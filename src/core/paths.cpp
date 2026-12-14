#include "paths.h"

#include <QDir>
#include <QStandardPaths>

namespace {

QString testRoot()
{
    // Only test-control instances relocate their state. That keeps the unit
    // and live suites' own XDG_CONFIG_HOME overrides authoritative when an
    // agent shell happens to export RILFIN_TEST_DIR.
    const QString control = qEnvironmentVariable("RILFIN_TEST_CONTROL").trimmed().toLower();
    const bool controlEnabled = !control.isEmpty() && control != QStringLiteral("0")
        && control != QStringLiteral("false") && control != QStringLiteral("no");
    if (!controlEnabled) {
        return {};
    }
    const QString dir = qEnvironmentVariable("RILFIN_TEST_DIR").trimmed();
    if (dir.isEmpty() || !QDir::isAbsolutePath(dir)) {
        return {};
    }
    return dir;
}

QString xdgHome(const char *variable, QStandardPaths::StandardLocation fallback)
{
    QString value = qEnvironmentVariable(variable);
    if (value.isEmpty() || !QDir::isAbsolutePath(value)) {
        value = QStandardPaths::writableLocation(fallback);
    }
    return value;
}

} // namespace

namespace Paths {

QString configHome()
{
    const QString root = testRoot();
    if (!root.isEmpty()) {
        return QDir(root).filePath(QStringLiteral("config"));
    }
    return xdgHome("XDG_CONFIG_HOME", QStandardPaths::GenericConfigLocation);
}

QString cacheHome()
{
    const QString root = testRoot();
    if (!root.isEmpty()) {
        return QDir(root).filePath(QStringLiteral("cache"));
    }
    return xdgHome("XDG_CACHE_HOME", QStandardPaths::GenericCacheLocation);
}

QString runtimeDir()
{
    const QString root = testRoot();
    if (!root.isEmpty()) {
        return QDir(root).filePath(QStringLiteral("run"));
    }
    QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (runtime.isEmpty() || !QDir::isAbsolutePath(runtime)) {
        runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    }
    if (runtime.isEmpty()) {
        runtime = QDir::tempPath();
    }
    return runtime;
}

} // namespace Paths
