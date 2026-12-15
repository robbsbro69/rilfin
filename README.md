<div align="center">

# Rilfin

**A fast, native Jellyfin desktop client for Linux.**
No web engine, no Electron — just Qt Quick and mpv.

![Rilfin — Home](docs/screenshots/home.png)

[![Get it on FlatPark](https://flatpark.org/badges/get-it-on-flatpark.svg)](https://flatpark.org/apps/io.github.robbsbro69.Rilfin)
[![GitHub stars](https://img.shields.io/github/stars/robbsbro69/rilfin?style=social)](https://github.com/robbsbro69/rilfin)

</div>

---

The official Jellyfin desktop app and the browser UI both run a full Chromium
engine under the hood. Rilfin doesn't: the interface is native Qt 6 / QML, and
video is played by **libmpv** with hardware decoding. The result is a client
that feels like a premium streaming app while staying light on memory.

> Rilfin is an independent, unofficial project and is not affiliated with the
> Jellyfin project.

## Screenshots

| Library | Detail | Appearance |
| :---: | :---: | :---: |
| ![Library](docs/screenshots/library.png) | ![Detail](docs/screenshots/detail.png) | ![Appearance settings](docs/screenshots/settings-appearance.png) |

## Features

**Browse**
- Home with a rotating hero (logo artwork, cross-fades), Continue Watching,
  Next Up, Favorites and "Latest in …" rows for every library
- Library grids with All / Unwatched / Watched filters, advanced genre, year,
  tag, official-rating and minimum-rating filters, and Title, Date added, Year
  and Rating sorting — paged, so huge libraries stay fast
- Instant search across all libraries
- Rich detail pages: ratings, quality badges (4K/1080p, HDR, 5.1/Atmos),
  cast & crew, file details, seasons and episodes, "More like this"
- Like/dislike ratings on Detail, alongside watched and favorite state
- Person pages with biography and every title from your library they appear in
- Collections (box sets): browse them and open the titles inside
- Playlists: create playlists, add titles from any detail page, reorder and
  remove entries, and play a playlist as a queue
- Live updates through Jellyfin's socket: new titles, watched/favorite changes
  and playlist edits refresh Home, libraries, Detail and Playlists without a
  restart. `R` or the refresh button reloads the current screen immediately,
  with focus and scroll kept in place

**Watch**
- Direct play through libmpv with hardware decoding (`hwdec=auto-safe`, e.g.
  NVDEC / VA-API)
- Quality presets from Auto down to 480p, with automatic server-side
  transcoding when a file is too large or incompatible, plus a Direct play only
  mode
- Plays the file straight from disk when Rilfin runs on the same machine as the
  server, and streams otherwise
- Resume, watched state and progress sync with every other Jellyfin client
- Audio and subtitle pickers, including external subtitles (e.g. from Bazarr)
  and preferred-language matching for embedded and external tracks
- Remote subtitle search and download when the server has a subtitle provider
- Media-source/version picker when an item has multiple versions
- Repeat off/one/all and shuffle for playlists and queues
- Audio output-device picker in the player
- Subtitle size, background, position, live offset and drift-speed controls
- Audio passthrough (AC3/E-AC3/DTS/TrueHD), exclusive audio output, and HDR
  tone mapping
- Playback speed, aspect-ratio overrides and zoom
- Skip intro / credits and seek-bar thumbnails (when the server provides them)
- Optional auto-skip for intros and credits
- Chapter list, chapter markers on the seek bar, and previous/next chapter keys
- Previous/next episode buttons, total duration at the end of the seek bar, an
  elapsed/remaining/“Ends at” time beside the shortcuts icon, and buffered
  ranges
- Mini player mode for keeping playback visible in a small window
- Up Next prompt in the last 20 seconds with autoplay for the next episode or
  queued item, plus a dismiss action that keeps the current video playing
- Media keys and desktop media controls via MPRIS

**Make it yours**
- Eight themes using their official palettes: Midnight, Catppuccin Mocha,
  Macchiato and Latte, Tokyo Night, Gruvbox Dark, Nord and Rosé Pine
- Accent colours, interface scale, poster size, corner style, backdrop
  dimming, reduced motion and scroll speed
- Playback quality, direct-play-only mode, audio passthrough, HDR tone mapping,
  audio device control and the player time-display mode
- Reorder and hide libraries, and pick an icon for each one
- Fully keyboard-driven, with mouse and touchpad support everywhere

## Requirements

- Linux, on **Wayland** (preferred) or X11. Developed on NixOS + Hyprland.
- A GPU with OpenGL support
- A **Jellyfin 10.11+** server

## Install

### Flatpak (recommended)

Rilfin is on [FlatPark](https://flatpark.org/apps/io.github.robbsbro69.Rilfin/).
It runs on the shared `org.kde.Platform` 6.11 runtime in a sandbox with only
network, display, audio and GPU access, and updates with `flatpak update`.

```bash
flatpak install --user https://dl.flatpark.org/io.github.robbsbro69.Rilfin.flatpakref
```

That adds the FlatPark remote and installs Rilfin. If you already use
FlatPark:

```bash
flatpak install --user flatpark io.github.robbsbro69.Rilfin
```

Drop `--user` for a system-wide install. The runtime is downloaded on first
install.

### Download the AppImage (any distribution)

Each release publishes a self-contained x86_64 AppImage. Qt, mpvqt, libmpv,
Inter and the Wayland plugins are bundled, so no distribution packages are
needed:

```bash
# pick the latest Rilfin-<version>-x86_64.AppImage from
# https://github.com/robbsbro69/rilfin/releases/latest
chmod +x Rilfin-0.3.0-x86_64.AppImage
./Rilfin-0.3.0-x86_64.AppImage
```

It needs the host's OpenGL/EGL drivers (and FUSE, or its extract-and-run
fallback). On NixOS, run AppImages through
[nixGL](https://github.com/nix-community/nixGL) if the window fails to start:

```bash
nix run --impure github:nix-community/nixGL -- ./Rilfin-0.3.0-x86_64.AppImage
```

### Try it (any distro with Nix)

```bash
nix run github:robbsbro69/rilfin
```

This works on NixOS and on any other distro with
[Nix](https://nixos.org/download) installed and flakes enabled.

> **Not on NixOS?** Nix-built graphical apps often can't find your system's
> GPU drivers (especially NVIDIA). If Rilfin fails to start or shows a black
> window, run it through [nixGL](https://github.com/nix-community/nixGL):
>
> ```bash
> nix run --impure github:nix-community/nixGL -- nix run github:robbsbro69/rilfin
> ```

### Add it to a NixOS flake

```nix
{
  inputs.rilfin = {
    url = "github:robbsbro69/rilfin";
    inputs.nixpkgs.follows = "nixpkgs";
  };

  outputs = { nixpkgs, rilfin, ... }: {
    nixosConfigurations.myhost = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        ({ pkgs, ... }: {
          environment.systemPackages = [
            rilfin.packages.${pkgs.stdenv.hostPlatform.system}.default
          ];
        })
      ];
    };
  };
}
```

Rilfin installs a desktop entry and icon, so it shows up in your app launcher.

### Build without Nix (Arch, Fedora, …)

Rilfin is a regular CMake project. You need **Qt 6.5+** (Base, Declarative,
Wayland, SVG, Image Formats, Shader Tools), **libmpv** and
[**mpvqt**](https://invent.kde.org/libraries/mpvqt), plus CMake and Ninja.

```bash
# Arch
sudo pacman -S --needed qt6-base qt6-declarative qt6-wayland qt6-svg \
  qt6-imageformats qt6-shadertools mpv mpvqt cmake ninja

# Fedora
sudo dnf install qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtwayland-devel \
  qt6-qtsvg-devel qt6-qtimageformats qt6-qtshadertools-devel mpv-libs-devel \
  mpvqt-devel cmake ninja-build

# Build, run, and optionally install for your user
git clone https://github.com/robbsbro69/rilfin && cd rilfin
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
./build/rilfin
cmake --install build
```

The desktop entry stores an absolute `Exec` path, so set
`CMAKE_INSTALL_PREFIX` when configuring rather than passing `--prefix` to
`cmake --install`.

Package names can differ between releases; older Ubuntu/Debian versions may
not ship mpvqt or a new enough Qt. Builds outside Nix are not regularly
tested yet — issues and fixes are welcome.

Windows and macOS are not supported for now.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| Arrow keys | Move focus |
| Enter | Open / activate |
| R | Refresh the current screen |
| Esc / Backspace | Go back |

**In the player**

| Key | Action |
| --- | --- |
| Space | Play / pause |
| ← / → | Seek 5 s back / forward |
| ↑ / ↓ | Volume |
| F | Fullscreen |
| S / A | Cycle subtitles / audio track |
| [ / ] | Playback speed down / up |
| V | Cycle aspect ratio |
| + / - | Zoom in / out |
| 0 | Reset zoom |
| P | Toggle mini player |
| PageUp / PageDown | Previous / next episode |
| Z / X | Subtitles earlier / later 0.1 s |
| Shift+Z | Reset subtitle offset |
| , / . | Previous / next chapter |
| C | Chapter list |
| N | Next episode |
| Enter | Skip intro / credits (when shown) |
| I | Playback stats |
| ? | Shortcut help |
| Esc | Close menu or player |

## Optional server features

Some features need support on the Jellyfin side:

- **Seek-bar thumbnails** — enable trickplay image extraction for your
  libraries in the Jellyfin dashboard.
- **Skip intro / credits** — install a media-segment provider plugin, such as
  [Intro Skipper](https://github.com/intro-skipper/intro-skipper). The optional
  auto-skip setting uses the same segment data. The Up Next prompt does not
  require the plugin.
- **Remote subtitle search** — requires a subtitle provider (for example
  OpenSubtitles) configured in Jellyfin and the user's “Allow subtitle
  management” permission. The subtitles menu also has “Sync subtitles…” for
  constant offset and drift-speed correction; burned-in subtitles cannot be
  shifted, so prefer an embedded soft subtitle when the release has one.

Without them, Rilfin simply hides those features.

## Server administration

Rilfin is a client, not an admin panel. It intentionally does **not** use
Jellyfin's admin APIs: you cannot trigger a library scan, edit metadata,
manage users or API keys, change server settings or create/delete collections
from Rilfin. Those actions belong in the Jellyfin dashboard. Rilfin only uses
user-scoped APIs, plus editing the playlists you own.

Refresh and live updates reload Rilfin's **view**. They cannot make Jellyfin scan
the disk: if you copy new files into a library folder, Jellyfin's scheduled or
manual scan must find them first. Once Jellyfin knows about them, Rilfin shows
them via its socket connection (with a polling fallback) without a restart.

> Rilfin prefers direct play and only asks Jellyfin to transcode when you pick a
> lower quality or the file is incompatible. Transcoding uses your server's CPU
> or GPU, so Direct play only is available in Settings if you want to avoid it.

## Privacy

- Rilfin talks only to the Jellyfin server you log in to. No telemetry.
- Your password is never stored. The session token lives in
  `~/.config/rilfin/config.json`, readable only by you (mode `0600`).
- Tokens are sent as HTTP headers, never in URLs or logs.

| Path | Contents |
| --- | --- |
| `~/.config/rilfin/config.json` | Server, session and preferences |
| `~/.cache/rilfin/images` | Artwork cache (size limit and Clear cache in Settings) |

## Building from source

```bash
git clone https://github.com/robbsbro69/rilfin
cd rilfin

nix build                      # package → ./result/bin/rilfin
nix develop -c bash -c 'cmake -B build -G Ninja && cmake --build build'
./build/rilfin                   # run inside `nix develop`
```

Tech stack: C++20, Qt 6 (Quick/QML), [mpvqt](https://invent.kde.org/libraries/mpvqt)
+ libmpv, CMake + Ninja, Nix flake.

```
src/      C++ backend: API client, auth, controllers, models, player, image cache
qml/      UI: Theme.qml (design tokens + themes), screens/, components/
tests/    C++ live/unit tests and a UI test suite
```

See [HANDOFF.md](HANDOFF.md) for the architecture, test suites, known issues
and roadmap.

## Roadmap

- Lower idle memory use
- Music library and player
- Multiple servers and user profiles
- Remaining playback parity: remote-player control/casting and a persistent
  play queue across launches
- Offline downloads

## Credits

- [Jellyfin](https://jellyfin.org) — the media server this client talks to
- [mpv](https://mpv.io) and [mpvqt](https://invent.kde.org/libraries/mpvqt) — playback
- [Phosphor Icons](https://phosphoricons.com) — icons (MIT)
- [Inter](https://rsms.me/inter/) — typeface
- [Catppuccin](https://catppuccin.com), [Tokyo Night](https://github.com/folke/tokyonight.nvim),
  [Gruvbox](https://github.com/morhetz/gruvbox), [Nord](https://www.nordtheme.com),
  [Rosé Pine](https://rosepinetheme.com) — colour palettes

## Star and share

Rilfin is a small independent project. If it's useful to you:

- [Star it on GitHub](https://github.com/robbsbro69/rilfin)
- Share it with other Jellyfin users: https://flatpark.org/apps/io.github.robbsbro69.Rilfin/

### Support Rilfin

Rilfin is free software and stays free. If you'd like to say thanks:

- [Buy me a momo](https://buymemomo.com/robbsbro69)

## License

Rilfin is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version.

Rilfin is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

GPL-3.0-or-later — see [LICENSE](LICENSE).
