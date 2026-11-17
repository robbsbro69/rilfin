<div align="center">

# Reel

**A fast, native Jellyfin desktop client for Linux.**
No web engine, no Electron — just Qt Quick and mpv.

![Reel — Home](docs/screenshots/home.png)

</div>

---

The official Jellyfin desktop app and the browser UI both run a full Chromium
engine under the hood. Reel doesn't: the interface is native Qt 6 / QML, and
video is played by **libmpv** with hardware decoding. The result is a client
that feels like a premium streaming app while staying light on memory.

> Reel is an independent, unofficial project and is not affiliated with the
> Jellyfin project.

## Screenshots

| Library | Detail | Appearance |
| :---: | :---: | :---: |
| ![Library](docs/screenshots/library.png) | ![Detail](docs/screenshots/detail.png) | ![Appearance settings](docs/screenshots/settings-appearance.png) |

## Features

**Browse**
- Home with a rotating hero (logo artwork, cross-fades), Continue Watching,
  Next Up, Favorites and "Latest in …" rows for every library
- Library grids with All / Unwatched / Watched filters and Title, Date added,
  Year and Rating sorting — paged, so huge libraries stay fast
- Instant search across all libraries
- Rich detail pages: ratings, quality badges (4K/1080p, HDR, 5.1/Atmos),
  cast & crew, file details, seasons and episodes, "More like this"
- Person pages with biography and every title from your library they appear in

**Watch**
- Direct play through libmpv with hardware decoding (`hwdec=auto-safe`, e.g.
  NVDEC / VA-API)
- Quality presets from Auto down to 480p, with automatic server-side
  transcoding when a file is too large or incompatible, plus a Direct play only
  mode
- Plays the file straight from disk when Reel runs on the same machine as the
  server, and streams otherwise
- Resume, watched state and progress sync with every other Jellyfin client
- Audio and subtitle pickers, including external subtitles (e.g. from Bazarr)
- Subtitle size, background, position and live delay controls
- Audio passthrough (AC3/E-AC3/DTS/TrueHD), exclusive audio output, and HDR
  tone mapping
- Playback speed, aspect-ratio overrides and zoom
- Skip intro / credits and seek-bar thumbnails (when the server provides them)
- Chapter list, chapter markers on the seek bar, and previous/next chapter keys
- Previous/next episode buttons, elapsed/remaining/“Ends at” time display and
  buffered ranges on the seek bar
- Mini player mode for keeping playback visible in a small window
- Up Next card with autoplay for the next episode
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

### Try it (any distro with Nix)

```bash
nix run github:robbsbro69/reel
```

This works on NixOS and on any other distro with
[Nix](https://nixos.org/download) installed and flakes enabled.

> **Not on NixOS?** Nix-built graphical apps often can't find your system's
> GPU drivers (especially NVIDIA). If Reel fails to start or shows a black
> window, run it through [nixGL](https://github.com/nix-community/nixGL):
>
> ```bash
> nix run --impure github:nix-community/nixGL -- nix run github:robbsbro69/reel
> ```

### Add it to a NixOS flake

```nix
{
  inputs.reel = {
    url = "github:robbsbro69/reel";
    inputs.nixpkgs.follows = "nixpkgs";
  };

  outputs = { nixpkgs, reel, ... }: {
    nixosConfigurations.myhost = nixpkgs.lib.nixosSystem {
      system = "x86_64-linux";
      modules = [
        ({ pkgs, ... }: {
          environment.systemPackages = [
            reel.packages.${pkgs.stdenv.hostPlatform.system}.default
          ];
        })
      ];
    };
  };
}
```

Reel installs a desktop entry and icon, so it shows up in your app launcher.

### Build without Nix (Arch, Fedora, …)

Reel is a regular CMake project. You need **Qt 6.5+** (Base, Declarative,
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
git clone https://github.com/robbsbro69/reel && cd reel
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/reel
cmake --install build --prefix ~/.local
```

Package names can differ between releases; older Ubuntu/Debian versions may
not ship mpvqt or a new enough Qt. Builds outside Nix are not regularly
tested yet — issues and fixes are welcome.

Windows and macOS are not supported for now.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| Arrow keys | Move focus |
| Enter | Open / activate |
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
| Z / X | Subtitle delay − / + 0.1 s |
| Shift+Z | Reset subtitle delay |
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
  [Intro Skipper](https://github.com/intro-skipper/intro-skipper).

Without them, Reel simply hides those features.

> Reel prefers direct play and only asks Jellyfin to transcode when you pick a
> lower quality or the file is incompatible. Transcoding uses your server's CPU
> or GPU, so Direct play only is available in Settings if you want to avoid it.

## Privacy

- Reel talks only to the Jellyfin server you log in to. No telemetry.
- Your password is never stored. The session token lives in
  `~/.config/reel/config.json`, readable only by you (mode `0600`).
- Tokens are sent as HTTP headers, never in URLs or logs.

| Path | Contents |
| --- | --- |
| `~/.config/reel/config.json` | Server, session and preferences |
| `~/.cache/reel/images` | Artwork cache (size limit and Clear cache in Settings) |

## Building from source

```bash
git clone https://github.com/robbsbro69/reel
cd reel

nix build                      # package → ./result/bin/reel
nix develop -c bash -c 'cmake -B build -G Ninja && cmake --build build'
./build/reel                   # run inside `nix develop`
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
- Collections and playlists screens
- Multiple servers and user profiles
- Remaining playback parity: audio passthrough, HDR tone mapping, speed,
  subtitle controls and chapters
- Offline downloads

## Credits

- [Jellyfin](https://jellyfin.org) — the media server this client talks to
- [mpv](https://mpv.io) and [mpvqt](https://invent.kde.org/libraries/mpvqt) — playback
- [Phosphor Icons](https://phosphoricons.com) — icons (MIT)
- [Inter](https://rsms.me/inter/) — typeface
- [Catppuccin](https://catppuccin.com), [Tokyo Night](https://github.com/folke/tokyonight.nvim),
  [Gruvbox](https://github.com/morhetz/gruvbox), [Nord](https://www.nordtheme.com),
  [Rosé Pine](https://rosepinetheme.com) — colour palettes

## License

GPL-3.0-or-later — see [LICENSE](LICENSE).
