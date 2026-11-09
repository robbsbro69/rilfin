#include "authmanager.h"

#include "configstore.h"

#include <QJsonObject>
#include <QUrl>

AuthManager::AuthManager(ConfigStore *config, ApiClient *api, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_api(api)
{
    Q_ASSERT(m_config);
    Q_ASSERT(m_api);

    connect(m_config, &ConfigStore::serverUrlChanged, this, &AuthManager::serverUrlChanged);
    connect(m_config, &ConfigStore::userNameChanged, this, &AuthManager::userNameChanged);
}

bool AuthManager::isBusy() const
{
    return m_busy;
}

bool AuthManager::isAuthenticated() const
{
    return m_authenticated;
}

QString AuthManager::userName() const
{
    return m_config->userName();
}

QString AuthManager::serverUrl() const
{
    return m_config->serverUrl();
}

QString AuthManager::errorCode() const
{
    return m_errorCode;
}

QString AuthManager::errorMessage() const
{
    return m_errorMessage;
}

void AuthManager::login(const QString &serverUrl, const QString &username, const QString &password)
{
    if (m_busy) {
        return;
    }

    clearErrorInternal();

    bool validUrl = false;
    const QString normalizedUrl = ApiClient::normalizeServerUrl(serverUrl, &validUrl);
    if (!validUrl) {
        failLogin(QStringLiteral("invalid_server"), QStringLiteral("Enter a valid server address."));
        return;
    }
    if (username.trimmed().isEmpty() || password.isEmpty()) {
        failLogin(QStringLiteral("invalid_credentials"),
                  QStringLiteral("Enter your username and password."));
        return;
    }

    setBusy(true);
    setAuthenticated(false);

    m_config->setServerUrl(normalizedUrl);
    m_api->setBaseUrl(QUrl(normalizedUrl));
    m_api->setDeviceId(m_config->ensureDeviceId());
    m_api->setToken(QString());

    QJsonObject body;
    body.insert(QStringLiteral("Username"), username);
    body.insert(QStringLiteral("Pw"), password);

    m_api->post(QStringLiteral("/Users/AuthenticateByName"), body,
                [this](const ApiClient::Response &response) {
                    if (!response.ok()) {
                        if (response.error == ApiClient::Error::Unauthorized) {
                            failLogin(QStringLiteral("invalid_credentials"),
                                      QStringLiteral("Wrong username or password."));
                        } else if (response.error == ApiClient::Error::Network
                                   || response.error == ApiClient::Error::Timeout) {
                            failLogin(QStringLiteral("unreachable"),
                                      QStringLiteral("Can't reach the Jellyfin server. Check the "
                                                     "address and that the server is running."));
                        } else if (response.error == ApiClient::Error::InvalidResponse) {
                            failLogin(QStringLiteral("invalid_response"),
                                      QStringLiteral("The server sent an unexpected response."));
                        } else {
                            failLogin(QStringLiteral("server_error"),
                                      response.message.isEmpty()
                                          ? QStringLiteral("The server returned an error.")
                                          : response.message);
                        }
                        return;
                    }

                    const QJsonObject result = response.json.object();
                    const QString token = result.value(QStringLiteral("AccessToken")).toString();
                    const QJsonObject user = result.value(QStringLiteral("User")).toObject();
                    const QString userId = user.value(QStringLiteral("Id")).toString();
                    const QString userName = user.value(QStringLiteral("Name")).toString();

                    if (token.isEmpty() || userId.isEmpty()) {
                        failLogin(QStringLiteral("invalid_response"),
                                  QStringLiteral("The server sent an unexpected response."));
                        return;
                    }

                    m_api->setToken(token);
                    m_api->get(QStringLiteral("/Users/Me"),
                               [this, token, userId, userName](const ApiClient::Response &me) {
                                   if (!me.ok()) {
                                       if (me.error == ApiClient::Error::Unauthorized) {
                                           failLogin(QStringLiteral("server_error"),
                                                     QStringLiteral("The server could not validate "
                                                                    "the new session."));
                                       } else if (me.error == ApiClient::Error::Network
                                                  || me.error == ApiClient::Error::Timeout) {
                                           failLogin(QStringLiteral("unreachable"),
                                                     QStringLiteral("Can't reach the Jellyfin "
                                                                    "server. Check the address and "
                                                                    "that the server is running."));
                                       } else {
                                           failLogin(QStringLiteral("server_error"),
                                                     me.message.isEmpty()
                                                         ? QStringLiteral("The server returned an "
                                                                          "error.")
                                                         : me.message);
                                       }
                                       return;
                                   }

                                   const QJsonObject meUser = me.json.object();
                                   const QString validatedId =
                                       meUser.value(QStringLiteral("Id")).toString();
                                   const QString validatedName =
                                       meUser.value(QStringLiteral("Name")).toString();

                                   completeLogin(validatedId.isEmpty() ? userId : validatedId,
                                                 validatedName.isEmpty() ? userName : validatedName,
                                                 token);
                               });
                });
}

void AuthManager::logout()
{
    if (m_busy) {
        return;
    }

    if (m_config->accessToken().isEmpty()) {
        m_config->clearSession();
        m_api->setToken(QString());
        setAuthenticated(false);
        clearErrorInternal();
        emit logoutFinished();
        return;
    }

    setBusy(true);
    m_api->setBaseUrl(QUrl(m_config->serverUrl()));
    m_api->setDeviceId(m_config->ensureDeviceId());
    m_api->setToken(m_config->accessToken());

    m_api->post(QStringLiteral("/Sessions/Logout"), [this](const ApiClient::Response &) {
        m_config->clearSession();
        m_config->save();
        m_api->setToken(QString());
        setAuthenticated(false);
        setBusy(false);
        clearErrorInternal();
        emit logoutFinished();
    });
}

void AuthManager::restoreSession()
{
    if (m_busy || m_authenticated) {
        return;
    }
    if (m_config->accessToken().isEmpty() || m_config->userId().isEmpty()) {
        return;
    }

    setBusy(true);

    m_api->setBaseUrl(QUrl(m_config->serverUrl()));
    m_api->setDeviceId(m_config->ensureDeviceId());
    m_api->setToken(m_config->accessToken());

    m_api->get(QStringLiteral("/Users/Me"), [this](const ApiClient::Response &response) {
        if (response.ok()) {
            const QJsonObject user = response.json.object();
            const QString userId = user.value(QStringLiteral("Id")).toString();
            const QString userName = user.value(QStringLiteral("Name")).toString();
            if (userId.isEmpty()) {
                m_config->clearSession();
                QString error;
                m_config->save(&error);
                m_api->setToken(QString());
                setAuthenticated(false);
                setBusy(false);
                setError(QStringLiteral("invalid_response"),
                         QStringLiteral("The server sent an unexpected response."));
                emit restoreFinished(false);
                return;
            }

            m_config->setSession(userId,
                                 userName.isEmpty() ? m_config->userName() : userName,
                                 m_config->accessToken());
            QString error;
            if (!m_config->save(&error)) {
                // The session still works in memory; persistence can be retried later.
            }
            setAuthenticated(true);
            setBusy(false);
            clearErrorInternal();
            emit restoreFinished(true);
            return;
        }

        if (response.error == ApiClient::Error::Unauthorized) {
            m_config->clearSession();
            QString error;
            m_config->save(&error);
            m_api->setToken(QString());
            setAuthenticated(false);
            setBusy(false);
            setError(QStringLiteral("invalid_credentials"),
                     QStringLiteral("Your session expired. Sign in again."));
        } else if (response.error == ApiClient::Error::Network
                   || response.error == ApiClient::Error::Timeout) {
            setAuthenticated(false);
            setBusy(false);
            setError(QStringLiteral("unreachable"),
                     QStringLiteral("Can't reach the Jellyfin server. Check the address and that "
                                    "the server is running."));
        } else {
            setAuthenticated(false);
            setBusy(false);
            setError(QStringLiteral("server_error"),
                     response.message.isEmpty() ? QStringLiteral("The server returned an error.")
                                                : response.message);
        }
        emit restoreFinished(false);
    });
}

void AuthManager::clearError()
{
    clearErrorInternal();
}

void AuthManager::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
}

void AuthManager::setAuthenticated(bool authenticated)
{
    if (m_authenticated == authenticated) {
        return;
    }
    m_authenticated = authenticated;
    emit authenticatedChanged();
}

void AuthManager::setError(const QString &code, const QString &message)
{
    if (m_errorCode == code && m_errorMessage == message) {
        return;
    }
    m_errorCode = code;
    m_errorMessage = message;
    emit errorChanged();
}

void AuthManager::clearErrorInternal()
{
    setError(QString(), QString());
}

void AuthManager::failLogin(const QString &code, const QString &message)
{
    m_api->setToken(QString());
    setAuthenticated(false);
    setError(code, message);
    setBusy(false);
    emit loginFinished(false);
}

void AuthManager::completeLogin(const QString &userId, const QString &userName, const QString &token)
{
    if (userId.isEmpty() || token.isEmpty()) {
        failLogin(QStringLiteral("invalid_response"),
                  QStringLiteral("The server sent an unexpected response."));
        return;
    }

    m_config->setSession(userId, userName, token);
    m_api->setToken(token);

    QString error;
    if (!m_config->save(&error)) {
        m_config->clearSession();
        m_api->setToken(QString());
        failLogin(QStringLiteral("server_error"), QStringLiteral("Couldn't save the session."));
        return;
    }

    clearErrorInternal();
    setAuthenticated(true);
    setBusy(false);
    emit loginFinished(true);
}
