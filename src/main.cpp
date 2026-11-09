#include "app/backend.h"
#include "app/testcontrol.h"
#include "images/iconprovider.h"
#include "images/imageprovider.h"
#include "player/mpvitem.h"

#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QtQml>

#include <QDebug>

namespace {

void loadApplicationFont()
{
    const QString fontDir = qEnvironmentVariable("REEL_FONT_DIR");
    if (fontDir.isEmpty()) {
        return;
    }

    const QDir directory(fontDir);
    const QStringList filters{QStringLiteral("*.ttf"), QStringLiteral("*.otf"), QStringLiteral("*.ttc")};
    for (const QString &fileName : directory.entryList(filters, QDir::Files)) {
        const int id = QFontDatabase::addApplicationFont(directory.filePath(fileName));
        if (id < 0) {
            qWarning() << "Could not load font:" << fileName;
        }
    }
}

void applyApplicationFont()
{
    if (!QFontDatabase::families().contains(QStringLiteral("Inter"))) {
        return;
    }

    QFont font(QStringLiteral("Inter"));
    font.setStyleStrategy(QFont::PreferAntialias);
    QGuiApplication::setFont(font);
}

} // namespace

int main(int argc, char *argv[])
{
    // Qt otherwise routes logs to the journal when stderr is not a terminal,
    // which hides playback diagnostics from redirected test logs.
    qputenv("QT_ASSUME_STDERR_HAS_CONSOLE", "1");

    // mpvqt renders through the libmpv OpenGL render API.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Reel"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Reel"));
    QGuiApplication::setApplicationVersion(QStringLiteral(REEL_VERSION));
    // Test instances get a distinct Wayland app id so the harness can find and
    // move exactly those windows. Normal runs keep the installed desktop name.
    QGuiApplication::setDesktopFileName(
        TestControl::enabled() ? QStringLiteral("reel-test") : QStringLiteral("reel"));
    QGuiApplication::setOrganizationName(QStringLiteral("Reel"));

    loadApplicationFont();
    applyApplicationFont();

    qmlRegisterType<MpvItem>("Reel.Player", 1, 0, "MpvItem");

    Backend backend;

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("jellyfin"), backend.imageProvider());
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    engine.rootContext()->setContextProperty(QStringLiteral("app"), &backend);
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Reel"), QStringLiteral("Main"));

    QScopedPointer<TestControl> testControl;
    if (TestControl::enabled()) {
        testControl.reset(new TestControl(&engine, &backend));
    }

    return app.exec();
}
