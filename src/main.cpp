#include "app/backend.h"
#include "app/testcontrol.h"
#include "images/iconprovider.h"
#include "images/imageprovider.h"
#include "player/mpvitem.h"

#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QSurfaceFormat>
#include <QtQml>

#include <QDebug>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

namespace {

void loadApplicationFont()
{
    const QString fontDir = qEnvironmentVariable("RILFIN_FONT_DIR");
    if (fontDir.isEmpty()) {
        return;
    }

    const QDir directory(fontDir);
    const QStringList filters{QStringLiteral("*.ttf"), QStringLiteral("*.otf"), QStringLiteral("*.ttc")};
    const QStringList files = directory.entryList(filters, QDir::Files);
    bool hasVariableFont = false;
    for (const QString &fileName : files) {
        if (fileName.contains(QStringLiteral("Variable"))
            && fileName.endsWith(QStringLiteral(".ttf"))) {
            hasVariableFont = true;
            break;
        }
    }
    for (const QString &fileName : files) {
        if (hasVariableFont && fileName.endsWith(QStringLiteral(".ttc"))) {
            continue;
        }
        const int id = QFontDatabase::addApplicationFont(directory.filePath(fileName));
        if (id < 0) {
            qWarning() << "Could not load font:" << fileName;
        }
    }
}

bool connectedOutputsUseOnlyNvidia()
{
    const QDir drm(QStringLiteral("/sys/class/drm"));
    const QStringList connectors =
        drm.entryList({QStringLiteral("card*-*")}, QDir::Dirs | QDir::NoDotAndDotDot);
    bool found = false;
    for (const QString &connector : connectors) {
        QFile status(drm.filePath(connector + QStringLiteral("/status")));
        if (!status.open(QIODevice::ReadOnly)
            || status.readAll().trimmed() != QByteArrayLiteral("connected")) {
            continue;
        }
        QFile enabled(drm.filePath(connector + QStringLiteral("/enabled")));
        if (!enabled.open(QIODevice::ReadOnly)
            || enabled.readAll().trimmed() != QByteArrayLiteral("enabled")) {
            continue;
        }
        found = true;
        const QString card = connector.left(connector.indexOf(QLatin1Char('-')));
        QFile vendor(QStringLiteral("/sys/class/drm/") + card
                     + QStringLiteral("/device/vendor"));
        if (!vendor.open(QIODevice::ReadOnly)
            || vendor.readAll().trimmed().toLower() != QByteArrayLiteral("0x10de")) {
            return false;
        }
    }
    return found;
}

bool softwareGlActive()
{
    return qEnvironmentVariableIsSet("LIBGL_ALWAYS_SOFTWARE")
        || qEnvironmentVariable("GALLIUM_DRIVER").contains(QStringLiteral("llvmpipe"),
                                                           Qt::CaseInsensitive)
        || QDir(QStringLiteral("/dev/dri"))
               .entryList({QStringLiteral("renderD*")}, QDir::System).isEmpty();
}

void limitEglVendorsToNvidiaWhenActive()
{
    // Inside a Flatpak sandbox the GL extension already mounts exactly the
    // driver that belongs to the host GPU, and the sandbox's view of /sys may
    // not match it. Leave the vendor list alone there.
    if (!qEnvironmentVariableIsEmpty("FLATPAK_ID")) {
        return;
    }
    if (!qEnvironmentVariableIsEmpty("__EGL_VENDOR_LIBRARY_FILENAMES")
        || softwareGlActive() || !connectedOutputsUseOnlyNvidia()) {
        return;
    }
    const QStringList directories{
        QStringLiteral("/run/opengl-driver/share/glvnd/egl_vendor.d"),
        QStringLiteral("/usr/share/glvnd/egl_vendor.d"),
        QStringLiteral("/etc/glvnd/egl_vendor.d"),
    };
    for (const QString &path : directories) {
        const QDir directory(path);
        const QStringList files =
            directory.entryList({QStringLiteral("*nvidia*.json")}, QDir::Files);
        if (!files.isEmpty()) {
            qputenv("__EGL_VENDOR_LIBRARY_FILENAMES",
                    directory.filePath(files.first()).toUtf8());
            return;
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
    limitEglVendorsToNvidiaWhenActive();
    if (qEnvironmentVariableIsEmpty("QSG_ATLAS_WIDTH")) {
        qputenv("QSG_ATLAS_WIDTH", "512");
    }
    if (qEnvironmentVariableIsEmpty("QSG_ATLAS_HEIGHT")) {
        qputenv("QSG_ATLAS_HEIGHT", "1024");
    }
#if defined(__GLIBC__)
    mallopt(M_ARENA_MAX, 2);
#endif

    // mpvqt renders through the libmpv OpenGL render API.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    // Keep a conventional depth/stencil buffer. Removing them made artwork
    // render black on some compositor/driver combinations (including Hyprland
    // on NVIDIA and Mesa llvmpipe), even though the 2D scene does not use depth.
    QSurfaceFormat surfaceFormat;
    surfaceFormat.setDepthBufferSize(24);
    surfaceFormat.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(surfaceFormat);

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Rilfin"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Rilfin"));
    QGuiApplication::setApplicationVersion(QStringLiteral(RILFIN_VERSION));
    // Test instances get a distinct Wayland app id so the harness can find and
    // move exactly those windows. Normal runs use the installed desktop name,
    // and inside Flatpak the sandbox app id so the compositor associates the
    // window with the exported desktop entry.
    const QString flatpakId = qEnvironmentVariable("FLATPAK_ID").trimmed();
    QGuiApplication::setDesktopFileName(
        TestControl::enabled()
            ? QStringLiteral("rilfin-test")
            : (!flatpakId.isEmpty() ? flatpakId : QStringLiteral("rilfin")));
    QGuiApplication::setOrganizationName(QStringLiteral("Rilfin"));

    loadApplicationFont();
    applyApplicationFont();

    qmlRegisterType<MpvItem>("Rilfin.Player", 1, 0, "MpvItem");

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

    engine.loadFromModule(QStringLiteral("Rilfin"), QStringLiteral("Main"));

    QScopedPointer<TestControl> testControl;
    if (TestControl::enabled()) {
        testControl.reset(new TestControl(&engine, &backend));
    }

    return app.exec();
}
