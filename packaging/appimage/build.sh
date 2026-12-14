#!/usr/bin/env bash
# Build a portable x86_64 AppImage of Rilfin.
#
# The result bundles Qt (including the Wayland platform plugin and the QML
# modules the app imports), mpvqt, libmpv and Inter so it runs on any reasonably
# current distribution without a Nix store or a distribution Qt. That is also
# the artifact FlatPark repackages.
#
# Inputs (environment):
#   SRC_DIR   repository root (default: two levels above this script)
#   WORK_DIR  build directory (default: $SRC_DIR/build-appimage)
#   OUT_DIR   where the AppImage is written (default: $WORK_DIR/out)
#   QT_ROOT   Qt installation to bundle (default: /opt/Qt/6.9.3/gcc_64)
#   JOBS      parallel build jobs (default: nproc)
#
# Dependencies expected on the system: cmake, ninja, a C++20 compiler,
# pkg-config, libmpv development files, the X11/Wayland/GL development headers,
# patchelf, file, curl and bsdtar. See .github/workflows/appimage.yml for the
# Ubuntu package list used by CI.
set -euo pipefail

SRC_DIR=${SRC_DIR:-$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)}
WORK_DIR=${WORK_DIR:-$SRC_DIR/build-appimage}
OUT_DIR=${OUT_DIR:-$WORK_DIR/out}
QT_ROOT=${QT_ROOT:-/opt/Qt/6.9.3/gcc_64}
JOBS=${JOBS:-$(nproc)}

ECM_VERSION=6.10.0
ECM_URL="https://download.kde.org/Attic/frameworks/6.10/extra-cmake-modules-${ECM_VERSION}.tar.xz"
ECM_SHA256=506989a0d400913403e669c1912238db053cd6b38dff74b17e2e6f879c79cca0

MPVQT_VERSION=1.1.1
MPVQT_URL="https://download.kde.org/stable/mpvqt/mpvqt-${MPVQT_VERSION}.tar.xz"
MPVQT_SHA256=bdd1ea69338cf3017f628a886218b8c185ca24e8257f03207a3cf1bbb51e3d32

INTER_VERSION=4.1
INTER_URL="https://github.com/rsms/inter/releases/download/v${INTER_VERSION}/Inter-${INTER_VERSION}.zip"
INTER_SHA256=9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e

# linuxdeploy and appimagetool only publish "continuous" builds. The hashes
# pin the exact tools this package was tested with; refresh them together when
# a newer tool is needed.
LINUXDEPLOY_URL=https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
LINUXDEPLOY_SHA256=36afdc02a991409fc418c110ecc23b1d0e89b792b437551d64a165c585efb0a1
LINUXDEPLOY_QT_URL=https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage
LINUXDEPLOY_QT_SHA256=cfc1055b2b9dbc08412b579f20990b7b41a17b61beaa5847dc9477c96c9e9617
APPIMAGETOOL_URL=https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
APPIMAGETOOL_SHA256=e8c1169c4af66c3184d7ee110713d4be04befe671fa358e2c1591ee840553b03

version=$(sed -n 's/^project(Rilfin VERSION \([0-9][0-9.]*\) LANGUAGES CXX)$/\1/p' \
    "$SRC_DIR/CMakeLists.txt")
[ -n "$version" ] || { echo "could not read the project version" >&2; exit 1; }

mkdir -p "$WORK_DIR/downloads" "$OUT_DIR"
cd "$WORK_DIR"

fetch() {
    url=$1 sha=$2 file=$3
    if [ ! -f "downloads/$file" ]; then
        curl -fL --retry 3 -o "downloads/$file.part" "$url"
        mv "downloads/$file.part" "downloads/$file"
    fi
    printf '%s  %s\n' "$sha" "downloads/$file" | sha256sum -c --quiet -
}

fetch "$ECM_URL" "$ECM_SHA256" "extra-cmake-modules-${ECM_VERSION}.tar.xz"
fetch "$MPVQT_URL" "$MPVQT_SHA256" "mpvqt-${MPVQT_VERSION}.tar.xz"
fetch "$INTER_URL" "$INTER_SHA256" "Inter-${INTER_VERSION}.zip"
fetch "$LINUXDEPLOY_URL" "$LINUXDEPLOY_SHA256" linuxdeploy-x86_64.AppImage
fetch "$LINUXDEPLOY_QT_URL" "$LINUXDEPLOY_QT_SHA256" linuxdeploy-plugin-qt-x86_64.AppImage
fetch "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA256" appimagetool-x86_64.AppImage

rm -rf "extra-cmake-modules-${ECM_VERSION}" "mpvqt-${MPVQT_VERSION}"
tar -xf "downloads/extra-cmake-modules-${ECM_VERSION}.tar.xz"
tar -xf "downloads/mpvqt-${MPVQT_VERSION}.tar.xz"

chmod +x downloads/linuxdeploy-x86_64.AppImage \
    downloads/linuxdeploy-plugin-qt-x86_64.AppImage \
    downloads/appimagetool-x86_64.AppImage
# The tools are AppImages themselves. Their runtime stub cannot exec everywhere
# (and needs FUSE nowhere), so read the appended SquashFS directly: find the
# superblock magic that follows the stub, then unpack from that offset.
squashfs_offset() {
    python3 - "$1" <<'PY'
import sys
data = open(sys.argv[1], "rb").read()
i = data.find(b"hsqs")
while i != -1:
    superblock = data[i:i + 32]
    if (len(superblock) == 32 and superblock[28:30] == b"\x04\x00"
            and superblock[30:32] == b"\x00\x00"):
        print(i)
        raise SystemExit
    i = data.find(b"hsqs", i + 1)
raise SystemExit(f"no SquashFS superblock in {sys.argv[1]}")
PY
}
rm -rf tools
mkdir -p tools/bin
for tool in linuxdeploy linuxdeploy-plugin-qt appimagetool; do
    offset=$(squashfs_offset "downloads/${tool}-x86_64.AppImage")
    unsquashfs -no-xattrs -o "$offset" -d "tools/$tool" \
        "downloads/${tool}-x86_64.AppImage" >/dev/null
done
ln -sf ../linuxdeploy/AppRun tools/bin/linuxdeploy
ln -sf ../linuxdeploy-plugin-qt/AppRun tools/bin/linuxdeploy-plugin-qt
ln -sf ../appimagetool/AppRun tools/bin/appimagetool
export PATH="$WORK_DIR/tools/bin:$PATH"

if [ ! -d "$QT_ROOT" ]; then
    echo "Qt not found at $QT_ROOT; set QT_ROOT" >&2
    exit 1
fi
PREFIX="$WORK_DIR/prefix"
rm -rf "$PREFIX"
export PATH="$QT_ROOT/bin:$PREFIX/bin:$PATH"
export CMAKE_PREFIX_PATH="$QT_ROOT:$PREFIX${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
export LD_LIBRARY_PATH="$QT_ROOT/lib:$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

echo "==> extra-cmake-modules ${ECM_VERSION}"
cmake -S "extra-cmake-modules-${ECM_VERSION}" -B ecm-build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DCMAKE_INSTALL_PREFIX="$PREFIX"
cmake --build ecm-build -j "$JOBS"
cmake --install ecm-build

echo "==> mpvqt ${MPVQT_VERSION}"
cmake -S "mpvqt-${MPVQT_VERSION}" -B mpvqt-build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX"
cmake --build mpvqt-build -j "$JOBS"
cmake --install mpvqt-build

echo "==> Rilfin ${version}"
rm -rf rilfin-build AppDir
cmake -S "$SRC_DIR" -B rilfin-build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build rilfin-build -j "$JOBS"
DESTDIR="$WORK_DIR/AppDir" cmake --install rilfin-build

# The installed desktop entry carries the distribution's absolute Exec path,
# which is wrong inside an AppImage. The AppRun puts the binary on PATH.
sed -i 's|^Exec=.*|Exec=rilfin|' AppDir/usr/share/applications/rilfin.desktop
sed -i 's|^TryExec=.*|TryExec=rilfin|' AppDir/usr/share/applications/rilfin.desktop

# Inter is loaded through RILFIN_FONT_DIR. Ship the variable font (plus the
# italic face) and its licence, so the app does not depend on a distribution
# font package.
mkdir -p AppDir/usr/share/fonts/inter AppDir/usr/share/licenses/rilfin
rm -rf inter-fonts
mkdir -p inter-fonts
bsdtar -xf "downloads/Inter-${INTER_VERSION}.zip" -C inter-fonts \
    InterVariable.ttf InterVariable-Italic.ttf LICENSE.txt
cp inter-fonts/InterVariable.ttf inter-fonts/InterVariable-Italic.ttf \
    AppDir/usr/share/fonts/inter/
cp "inter-fonts/LICENSE.txt" AppDir/usr/share/licenses/rilfin/INTER-LICENSE
cp "$SRC_DIR/LICENSE" AppDir/usr/share/licenses/rilfin/LICENSE

echo "==> bundling"
export QML_SOURCES_PATHS="$SRC_DIR/qml"
export EXTRA_PLATFORM_PLUGINS="libqwayland-egl.so;libqwayland-generic.so"
# linuxdeploy resolves the binary's NEEDED libraries before it deploys them, so
# point it at the Qt install being bundled.
export LD_LIBRARY_PATH="$QT_ROOT/lib:$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# GL, EGL, Vulkan, GBM and libdrm must come from the host: they dispatch to the
# user's actual driver. Bundling the build machine's copies breaks proprietary
# drivers (the NVIDIA EGL client cannot initialise).
excludes=(
    --exclude-library 'libEGL.so*'
    --exclude-library 'libGL.so*'
    --exclude-library 'libGLX.so*'
    --exclude-library 'libGLdispatch.so*'
    --exclude-library 'libOpenGL.so*'
    --exclude-library 'libgbm.so*'
    --exclude-library 'libdrm.so*'
    --exclude-library 'libvulkan.so*'
)
linuxdeploy \
    --appdir "$WORK_DIR/AppDir" \
    --executable "$WORK_DIR/AppDir/usr/bin/rilfin" \
    --desktop-file "$WORK_DIR/AppDir/usr/share/applications/rilfin.desktop" \
    --icon-file "$SRC_DIR/data/icons/hicolor/scalable/apps/rilfin.svg" \
    --custom-apprun "$SRC_DIR/packaging/appimage/AppRun" \
    "${excludes[@]}" \
    --plugin qt

# linuxdeploy's Qt plugin deploys the Wayland platform, shell and decoration
# plugins but not the graphics integration plugins, without which Qt falls back
# to wl_shm and libmpv cannot render through EGL. Copy them in afterwards:
# linuxdeploy relocates plugin files it sees before it runs the Qt plugin.
cp -a "$QT_ROOT/plugins/wayland-graphics-integration-client" AppDir/usr/plugins/

# The root entries appimagetool expects.
ln -sf usr/share/applications/rilfin.desktop AppDir/rilfin.desktop
ln -sf usr/share/icons/hicolor/scalable/apps/rilfin.svg AppDir/rilfin.svg
ln -sf rilfin.svg AppDir/.DirIcon

final="$OUT_DIR/Rilfin-${version}-x86_64.AppImage"
rm -f "$final"
ARCH=x86_64 appimagetool "$WORK_DIR/AppDir" "$final"
echo "==> $final"
sha256sum "$final"
