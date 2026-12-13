#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "sessionguard.h"
#include "testenv.h"
#include "core/homecontroller.h"
#include "core/librarycontroller.h"
#include "core/searchcontroller.h"
#include "core/settingscontroller.h"
#include "images/imagecache.h"
#include "models/latestrowsmodel.h"
#include "models/mediaitemmodel.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

namespace {

QTextStream &out()
{
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err()
{
    static QTextStream stream(stderr);
    return stream;
}

void ok(const char *name)
{
    out() << name << ": ok" << Qt::endl;
}

int fail(const char *name, const QString &detail)
{
    err() << name << ": FAIL";
    if (!detail.isEmpty()) {
        err() << " (" << detail << ")";
    }
    err() << Qt::endl;
    return 1;
}

template<typename Sender, typename Signal>
bool waitForSignal(Sender *sender, Signal signal, int timeoutMs = 30000)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;

    QObject::connect(&timer, &QTimer::timeout, &loop, [&timedOut, &loop] {
        timedOut = true;
        loop.quit();
    });
    const QMetaObject::Connection connection =
        QObject::connect(sender, signal, &loop, &QEventLoop::quit);

    timer.start(timeoutMs);
    loop.exec();
    QObject::disconnect(connection);
    return !timedOut;
}

struct Session
{
    bool ownsSession = false;
    QTemporaryDir temporaryConfig;
};

bool prepareConfig(Session &session)
{
    const QString username = testUser();
    const QString password = testPass();
    if (username.isEmpty() || password.isEmpty()) {
        return false;
    }

    if (!session.temporaryConfig.isValid()) {
        return false;
    }

    qputenv("XDG_CONFIG_HOME", session.temporaryConfig.path().toUtf8());
    qputenv("XDG_CACHE_HOME", session.temporaryConfig.path().toUtf8());
    return true;
}

bool signIn(ConfigStore &config,
            ApiClient &api,
            AuthManager &auth)
{
    Q_UNUSED(config)
    Q_UNUSED(api)
    auth.login(QStringLiteral("http://localhost:8096"),
               testUser(),
               testPass());
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return false;
    }
    return auth.isAuthenticated();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    if (testUser().isEmpty()
        || testPass().isEmpty()) {
        err() << "RILFIN_TEST_USER and RILFIN_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    Session session;
    if (!prepareConfig(session)) {
        return fail("session config", QStringLiteral("could not prepare a temporary config"));
    }
    session.ownsSession = true;

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(RILFIN_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);
    SessionGuard sessionGuard(&auth);

    if (!signIn(config, api, auth)) {
        return fail("session", QStringLiteral("could not sign in with the test account"));
    }
    ok("session");

    HomeController home(&config, &api);
    home.loadForUser(config.userId());
    if (!waitForSignal(&home, &HomeController::loaded)) {
        return fail("home", QStringLiteral("timeout"));
    }
    if (home.libraries().isEmpty()) {
        return fail("home libraries", QStringLiteral("empty"));
    }
    ok("home libraries");

    {
        const QVariantList before = home.allLibraries();
        if (before.size() < 2) {
            return fail("library reorder", QStringLiteral("not enough libraries"));
        }
        const QString firstId = before.at(0).toMap().value(QStringLiteral("id")).toString();
        const QString secondId = before.at(1).toMap().value(QStringLiteral("id")).toString();
        home.moveLibrary(secondId, -1);
        const QVariantList moved = home.allLibraries();
        if (moved.value(0).toMap().value(QStringLiteral("id")).toString() != secondId) {
            return fail("library reorder", QStringLiteral("order did not change"));
        }
        home.moveLibrary(secondId, 1);
        const QVariantList restored = home.allLibraries();
        if (restored.value(0).toMap().value(QStringLiteral("id")).toString() != firstId) {
            return fail("library reorder", QStringLiteral("order was not restored"));
        }
        ok("library reorder");

        home.setLibraryHidden(secondId, true);
        bool hiddenFromRail = true;
        for (const QVariant &value : home.libraries()) {
            if (value.toMap().value(QStringLiteral("id")).toString() == secondId) {
                hiddenFromRail = false;
                break;
            }
        }
        if (!hiddenFromRail) {
            return fail("library hiding", QStringLiteral("hidden library still visible"));
        }
        home.setLibraryHidden(secondId, false);
        bool visibleAgain = false;
        for (const QVariant &value : home.libraries()) {
            if (value.toMap().value(QStringLiteral("id")).toString() == secondId) {
                visibleAgain = true;
                break;
            }
        }
        if (!visibleAgain) {
            return fail("library hiding", QStringLiteral("show did not restore the library"));
        }
        ok("library hiding");

        const QString originalIcon =
            home.allLibraries().at(0).toMap().value(QStringLiteral("iconKind")).toString();
        home.setLibraryIcon(firstId, QStringLiteral("popcorn"));
        if (home.allLibraries().at(0).toMap().value(QStringLiteral("iconKind")).toString()
            != QStringLiteral("popcorn")) {
            return fail("library icon picker", QStringLiteral("icon did not update"));
        }
        {
            ConfigStore reloaded;
            if (reloaded.libraryIcon(firstId) != QStringLiteral("popcorn")) {
                return fail("library icon picker", QStringLiteral("icon did not persist"));
            }
        }
        home.setLibraryIcon(firstId, QString());
        if (home.allLibraries().at(0).toMap().value(QStringLiteral("iconKind")).toString()
            != originalIcon) {
            return fail("library icon picker", QStringLiteral("default icon not restored"));
        }
        ok("library icon picker");
    }

    LibraryController libraryController(&config, &api);
    bool libraryLoaded = false;
    for (const QVariant &value : home.libraries()) {
        const QVariantMap library = value.toMap();
        libraryController.load(library.value(QStringLiteral("id")).toString(),
                               library.value(QStringLiteral("name")).toString(),
                               library.value(QStringLiteral("collectionType")).toString());
        if (!waitForSignal(&libraryController, &LibraryController::loaded)) {
            return fail("library load", QStringLiteral("timeout"));
        }
        if (libraryController.errorMessage().isEmpty()
            && libraryController.items()->count() > 0) {
            libraryLoaded = true;
            break;
        }
    }
    if (!libraryLoaded) {
        return fail("library items", QStringLiteral("all libraries empty"));
    }
    if (libraryController.totalCount() < libraryController.items()->count()) {
        return fail("library paging", QStringLiteral("inconsistent total"));
    }
    ok("library grid page");

    libraryController.setSort(QStringLiteral("dateAdded"));
    if (!waitForSignal(&libraryController, &LibraryController::loaded)) {
        return fail("library sort", QStringLiteral("timeout"));
    }
    if (libraryController.items()->count() == 0) {
        return fail("library sort", QStringLiteral("empty after sort"));
    }
    libraryController.setFilter(QStringLiteral("unwatched"));
    if (!waitForSignal(&libraryController, &LibraryController::loaded)) {
        return fail("library filter", QStringLiteral("timeout"));
    }
    for (const MediaItem &item : libraryController.items()->items()) {
        if (item.played) {
            return fail("library filter", QStringLiteral("played item in unwatched filter"));
        }
    }
    ok("library sort and filter");

    libraryController.setFilter(QStringLiteral("all"));
    if (!waitForSignal(&libraryController, &LibraryController::loaded)) {
        return fail("library filter reset", QStringLiteral("timeout"));
    }
    libraryController.refreshFilters();
    if (!waitForSignal(&libraryController, &LibraryController::filtersChanged)) {
        return fail("library facets", QStringLiteral("timeout"));
    }
    if (libraryController.availableGenres().isEmpty()) {
        return fail("library facets", QStringLiteral("no genres available"));
    }
    const QString genre = libraryController.availableGenres().first();
    const int unfilteredTotal = libraryController.totalCount();
    libraryController.setSelectedGenres({ genre });
    if (!waitForSignal(&libraryController, &LibraryController::loaded)) {
        return fail("library genre filter", QStringLiteral("timeout"));
    }
    if (!libraryController.filtersActive()
        || libraryController.activeFilterCount() != 1) {
        return fail("library genre filter", QStringLiteral("filter state not active"));
    }
    for (const MediaItem &item : libraryController.items()->items()) {
        if (!item.genres.contains(genre)) {
            return fail("library genre filter",
                        QStringLiteral("item does not match genre %1").arg(genre));
        }
    }
    const int filteredTotal = libraryController.totalCount();
    libraryController.clearFilters();
    if (!waitForSignal(&libraryController, &LibraryController::loaded)) {
        return fail("library filter clear", QStringLiteral("timeout"));
    }
    if (libraryController.filtersActive()
        || libraryController.totalCount() < filteredTotal) {
        return fail("library filter clear", QStringLiteral("filters did not reset"));
    }
    Q_UNUSED(unfilteredTotal)
    ok("library advanced filters");

    SearchController search(&config, &api);
    search.setQuery(QStringLiteral("interstellar"));
    if (!waitForSignal(&search, &SearchController::loaded)) {
        return fail("search", QStringLiteral("timeout"));
    }
    if (search.resultCount() == 0) {
        return fail("search", QStringLiteral("no results"));
    }
    ok("search");

    const QString oldQuery = search.query();
    search.setQuery(QStringLiteral("inter"));
    search.setQuery(QStringLiteral("interstellar"));
    if (!waitForSignal(&search, &SearchController::loaded)) {
        return fail("search debounce", QStringLiteral("timeout"));
    }
    if (search.query() != QStringLiteral("interstellar") || search.resultCount() == 0) {
        return fail("search debounce", QStringLiteral("stale results"));
    }
    Q_UNUSED(oldQuery)
    ok("search debounce and stale cancellation");

    ImageDiskCache cache;
    SettingsController settings(&config, &auth, &cache);
    settings.setImageCacheLimitMb(128);
    if (config.imageCacheLimitMb() != 128) {
        return fail("settings cache limit", QStringLiteral("preference not applied"));
    }
    if (cache.limitBytes() != 128LL * 1024LL * 1024LL) {
        return fail("settings cache limit", QStringLiteral("cache limit not applied"));
    }
    ok("settings cache limit");

    if (settings.scrollSpeed() != QStringLiteral("normal")
        || !qFuzzyCompare(settings.scrollSpeedMultiplier(), 1.0)) {
        return fail("scroll speed default", QStringLiteral("expected normal 1.0x"));
    }
    settings.setScrollSpeed(QStringLiteral("slow"));
    if (settings.scrollSpeed() != QStringLiteral("slow")
        || !qFuzzyCompare(settings.scrollSpeedMultiplier(), 0.5)) {
        return fail("scroll speed slow", QStringLiteral("expected slow 0.5x"));
    }
    settings.setScrollSpeed(QStringLiteral("fast"));
    if (settings.scrollSpeed() != QStringLiteral("fast")
        || !qFuzzyCompare(settings.scrollSpeedMultiplier(), 1.5)) {
        return fail("scroll speed fast", QStringLiteral("expected fast 1.5x"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.scrollSpeed() != QStringLiteral("fast")) {
            return fail("scroll speed persist", QStringLiteral("not persisted"));
        }
    }
    settings.setScrollSpeed(QStringLiteral("normal"));
    ok("scroll speed setting");

    if (settings.playbackQuality() != QStringLiteral("auto")
        || settings.directPlayOnly()) {
        return fail("playback defaults", QStringLiteral("expected auto and transcoding allowed"));
    }
    settings.setPlaybackQuality(QStringLiteral("720p-6"));
    settings.setDirectPlayOnly(true);
    if (settings.playbackQuality() != QStringLiteral("720p-6") || !settings.directPlayOnly()) {
        return fail("playback settings", QStringLiteral("preferences not applied"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.playbackQuality() != QStringLiteral("720p-6")
            || !reloaded.isDirectPlayOnly()) {
            return fail("playback settings persist", QStringLiteral("not persisted"));
        }
    }
    settings.setPlaybackQuality(QStringLiteral("auto"));
    settings.setDirectPlayOnly(false);
    ok("playback quality and direct-only settings");

    if (settings.autoSkipSegments()) {
        return fail("auto-skip default", QStringLiteral("expected off"));
    }
    settings.setAutoSkipSegments(true);
    if (!settings.autoSkipSegments()) {
        return fail("auto-skip setting", QStringLiteral("preference not applied"));
    }
    {
        ConfigStore reloaded;
        if (!reloaded.autoSkipSegments()) {
            return fail("auto-skip persist", QStringLiteral("not persisted"));
        }
    }
    settings.setAutoSkipSegments(false);
    ok("auto-skip segments setting");

    config.setRepeatMode(QStringLiteral("all"));
    config.setShuffleEnabled(true);
    if (!config.save()) {
        return fail("queue modes", QStringLiteral("could not save config"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.repeatMode() != QStringLiteral("all")
            || !reloaded.shuffleEnabled()) {
            return fail("queue modes persist", QStringLiteral("not persisted"));
        }
    }
    config.setRepeatMode(QStringLiteral("off"));
    config.setShuffleEnabled(false);
    ok("queue mode settings");

    settings.setAudioPassthrough(true);
    settings.setAudioExclusive(true);
    settings.setHdrToneMapping(QStringLiteral("bt.2390"));
    if (!settings.audioPassthrough() || !settings.audioExclusive()
        || settings.hdrToneMapping() != QStringLiteral("bt.2390")) {
        return fail("audio and hdr settings", QStringLiteral("preferences not applied"));
    }
    {
        ConfigStore reloaded;
        if (!reloaded.audioPassthrough() || !reloaded.audioExclusive()
            || reloaded.hdrToneMapping() != QStringLiteral("bt.2390")) {
            return fail("audio and hdr settings persist", QStringLiteral("not persisted"));
        }
    }
    settings.setAudioPassthrough(false);
    settings.setAudioExclusive(false);
    settings.setHdrToneMapping(QStringLiteral("auto"));
    ok("audio and hdr settings");

    config.setAudioDevice(QStringLiteral("test-output"));
    if (!config.save()) {
        return fail("audio device setting", QStringLiteral("could not save config"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.audioDevice() != QStringLiteral("test-output")) {
            return fail("audio device persist", QStringLiteral("not persisted"));
        }
    }
    config.setAudioDevice(QStringLiteral("auto"));
    ok("audio device setting");

    settings.setSubtitleSize(QStringLiteral("large"));
    settings.setSubtitleBackground(QStringLiteral("solid"));
    settings.setSubtitlePosition(QStringLiteral("raised"));
    if (settings.subtitleSize() != QStringLiteral("large")
        || settings.subtitleBackground() != QStringLiteral("solid")
        || settings.subtitlePosition() != QStringLiteral("raised")) {
        return fail("subtitle style settings", QStringLiteral("preferences not applied"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.subtitleSize() != QStringLiteral("large")
            || reloaded.subtitleBackground() != QStringLiteral("solid")
            || reloaded.subtitlePosition() != QStringLiteral("raised")) {
            return fail("subtitle style persist", QStringLiteral("not persisted"));
        }
    }
    settings.setSubtitleSize(QStringLiteral("normal"));
    settings.setSubtitleBackground(QStringLiteral("translucent"));
    settings.setSubtitlePosition(QStringLiteral("bottom"));
    ok("subtitle style settings");

    settings.setTimeDisplay(QStringLiteral("remaining"));
    if (settings.timeDisplay() != QStringLiteral("remaining")) {
        return fail("time display setting", QStringLiteral("not applied"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.timeDisplay() != QStringLiteral("remaining")) {
            return fail("time display persist", QStringLiteral("not persisted"));
        }
    }
    settings.setTimeDisplay(QStringLiteral("endsAt"));
    ok("time display setting");

    config.setHiddenLibraryIds({ QStringLiteral("library-b"), QStringLiteral("library-c") });
    config.setLibraryOrderIds({ QStringLiteral("library-c"), QStringLiteral("library-b") });
    if (!config.save()) {
        return fail("library preferences", QStringLiteral("could not save config"));
    }
    {
        ConfigStore reloaded;
        if (reloaded.hiddenLibraryIds() != QStringList{ QStringLiteral("library-b"),
                                                        QStringLiteral("library-c") }) {
            return fail("library preferences", QStringLiteral("hidden ids not persisted"));
        }
        if (reloaded.libraryOrderIds() != QStringList{ QStringLiteral("library-c"),
                                                       QStringLiteral("library-b") }) {
            return fail("library preferences", QStringLiteral("order ids not persisted"));
        }
    }
    ok("library preferences persist");

    cache.setLimitBytes(64LL * 1024LL * 1024LL);
    const QString key = QStringLiteral("test/image/key");
    const QByteArray payload(2048, 'x');
    cache.write(key, payload);
    if (cache.read(key) != payload) {
        return fail("image disk cache", QStringLiteral("read/write mismatch"));
    }
    if (cache.sizeBytes() < payload.size()) {
        return fail("image disk cache", QStringLiteral("size not counted"));
    }
    cache.clear();
    if (cache.sizeBytes() != 0 || !cache.read(key).isEmpty()) {
        return fail("image disk cache", QStringLiteral("clear failed"));
    }
    ok("image disk cache read/write/clear");

    if (session.ownsSession) {
        auth.logout();
        if (!waitForSignal(&auth, &AuthManager::logoutFinished)) {
            return fail("logout", QStringLiteral("timeout"));
        }
        if (auth.isAuthenticated()) {
            return fail("logout", QStringLiteral("still authenticated"));
        }
        ok("logout");
    }

    out() << "all feature live checks passed" << Qt::endl;
    return 0;
}
