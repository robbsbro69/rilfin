#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class ConfigStore;
class QTimer;
class QWebSocket;

class LiveUpdates : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    enum class EventType {
        Unknown,
        KeepAlive,
        ForceKeepAlive,
        LibraryChanged,
        UserDataChanged,
    };
    Q_ENUM(EventType)

    struct Event
    {
        EventType type = EventType::Unknown;
        QStringList itemsAdded;
        QStringList itemsUpdated;
        QStringList itemsRemoved;
        QStringList foldersAdded;
        QStringList foldersRemoved;
        QStringList itemIds;
        int keepAliveSeconds = 0;
    };

    explicit LiveUpdates(ConfigStore *config, QObject *parent = nullptr);

    bool isConnected() const;
    QString errorMessage() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

    static QUrl socketUrl(const QString &serverUrl, const QString &deviceId);
    static Event parseMessage(const QJsonObject &object);

signals:
    void connectedChanged();
    void errorMessageChanged();
    void libraryChanged(const QStringList &itemsAdded,
                        const QStringList &itemsUpdated,
                        const QStringList &itemsRemoved,
                        const QStringList &foldersAdded,
                        const QStringList &foldersRemoved);
    void userDataChanged(const QStringList &itemIds);

private:
    void openSocket();
    void scheduleReconnect();
    void handleTextMessage(const QString &message);
    void handleEvent(const Event &event);
    void setError(const QString &message);
    void sendKeepAlive();
    static QStringList stringList(const QJsonObject &object, const QString &key);

    ConfigStore *m_config = nullptr;
    QWebSocket *m_socket = nullptr;
    QTimer *m_reconnectTimer = nullptr;
    QTimer *m_keepAliveTimer = nullptr;

    QString m_errorMessage;
    bool m_running = false;
    int m_reconnectAttempt = 0;
};
