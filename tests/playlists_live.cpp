#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "core/homecontroller.h"
#include "core/librarycontroller.h"
#include "core/playlistcontroller.h"
#include "models/mediaitemmodel.h"
#include "sessionguard.h"
#include "testenv.h"

#include <QCoreApplication>
#include <QDateTime>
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

bool prepareConfig(QTemporaryDir &temporaryConfig)
{
    if (!temporaryConfig.isValid()) {
        return false;
    }
    qputenv("XDG_CONFIG_HOME", temporaryConfig.path().toUtf8());
    qputenv("XDG_CACHE_HOME", temporaryConfig.path().toUtf8());
    return true;
}

bool signIn(ConfigStore &config, ApiClient &api, AuthManager &auth)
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

QStringList findPlayableItems(ConfigStore &config, ApiClient &api,
                              HomeController &home)
{
    home.loadForUser(config.userId());
    if (!waitForSignal(&home, &HomeController::loaded)) {
        return {};
    }

    LibraryController library(&config, &api);
    for (const QVariant &value : home.libraries()) {
        const QVariantMap entry = value.toMap();
        library.load(entry.value(QStringLiteral("id")).toString(),
                     entry.value(QStringLiteral("name")).toString(),
                     entry.value(QStringLiteral("collectionType")).toString());
        if (!waitForSignal(&library, &LibraryController::loaded)) {
            continue;
        }
        QStringList ids;
        for (const MediaItem &item : library.items()->items()) {
            if (!item.id.isEmpty()) {
                ids.append(item.id);
            }
            if (ids.size() >= 2) {
                return ids;
            }
        }
    }
    return {};
}

struct PlaylistCleanup
{
    PlaylistController *controller = nullptr;
    QString playlistId;

    ~PlaylistCleanup()
    {
        if (!controller || playlistId.isEmpty()) {
            return;
        }
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        const QMetaObject::Connection connection = QObject::connect(
            controller, &PlaylistController::operationFinished, &loop,
            [&loop](bool, const QString &) { loop.quit(); });
        controller->deletePlaylist(playlistId);
        timer.start(15000);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        loop.exec();
        QObject::disconnect(connection);
    }
};

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    if (testUser().isEmpty()
        || testPass().isEmpty()) {
        err() << "RILFIN_TEST_USER and RILFIN_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    QTemporaryDir temporaryConfig;
    if (!prepareConfig(temporaryConfig)) {
        return fail("session config", QStringLiteral("could not prepare a temporary config"));
    }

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
    const QStringList itemIds = findPlayableItems(config, api, home);
    if (itemIds.size() < 2) {
        return fail("playlist items", QStringLiteral("need two library items"));
    }
    ok("found library items");

    PlaylistController playlists(&config, &api);
    playlists.loadForUser(config.userId());
    if (!waitForSignal(&playlists, &PlaylistController::playlistsLoaded)) {
        return fail("playlists load", QStringLiteral("timeout"));
    }
    if (!playlists.errorMessage().isEmpty()) {
        return fail("playlists load", playlists.errorMessage());
    }
    const int initialCount = playlists.playlists()->count();
    ok("playlists load");

    PlaylistCleanup cleanup{ &playlists, QString() };
    QString createdId;
    QObject::connect(&playlists, &PlaylistController::created,
                     [&createdId](const QString &id) { createdId = id; });

    const QString name = QStringLiteral("Rilfin test playlist %1")
        .arg(QDateTime::currentSecsSinceEpoch());
    {
        bool operationOk = false;
        const QMetaObject::Connection connection = QObject::connect(
            &playlists, &PlaylistController::operationFinished,
            [&operationOk](bool ok, const QString &) { operationOk = ok; });
        playlists.createPlaylist(name);
        if (!waitForSignal(&playlists, &PlaylistController::operationFinished)) {
            QObject::disconnect(connection);
            return fail("playlist create", QStringLiteral("timeout"));
        }
        QObject::disconnect(connection);
        if (!operationOk || createdId.isEmpty()) {
            return fail("playlist create", QStringLiteral("no playlist id"));
        }
        cleanup.playlistId = createdId;
        ok("playlist create");
    }

    for (const QString &itemId : itemIds) {
        bool operationOk = false;
        const QMetaObject::Connection connection = QObject::connect(
            &playlists, &PlaylistController::operationFinished,
            [&operationOk](bool ok, const QString &) { operationOk = ok; });
        playlists.addItemToPlaylist(createdId, itemId);
        if (!waitForSignal(&playlists, &PlaylistController::operationFinished)) {
            QObject::disconnect(connection);
            return fail("playlist add", QStringLiteral("timeout"));
        }
        QObject::disconnect(connection);
        if (!operationOk) {
            return fail("playlist add", playlists.errorMessage());
        }
    }
    ok("playlist add items");

    playlists.loadPlaylist(createdId, name);
    if (!waitForSignal(&playlists, &PlaylistController::entriesLoaded)) {
        return fail("playlist entries", QStringLiteral("timeout"));
    }
    if (playlists.entries()->count() != 2) {
        return fail("playlist entries",
                    QStringLiteral("expected 2 entries, got %1")
                        .arg(playlists.entries()->count()));
    }
    for (const MediaItem &item : playlists.entries()->items()) {
        if (item.playlistItemId.isEmpty()) {
            return fail("playlist entry ids", QStringLiteral("missing PlaylistItemId"));
        }
    }
    const QString firstId = playlists.entries()->items().at(0).id;
    const QString secondId = playlists.entries()->items().at(1).id;
    ok("playlist entries and entry ids");

    {
        bool operationOk = false;
        const QMetaObject::Connection connection = QObject::connect(
            &playlists, &PlaylistController::operationFinished,
            [&operationOk](bool ok, const QString &) { operationOk = ok; });
        playlists.moveEntry(0, 1);
        if (!waitForSignal(&playlists, &PlaylistController::operationFinished)) {
            QObject::disconnect(connection);
            return fail("playlist move", QStringLiteral("timeout"));
        }
        QObject::disconnect(connection);
        if (!operationOk) {
            return fail("playlist move", playlists.errorMessage());
        }
    }
    playlists.reloadEntries();
    if (!waitForSignal(&playlists, &PlaylistController::entriesLoaded)) {
        return fail("playlist move reload", QStringLiteral("timeout"));
    }
    if (playlists.entries()->count() != 2
        || playlists.entries()->items().at(0).id != secondId
        || playlists.entries()->items().at(1).id != firstId) {
        return fail("playlist move", QStringLiteral("order did not change"));
    }
    ok("playlist move");

    {
        bool operationOk = false;
        const QMetaObject::Connection connection = QObject::connect(
            &playlists, &PlaylistController::operationFinished,
            [&operationOk](bool ok, const QString &) { operationOk = ok; });
        playlists.removeEntry(0);
        if (!waitForSignal(&playlists, &PlaylistController::operationFinished)) {
            QObject::disconnect(connection);
            return fail("playlist remove", QStringLiteral("timeout"));
        }
        QObject::disconnect(connection);
        if (!operationOk) {
            return fail("playlist remove", playlists.errorMessage());
        }
    }
    playlists.reloadEntries();
    if (!waitForSignal(&playlists, &PlaylistController::entriesLoaded)) {
        return fail("playlist remove reload", QStringLiteral("timeout"));
    }
    if (playlists.entries()->count() != 1) {
        return fail("playlist remove",
                    QStringLiteral("expected 1 entry, got %1")
                        .arg(playlists.entries()->count()));
    }
    ok("playlist remove");

    {
        bool operationOk = false;
        const QMetaObject::Connection connection = QObject::connect(
            &playlists, &PlaylistController::operationFinished,
            [&operationOk](bool ok, const QString &) { operationOk = ok; });
        playlists.deletePlaylist(createdId);
        if (!waitForSignal(&playlists, &PlaylistController::operationFinished)) {
            QObject::disconnect(connection);
            return fail("playlist delete", QStringLiteral("timeout"));
        }
        QObject::disconnect(connection);
        if (!operationOk) {
            return fail("playlist delete", playlists.errorMessage());
        }
        cleanup.playlistId.clear();
    }
    playlists.refresh();
    if (!waitForSignal(&playlists, &PlaylistController::playlistsLoaded)) {
        return fail("playlist delete reload", QStringLiteral("timeout"));
    }
    if (playlists.playlists()->count() >= initialCount + 1) {
        return fail("playlist delete", QStringLiteral("playlist still listed"));
    }
    ok("playlist delete");

    out() << "all playlist live checks passed" << Qt::endl;
    return 0;
}
