#!/usr/bin/env bash
# Turn an installed Flatpak app tree into the FlatPark extra-data payload.
#
# FlatPark does not build from source. This takes the app tree produced by
# io.github.robbsbro69.Rilfin.yml, keeps only what the app needs on top of the
# shared org.kde.Platform runtime, rewrites /app RUNPATHs so it can live under
# /app/extra, strips it, and writes a versioned tarball plus its hash.
#
# Usage:
#   make-flatpark-tree.sh <app-files-dir> <version> <out-dir>
#
# <app-files-dir> is the "files" directory of the installed app, for example:
#   flatpak --user info --show-location io.github.robbsbro69.Rilfin
set -euo pipefail

src=${1:?usage: make-flatpark-tree.sh <app-files-dir> <version> <out-dir>}
version=${2:?usage: make-flatpark-tree.sh <app-files-dir> <version> <out-dir>}
out=${3:?usage: make-flatpark-tree.sh <app-files-dir> <version> <out-dir>}

[ -d "$src" ] || { echo "no app files at $src" >&2; exit 1; }
[ -x "$src/bin/rilfin" ] || { echo "$src is not a Rilfin app tree" >&2; exit 1; }
mkdir -p "$out"

stage=$(mktemp -d "${out%/}/rilfin-tree.XXXXXX")
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/tree"
cp -a "$src"/. "$stage/tree"/

tree="$stage/tree"

# FlatPark ships the desktop entry, icon and metainfo itself; docs and
# completions are not needed at run time.
rm -rf "$tree/share/applications" "$tree/share/metainfo" "$tree/share/icons" \
       "$tree/share/mime" "$tree/share/dbus-1" "$tree/share/man" \
       "$tree/share/doc" "$tree/share/info" "$tree/share/bash-completion" \
       "$tree/share/fish" "$tree/share/zsh" "$tree/share/pkgconfig"
rm -rf "$tree/include" "$tree/lib/pkgconfig" "$tree/lib/cmake" "$tree/mkspecs"
find "$tree" -name '*.a' -o -name '*.la' -delete
rm -f "$tree/bin/mpv"

# The tree must only contain what the KDE runtime lacks. If Qt or ffmpeg end up
# here, the build linked against the wrong SDK/runtime and the payload is not
# the small FlatPark one.
for forbidden in "$tree"/lib/libQt6* "$tree"/lib/libavcodec* "$tree"/lib/libavformat* \
                 "$tree"/lib/libavutil* "$tree"/lib/libavfilter* "$tree"/lib/libavdevice* \
                 "$tree"/lib/libswresample* "$tree"/lib/libswscale*; do
    [ -e "$forbidden" ] || continue
    echo "tree unexpectedly bundles runtime libraries: $forbidden" >&2
    exit 1
done

find "$tree" -type f \( -name 'rilfin' -o -name 'lib*.so' -o -name 'lib*.so.*' \) \
    -exec strip --strip-unneeded {} + 2>/dev/null || true

# Absolute /app RUNPATHs are wrong under /app/extra.
patchelf --set-rpath '$ORIGIN/../lib' "$tree/bin/rilfin"
find "$tree/lib" -maxdepth 1 -type f -name '*.so*' -exec \
    patchelf --set-rpath '$ORIGIN' {} +

archive="$out/Rilfin-${version}-x86_64-flatpak-tree.tar.xz"
tar -C "$tree" -cJf "$archive" bin lib share/fonts share/licenses

echo "payload: $archive"
echo "size: $(stat -c %s "$archive")"
sha256sum "$archive"
