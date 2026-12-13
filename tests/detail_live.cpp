#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "sessionguard.h"
#include "testenv.h"
#include "core/detailcontroller.h"
#include "models/mediaitemmodel.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QUrlQuery>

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

template<typename Predicate>
bool waitForCondition(Predicate predicate, int timeoutMs = 5000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        if (predicate()) {
            return true;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QThread::msleep(10);
    }
    return predicate();
}

bool fetch(ApiClient &api, const QString &path, const QUrlQuery &query, QJsonDocument *document)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool done = false;
    bool success = false;

    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    api.get(path, query, [&](const ApiClient::Response &response) {
        if (response.ok()) {
            *document = response.json;
            success = true;
        }
        done = true;
        loop.quit();
    });

    timer.start(30000);
    loop.exec();
    return done && success;
}

QStringList itemIds(ApiClient &api, const QString &userId, const QString &types)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), userId);
    query.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("includeItemTypes"), types);
    query.addQueryItem(QStringLiteral("limit"), QStringLiteral("30"));
    query.addQueryItem(QStringLiteral("fields"), QStringLiteral("Id,Name,Type,ChildCount"));

    QJsonDocument document;
    if (!fetch(api, QStringLiteral("/Items"), query, &document)) {
        return {};
    }
    QStringList ids;
    for (const QJsonValue &value :
         document.object().value(QStringLiteral("Items")).toArray()) {
        const QString id = value.toObject().value(QStringLiteral("Id")).toString();
        if (!id.isEmpty()) {
            ids.append(id);
        }
    }
    return ids;
}

QString firstItemId(ApiClient &api, const QString &userId, const QString &types)
{
    return itemIds(api, userId, types).value(0);
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    const QString username = testUser();
    const QString password = testPass();
    if (username.isEmpty() || password.isEmpty()) {
        err() << "RILFIN_TEST_USER and RILFIN_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    QTemporaryDir temporaryConfig;
    if (!temporaryConfig.isValid()) {
        return fail("temporary config", QStringLiteral("could not create directory"));
    }
    qputenv("XDG_CONFIG_HOME", temporaryConfig.path().toUtf8());

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(RILFIN_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);
    SessionGuard sessionGuard(&auth);

    auth.login(QStringLiteral("http://localhost:8096"), username, password);
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return fail("login", QStringLiteral("timeout"));
    }
    if (!auth.isAuthenticated()) {
        return fail("login", auth.errorCode());
    }
    ok("login");

    DetailController detail(&config, &api);

    const QString seriesId = firstItemId(api, config.userId(), QStringLiteral("Series"));
    if (seriesId.isEmpty()) {
        return fail("find series", QStringLiteral("none found"));
    }

    detail.load(seriesId);
    if (!waitForSignal(&detail, &DetailController::loaded)) {
        return fail("load series", QStringLiteral("timeout"));
    }
    if (detail.item().value(QStringLiteral("id")).toString() != seriesId) {
        return fail("load series", detail.errorMessage());
    }
    if (detail.seasons().isEmpty()) {
        return fail("series seasons", QStringLiteral("no seasons"));
    }
    if (detail.episodes()->count() == 0) {
        return fail("series episodes", QStringLiteral("no episodes"));
    }
    if (!detail.playEnabled() || detail.playItemId().isEmpty()) {
        return fail("series play target", QStringLiteral("not playable"));
    }
    ok("series detail with seasons and episodes");

    const QString episodeId = detail.episodes()->itemIdAt(0);
    if (episodeId.isEmpty()) {
        return fail("episode item id", QStringLiteral("empty"));
    }
    detail.load(episodeId);
    if (!waitForSignal(&detail, &DetailController::loaded)) {
        return fail("load episode", QStringLiteral("timeout"));
    }
    if (detail.item().value(QStringLiteral("type")).toString() != QStringLiteral("Episode")) {
        return fail("episode detail", detail.errorMessage());
    }
    if (!detail.playEnabled()) {
        return fail("episode play target", QStringLiteral("not playable"));
    }
    ok("episode detail");

    const QStringList movieIds = itemIds(api, config.userId(), QStringLiteral("Movie"));
    if (movieIds.isEmpty()) {
        return fail("find movie", QStringLiteral("none found"));
    }
    bool metadataOk = false;
    QString metadataError;
    for (const QString &movieId : movieIds) {
        detail.load(movieId);
        if (!waitForSignal(&detail, &DetailController::loaded)) {
            return fail("load movie", QStringLiteral("timeout"));
        }
        waitForCondition([&detail] { return detail.similar()->count() > 0; }, 4000);
        if (detail.item().value(QStringLiteral("type")).toString()
            != QStringLiteral("Movie")) {
            return fail("movie detail", detail.errorMessage());
        }
        if (!detail.playEnabled()) {
            metadataError = QStringLiteral("not playable");
            continue;
        }
        const QVariantList cast = detail.item().value(QStringLiteral("cast")).toList();
        if (cast.isEmpty()) {
            metadataError = QStringLiteral("no people returned");
            continue;
        }
        bool hasDirector = false;
        for (const QVariant &value : cast) {
            const QStringList roles = value.toMap().value(QStringLiteral("role"))
                                          .toString()
                                          .split(QStringLiteral(", "),
                                                 Qt::SkipEmptyParts);
            if (roles.contains(QStringLiteral("Director"))) {
                hasDirector = true;
                break;
            }
        }
        if (!hasDirector) {
            metadataError = QStringLiteral("directors are not listed first");
            continue;
        }
        QSet<QString> castIds;
        bool duplicateCast = false;
        for (const QVariant &value : cast) {
            const QString id = value.toMap().value(QStringLiteral("id")).toString();
            if (id.isEmpty() || castIds.contains(id)) {
                duplicateCast = true;
                break;
            }
            castIds.insert(id);
        }
        if (duplicateCast) {
            metadataError = QStringLiteral("cast contains duplicate people");
            continue;
        }
        if (detail.item().value(QStringLiteral("badges")).toList().isEmpty()) {
            metadataError = QStringLiteral("no stream badges");
            continue;
        }
        if (detail.item().value(QStringLiteral("details")).toList().isEmpty()) {
            metadataError = QStringLiteral("no detail rows");
            continue;
        }
        if (detail.similar()->count() == 0) {
            metadataError = QStringLiteral("no similar titles");
            continue;
        }
        metadataOk = true;
        break;
    }
    if (!metadataOk) {
        return fail("movie metadata, cast and similar", metadataError);
    }
    ok("movie metadata, cast and similar");

    const bool watchedBefore = detail.isWatched();
    detail.toggleWatched();
    if (!waitForSignal(&detail, &DetailController::watchedChanged)) {
        return fail("toggle watched on", QStringLiteral("timeout"));
    }
    if (detail.isWatched() == watchedBefore) {
        return fail("toggle watched on", QStringLiteral("state did not change"));
    }
    detail.toggleWatched();
    if (!waitForSignal(&detail, &DetailController::watchedChanged)) {
        return fail("toggle watched off", QStringLiteral("timeout"));
    }
    if (detail.isWatched() != watchedBefore) {
        return fail("toggle watched off", QStringLiteral("state was not restored"));
    }
    ok("watched toggle round trip");

    const bool favoriteBefore = detail.isFavorite();
    detail.toggleFavorite();
    if (!waitForSignal(&detail, &DetailController::favoriteChanged)) {
        return fail("toggle favorite on", QStringLiteral("timeout"));
    }
    if (detail.isFavorite() == favoriteBefore) {
        return fail("toggle favorite on", QStringLiteral("state did not change"));
    }
    detail.toggleFavorite();
    if (!waitForSignal(&detail, &DetailController::favoriteChanged)) {
        return fail("toggle favorite off", QStringLiteral("timeout"));
    }
    if (detail.isFavorite() != favoriteBefore) {
        return fail("toggle favorite off", QStringLiteral("state was not restored"));
    }
    ok("favorite toggle round trip");

    const QString ratingBefore = detail.ratingState();
    if (ratingBefore != QStringLiteral("none")) {
        detail.setRatingState(QStringLiteral("none"));
        if (!waitForSignal(&detail, &DetailController::ratingChanged)) {
            return fail("rating reset", QStringLiteral("timeout"));
        }
    }
    detail.setRatingState(QStringLiteral("like"));
    if (!waitForSignal(&detail, &DetailController::ratingChanged)
        || detail.ratingState() != QStringLiteral("like")) {
        return fail("rating like", detail.ratingState());
    }
    detail.setRatingState(QStringLiteral("dislike"));
    if (!waitForSignal(&detail, &DetailController::ratingChanged)
        || detail.ratingState() != QStringLiteral("dislike")) {
        return fail("rating dislike", detail.ratingState());
    }
    detail.setRatingState(QStringLiteral("none"));
    if (!waitForSignal(&detail, &DetailController::ratingChanged)
        || detail.ratingState() != QStringLiteral("none")) {
        return fail("rating clear", detail.ratingState());
    }
    if (ratingBefore != QStringLiteral("none")) {
        detail.setRatingState(ratingBefore);
        if (!waitForSignal(&detail, &DetailController::ratingChanged)) {
            return fail("rating restore", QStringLiteral("timeout"));
        }
    }
    ok("rating round trip");

    auth.logout();
    if (!waitForSignal(&auth, &AuthManager::logoutFinished)) {
        return fail("logout", QStringLiteral("timeout"));
    }
    ok("logout");

    out() << "all detail live checks passed" << Qt::endl;
    return 0;
}
