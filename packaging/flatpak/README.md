# Rilfin Flatpak build

`io.github.robbsbro69.Rilfin.yml` is the source-built Flatpak: Qt comes from the
shared `org.kde.Platform` 6.11 runtime, while libmpv, mpvqt, libass, libplacebo,
libXpresent and uchardet are built here because the runtime does not ship them.

Build and install it into a throwaway Flatpak user installation:

```bash
export FLATPAK_USER_DIR=/tmp/opencode/flatpak-kde
flatpak --user remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak --user install -y flathub org.kde.Platform/x86_64/6.11 org.kde.Sdk/x86_64/6.11
flatpak-builder --user --install --force-clean \
  --state-dir=/tmp/opencode/flatpak-kde-state \
  /tmp/opencode/flatpak-build packaging/flatpak/io.github.robbsbro69.Rilfin.yml
```

The `rilfin` module uses a directory source (`../..`), so build from a clean
checkout (a git worktree is fine; `/build` and `/result` must not be present).

This manifest is not the FlatPark package. FlatPark does not build from source;
the release workflow turns this build's app tree into the pinned prebuilt
payload that the FlatPark registry entry unpacks.
