#include "liveupdates.h"

#include "apiclient.h"
#include "configstore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>
#include <QWebSocket>

namespace {

constexpr int defaultKeepAliveSeconds = 30;
constexpr int maxReconnectSeconds = 60;

int nextReconnectDelay(int attempt)
{
    const int delay = 2 << qMin(attempt, 5);
    return qMin(delay, maxReconnectSeconds);
}

} // namespace

LiveUpdates::LiveUpdates(ConfigStore *config, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_socket(new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this))
    , m_reconnectTimer(new QTimer(this))
    , m_keepAliveTimer(new QTimer(this))
{
    Q_ASSERT(m_config);

    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &LiveUpdates::openSocket);

    m_keepAliveTimer->setInterval(defaultKeepAliveSeconds * 1000 / 2);
    connect(m_keepAliveTimer, &QTimer::timeout, this, &LiveUpdates::sendKeepAlive);

    connect(m_socket, &QWebSocket::connected, this, [this] {
        m_reconnectAttempt = 0;
        m_keepAliveTimer->start();
        setError(QString());
        emit connectedChanged();
    });
    connect(m_socket, &QWebSocket::disconnected, this, [this] {
        m_keepAliveTimer->stop();
        m_reconnectTimer->stop();
        emit connectedChanged();
        if (m_running) {
            scheduleReconnect();
        }
    });
    connect(m_socket, &QWebSocket::textMessageReceived,
            this, &LiveUpdates::handleTextMessage);
    connect(m_socket, &QWebSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                setError(QStringLiteral("Live updates are unavailable."));
                if (m_running && m_socket->state() != QAbstractSocket::ConnectedState
                    && !m_reconnectTimer->isActive()) {
                    scheduleReconnect();
                }
            });
}

bool LiveUpdates::isConnected() const
{
    return m_socket && m_socket->state() == QAbstractSocket::ConnectedState;
}

QString LiveUpdates::errorMessage() const
{
    return m_errorMessage;
}

void LiveUpdates::start()
{
    m_running = true;
    m_reconnectAttempt = 0;
    m_reconnectTimer->stop();
    if (isConnected()) {
        return;
    }
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }
    openSocket();
}

void LiveUpdates::stop()
{
    m_running = false;
    m_reconnectAttempt = 0;
    m_reconnectTimer->stop();
    m_keepAliveTimer->stop();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->close();
    }
    setError(QString());
}

void LiveUpdates::openSocket()
{
    if (!m_running) {
        return;
    }

    const QString serverUrl = m_config->serverUrl();
    const QString deviceId = m_config->deviceId();
    const QString token = m_config->accessToken();
    if (serverUrl.isEmpty() || deviceId.isEmpty() || token.isEmpty()) {
        setError(QStringLiteral("Sign in to receive live updates."));
        return;
    }

    const QUrl url = socketUrl(serverUrl, deviceId);
    if (!url.isValid() || url.host().isEmpty()) {
        setError(QStringLiteral("Live updates are unavailable."));
        scheduleReconnect();
        return;
    }

    QNetworkRequest request(url);
    request.setRawHeader("Authorization",
                         ApiClient::makeAuthorizationHeader(deviceId, token,
                                                            QStringLiteral(RILFIN_VERSION)));
    request.setRawHeader("Accept", "application/json");
    m_socket->open(request);
}

void LiveUpdates::scheduleReconnect()
{
    if (!m_running) {
        return;
    }
    if (m_reconnectTimer->isActive()) {
        return;
    }
    m_reconnectTimer->start(nextReconnectDelay(m_reconnectAttempt) * 1000);
    ++m_reconnectAttempt;
}

void LiveUpdates::handleTextMessage(const QString &message)
{
    const QJsonDocument document = QJsonDocument::fromJson(message.toUtf8());
    if (document.isArray()) {
        for (const QJsonValue &value : document.array()) {
            if (value.isObject()) {
                handleEvent(parseMessage(value.toObject()));
            }
        }
        return;
    }
    if (document.isObject()) {
        handleEvent(parseMessage(document.object()));
    }
}

void LiveUpdates::handleEvent(const Event &event)
{
    switch (event.type) {
    case EventType::KeepAlive:
        return;
    case EventType::ForceKeepAlive:
        sendKeepAlive();
        if (event.keepAliveSeconds > 0) {
            m_keepAliveTimer->start(qMax(5, event.keepAliveSeconds / 2) * 1000);
        }
        return;
    case EventType::LibraryChanged:
        emit libraryChanged(event.itemsAdded, event.itemsUpdated, event.itemsRemoved,
                            event.foldersAdded, event.foldersRemoved);
        return;
    case EventType::UserDataChanged:
        emit userDataChanged(event.itemIds);
        return;
    case EventType::Unknown:
        return;
    }
}

void LiveUpdates::sendKeepAlive()
{
    if (isConnected()) {
        m_socket->sendTextMessage(QStringLiteral("{\"MessageType\":\"KeepAlive\"}"));
    }
}

void LiveUpdates::setError(const QString &message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
}

QUrl LiveUpdates::socketUrl(const QString &serverUrl, const QString &deviceId)
{
    QUrl url(serverUrl);
    if (!url.isValid() || url.host().isEmpty()) {
        return {};
    }
    url.setScheme(url.scheme() == QStringLiteral("https") ? QStringLiteral("wss")
                                                          : QStringLiteral("ws"));
    QString path = url.path();
    while (path.endsWith('/')) {
        path.chop(1);
    }
    url.setPath(path + QStringLiteral("/socket"));
    url.setQuery(QString());
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("deviceId"), deviceId);
    url.setQuery(query);
    return url;
}

LiveUpdates::Event LiveUpdates::parseMessage(const QJsonObject &object)
{
    Event event;
    const QString type = object.value(QStringLiteral("MessageType")).toString();
    if (type == QStringLiteral("LibraryChanged")) {
        event.type = EventType::LibraryChanged;
        const QJsonObject data = object.value(QStringLiteral("Data")).toObject();
        event.itemsAdded = stringList(data, QStringLiteral("ItemsAdded"));
        event.itemsUpdated = stringList(data, QStringLiteral("ItemsUpdated"));
        event.itemsRemoved = stringList(data, QStringLiteral("ItemsRemoved"));
        event.foldersAdded = stringList(data, QStringLiteral("FoldersAddedTo"));
        if (event.foldersAdded.isEmpty()) {
            event.foldersAdded = stringList(data, QStringLiteral("FoldersAdded"));
        }
        event.foldersRemoved = stringList(data, QStringLiteral("FoldersRemovedFrom"));
        if (event.foldersRemoved.isEmpty()) {
            event.foldersRemoved = stringList(data, QStringLiteral("FoldersRemoved"));
        }
        return event;
    }
    if (type == QStringLiteral("UserDataChanged")) {
        event.type = EventType::UserDataChanged;
        const QJsonObject data = object.value(QStringLiteral("Data")).toObject();
        const QJsonArray changed = data.value(QStringLiteral("UserDataList")).toArray();
        for (const QJsonValue &value : changed) {
            const QString itemId =
                value.toObject().value(QStringLiteral("ItemId")).toString();
            if (!itemId.isEmpty()) {
                event.itemIds.append(itemId);
            }
        }
        return event;
    }
    if (type == QStringLiteral("KeepAlive")) {
        event.type = EventType::KeepAlive;
        return event;
    }
    if (type == QStringLiteral("ForceKeepAlive")) {
        event.type = EventType::ForceKeepAlive;
        event.keepAliveSeconds = object.value(QStringLiteral("Data")).toInt();
        return event;
    }
    return event;
}

QStringList LiveUpdates::stringList(const QJsonObject &object, const QString &key)
{
    QStringList values;
    for (const QJsonValue &value : object.value(key).toArray()) {
        const QString text = value.toString();
        if (!text.isEmpty()) {
            values.append(text);
        }
    }
    return values;
}
