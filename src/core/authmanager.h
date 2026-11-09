#pragma once

#include "apiclient.h"

#include <QObject>
#include <QString>

class ConfigStore;

class AuthManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(bool authenticated READ isAuthenticated NOTIFY authenticatedChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY userNameChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString errorCode READ errorCode NOTIFY errorChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)

public:
    explicit AuthManager(ConfigStore *config, ApiClient *api, QObject *parent = nullptr);

    bool isBusy() const;
    bool isAuthenticated() const;
    QString userName() const;
    QString serverUrl() const;
    QString errorCode() const;
    QString errorMessage() const;

    Q_INVOKABLE void login(const QString &serverUrl, const QString &username, const QString &password);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void restoreSession();
    Q_INVOKABLE void clearError();

signals:
    void busyChanged();
    void authenticatedChanged();
    void userNameChanged();
    void serverUrlChanged();
    void errorChanged();
    void loginFinished(bool success);
    void restoreFinished(bool success);
    void logoutFinished();

private:
    void setBusy(bool busy);
    void setAuthenticated(bool authenticated);
    void setError(const QString &code, const QString &message);
    void clearErrorInternal();
    void failLogin(const QString &code, const QString &message);
    void completeLogin(const QString &userId, const QString &userName, const QString &token);

    ConfigStore *m_config = nullptr;
    ApiClient *m_api = nullptr;
    bool m_busy = false;
    bool m_authenticated = false;
    QString m_errorCode;
    QString m_errorMessage;
};
