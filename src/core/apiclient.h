#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <QUrlQuery>

#include <functional>

class QNetworkReply;

class ApiClient : public QObject
{
    Q_OBJECT

public:
    enum class Error {
        None,
        Network,
        Timeout,
        Unauthorized,
        NotFound,
        Server,
        InvalidResponse,
    };
    Q_ENUM(Error)

    struct Response
    {
        Error error = Error::None;
        int status = 0;
        QJsonDocument json;
        QString message;

        bool ok() const { return error == Error::None; }
    };

    using Callback = std::function<void(const Response &)>;

    explicit ApiClient(QObject *parent = nullptr);

    void setBaseUrl(const QUrl &url);
    QUrl baseUrl() const;

    void setDeviceId(const QString &deviceId);
    void setToken(const QString &token);
    void setClientVersion(const QString &version);
    void setTimeout(int milliseconds);

    void get(const QString &path, Callback callback);
    void get(const QString &path, const QUrlQuery &query, Callback callback);
    void post(const QString &path, const QJsonObject &body, Callback callback);
    void post(const QString &path, const QUrlQuery &query, Callback callback);
    void post(const QString &path, Callback callback);
    void del(const QString &path, const QUrlQuery &query, Callback callback);
    void del(const QString &path, Callback callback);

    static QString normalizeServerUrl(const QString &input, bool *ok = nullptr);
    static QByteArray makeAuthorizationHeader(const QString &deviceId,
                                              const QString &token,
                                              const QString &version);

private:
    void send(QNetworkAccessManager::Operation operation,
              const QString &path,
              const QUrlQuery &query,
              const QJsonObject *body,
              bool expectJson,
              Callback callback);

    QUrl buildUrl(const QString &path, const QUrlQuery &query) const;
    QByteArray authorizationHeader() const;
    static Response buildResponse(QNetworkReply *reply, const QByteArray &body, bool expectJson);

    QNetworkAccessManager m_manager;
    QUrl m_baseUrl;
    QString m_deviceId;
    QString m_token;
    QString m_clientVersion;
    int m_timeoutMs = 15000;
};
