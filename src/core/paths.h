#pragma once

#include <QString>

// Writable locations used by the app. RILFIN_TEST_DIR relocates all of them
// under one throwaway directory (config/, cache/, run/). That keeps test runs
// isolated when the process cannot redirect XDG_CONFIG_HOME itself, as inside
// a Flatpak sandbox, where Flatpak pins the XDG directories to ~/.var/app/<id>.
namespace Paths {

QString configHome();
QString cacheHome();
QString runtimeDir();

} // namespace Paths
