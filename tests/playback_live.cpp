#include "core/apiclient.h"
#include "core/authmanager.h"
#include "core/configstore.h"
#include "core/playbackoptions.h"
#include "core/playbackprofiles.h"
#include "sessionguard.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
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

struct Session
{
    QTemporaryDir temporaryConfig;
};

bool prepareConfig(Session &session)
{
    const QString username = qEnvironmentVariable("REEL_TEST_USER");
    const QString password = qEnvironmentVariable("REEL_TEST_PASS");
    if (username.isEmpty() || password.isEmpty() || !session.temporaryConfig.isValid()) {
        return false;
    }
    qputenv("XDG_CONFIG_HOME", session.temporaryConfig.path().toUtf8());
    qputenv("XDG_CACHE_HOME", session.temporaryConfig.path().toUtf8());
    return true;
}

bool signIn(AuthManager &auth)
{
    auth.login(QStringLiteral("http://localhost:8096"),
               qEnvironmentVariable("REEL_TEST_USER"),
               qEnvironmentVariable("REEL_TEST_PASS"));
    if (!waitForSignal(&auth, &AuthManager::loginFinished)) {
        return false;
    }
    return auth.isAuthenticated();
}

ApiClient::Response waitForResponse(
    const std::function<void(ApiClient::Callback)> &request,
    int timeoutMs = 20000)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;
    ApiClient::Response response;

    QObject::connect(&timer, &QTimer::timeout, &loop, [&timedOut, &loop] {
        timedOut = true;
        loop.quit();
    });

    request([&response, &loop](const ApiClient::Response &value) {
        response = value;
        loop.quit();
    });

    timer.start(timeoutMs);
    loop.exec();
    if (timedOut) {
        response.error = ApiClient::Error::Timeout;
        response.message = QStringLiteral("timeout");
    }
    return response;
}

int videoHeight(const QJsonObject &source)
{
    for (const QJsonValue &value :
         source.value(QStringLiteral("MediaStreams")).toArray()) {
        const QJsonObject stream = value.toObject();
        if (stream.value(QStringLiteral("Type")).toString() == QStringLiteral("Video")) {
            return stream.value(QStringLiteral("Height")).toInt();
        }
    }
    return 0;
}

QString findTranscodingUrl(const QJsonObject &response)
{
    for (const QJsonValue &value :
         response.value(QStringLiteral("MediaSources")).toArray()) {
        const QJsonObject source = value.toObject();
        const QString url = source.value(QStringLiteral("TranscodingUrl")).toString();
        if (!url.isEmpty()) {
            return url;
        }
    }
    return QString();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    if (qEnvironmentVariable("REEL_TEST_USER").isEmpty()
        || qEnvironmentVariable("REEL_TEST_PASS").isEmpty()) {
        err() << "REEL_TEST_USER and REEL_TEST_PASS must be set" << Qt::endl;
        return 2;
    }

    Session session;
    if (!prepareConfig(session)) {
        return fail("session config", QStringLiteral("could not prepare a temporary config"));
    }

    ConfigStore config;
    ApiClient api;
    api.setClientVersion(QStringLiteral(REEL_VERSION));
    api.setDeviceId(config.ensureDeviceId());
    AuthManager auth(&config, &api);
    SessionGuard sessionGuard(&auth);

    if (!signIn(auth)) {
        return fail("session", QStringLiteral("could not sign in with the test account"));
    }
    ok("session");

    QUrlQuery itemsQuery;
    itemsQuery.addQueryItem(QStringLiteral("userId"), config.userId());
    itemsQuery.addQueryItem(QStringLiteral("includeItemTypes"),
                            QStringLiteral("Movie,Episode"));
    itemsQuery.addQueryItem(QStringLiteral("recursive"), QStringLiteral("true"));
    itemsQuery.addQueryItem(QStringLiteral("limit"), QStringLiteral("500"));
    itemsQuery.addQueryItem(QStringLiteral("fields"), QStringLiteral("MediaSources"));
    itemsQuery.addQueryItem(QStringLiteral("enableImages"), QStringLiteral("false"));
    itemsQuery.addQueryItem(QStringLiteral("sortBy"), QStringLiteral("DateCreated"));
    itemsQuery.addQueryItem(QStringLiteral("sortOrder"), QStringLiteral("Descending"));

    const ApiClient::Response itemsResponse = waitForResponse(
        [&api, &itemsQuery](ApiClient::Callback callback) {
            api.get(QStringLiteral("/Items"), itemsQuery, std::move(callback));
        });
    if (!itemsResponse.ok()) {
        return fail("playable items", itemsResponse.message);
    }
    const QJsonArray items =
        itemsResponse.json.object().value(QStringLiteral("Items")).toArray();
    if (items.isEmpty()) {
        return fail("playable items", QStringLiteral("the test account has no movies or episodes"));
    }

    QString directItemId;
    QJsonObject directSource;
    for (const QJsonValue &value : items) {
        const QJsonObject item = value.toObject();
        const QString itemId = item.value(QStringLiteral("Id")).toString();
        if (itemId.isEmpty()) {
            continue;
        }
        const QJsonObject requestBody = buildPlaybackInfoRequest(
            config.userId(), QStringLiteral("auto"), 0, false);
        const ApiClient::Response response = waitForResponse(
            [&api, &itemId, &requestBody](ApiClient::Callback callback) {
                api.post(QStringLiteral("/Items/") + itemId
                             + QStringLiteral("/PlaybackInfo"),
                         requestBody, std::move(callback));
            });
        if (!response.ok()) {
            continue;
        }
        for (const QJsonValue &sourceValue :
             response.json.object().value(QStringLiteral("MediaSources")).toArray()) {
            const QJsonObject source = sourceValue.toObject();
            if (source.value(QStringLiteral("SupportsDirectPlay")).toBool()) {
                directItemId = itemId;
                directSource = source;
                break;
            }
        }
        if (!directSource.isEmpty()) {
            break;
        }
    }
    if (directItemId.isEmpty()) {
        return fail("direct play",
                    QStringLiteral("no test item is direct playable with the mpv profile"));
    }
    ok("direct play profile");

    const QString transcodeItemId = items.first().toObject()
                                        .value(QStringLiteral("Id")).toString();
    const QJsonObject transcodeBody = buildPlaybackInfoRequest(
        config.userId(), QStringLiteral("480p-3"), 0, false);
    const ApiClient::Response transcodeResponse = waitForResponse(
        [&api, &transcodeItemId, &transcodeBody](ApiClient::Callback callback) {
            api.post(QStringLiteral("/Items/") + transcodeItemId
                         + QStringLiteral("/PlaybackInfo"),
                     transcodeBody, std::move(callback));
        });
    if (!transcodeResponse.ok()) {
        return fail("transcode info", transcodeResponse.message);
    }
    const QJsonObject transcodeRoot = transcodeResponse.json.object();
    const QJsonArray transcodeSources =
        transcodeRoot.value(QStringLiteral("MediaSources")).toArray();
    if (transcodeSources.isEmpty()) {
        return fail("transcode info", QStringLiteral("no media sources returned"));
    }

    const QJsonObject qualitySource = transcodeSources.first().toObject();
    const int height = videoHeight(qualitySource);
    const int bitrate = qualitySource.value(QStringLiteral("Bitrate")).toInt();
    const QString rawTranscodingUrl = findTranscodingUrl(transcodeRoot);
    if (rawTranscodingUrl.isEmpty()) {
        return fail("transcode url",
                    QStringLiteral("the server did not return a transcoding URL "
                                   "(height %1, bitrate %2)")
                        .arg(height)
                        .arg(bitrate));
    }
    if (rawTranscodingUrl.contains(QStringLiteral("api_key"), Qt::CaseInsensitive)) {
        ok("server returns an api_key in the transcode URL");
    }

    const QString resolved = resolveTranscodingUrl(config.serverUrl(), rawTranscodingUrl);
    if (resolved.isEmpty() || !resolved.startsWith(config.serverUrl())) {
        return fail("transcode url", resolved);
    }
    if (resolved.contains(QStringLiteral("api_key"), Qt::CaseInsensitive)) {
        return fail("transcode url", QStringLiteral("api_key was not removed"));
    }
    ok("transcode url");

    QNetworkAccessManager manager;
    QNetworkRequest playlistRequest{ QUrl(resolved) };
    playlistRequest.setRawHeader(
        "Authorization",
        ApiClient::makeAuthorizationHeader(config.deviceId(), config.accessToken(),
                                           QStringLiteral(REEL_VERSION)));
    playlistRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                                 QNetworkRequest::NoLessSafeRedirectPolicy);
    playlistRequest.setTransferTimeout(20000);

    int playlistStatus = 0;
    QByteArray playlistBody;
    {
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        bool timedOut = false;
        QObject::connect(&timer, &QTimer::timeout, &loop, [&timedOut, &loop] {
            timedOut = true;
            loop.quit();
        });
        QNetworkReply *reply = manager.get(playlistRequest);
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        timer.start(20000);
        loop.exec();
        if (timedOut) {
            reply->abort();
            reply->deleteLater();
            return fail("transcode playlist", QStringLiteral("timeout"));
        }
        playlistStatus =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        playlistBody = reply->readAll();
        reply->deleteLater();
    }
    if (playlistStatus != 200) {
        return fail("transcode playlist",
                    QStringLiteral("HTTP %1").arg(playlistStatus));
    }
    if (playlistBody.trimmed().isEmpty()) {
        return fail("transcode playlist", QStringLiteral("empty body"));
    }
    if (!playlistBody.contains("#EXTM3U")) {
        return fail("transcode playlist",
                    QStringLiteral("response is not an HLS playlist"));
    }
    ok("transcode playlist with header auth");

    bool hdrFound = false;
    QString hdrRangeType;
    for (const QJsonValue &value : items) {
        const QJsonObject item = value.toObject();
        for (const QJsonValue &sourceValue :
             item.value(QStringLiteral("MediaSources")).toArray()) {
            const QJsonObject source = sourceValue.toObject();
            const VideoRangeInfo info = detectVideoRange(
                source.value(QStringLiteral("MediaStreams")).toArray());
            if (info.hdr) {
                hdrFound = true;
                hdrRangeType = info.rangeType;
                break;
            }
        }
        if (hdrFound) {
            break;
        }
    }
    if (!hdrFound) {
        return fail("hdr metadata", QStringLiteral("no HDR item in the test library"));
    }
    if (hdrRangeLabel(hdrRangeType).isEmpty()) {
        return fail("hdr metadata", QStringLiteral("HDR item has no range label"));
    }
    ok("hdr metadata");

    sessionGuard.cleanup();
    if (auth.isAuthenticated()) {
        return fail("logout", QStringLiteral("still authenticated"));
    }
    ok("logout");

    out() << "all playback live checks passed" << Qt::endl;
    return 0;
}
