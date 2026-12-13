#include "apiclient.h"

#include <QJsonParseError>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSysInfo>

namespace {

QString escapeHeaderValue(const QString &value)
{
    QString escaped = value;
    escaped.replace('\\', QStringLiteral("\\\\"));
    escaped.replace('"', QStringLiteral("\\\""));
    return escaped;
}

} // namespace

ApiClient::ApiClient(QObject *parent)
    : QObject(parent)
{
}

void ApiClient::setBaseUrl(const QUrl &url)
{
    m_baseUrl = url;
}

QUrl ApiClient::baseUrl() const
{
    return m_baseUrl;
}

void ApiClient::setDeviceId(const QString &deviceId)
{
    m_deviceId = deviceId;
}

void ApiClient::setToken(const QString &token)
{
    m_token = token;
}

void ApiClient::setClientVersion(const QString &version)
{
    m_clientVersion = version;
}

void ApiClient::setTimeout(int milliseconds)
{
    m_timeoutMs = milliseconds;
}

void ApiClient::get(const QString &path, Callback callback)
{
    get(path, QUrlQuery(), std::move(callback));
}

void ApiClient::get(const QString &path, const QUrlQuery &query, Callback callback)
{
    send(QNetworkAccessManager::GetOperation, path, query, nullptr, true, std::move(callback));
}

void ApiClient::post(const QString &path, const QJsonObject &body, Callback callback)
{
    send(QNetworkAccessManager::PostOperation, path, QUrlQuery(), &body, true, std::move(callback));
}

void ApiClient::post(const QString &path, const QUrlQuery &query, Callback callback)
{
    send(QNetworkAccessManager::PostOperation, path, query, nullptr, false, std::move(callback));
}

void ApiClient::post(const QString &path, Callback callback)
{
    send(QNetworkAccessManager::PostOperation, path, QUrlQuery(), nullptr, false, std::move(callback));
}

void ApiClient::del(const QString &path, const QUrlQuery &query, Callback callback)
{
    send(QNetworkAccessManager::DeleteOperation, path, query, nullptr, false, std::move(callback));
}

void ApiClient::del(const QString &path, Callback callback)
{
    del(path, QUrlQuery(), std::move(callback));
}

void ApiClient::send(QNetworkAccessManager::Operation operation,
                     const QString &path,
                     const QUrlQuery &query,
                     const QJsonObject *body,
                     bool expectJson,
                     Callback callback)
{
    QNetworkRequest request(buildUrl(path, query));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("Authorization", authorizationHeader());
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setTransferTimeout(m_timeoutMs);

    QNetworkReply *reply = nullptr;
    if (operation == QNetworkAccessManager::PostOperation) {
        const QByteArray payload = body ? QJsonDocument(*body).toJson(QJsonDocument::Compact) : QByteArray();
        reply = m_manager.post(request, payload);
    } else if (operation == QNetworkAccessManager::DeleteOperation) {
        reply = m_manager.deleteResource(request);
    } else {
        reply = m_manager.get(request);
    }

    connect(reply, &QNetworkReply::finished, this,
            [reply, expectJson, callback = std::move(callback)]() {
                const QByteArray body = reply->readAll();
                const Response response = buildResponse(reply, body, expectJson);
                reply->deleteLater();
                if (callback) {
                    callback(response);
                }
            });
}

QUrl ApiClient::buildUrl(const QString &path, const QUrlQuery &query) const
{
    QUrl url = m_baseUrl;
    QString basePath = url.path();
    while (basePath.endsWith('/')) {
        basePath.chop(1);
    }

    QString endpoint = path;
    if (!endpoint.startsWith('/')) {
        endpoint.prepend('/');
    }

    url.setPath(basePath + endpoint);
    url.setQuery(query);
    return url;
}

QByteArray ApiClient::authorizationHeader() const
{
    return makeAuthorizationHeader(m_deviceId, m_token, m_clientVersion);
}

QByteArray ApiClient::makeAuthorizationHeader(const QString &deviceId,
                                              const QString &token,
                                              const QString &version)
{
    QString host = qEnvironmentVariable("RILFIN_TEST_DEVICE_NAME").trimmed();
    if (host.isEmpty()) {
        host = QSysInfo::machineHostName().isEmpty()
            ? QStringLiteral("Rilfin Desktop")
            : QSysInfo::machineHostName();
    }
    const QString resolvedVersion = version.isEmpty() ? QStringLiteral("0.1.0") : version;
    const QString resolvedDeviceId = deviceId.isEmpty() ? QStringLiteral("rilfin") : deviceId;

    QString header = QStringLiteral(
        "MediaBrowser Client=\"Rilfin\", Device=\"%1\", DeviceId=\"%2\", Version=\"%3\"")
        .arg(escapeHeaderValue(host), escapeHeaderValue(resolvedDeviceId),
             escapeHeaderValue(resolvedVersion));
    if (!token.isEmpty()) {
        header += QStringLiteral(", Token=\"%1\"").arg(escapeHeaderValue(token));
    }
    return header.toUtf8();
}

ApiClient::Response ApiClient::buildResponse(QNetworkReply *reply, const QByteArray &body, bool expectJson)
{
    Response response;
    response.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (response.status == 401 || response.status == 403) {
        response.error = Error::Unauthorized;
        response.message = QStringLiteral("Authentication failed.");
        return response;
    }
    if (response.status == 404) {
        response.error = Error::NotFound;
        response.message = QStringLiteral("The requested resource was not found.");
        return response;
    }
    if (response.status == 204 || response.status == 205) {
        return response;
    }
    if (response.status >= 400) {
        response.error = Error::Server;
        response.message = QStringLiteral("The server returned an error (HTTP %1).").arg(response.status);

        const QJsonDocument document = QJsonDocument::fromJson(body);
        if (document.isObject()) {
            const QJsonObject problem = document.object();
            QString detail = problem.value(QStringLiteral("detail")).toString();
            if (detail.isEmpty()) {
                detail = problem.value(QStringLiteral("title")).toString();
            }
            if (!detail.isEmpty()) {
                response.message = detail;
            }
        }
        return response;
    }

    const QNetworkReply::NetworkError networkError = reply->error();
    if (networkError != QNetworkReply::NoError) {
        if (networkError == QNetworkReply::TimeoutError
            || networkError == QNetworkReply::OperationCanceledError) {
            response.error = Error::Timeout;
            response.message = QStringLiteral("The Jellyfin server took too long to respond.");
        } else {
            response.error = Error::Network;
            response.message = QStringLiteral("Can't reach the Jellyfin server.");
        }
        return response;
    }

    if (expectJson) {
        if (body.trimmed().isEmpty()) {
            response.error = Error::InvalidResponse;
            response.message = QStringLiteral("The server sent an unexpected response.");
            return response;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            response.error = Error::InvalidResponse;
            response.message = QStringLiteral("The server sent an unexpected response.");
            return response;
        }
        response.json = document;
    }

    return response;
}

QString ApiClient::normalizeServerUrl(const QString &input, bool *ok)
{
    auto fail = [ok]() {
        if (ok) {
            *ok = false;
        }
        return QString();
    };

    QString text = input.trimmed();
    if (text.isEmpty()) {
        return fail();
    }
    if (!text.contains(QStringLiteral("://"))) {
        text.prepend(QStringLiteral("http://"));
    }

    QUrl url(text, QUrl::StrictMode);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || url.host().isEmpty()
        || (scheme != QStringLiteral("http") && scheme != QStringLiteral("https"))) {
        return fail();
    }

    url.setQuery(QString());
    url.setFragment(QString());

    QString path = url.path();
    while (path.endsWith('/')) {
        path.chop(1);
    }
    url.setPath(path);

    if (ok) {
        *ok = true;
    }
    return url.toString();
}
