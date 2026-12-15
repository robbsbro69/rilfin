#include "testcontrol.h"

#include "backend.h"
#include "core/authmanager.h"
#include "core/mediasegments.h"
#include "core/paths.h"
#include "core/playbackcontroller.h"
#include "images/imageprovider.h"

#include <QAccessible>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QHoverEvent>
#include <QInputMethodEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMouseEvent>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScreen>
#include <QStringList>
#include <QTimer>

#include <cmath>
#include <cstdio>
#include <utility>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

namespace {

QString resolveSocketPath()
{
    return QDir(Paths::runtimeDir()).filePath(
        QStringLiteral("rilfin-test-%1.sock").arg(QCoreApplication::applicationPid()));
}

int keyForName(const QString &name)
{
    static const QHash<QString, int> keys{
        { QStringLiteral("Space"), Qt::Key_Space },
        { QStringLiteral("Left"), Qt::Key_Left },
        { QStringLiteral("Right"), Qt::Key_Right },
        { QStringLiteral("Up"), Qt::Key_Up },
        { QStringLiteral("Down"), Qt::Key_Down },
        { QStringLiteral("Return"), Qt::Key_Return },
        { QStringLiteral("Enter"), Qt::Key_Enter },
        { QStringLiteral("Escape"), Qt::Key_Escape },
        { QStringLiteral("Esc"), Qt::Key_Escape },
        { QStringLiteral("Tab"), Qt::Key_Tab },
        { QStringLiteral("Backspace"), Qt::Key_Backspace },
        { QStringLiteral("Delete"), Qt::Key_Delete },
        { QStringLiteral("Home"), Qt::Key_Home },
        { QStringLiteral("End"), Qt::Key_End },
        { QStringLiteral("PageUp"), Qt::Key_PageUp },
        { QStringLiteral("PageDown"), Qt::Key_PageDown },
        { QStringLiteral("Question"), Qt::Key_Question },
        { QStringLiteral("Slash"), Qt::Key_Slash },
        { QStringLiteral("BracketLeft"), Qt::Key_BracketLeft },
        { QStringLiteral("BracketRight"), Qt::Key_BracketRight },
        { QStringLiteral("Minus"), Qt::Key_Minus },
        { QStringLiteral("Equal"), Qt::Key_Equal },
        { QStringLiteral("Plus"), Qt::Key_Plus },
        { QStringLiteral("Comma"), Qt::Key_Comma },
        { QStringLiteral("Period"), Qt::Key_Period },
    };

    QString normalized = name.trimmed();
    if (normalized.startsWith(QStringLiteral("Key_"))) {
        normalized = normalized.mid(4);
    }
    if (normalized.startsWith(QStringLiteral("Qt.Key_"))) {
        normalized = normalized.mid(7);
    }
    if (keys.contains(normalized)) {
        return keys.value(normalized);
    }
    if (normalized.size() == 1) {
        const QChar ch = normalized.at(0).toUpper();
        if (ch.isLetterOrNumber()) {
            return ch.unicode();
        }
    }
    bool ok = false;
    const int numeric = normalized.toInt(&ok);
    if (ok) {
        return numeric;
    }
    return 0;
}

QString keyText(int key, const QString &name)
{
    if (key == Qt::Key_Space) {
        return QStringLiteral(" ");
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        return QStringLiteral("\r");
    }
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        return QString(QChar(key)).toLower();
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return QString(QChar(key));
    }
    return name.size() == 1 ? name.toLower() : QString();
}

QJsonObject keyEventReply(int key, const QString &name, bool sent,
                          Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), sent);
    reply.insert(QStringLiteral("key"), name);
    reply.insert(QStringLiteral("code"), key);
    reply.insert(QStringLiteral("modifiers"), static_cast<int>(modifiers));
    return reply;
}

QString focusDescription(QQuickWindow *window)
{
    QObject *focus = window ? window->activeFocusItem() : nullptr;
    if (!focus) {
        focus = QGuiApplication::focusObject();
    }
    if (!focus) {
        return QString();
    }
    QString description = QString::fromLatin1(focus->metaObject()->className());
    if (auto *item = qobject_cast<QQuickItem *>(focus)) {
        if (!item->objectName().isEmpty()) {
            description = item->objectName() + QStringLiteral(" (") + description + QLatin1Char(')');
        }
        const QVariant echoMode = item->property("echoMode");
        const bool masked = echoMode.isValid() && echoMode.toInt() != 0;
        const QVariant text = item->property("text");
        if (!masked && text.isValid() && !text.toString().isEmpty()) {
            QString preview = text.toString();
            if (preview.size() > 48) {
                preview = preview.left(48) + QStringLiteral("…");
            }
            description += QStringLiteral(" text=\"") + preview + QLatin1Char('"');
        }
    }
    return description;
}

QJsonObject memoryObject()
{
    QJsonObject memory;
    QFile status(QStringLiteral("/proc/self/status"));
    if (status.open(QIODevice::ReadOnly)) {
        const QByteArray contents = status.readAll();
        const QRegularExpression expression(QStringLiteral("^VmRSS:\\s*(\\d+) kB"),
                                            QRegularExpression::MultilineOption);
        const QRegularExpressionMatch match = expression.match(QString::fromLatin1(contents));
        if (match.hasMatch()) {
            memory.insert(QStringLiteral("rssKb"), match.captured(1).toLongLong());
        }
    }
    QFile rollup(QStringLiteral("/proc/self/smaps_rollup"));
    if (rollup.open(QIODevice::ReadOnly)) {
        const QByteArray contents = rollup.readAll();
        const QRegularExpression expression(QStringLiteral("^Pss:\\s*(\\d+) kB"),
                                            QRegularExpression::MultilineOption);
        const QRegularExpressionMatch match = expression.match(QString::fromLatin1(contents));
        if (match.hasMatch()) {
            memory.insert(QStringLiteral("pssKb"), match.captured(1).toLongLong());
        }
    }
    return memory;
}

QJsonArray tracksToJson(const QVariantList &tracks)
{
    return QJsonArray::fromVariantList(tracks);
}

} // namespace

TestControl::TestControl(QQmlApplicationEngine *engine, Backend *backend, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_backend(backend)
{
    start();
}

TestControl::~TestControl()
{
    if (m_server) {
        m_server->close();
        QFile::remove(m_server->fullServerName());
    }
}

bool TestControl::enabled()
{
    const QString value = qEnvironmentVariable("RILFIN_TEST_CONTROL").trimmed().toLower();
    return !value.isEmpty() && value != QStringLiteral("0") && value != QStringLiteral("false")
        && value != QStringLiteral("no");
}

QString TestControl::socketPath()
{
    return resolveSocketPath();
}

void TestControl::start()
{
    if (!m_engine || m_engine->rootObjects().isEmpty()) {
        return;
    }
    m_window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().first());
    if (!m_window) {
        return;
    }
    m_window->setObjectName(QStringLiteral("mainWindow"));

    m_frameClock.start();
    connect(m_window, &QQuickWindow::frameSwapped, this, [this] {
        m_frameTimes.append(m_frameClock.nsecsElapsed());
        if (m_frameTimes.size() > 20000) {
            m_frameTimes.remove(0, m_frameTimes.size() - 20000);
        }
    });

    const QString path = socketPath();
    QDir().mkpath(Paths::runtimeDir());
    QLocalServer::removeServer(path);
    m_server = new QLocalServer(this);
    if (!m_server->listen(path)) {
        qWarning().noquote() << "Test control could not listen on" << path
                             << m_server->errorString();
        return;
    }
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server->nextPendingConnection()) {
            handleConnection(socket);
        }
    });
    qInfo().noquote() << "Test control listening on" << path;
}

void TestControl::handleConnection(QLocalSocket *socket)
{
    auto *buffer = new QByteArray;
    connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
    connect(socket, &QLocalSocket::destroyed, this, [buffer] { delete buffer; });
    connect(socket, &QLocalSocket::readyRead, this, [this, socket, buffer] {
        buffer->append(socket->readAll());
        int newline = buffer->indexOf('\n');
        while (newline >= 0) {
            const QByteArray line = buffer->left(newline);
            buffer->remove(0, newline + 1);
            handleCommand(socket, QString::fromUtf8(line).trimmed());
            newline = buffer->indexOf('\n');
        }
    });
}

void TestControl::handleCommand(QLocalSocket *socket, const QString &line)
{
    if (line.isEmpty()) {
        return;
    }

    QJsonObject reply;
    const QString command = line.section(QLatin1Char(' '), 0, 0);
    const QString argument = line.section(QLatin1Char(' '), 1).trimmed();

    if (command == QStringLiteral("key")) {
        reply = keyCommand(argument);
    } else if (command == QStringLiteral("text")) {
        reply = textCommand(argument);
    } else if (command == QStringLiteral("click")) {
        reply = clickCommand(argument);
    } else if (command == QStringLiteral("hover")) {
        reply = hoverCommand(argument);
    } else if (command == QStringLiteral("pointer")) {
        reply = pointerCommand(argument);
    } else if (command == QStringLiteral("accessibility")) {
        reply = accessibilityCommand(argument);
    } else if (command == QStringLiteral("artworkStats")) {
        reply = artworkStatsCommand();
    } else if (command == QStringLiteral("screenshot")) {
        reply = screenshotCommand(argument);
    } else if (command == QStringLiteral("state")) {
        reply = stateObject();
        reply.insert(QStringLiteral("ok"), true);
    } else if (command == QStringLiteral("resize")) {
        const QStringList parts = argument.split(QRegularExpression(QStringLiteral("\\s+")),
                                                 Qt::SkipEmptyParts);
        bool widthOk = false;
        bool heightOk = false;
        const int width = parts.value(0).toInt(&widthOk);
        const int height = parts.value(1).toInt(&heightOk);
        reply = widthOk && heightOk ? resizeCommand(width, height) : QJsonObject{
            { QStringLiteral("ok"), false },
            { QStringLiteral("error"), QStringLiteral("resize needs width and height") },
        };
    } else if (command == QStringLiteral("wheel")) {
        const QStringList parts = argument.split(QRegularExpression(QStringLiteral("\\s+")),
                                                 Qt::SkipEmptyParts);
        bool dxOk = false;
        bool dyOk = false;
        const int dx = parts.value(0).toInt(&dxOk);
        const int dy = parts.value(1).toInt(&dyOk);
        const int count = parts.size() >= 3 ? qMax(1, parts.value(2).toInt()) : 1;
        reply = dxOk && dyOk ? wheelCommand(dx, dy, count) : QJsonObject{
            { QStringLiteral("ok"), false },
            { QStringLiteral("error"), QStringLiteral("wheel needs dx and dy") },
        };
    } else if (command == QStringLiteral("wheelRaw")) {
        const QStringList parts = argument.split(QRegularExpression(QStringLiteral("\\s+")),
                                                 Qt::SkipEmptyParts);
        bool angleXOk = false;
        bool angleYOk = false;
        bool pixelXOk = false;
        bool pixelYOk = false;
        const int angleX = parts.value(0).toInt(&angleXOk);
        const int angleY = parts.value(1).toInt(&angleYOk);
        const int pixelX = parts.value(2).toInt(&pixelXOk);
        const int pixelY = parts.value(3).toInt(&pixelYOk);
        const int count = parts.size() >= 5 ? qMax(1, parts.value(4).toInt()) : 1;
        const QString phaseName = parts.value(5).trimmed().toLower();
        int phase = 0;
        bool phaseOk = true;
        if (phaseName == QStringLiteral("begin")) {
            phase = static_cast<int>(Qt::ScrollBegin);
        } else if (phaseName == QStringLiteral("update")) {
            phase = static_cast<int>(Qt::ScrollUpdate);
        } else if (phaseName == QStringLiteral("end")) {
            phase = static_cast<int>(Qt::ScrollEnd);
        } else if (phaseName == QStringLiteral("momentum")) {
            phase = static_cast<int>(Qt::ScrollMomentum);
        } else if (!phaseName.isEmpty() && phaseName != QStringLiteral("none")) {
            bool phaseNumberOk = false;
            phase = phaseName.toInt(&phaseNumberOk);
            phaseOk = phaseNumberOk;
        }
        reply = angleXOk && angleYOk && pixelXOk && pixelYOk && phaseOk
            ? wheelRawCommand(angleX, angleY, pixelX, pixelY, count, phase)
            : QJsonObject{
                  { QStringLiteral("ok"), false },
                  { QStringLiteral("error"),
                    QStringLiteral("wheelRaw needs angleX angleY pixelX pixelY [count] [phase]") },
              };
    } else if (command == QStringLiteral("frameStats")) {
        bool secondsOk = false;
        const int seconds = argument.isEmpty() ? 5 : argument.toInt(&secondsOk);
        reply = frameStatsCommand(argument.isEmpty() ? 5 : (secondsOk ? seconds : 5));
    } else if (command == QStringLiteral("render")) {
        const int count = argument.isEmpty() ? 1 : qMax(1, argument.toInt());
        reply = renderCommand(count);
    } else if (command == QStringLiteral("frameStatsReset")) {
        reply = resetFrameStatsCommand();
    } else if (command == QStringLiteral("framePump")) {
        const QString value = argument.trimmed().toLower();
        const bool enabled = value.isEmpty() || value == QStringLiteral("1")
            || value == QStringLiteral("on") || value == QStringLiteral("true");
        reply = framePumpCommand(enabled);
    } else if (command == QStringLiteral("memoryTrim")) {
#if defined(__GLIBC__)
        malloc_trim(0);
#endif
        reply = memoryObject();
        reply.insert(QStringLiteral("ok"), true);
    } else if (command == QStringLiteral("logout")) {
        reply = logoutCommand();
    } else if (command == QStringLiteral("play")) {
        reply = playCommand(argument);
    } else if (command == QStringLiteral("queue")) {
        reply = queueCommand(argument);
    } else if (command == QStringLiteral("source")) {
        reply = sourceCommand(argument);
    } else if (command == QStringLiteral("seek")) {
        reply = seekCommand(argument);
    } else if (command == QStringLiteral("segments")) {
        reply = segmentsCommand(argument);
    } else if (command == QStringLiteral("rect")) {
        reply = rectCommand(argument);
    } else {
        reply.insert(QStringLiteral("ok"), false);
        reply.insert(QStringLiteral("error"), QStringLiteral("unknown command"));
    }

    sendReply(socket, reply);
}

void TestControl::sendReply(QLocalSocket *socket, const QJsonObject &reply)
{
    QByteArray payload = QJsonDocument(reply).toJson(QJsonDocument::Compact);
    payload.append('\n');
    socket->write(payload);
    socket->flush();
}

QQuickWindow *TestControl::window() const
{
    return m_window;
}

QQuickItem *TestControl::findItemRecursive(QQuickItem *parent, const QString &objectName)
{
    if (!parent) {
        return nullptr;
    }
    if (parent->objectName() == objectName) {
        return parent;
    }
    for (QQuickItem *child : parent->childItems()) {
        if (QQuickItem *match = findItemRecursive(child, objectName)) {
            return match;
        }
    }
    return nullptr;
}

QQuickItem *TestControl::findItem(const QString &objectName) const
{
    QQuickWindow *win = window();
    if (!win || objectName.isEmpty()) {
        return nullptr;
    }
    if (QQuickItem *content = win->contentItem()) {
        return findItemRecursive(content, objectName);
    }
    return nullptr;
}

QJsonObject TestControl::keyCommand(const QString &keyName)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    const QStringList parts =
        keyName.trimmed().split(QLatin1Char('+'), Qt::SkipEmptyParts);
    const QString keyPart = parts.isEmpty() ? keyName.trimmed() : parts.last().trimmed();
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;
    for (int i = 0; i < parts.size() - 1; ++i) {
        const QString modifier = parts.at(i).trimmed().toLower();
        if (modifier == QStringLiteral("ctrl") || modifier == QStringLiteral("control")) {
            modifiers |= Qt::ControlModifier;
        } else if (modifier == QStringLiteral("shift")) {
            modifiers |= Qt::ShiftModifier;
        } else if (modifier == QStringLiteral("alt")) {
            modifiers |= Qt::AltModifier;
        } else if (modifier == QStringLiteral("meta") || modifier == QStringLiteral("super")) {
            modifiers |= Qt::MetaModifier;
        } else {
            return { { QStringLiteral("ok"), false },
                     { QStringLiteral("error"), QStringLiteral("unknown modifier") } };
        }
    }
    const int key = keyForName(keyPart);
    if (key == 0) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("unknown key") } };
    }
    QString text = keyText(key, keyPart);
    if (modifiers.testFlag(Qt::ShiftModifier) && text.size() == 1) {
        text = text.toUpper();
    }
    QKeyEvent press(QEvent::KeyPress, key, modifiers, text);
    QCoreApplication::sendEvent(win, &press);
    QKeyEvent release(QEvent::KeyRelease, key, modifiers, text);
    QCoreApplication::sendEvent(win, &release);
    return keyEventReply(key, keyName, true, modifiers);
}

QJsonObject TestControl::textCommand(const QString &text)
{
    QObject *focus = window() ? window()->activeFocusItem() : nullptr;
    if (!focus) {
        focus = QGuiApplication::focusObject();
    }
    if (!focus) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("nothing has focus") } };
    }
    QInputMethodEvent event;
    event.setCommitString(text);
    QCoreApplication::sendEvent(focus, &event);
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("text"), text);
    return reply;
}

QJsonObject TestControl::clickCommand(const QString &objectName)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    if (!win->isExposed()) {
        (void)win->grabWindow();
    }
    QQuickItem *item = findItem(objectName);
    if (!item) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("item not found") } };
    }
    const QPointF scenePoint = item->mapToScene(
        QPointF(item->width() / 2.0, item->height() / 2.0));
    const QPointF globalPoint = win->mapToGlobal(scenePoint.toPoint());
    QMouseEvent press(QEvent::MouseButtonPress, scenePoint, globalPoint, Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(win, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, scenePoint, globalPoint, Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(win, &release);
    QHoverEvent leaveEvent(QEvent::HoverLeave, QPointF(-1, -1), globalPoint, QPointF(0, 0));
    QCoreApplication::sendEvent(item, &leaveEvent);
    for (QQuickItem *child : item->childItems()) {
        QCoreApplication::sendEvent(child, &leaveEvent);
    }

    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("item"), objectName);
    reply.insert(QStringLiteral("x"), scenePoint.x());
    reply.insert(QStringLiteral("y"), scenePoint.y());
    return reply;
}

QJsonObject TestControl::hoverCommand(const QString &objectName)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    if (!win->isExposed()) {
        (void)win->grabWindow();
    }
    QQuickItem *item = findItem(objectName);
    if (!item) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("item not found") } };
    }
    const QPointF scenePoint = item->mapToScene(
        QPointF(item->width() / 2.0, item->height() / 2.0));
    const QPointF globalPoint = win->mapToGlobal(scenePoint.toPoint());
    QMouseEvent move(QEvent::MouseMove, scenePoint, globalPoint, Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(win, &move);
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("item"), objectName);
    reply.insert(QStringLiteral("x"), scenePoint.x());
    reply.insert(QStringLiteral("y"), scenePoint.y());
    return reply;
}

QJsonObject TestControl::pointerCommand(const QString &argument)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    const QStringList parts = argument.split(QRegularExpression(QStringLiteral("\\s+")),
                                             Qt::SkipEmptyParts);
    const QString action = parts.value(0).toLower();
    const QString objectName = parts.value(1);
    bool xOk = true;
    bool yOk = true;
    const double xFraction = parts.size() >= 3 ? parts.value(2).toDouble(&xOk) : 0.5;
    const double yFraction = parts.size() >= 4 ? parts.value(3).toDouble(&yOk) : 0.5;
    if (objectName.isEmpty() || !xOk || !yOk) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"),
                   QStringLiteral("pointer needs <action> <item> <x 0..1> <y 0..1>") } };
    }
    QQuickItem *item = findItem(objectName);
    if (!item) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("item not found") } };
    }
    if (!win->isExposed()) {
        (void)win->grabWindow();
    }
    const double clampedX = qBound(0.0, xFraction, 1.0);
    const double clampedY = qBound(0.0, yFraction, 1.0);
    const QPointF scenePoint = item->mapToScene(
        QPointF(item->width() * clampedX, item->height() * clampedY));
    const QPointF globalPoint = win->mapToGlobal(scenePoint.toPoint());

    if (action == QStringLiteral("leave")) {
        QHoverEvent leaveEvent(QEvent::HoverLeave, QPointF(-1, -1), globalPoint,
                               QPointF(0, 0));
        QCoreApplication::sendEvent(item, &leaveEvent);
        for (QQuickItem *child : item->childItems()) {
            QCoreApplication::sendEvent(child, &leaveEvent);
        }
    } else if (action == QStringLiteral("hover")) {
        QMouseEvent move(QEvent::MouseMove, scenePoint, globalPoint, Qt::NoButton,
                         Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(win, &move);
    } else if (action == QStringLiteral("press")) {
        QMouseEvent press(QEvent::MouseButtonPress, scenePoint, globalPoint,
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(win, &press);
    } else if (action == QStringLiteral("move")) {
        QMouseEvent move(QEvent::MouseMove, scenePoint, globalPoint, Qt::LeftButton,
                         Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(win, &move);
    } else if (action == QStringLiteral("release")) {
        QMouseEvent release(QEvent::MouseButtonRelease, scenePoint, globalPoint,
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(win, &release);
    } else {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("unknown pointer action") } };
    }

    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("action"), action);
    reply.insert(QStringLiteral("item"), objectName);
    reply.insert(QStringLiteral("x"), scenePoint.x());
    reply.insert(QStringLiteral("y"), scenePoint.y());
    return reply;
}

QJsonObject TestControl::accessibilityCommand(const QString &objectName)
{
    QQuickItem *item = findItem(objectName);
    if (!item) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("item not found") } };
    }
    QAccessibleInterface *interface = QAccessible::queryAccessibleInterface(item);
    if (!interface) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no accessibility interface") } };
    }
    const QAccessible::State state = interface->state();
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("objectName"), objectName);
    reply.insert(QStringLiteral("role"), static_cast<int>(interface->role()));
    reply.insert(QStringLiteral("name"), interface->text(QAccessible::Name));
    reply.insert(QStringLiteral("description"), interface->text(QAccessible::Description));
    reply.insert(QStringLiteral("focusable"), static_cast<bool>(state.focusable));
    reply.insert(QStringLiteral("passwordEdit"), static_cast<bool>(state.passwordEdit));
    reply.insert(QStringLiteral("activeFocusOnTab"),
                 item->property("activeFocusOnTab").toBool());
    reply.insert(QStringLiteral("focusPolicy"), item->property("focusPolicy").toInt());
    reply.insert(QStringLiteral("activeFocus"), item->hasActiveFocus());
    return reply;
}

QJsonObject TestControl::artworkStatsCommand()
{
    QQuickWindow *win = window();
    QQuickItem *tile = nullptr;
    const auto findTile = [&](auto &&self, QQuickItem *item) -> void {
        if (!item || tile) {
            return;
        }
        if (item->objectName().startsWith(QStringLiteral("tile-"))
            && item->isVisible() && item->width() > 1 && item->height() > 1) {
            tile = item;
            return;
        }
        for (QQuickItem *child : item->childItems()) {
            self(self, child);
        }
    };
    findTile(findTile, win ? win->contentItem() : nullptr);
    if (!tile) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no visible tile") } };
    }

    QRectF sceneRect = tile->mapRectToScene(
        QRectF(0, 0, tile->width(),
               qMin(tile->height(), tile->property("tileHeight").toDouble())));
    const QImage image = win->grabWindow();
    if (image.isNull()) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("empty window grab") } };
    }
    const qreal scaleX = image.width() / qMax(1.0, static_cast<double>(win->width()));
    const qreal scaleY = image.height() / qMax(1.0, static_cast<double>(win->height()));
    QRect sample = QRectF(sceneRect.x() * scaleX, sceneRect.y() * scaleY,
                          sceneRect.width() * scaleX, sceneRect.height() * scaleY)
                       .toAlignedRect()
                       .intersected(image.rect());
    if (sample.isEmpty()) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("tile outside window") } };
    }

    const int stepX = qMax(1, sample.width() / 24);
    const int stepY = qMax(1, sample.height() / 24);
    double luma = 0.0;
    double lumaSquared = 0.0;
    double saturation = 0.0;
    int samples = 0;
    int nonBlack = 0;
    for (int y = sample.top(); y <= sample.bottom(); y += stepY) {
        for (int x = sample.left(); x <= sample.right(); x += stepX) {
            const QColor color = image.pixelColor(x, y);
            const double value = 0.2126 * color.redF() + 0.7152 * color.greenF()
                + 0.0722 * color.blueF();
            luma += value;
            lumaSquared += value * value;
            const int high = qMax(color.red(), qMax(color.green(), color.blue()));
            const int low = qMin(color.red(), qMin(color.green(), color.blue()));
            saturation += high > 0 ? static_cast<double>(high - low) / high : 0.0;
            ++samples;
            if (value > 0.02) {
                ++nonBlack;
            }
        }
    }
    const double meanLuma = samples > 0 ? luma / samples : 0.0;
    const double variance = samples > 0
        ? qMax(0.0, lumaSquared / samples - meanLuma * meanLuma) : 0.0;
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("objectName"), tile->objectName());
    reply.insert(QStringLiteral("meanLuma"), meanLuma);
    reply.insert(QStringLiteral("lumaStdDev"), std::sqrt(variance));
    reply.insert(QStringLiteral("meanSaturation"),
                 samples > 0 ? saturation / samples : 0.0);
    reply.insert(QStringLiteral("nonBlackRatio"),
                 samples > 0 ? static_cast<double>(nonBlack) / samples : 0.0);
    reply.insert(QStringLiteral("samples"), samples);
    return reply;
}

QJsonObject TestControl::screenshotCommand(const QString &path)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    const QFileInfo info(path);
    if (!info.absoluteDir().exists() && !QDir().mkpath(info.absolutePath())) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("could not create directory") } };
    }
    const QImage image = win->grabWindow();
    if (image.isNull() || !image.save(path, "PNG")) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("grab failed") } };
    }
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("path"), path);
    reply.insert(QStringLiteral("width"), image.width());
    reply.insert(QStringLiteral("height"), image.height());
    return reply;
}

QJsonObject TestControl::resizeCommand(int width, int height)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    win->resize(qMax(1, width), qMax(1, height));
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("width"), win->width());
    reply.insert(QStringLiteral("height"), win->height());
    return reply;
}

QJsonObject TestControl::wheelCommand(int dx, int dy, int count)
{
    return wheelRawCommand(dx * 120, dy * 120, 0, 0, count,
                           static_cast<int>(Qt::NoScrollPhase));
}

QJsonObject TestControl::wheelRawCommand(int angleX, int angleY, int pixelX, int pixelY,
                                         int count, int phase)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    const QPointF scenePoint(win->width() / 2.0, win->height() / 2.0);
    const QPointF globalPoint = win->mapToGlobal(scenePoint.toPoint());
    // Some handlers only receive wheel events once the window knows the
    // pointer position, which matters while the test window is unfocused.
    QMouseEvent move(QEvent::MouseMove, scenePoint, globalPoint, Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(win, &move);
    for (int i = 0; i < qMax(1, count); ++i) {
        QWheelEvent event(scenePoint, globalPoint, QPoint(pixelX, pixelY),
                          QPoint(angleX, angleY), Qt::NoButton, Qt::NoModifier,
                          static_cast<Qt::ScrollPhase>(phase), false);
        QCoreApplication::sendEvent(win, &event);
    }
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("angleX"), angleX);
    reply.insert(QStringLiteral("angleY"), angleY);
    reply.insert(QStringLiteral("pixelX"), pixelX);
    reply.insert(QStringLiteral("pixelY"), pixelY);
    reply.insert(QStringLiteral("count"), qMax(1, count));
    reply.insert(QStringLiteral("phase"), phase);
    return reply;
}

QJsonObject TestControl::frameStatsCommand(int seconds)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    const qint64 windowNanos = qMax<qint64>(1, seconds) * 1000000000LL;
    const qint64 now = m_frameClock.isValid() ? m_frameClock.nsecsElapsed() : 0;
    const qint64 threshold = now - windowNanos;

    QVector<qint64> times;
    times.reserve(m_frameTimes.size());
    for (qint64 time : std::as_const(m_frameTimes)) {
        if (time >= threshold) {
            times.append(time);
        }
    }

    qint64 worst = 0;
    for (int i = 1; i < times.size(); ++i) {
        worst = qMax(worst, times.at(i) - times.at(i - 1));
    }
    const double average = times.size() > 1
        ? static_cast<double>(times.last() - times.first())
            / static_cast<double>(times.size() - 1) / 1000000.0
        : 0.0;
    const double refresh = win->screen() ? win->screen()->refreshRate() : 0.0;

    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("seconds"), qMax(1, seconds));
    reply.insert(QStringLiteral("frames"), times.size());
    reply.insert(QStringLiteral("averageMs"), average);
    reply.insert(QStringLiteral("worstMs"), static_cast<double>(worst) / 1000000.0);
    reply.insert(QStringLiteral("refreshHz"), refresh);
    reply.insert(QStringLiteral("intervalMs"), refresh > 0.0 ? 1000.0 / refresh : 0.0);
    return reply;
}

QJsonObject TestControl::renderCommand(int count)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    for (int i = 0; i < qMax(1, count); ++i) {
        win->update();
    }
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("count"), qMax(1, count));
    return reply;
}

QJsonObject TestControl::resetFrameStatsCommand()
{
    m_frameTimes.clear();
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    return reply;
}

QJsonObject TestControl::framePumpCommand(bool enabled)
{
    QQuickWindow *win = window();
    if (!win) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no window") } };
    }
    if (!m_framePump) {
        m_framePump = new QTimer(this);
        m_framePump->setTimerType(Qt::PreciseTimer);
        m_framePump->setInterval(16);
        connect(m_framePump, &QTimer::timeout, win, [win] { win->update(); });
    }
    if (enabled) {
        m_framePump->start();
    } else {
        m_framePump->stop();
    }
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("enabled"), enabled);
    return reply;
}

QJsonObject TestControl::rectCommand(const QString &objectName)
{
    QQuickItem *item = findItem(objectName);
    if (!item) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("item not found") } };
    }
    const QPointF origin = item->mapToScene(QPointF(0, 0));
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), true);
    reply.insert(QStringLiteral("x"), origin.x());
    reply.insert(QStringLiteral("y"), origin.y());
    reply.insert(QStringLiteral("width"), item->width());
    reply.insert(QStringLiteral("height"), item->height());
    reply.insert(QStringLiteral("visible"), item->isVisible());
    return reply;
}

QJsonObject TestControl::playCommand(const QString &itemId)
{
    if (!m_backend || itemId.trimmed().isEmpty()) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("play needs an item id") } };
    }
    m_backend->player()->play(itemId.trimmed(), 0);
    return { { QStringLiteral("ok"), true },
             { QStringLiteral("itemId"), itemId.trimmed() } };
}

QJsonObject TestControl::queueCommand(const QString &argument)
{
    if (!m_backend) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no backend") } };
    }
    QStringList items;
    for (const QString &part : argument.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString item = part.trimmed();
        if (!item.isEmpty()) {
            items.append(item);
        }
    }
    if (items.isEmpty()) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("queue needs item ids") } };
    }
    m_backend->player()->playQueue(items, 0);
    return { { QStringLiteral("ok"), true },
             { QStringLiteral("count"), items.size() } };
}

QJsonObject TestControl::sourceCommand(const QString &argument)
{
    if (!m_backend) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no backend") } };
    }
    bool ok = false;
    const int index = argument.trimmed().toInt(&ok);
    if (!ok || index < 0) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("source needs an index") } };
    }
    m_backend->player()->selectSource(index);
    return { { QStringLiteral("ok"), true },
             { QStringLiteral("index"), m_backend->player()->sourceIndex() } };
}

QJsonObject TestControl::seekCommand(const QString &argument)
{
    if (!m_backend) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no backend") } };
    }
    bool ok = false;
    const double seconds = argument.trimmed().toDouble(&ok);
    if (!ok || seconds < 0.0) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("seek needs seconds") } };
    }
    m_backend->player()->seekTo(seconds);
    return { { QStringLiteral("ok"), true },
             { QStringLiteral("position"), m_backend->player()->position() } };
}

QJsonObject TestControl::segmentsCommand(const QString &argument)
{
    if (!m_backend) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no backend") } };
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(argument.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), parseError.errorString() } };
    }

    QJsonObject root;
    if (document.isArray()) {
        root.insert(QStringLiteral("Items"), document.array());
    } else if (document.isObject()) {
        const QJsonObject object = document.object();
        if (object.contains(QStringLiteral("Items"))) {
            root = object;
        } else {
            QJsonArray items;
            items.append(object);
            root.insert(QStringLiteral("Items"), items);
        }
    } else {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("segments needs JSON") } };
    }

    const QVector<MediaSegment> segments = parseMediaSegments(root);
    m_backend->player()->setSegmentsForTest(segments);
    return { { QStringLiteral("ok"), true },
             { QStringLiteral("count"), segments.size() } };
}

QJsonObject TestControl::logoutCommand()
{
    if (!m_backend) {
        return { { QStringLiteral("ok"), false },
                 { QStringLiteral("error"), QStringLiteral("no backend") } };
    }
    AuthManager *auth = m_backend->auth();
    if (!auth->isAuthenticated()) {
        QJsonObject reply;
        reply.insert(QStringLiteral("ok"), true);
        reply.insert(QStringLiteral("alreadySignedOut"), true);
        return reply;
    }

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&timedOut, &loop] {
        timedOut = true;
        loop.quit();
    });
    QObject::connect(auth, &AuthManager::logoutFinished, &loop, &QEventLoop::quit);
    auth->logout();
    if (auth->isAuthenticated()) {
        timer.start(6000);
        loop.exec();
    }
    QJsonObject reply;
    reply.insert(QStringLiteral("ok"), !timedOut);
    reply.insert(QStringLiteral("signedOut"), !auth->isAuthenticated());
    return reply;
}

QJsonObject TestControl::stateObject() const
{
    QJsonObject state;
    QQuickWindow *win = window();
    if (!win) {
        state.insert(QStringLiteral("ok"), false);
        state.insert(QStringLiteral("error"), QStringLiteral("no window"));
        return state;
    }

    state.insert(QStringLiteral("screen"), win->property("activeSection").toString());
    state.insert(QStringLiteral("detailVisible"), win->property("detailVisible").toBool());
    state.insert(QStringLiteral("personVisible"), win->property("personVisible").toBool());
    state.insert(QStringLiteral("playlistVisible"), win->property("playlistVisible").toBool());
    state.insert(QStringLiteral("homeRevision"),
                 m_backend ? m_backend->home()->revision() : 0);
    state.insert(QStringLiteral("homeLoadedAtMs"),
                 m_backend ? m_backend->home()->loadedAtMs() : 0);
    state.insert(QStringLiteral("focus"), focusDescription(win));
    state.insert(QStringLiteral("width"), win->width());
    state.insert(QStringLiteral("height"), win->height());
    state.insert(QStringLiteral("miniPlayer"), win->property("miniPlayer").toBool());
    state.insert(QStringLiteral("visible"), win->isVisible());
    state.insert(QStringLiteral("exposed"), win->isExposed());
    state.insert(QStringLiteral("windowActive"), win->isActive());
    state.insert(QStringLiteral("activeFocusItem"),
                 win->activeFocusItem()
                     ? QString::fromLatin1(win->activeFocusItem()->metaObject()->className())
                     : QString());
    state.insert(QStringLiteral("memory"), memoryObject());

    int tileCount = 0;
    int tileSourceCount = 0;
    int tileVisibleCount = 0;
    int tileReady = 0;
    int tileLoading = 0;
    int tileError = 0;
    const auto countTiles = [&](auto &&self, QQuickItem *item) -> void {
        if (!item) {
            return;
        }
        if (item->objectName().startsWith(QStringLiteral("tile-"))) {
            ++tileCount;
            if (!item->property("imageSource").toString().isEmpty()) {
                ++tileSourceCount;
            }
            if (item->isVisible()) {
                ++tileVisibleCount;
            }
            switch (item->property("imageStatus").toInt()) {
            case 1:
                ++tileReady;
                break;
            case 2:
                ++tileLoading;
                break;
            case 3:
                ++tileError;
                break;
            default:
                break;
            }
        }
        for (QQuickItem *child : item->childItems()) {
            self(self, child);
        }
    };
    countTiles(countTiles, win->contentItem());
    QJsonObject tiles;
    tiles.insert(QStringLiteral("count"), tileCount);
    tiles.insert(QStringLiteral("withSource"), tileSourceCount);
    tiles.insert(QStringLiteral("visible"), tileVisibleCount);
    tiles.insert(QStringLiteral("ready"), tileReady);
    tiles.insert(QStringLiteral("loading"), tileLoading);
    tiles.insert(QStringLiteral("error"), tileError);
    state.insert(QStringLiteral("tiles"), tiles);

    if (m_backend && m_backend->imageProvider()) {
        const JellyfinImageProvider::CacheStats stats =
            m_backend->imageProvider()->cacheStats();
        QJsonObject cache;
        cache.insert(QStringLiteral("costKb"), stats.costKb);
        cache.insert(QStringLiteral("count"), stats.count);
        cache.insert(QStringLiteral("limitKb"), stats.limitKb);
        cache.insert(QStringLiteral("trickplayCostKb"), stats.trickplayCostKb);
        cache.insert(QStringLiteral("trickplayCount"), stats.trickplayCount);
        cache.insert(QStringLiteral("trickplayLimitKb"), stats.trickplayLimitKb);
        cache.insert(QStringLiteral("requests"), stats.requests);
        cache.insert(QStringLiteral("finished"), stats.finished);
        cache.insert(QStringLiteral("errors"), stats.errors);
        state.insert(QStringLiteral("imageCache"), cache);
    }

    if (QQuickItem *homeFlick = findItem(QStringLiteral("homeFlickable"))) {
        QJsonObject scroll;
        scroll.insert(QStringLiteral("contentY"), homeFlick->property("contentY").toDouble());
        scroll.insert(QStringLiteral("contentHeight"),
                      homeFlick->property("contentHeight").toDouble());
        scroll.insert(QStringLiteral("height"), homeFlick->height());
        state.insert(QStringLiteral("homeScroll"), scroll);
    }
    if (QQuickItem *libraryScreenItem = findItem(QStringLiteral("libraryScreen"))) {
        state.insert(QStringLiteral("libraryFocusIndex"),
                     libraryScreenItem->property("focusIndex").toInt());
        state.insert(QStringLiteral("libraryFiltersOpen"),
                     libraryScreenItem->property("filterPanelOpen").toBool());
    }
    if (QQuickItem *homeScreenItem = findItem(QStringLiteral("homeScreen"))) {
        state.insert(QStringLiteral("homeFocusRow"),
                     homeScreenItem->property("focusRow").toInt());
        state.insert(QStringLiteral("homeFocusIndex"),
                     homeScreenItem->property("focusIndex").toInt());
        state.insert(QStringLiteral("homeRowCount"),
                     homeScreenItem->property("focusableRows").toList().size());
    }
    if (QQuickItem *homeContent = findItem(QStringLiteral("homeContentScope"))) {
        state.insert(QStringLiteral("homeFocusActive"),
                     homeContent->property("activeFocus").toBool());
    }
    if (QQuickItem *grid = findItem(QStringLiteral("mediaGridView"))) {
        QJsonObject scroll;
        scroll.insert(QStringLiteral("contentY"), grid->property("contentY").toDouble());
        scroll.insert(QStringLiteral("contentHeight"),
                      grid->property("contentHeight").toDouble());
        scroll.insert(QStringLiteral("height"), grid->height());
        state.insert(QStringLiteral("gridScroll"), scroll);
    }

    QQuickItem *overlay = findItem(QStringLiteral("playerOverlay"));
    state.insert(QStringLiteral("playerOverlayPresent"), overlay != nullptr);
    if (overlay) {
        state.insert(QStringLiteral("playerMenuAudio"),
                     overlay->property("audioMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuSubtitle"),
                     overlay->property("subtitleMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuRemoteSubtitle"),
                     overlay->property("remoteSubtitleMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuSubtitleSync"),
                     overlay->property("subtitleSyncMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuQuality"),
                     overlay->property("qualityMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuAudioDevice"),
                     overlay->property("audioDeviceMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuSource"),
                     overlay->property("sourceMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuSpeed"),
                     overlay->property("speedMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuAspect"),
                     overlay->property("aspectMenuOpen").toBool());
        state.insert(QStringLiteral("playerMenuChapter"),
                     overlay->property("chapterMenuOpen").toBool());
        state.insert(QStringLiteral("playerControlsVisible"),
                     overlay->property("controlsVisible").toBool());
        state.insert(QStringLiteral("playerHelpVisible"),
                     overlay->property("helpVisible").toBool());
        state.insert(QStringLiteral("playerStatsVisible"),
                     overlay->property("statsVisible").toBool());
    } else {
        state.insert(QStringLiteral("playerMenuAudio"), false);
        state.insert(QStringLiteral("playerMenuSubtitle"), false);
        state.insert(QStringLiteral("playerMenuRemoteSubtitle"), false);
        state.insert(QStringLiteral("playerMenuSubtitleSync"), false);
        state.insert(QStringLiteral("playerMenuQuality"), false);
        state.insert(QStringLiteral("playerMenuAudioDevice"), false);
        state.insert(QStringLiteral("playerMenuSource"), false);
        state.insert(QStringLiteral("playerMenuSpeed"), false);
        state.insert(QStringLiteral("playerMenuAspect"), false);
        state.insert(QStringLiteral("playerMenuChapter"), false);
        state.insert(QStringLiteral("playerControlsVisible"), false);
        state.insert(QStringLiteral("playerHelpVisible"), false);
        state.insert(QStringLiteral("playerStatsVisible"), false);
    }

    if (QQuickItem *seekBar = findItem(QStringLiteral("seekBar"))) {
        QJsonObject bar;
        bar.insert(QStringLiteral("fraction"), seekBar->property("fraction").toDouble());
        bar.insert(QStringLiteral("fillFraction"),
                   seekBar->property("fillFraction").toDouble());
        bar.insert(QStringLiteral("previewFraction"),
                   seekBar->property("previewFraction").toDouble());
        bar.insert(QStringLiteral("hovering"), seekBar->property("hovering").toBool());
        bar.insert(QStringLiteral("scrubbing"), seekBar->property("scrubbing").toBool());
        state.insert(QStringLiteral("seekBar"), bar);
    }

    if (m_backend) {
        PlaybackController *player = m_backend->player();
        QJsonObject playback;
        playback.insert(QStringLiteral("active"), player->isActive());
        playback.insert(QStringLiteral("loading"), player->isLoading());
        playback.insert(QStringLiteral("paused"), player->isPaused());
        playback.insert(QStringLiteral("position"), player->position());
        playback.insert(QStringLiteral("duration"), player->duration());
        playback.insert(QStringLiteral("hwdec"), player->hwdec());
        playback.insert(QStringLiteral("videoCodec"), player->videoCodec());
        playback.insert(QStringLiteral("audioCodec"), player->audioCodec());
        playback.insert(QStringLiteral("videoWidth"), player->videoWidth());
        playback.insert(QStringLiteral("videoHeight"), player->videoHeight());
        playback.insert(QStringLiteral("droppedFrames"), player->droppedFrames());
        playback.insert(QStringLiteral("title"), player->title());
        playback.insert(QStringLiteral("itemId"), player->itemId());
        playback.insert(QStringLiteral("badge"), player->badge());
        playback.insert(QStringLiteral("playbackQuality"), player->playbackQuality());
        playback.insert(QStringLiteral("qualityLabel"), player->qualityLabel());
        playback.insert(QStringLiteral("qualityOptions"),
                        QJsonArray::fromVariantList(player->qualityOptions()));
        playback.insert(QStringLiteral("hasMultipleSources"),
                        player->hasMultipleSources());
        playback.insert(QStringLiteral("sourceOptions"),
                        QJsonArray::fromVariantList(player->sourceOptions()));
        playback.insert(QStringLiteral("sourceIndex"), player->sourceIndex());
        playback.insert(QStringLiteral("sourceLabel"), player->sourceLabel());
        playback.insert(QStringLiteral("playMethod"), player->playMethod());
        playback.insert(QStringLiteral("transcoded"), player->isTranscoded());
        playback.insert(QStringLiteral("sourceBitrate"), player->sourceBitrate());
        playback.insert(QStringLiteral("transcodeReason"), player->transcodeReason());
        playback.insert(QStringLiteral("playbackSpeed"), player->playbackSpeed());
        playback.insert(QStringLiteral("playbackSpeedLabel"), player->playbackSpeedLabel());
        playback.insert(QStringLiteral("aspectMode"), player->aspectMode());
        playback.insert(QStringLiteral("aspectLabel"), player->aspectLabel());
        playback.insert(QStringLiteral("videoZoom"), player->videoZoom());
        playback.insert(QStringLiteral("audioPassthrough"), player->audioPassthrough());
        playback.insert(QStringLiteral("audioExclusive"), player->audioExclusive());
        playback.insert(QStringLiteral("audioOutputMode"), player->audioOutputMode());
        playback.insert(QStringLiteral("audioDevices"),
                        QJsonArray::fromVariantList(player->audioDevices()));
        playback.insert(QStringLiteral("audioDevice"), player->audioDevice());
        playback.insert(QStringLiteral("audioDeviceLabel"), player->audioDeviceLabel());
        playback.insert(QStringLiteral("hdrToneMapping"), player->hdrToneMapping());
        playback.insert(QStringLiteral("hdrToneMappingLabel"),
                        player->hdrToneMappingLabel());
        playback.insert(QStringLiteral("videoRange"), player->videoRange());
        playback.insert(QStringLiteral("videoRangeType"), player->videoRangeType());
        playback.insert(QStringLiteral("videoRangeLabel"), player->videoRangeLabel());
        playback.insert(QStringLiteral("hdrActive"), player->isHdrActive());
        playback.insert(QStringLiteral("subtitleDelay"), player->subtitleDelay());
        playback.insert(QStringLiteral("subtitleDelayLabel"), player->subtitleDelayLabel());
        playback.insert(QStringLiteral("subtitleSpeed"), player->subtitleSpeed());
        playback.insert(QStringLiteral("subtitleSpeedLabel"), player->subtitleSpeedLabel());
        playback.insert(QStringLiteral("subtitleSize"), player->subtitleSize());
        playback.insert(QStringLiteral("subtitleBackground"), player->subtitleBackground());
        playback.insert(QStringLiteral("subtitlePosition"), player->subtitlePosition());
        playback.insert(QStringLiteral("subtitleStyleLabel"), player->subtitleStyleLabel());
        playback.insert(QStringLiteral("remoteSubtitlesLoading"),
                        player->isRemoteSubtitlesLoading());
        playback.insert(QStringLiteral("remoteSubtitlesError"),
                        player->remoteSubtitlesError());
        playback.insert(QStringLiteral("remoteSubtitleLanguage"),
                        player->remoteSubtitleLanguage());
        playback.insert(QStringLiteral("remoteSubtitles"),
                        QJsonArray::fromVariantList(player->remoteSubtitles()));
        playback.insert(QStringLiteral("chapters"),
                        QJsonArray::fromVariantList(player->chapters()));
        playback.insert(QStringLiteral("currentChapter"), player->currentChapter());
        playback.insert(QStringLiteral("currentChapterName"), player->currentChapterName());
        playback.insert(QStringLiteral("timeDisplay"), player->timeDisplay());
        playback.insert(QStringLiteral("endTimeLabel"), player->endTimeLabel());
        playback.insert(QStringLiteral("remainingSeconds"), player->remainingSeconds());
        playback.insert(QStringLiteral("bufferedRanges"),
                        QJsonArray::fromVariantList(player->bufferedRanges()));
        playback.insert(QStringLiteral("hasPreviousEpisode"),
                        player->hasPreviousEpisode());
        playback.insert(QStringLiteral("hasNextEpisode"), player->hasNextEpisode());
        playback.insert(QStringLiteral("queueActive"), player->isQueueActive());
        playback.insert(QStringLiteral("queueIndex"), player->queueIndex());
        playback.insert(QStringLiteral("queueCount"), player->queueCount());
        playback.insert(QStringLiteral("repeatMode"), player->repeatMode());
        playback.insert(QStringLiteral("repeatModeLabel"), player->repeatModeLabel());
        playback.insert(QStringLiteral("shuffleEnabled"), player->shuffleEnabled());
        playback.insert(QStringLiteral("error"), player->errorMessage());
        playback.insert(QStringLiteral("upNextVisible"), player->isUpNextVisible());
        playback.insert(QStringLiteral("upNextSeconds"), player->upNextSeconds());
        playback.insert(QStringLiteral("skipButtonVisible"), player->isSkipButtonVisible());
        playback.insert(QStringLiteral("skipLabel"), player->skipLabel());
        playback.insert(QStringLiteral("segmentCount"), player->segmentCount());
        playback.insert(QStringLiteral("trickplayAvailable"), player->isTrickplayAvailable());
        playback.insert(QStringLiteral("trickplayInfo"),
                        QJsonObject::fromVariantMap(player->trickplayInfo()));
        playback.insert(QStringLiteral("audioTrackIndex"), player->audioTrackIndex());
        playback.insert(QStringLiteral("subtitleTrackIndex"), player->subtitleTrackIndex());
        playback.insert(QStringLiteral("audioTracks"), tracksToJson(player->audioTracks()));
        playback.insert(QStringLiteral("subtitleTracks"),
                        tracksToJson(player->subtitleTracks()));
        if (QQuickItem *video = findItem(QStringLiteral("mpvVideo"))) {
            QVariant mpvDelay;
            QVariant mpvSpeed;
            QMetaObject::invokeMethod(video, "getProperty",
                                      Q_RETURN_ARG(QVariant, mpvDelay),
                                      Q_ARG(QString, QStringLiteral("sub-delay")));
            QMetaObject::invokeMethod(video, "getProperty",
                                      Q_RETURN_ARG(QVariant, mpvSpeed),
                                      Q_ARG(QString, QStringLiteral("sub-speed")));
            playback.insert(QStringLiteral("mpvSubtitleDelay"),
                            QJsonValue::fromVariant(mpvDelay));
            playback.insert(QStringLiteral("mpvSubtitleSpeed"),
                            QJsonValue::fromVariant(mpvSpeed));
        }
        state.insert(QStringLiteral("player"), playback);

        QJsonObject account;
        account.insert(QStringLiteral("authenticated"), m_backend->auth()->isAuthenticated());
        account.insert(QStringLiteral("busy"), m_backend->auth()->isBusy());
        account.insert(QStringLiteral("userName"), m_backend->auth()->userName());
        account.insert(QStringLiteral("serverUrl"), m_backend->auth()->serverUrl());
        account.insert(QStringLiteral("errorCode"), m_backend->auth()->errorCode());
        account.insert(QStringLiteral("errorMessage"), m_backend->auth()->errorMessage());
        state.insert(QStringLiteral("auth"), account);

        QJsonArray libraries;
        for (const QVariant &value : m_backend->home()->libraries()) {
            libraries.append(QJsonObject::fromVariantMap(value.toMap()));
        }
        state.insert(QStringLiteral("libraries"), libraries);

        QJsonObject live;
        live.insert(QStringLiteral("connected"), m_backend->liveUpdates()->isConnected());
        live.insert(QStringLiteral("error"), m_backend->liveUpdates()->errorMessage());
        state.insert(QStringLiteral("live"), live);

        PlaylistController *playlists = m_backend->playlists();
        QJsonObject playlistState;
        playlistState.insert(QStringLiteral("count"), playlists->playlists()->count());
        playlistState.insert(QStringLiteral("entries"), playlists->entries()->count());
        playlistState.insert(QStringLiteral("loading"), playlists->isLoading());
        playlistState.insert(QStringLiteral("entriesLoading"), playlists->isEntriesLoading());
        playlistState.insert(QStringLiteral("playlistId"), playlists->playlistId());
        playlistState.insert(QStringLiteral("playlistName"), playlists->playlistName());
        playlistState.insert(QStringLiteral("error"), playlists->errorMessage());
        playlistState.insert(QStringLiteral("revision"), playlists->revision());
        playlistState.insert(QStringLiteral("loadedAtMs"), playlists->loadedAtMs());
        QJsonArray playlistItems;
        for (const MediaItem &item : playlists->playlists()->items()) {
            QJsonObject entry;
            entry.insert(QStringLiteral("id"), item.id);
            entry.insert(QStringLiteral("name"), item.name);
            entry.insert(QStringLiteral("count"), item.childCount);
            entry.insert(QStringLiteral("imageItemId"),
                         item.posterItemId.isEmpty() ? item.primaryItemId : item.posterItemId);
            entry.insert(QStringLiteral("imageTag"),
                         item.posterTag.isEmpty() ? item.primaryTag : item.posterTag);
            playlistItems.append(entry);
        }
        playlistState.insert(QStringLiteral("items"), playlistItems);
        QJsonArray entryIds;
        QJsonArray entryPlaylistItemIds;
        for (const MediaItem &item : playlists->entries()->items()) {
            entryIds.append(item.id);
            entryPlaylistItemIds.append(item.playlistItemId);
        }
        playlistState.insert(QStringLiteral("entryIds"), entryIds);
        playlistState.insert(QStringLiteral("entryPlaylistItemIds"), entryPlaylistItemIds);
        state.insert(QStringLiteral("playlists"), playlistState);
        QJsonArray allLibraries;
        for (const QVariant &value : m_backend->home()->allLibraries()) {
            allLibraries.append(QJsonObject::fromVariantMap(value.toMap()));
        }
        state.insert(QStringLiteral("allLibraries"), allLibraries);
        state.insert(QStringLiteral("hiddenLibraries"),
                     QJsonArray::fromStringList(m_backend->home()->hiddenLibraryIds()));
        QJsonObject libraryIcons;
        for (const QVariant &value : m_backend->home()->allLibraries()) {
            const QVariantMap lib = value.toMap();
            libraryIcons.insert(lib.value(QStringLiteral("id")).toString(),
                                lib.value(QStringLiteral("iconKind")).toString());
        }
        state.insert(QStringLiteral("libraryIcons"), libraryIcons);

        state.insert(QStringLiteral("favoritesCount"),
                     m_backend->home()->favorites()->count());
        const QVariantMap hero = m_backend->home()->hero();
        state.insert(QStringLiteral("heroItemId"),
                     hero.value(QStringLiteral("itemId")).toString());
        state.insert(QStringLiteral("heroTitle"),
                     hero.value(QStringLiteral("title")).toString());
        state.insert(QStringLiteral("heroItemCount"),
                     m_backend->home()->heroItems().size());
        if (QQuickItem *homeItem = findItem(QStringLiteral("homeScreen"))) {
            state.insert(QStringLiteral("heroIndex"),
                         homeItem->property("heroIndex").toInt());
        }

        const QVariantMap detail = m_backend->detail()->item();
        state.insert(QStringLiteral("detailItemId"),
                     detail.value(QStringLiteral("id")).toString());
        state.insert(QStringLiteral("detailTitle"),
                     detail.value(QStringLiteral("name")).toString());
        state.insert(QStringLiteral("detailPlayLabel"),
                     m_backend->detail()->playLabel());
        state.insert(QStringLiteral("detailPlayEnabled"),
                     m_backend->detail()->playEnabled());
        state.insert(QStringLiteral("detailFavorite"),
                     m_backend->detail()->isFavorite());
        state.insert(QStringLiteral("detailRatingState"),
                     m_backend->detail()->ratingState());
        state.insert(QStringLiteral("detailError"),
                     m_backend->detail()->errorMessage());
        const QVariantList cast = m_backend->detail()->item()
            .value(QStringLiteral("cast")).toList();
        QJsonArray castState;
        for (const QVariant &value : cast) {
            castState.append(QJsonObject::fromVariantMap(value.toMap()));
        }
        state.insert(QStringLiteral("detailCast"), castState);
        state.insert(QStringLiteral("detailSimilarCount"),
                     m_backend->detail()->similar()->count());
        state.insert(QStringLiteral("detailCollectionCount"),
                     m_backend->detail()->collectionItems()->count());
        QJsonArray collectionIds;
        for (const MediaItem &item : m_backend->detail()->collectionItems()->items()) {
            collectionIds.append(item.id);
        }
        state.insert(QStringLiteral("detailCollectionIds"), collectionIds);
        state.insert(QStringLiteral("detailRevision"),
                     m_backend->detail()->revision());
        state.insert(QStringLiteral("detailLoadedAtMs"),
                     m_backend->detail()->loadedAtMs());
        state.insert(QStringLiteral("detailSeasonCount"),
                     m_backend->detail()->seasons().size());
        state.insert(QStringLiteral("detailEpisodeCount"),
                     m_backend->detail()->episodes()->count());
        state.insert(QStringLiteral("detailPlayRemaining"),
                     m_backend->detail()->playRemaining());
        state.insert(QStringLiteral("detailPlayProgress"),
                     m_backend->detail()->playProgress());
        state.insert(QStringLiteral("detailTrailer"),
                     !m_backend->detail()->trailerUrl().isEmpty());
        if (QQuickItem *detailScreen = findItem(QStringLiteral("detailScreen"))) {
            state.insert(QStringLiteral("detailResumeDialog"),
                         detailScreen->property("resumeDialogOpen").toBool());
        }
        state.insert(QStringLiteral("detailType"),
                     m_backend->detail()->item().value(QStringLiteral("type")).toString());
        const QVariantMap person = m_backend->person()->person();
        state.insert(QStringLiteral("personId"),
                     person.value(QStringLiteral("id")).toString());
        state.insert(QStringLiteral("personName"),
                     person.value(QStringLiteral("name")).toString());
        state.insert(QStringLiteral("personTitlesCount"),
                     m_backend->person()->titles()->count());
        state.insert(QStringLiteral("personLoading"),
                     m_backend->person()->isLoading());
        state.insert(QStringLiteral("personError"),
                     m_backend->person()->errorMessage());

        QJsonObject libraryState;
        libraryState.insert(QStringLiteral("id"),
                            m_backend->library()->libraryId());
        libraryState.insert(QStringLiteral("name"),
                            m_backend->library()->libraryName());
        libraryState.insert(QStringLiteral("collectionType"),
                            m_backend->library()->collectionType());
        libraryState.insert(QStringLiteral("sort"), m_backend->library()->sort());
        libraryState.insert(QStringLiteral("sortDescending"),
                            m_backend->library()->sortDescending());
        libraryState.insert(QStringLiteral("filter"), m_backend->library()->filter());
        libraryState.insert(QStringLiteral("totalCount"),
                            m_backend->library()->totalCount());
        libraryState.insert(QStringLiteral("loading"),
                            m_backend->library()->isLoading());
        libraryState.insert(QStringLiteral("loadingMore"),
                            m_backend->library()->isLoadingMore());
        libraryState.insert(QStringLiteral("itemCount"),
                            m_backend->library()->items()->count());
        QJsonArray itemIds;
        for (int i = 0; i < m_backend->library()->items()->count(); ++i) {
            itemIds.append(m_backend->library()->items()->itemIdAt(i));
        }
        libraryState.insert(QStringLiteral("itemIds"), itemIds);
        libraryState.insert(QStringLiteral("revision"),
                            m_backend->library()->revision());
        libraryState.insert(QStringLiteral("loadedAtMs"),
                            m_backend->library()->loadedAtMs());
        libraryState.insert(QStringLiteral("error"),
                            m_backend->library()->errorMessage());
        libraryState.insert(QStringLiteral("filtersActive"),
                            m_backend->library()->filtersActive());
        libraryState.insert(QStringLiteral("activeFilterCount"),
                            m_backend->library()->activeFilterCount());
        libraryState.insert(QStringLiteral("minCommunityRating"),
                            m_backend->library()->minCommunityRating());
        libraryState.insert(QStringLiteral("availableGenres"),
                            QJsonArray::fromStringList(m_backend->library()->availableGenres()));
        libraryState.insert(QStringLiteral("availableYears"),
                            QJsonArray::fromStringList(m_backend->library()->availableYears()));
        libraryState.insert(QStringLiteral("availableTags"),
                            QJsonArray::fromStringList(m_backend->library()->availableTags()));
        libraryState.insert(QStringLiteral("availableOfficialRatings"),
                            QJsonArray::fromStringList(
                                m_backend->library()->availableOfficialRatings()));
        libraryState.insert(QStringLiteral("selectedGenres"),
                            QJsonArray::fromStringList(m_backend->library()->selectedGenres()));
        libraryState.insert(QStringLiteral("selectedYears"),
                            QJsonArray::fromStringList(m_backend->library()->selectedYears()));
        libraryState.insert(QStringLiteral("selectedTags"),
                            QJsonArray::fromStringList(m_backend->library()->selectedTags()));
        libraryState.insert(QStringLiteral("selectedOfficialRatings"),
                            QJsonArray::fromStringList(
                                m_backend->library()->selectedOfficialRatings()));
        state.insert(QStringLiteral("library"), libraryState);

        QJsonObject searchState;
        searchState.insert(QStringLiteral("query"), m_backend->search()->query());
        searchState.insert(QStringLiteral("resultCount"),
                           m_backend->search()->resultCount());
        searchState.insert(QStringLiteral("empty"), m_backend->search()->isEmpty());
        searchState.insert(QStringLiteral("error"),
                           m_backend->search()->errorMessage());
        state.insert(QStringLiteral("search"), searchState);

        QJsonObject settingsState;
        settingsState.insert(QStringLiteral("imageCacheLimitMb"),
                             m_backend->settings()->imageCacheLimitMb());
        settingsState.insert(QStringLiteral("imageCacheSizeMb"),
                             m_backend->settings()->imageCacheSizeMb());
        settingsState.insert(QStringLiteral("preferredAudioLanguage"),
                             m_backend->settings()->preferredAudioLanguage());
        settingsState.insert(QStringLiteral("preferredSubtitleLanguage"),
                             m_backend->settings()->preferredSubtitleLanguage());
        settingsState.insert(QStringLiteral("showInMediaControls"),
                             m_backend->settings()->showInMediaControls());
        settingsState.insert(QStringLiteral("playbackQuality"),
                             m_backend->settings()->playbackQuality());
        settingsState.insert(QStringLiteral("directPlayOnly"),
                             m_backend->settings()->directPlayOnly());
        settingsState.insert(QStringLiteral("autoSkipSegments"),
                             m_backend->settings()->autoSkipSegments());
        settingsState.insert(QStringLiteral("audioPassthrough"),
                             m_backend->settings()->audioPassthrough());
        settingsState.insert(QStringLiteral("audioExclusive"),
                             m_backend->settings()->audioExclusive());
        settingsState.insert(QStringLiteral("hdrToneMapping"),
                             m_backend->settings()->hdrToneMapping());
        settingsState.insert(QStringLiteral("subtitleSize"),
                             m_backend->settings()->subtitleSize());
        settingsState.insert(QStringLiteral("subtitleBackground"),
                             m_backend->settings()->subtitleBackground());
        settingsState.insert(QStringLiteral("subtitlePosition"),
                             m_backend->settings()->subtitlePosition());
        settingsState.insert(QStringLiteral("timeDisplay"),
                             m_backend->settings()->timeDisplay());
        settingsState.insert(QStringLiteral("theme"),
                             m_backend->settings()->theme());
        settingsState.insert(QStringLiteral("accentColor"),
                             m_backend->settings()->accentColor());
        settingsState.insert(QStringLiteral("interfaceScale"),
                             m_backend->settings()->interfaceScale());
        settingsState.insert(QStringLiteral("posterSize"),
                             m_backend->settings()->posterSize());
        settingsState.insert(QStringLiteral("cornerStyle"),
                             m_backend->settings()->cornerStyle());
        settingsState.insert(QStringLiteral("showTitlesUnderPosters"),
                             m_backend->settings()->showTitlesUnderPosters());
        settingsState.insert(QStringLiteral("homeHeroAutoRotate"),
                             m_backend->settings()->homeHeroAutoRotate());
        settingsState.insert(QStringLiteral("backdropDimming"),
                             m_backend->settings()->backdropDimming());
        settingsState.insert(QStringLiteral("reduceMotion"),
                             m_backend->settings()->reduceMotion());
        settingsState.insert(QStringLiteral("scrollSpeed"),
                             m_backend->settings()->scrollSpeed());
        settingsState.insert(QStringLiteral("scrollSpeedMultiplier"),
                             m_backend->settings()->scrollSpeedMultiplier());
        state.insert(QStringLiteral("settings"), settingsState);
        QJsonObject themeObj = QJsonObject::fromVariantMap(m_backend->settings()->palette());
        themeObj.insert(QStringLiteral("interfaceScale"), m_backend->settings()->interfaceScale());
        themeObj.insert(QStringLiteral("posterSize"), m_backend->settings()->posterSize());
        themeObj.insert(QStringLiteral("cornerStyle"), m_backend->settings()->cornerStyle());
        themeObj.insert(QStringLiteral("windowColor"), win->color().name(QColor::HexRgb).toUpper());
        state.insert(QStringLiteral("theme"), themeObj);
    }

    state.insert(QStringLiteral("ok"), true);
    return state;
}
