#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVector>

class Backend;
class QLocalServer;
class QLocalSocket;
class QQmlApplicationEngine;
class QQuickItem;
class QQuickWindow;
class QTimer;

class TestControl : public QObject
{
    Q_OBJECT

public:
    TestControl(QQmlApplicationEngine *engine, Backend *backend, QObject *parent = nullptr);
    ~TestControl() override;

    static bool enabled();
    static QString socketPath();

private:
    void start();
    void handleConnection(QLocalSocket *socket);
    void handleCommand(QLocalSocket *socket, const QString &line);
    void sendReply(QLocalSocket *socket, const QJsonObject &reply);

    QQuickWindow *window() const;
    QQuickItem *findItem(const QString &objectName) const;
    static QQuickItem *findItemRecursive(QQuickItem *parent, const QString &objectName);

    QJsonObject stateObject() const;
    QJsonObject keyCommand(const QString &keyName);
    QJsonObject textCommand(const QString &text);
    QJsonObject clickCommand(const QString &objectName);
    QJsonObject hoverCommand(const QString &objectName);
    QJsonObject pointerCommand(const QString &argument);
    QJsonObject accessibilityCommand(const QString &objectName);
    QJsonObject artworkStatsCommand();
    QJsonObject screenshotCommand(const QString &path);
    QJsonObject resizeCommand(int width, int height);
    QJsonObject wheelCommand(int dx, int dy, int count);
    QJsonObject wheelRawCommand(int angleX, int angleY, int pixelX, int pixelY,
                                int count, int phase);
    QJsonObject frameStatsCommand(int seconds);
    QJsonObject resetFrameStatsCommand();
    QJsonObject renderCommand(int count);
    QJsonObject framePumpCommand(bool enabled);
    QJsonObject logoutCommand();
    QJsonObject playCommand(const QString &itemId);
    QJsonObject queueCommand(const QString &argument);
    QJsonObject sourceCommand(const QString &argument);
    QJsonObject seekCommand(const QString &argument);
    QJsonObject segmentsCommand(const QString &argument);
    QJsonObject rectCommand(const QString &objectName);

    QQmlApplicationEngine *m_engine = nullptr;
    Backend *m_backend = nullptr;
    QLocalServer *m_server = nullptr;
    QPointer<QQuickWindow> m_window;
    QElapsedTimer m_frameClock;
    QVector<qint64> m_frameTimes;
    QTimer *m_framePump = nullptr;
};
