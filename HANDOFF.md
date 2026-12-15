# Rilfin — Handoff

Rilfin is a native Jellyfin desktop client for NixOS + Hyprland. It is C++20 +
Qt 6 Quick/QML + libmpv (`mpvqt`), with no web engine. This document is the
maintainer handoff: architecture, test workflow, known issues and roadmap.

## Architecture

### Application wiring

- `src/main.cpp` — forces the OpenGL Qt Quick renderer (required by `mpvqt`)
  before `QGuiApplication`, sets the desktop file name (`rilfin`, or `rilfin-test`
  when `RILFIN_TEST_CONTROL=1`), loads Inter from `RILFIN_FONT_DIR`, registers
  `MpvItem` with the `Rilfin.Player` QML module and builds the QML engine.
- `src/app/backend.*` — owns every long-lived object: `ConfigStore`,
  `ImageDiskCache`, `ApiClient`, all controllers, `MprisController` and the
  Jellyfin image provider. Exposed to QML as the `app` context property.
- `src/app/mpriscontroller.*` — exports `org.mpris.MediaPlayer2.rilfin` on the
  session bus and caches artwork under `$XDG_CACHE_HOME/rilfin/mpris`. Test
  instances use `org.mpris.MediaPlayer2.rilfin.test.p<pid>` so they cannot
  collide with a real Rilfin instance.
- `src/app/testcontrol.*` — test-only `QLocalServer` on
  `$XDG_RUNTIME_DIR/rilfin-test-<pid>.sock`; see the test section below.

### Core

- `src/core/configstore.*` — `$XDG_CONFIG_HOME/rilfin/config.json`, mode 0600,
  atomic writes, stable device UUID, auth/session and preference persistence.
- `src/core/apiclient.*` — one shared async `QNetworkAccessManager`, the
  `MediaBrowser` Authorization header, timeouts and typed errors. All HTTP is
  asynchronous and never blocks the UI thread.
- `src/core/authmanager.*` — `POST /Users/AuthenticateByName`, validation via
  `GET /Users/Me`, session restore and `POST /Sessions/Logout`.
- `src/core/liveupdates.*` — `QWebSocket` connection to Jellyfin's `/socket`
  using the normal Authorization header (never a token query), keepalive,
  reconnect backoff, and `LibraryChanged` / `UserDataChanged` parsing.
  `Backend` debounces the events and refreshes Home, the open library, Detail
  and Playlists, deferring UI refreshes while the player is active.
- `src/core/librarycontroller.*` — `/Items` paging, sorting, played filters and
  advanced genre/year/tag/official-rating/minimum-rating filters; facets come
  from `/Items/Filters`. Filter selections are session state and reset when the
  library changes.
- `src/core/homecontroller.*` — `/UserViews`, `/UserItems/Resume`,
  `/Shows/NextUp`, `/Items/Latest`, Favorites and the rotating hero items,
  plus persisted library order/visibility. `refreshQuietly()` reloads in place
  without clearing rows; `revision`/`loadedAtMs` expose refresh state.
- `src/core/detailcontroller.*` — `/Items/{id}`, seasons/episodes, similar
  titles, BoxSet contents (`/Items?parentId=…`), watched/favorite/rating
  mutations and play/resume labels.
- `src/core/personcontroller.*` — person metadata and their library titles
  (`/Items?personIds=...&recursive=true`).
- `src/core/playlistcontroller.*` — playlist list, entries with
  `PlaylistItemId`, create/add/remove/move/delete, and the options used by the
  Detail "Add to playlist" menu. Playlists are user content; no admin APIs.
- `src/core/playlistqueue.*` — plain, testable ordered queue used by
  `PlaybackController::playQueue` for Play all, next/previous and Up Next.
- `src/core/librarycontroller.*` — paged `/Items` grid with sort/filter state.
- `src/core/searchcontroller.*` — 250 ms debounce, stale-request cancellation.
- `src/core/settingscontroller.*` — preferences (languages, playback quality,
  direct-play-only, audio passthrough, exclusive audio, HDR tone mapping,
  subtitle size/background/position, time display, cache limit, theme, accent,
  scale, poster size, corners, dimming, motion, scroll speed, MPRIS) and the
  resolved `ThemePalette`.
- `src/core/playbackcontroller.*` — see below. `trickplay.*` and
  `mediasegments.*` contain the parsing/selection logic as testable plain C++.
- `src/core/themepalette.*` — official colour sets for the eight themes, accent
  lists, backdrop dimming and WCAG contrast helpers.

### Models and images

- `src/models/mediaitem.*` — typed metadata conversion from Jellyfin JSON.
- `src/models/mediaitemmodel.*`, `src/models/latestrowsmodel.*` — poster grids
  and Home rows.
- `src/images/imageprovider.*` — async `image://jellyfin/...` provider with a
  12 MiB in-memory decoded-image `QCache`, a worker thread and Authorization
  headers. Trickplay tiles use a separate 24 MB in-memory cache cleared when
  playback stops. Test-control `state` exposes cache cost/count/limits.
- `src/images/imagecache.*` — disk LRU cache at `$XDG_CACHE_HOME/rilfin/images`
  with a configurable byte limit and a Clear cache operation.
- `src/images/iconprovider.*` — tinting SVG provider for the vendored Phosphor
  icon set and the Rilfin mark.

### Player

- `src/player/mpvitem.*` — `MpvAbstractItem` subclass that exposes mpv state
  to QML (position, duration, tracks, volume, video size, dropped frames).
- `src/core/playbackcontroller.cpp` — POSTs `/Items/{id}/PlaybackInfo` with a
  DLNA `DeviceProfile`, chooses direct play (local file or static stream),
  direct stream or HLS transcode, sets up mpv through `mpvqt` (`vo=libmpv`,
  `hwdec=auto-safe`, OpenGL), maps Jellyfin audio and subtitle streams to mpv
  track ids, handles external subtitle URLs, resume, preferred languages,
  audio passthrough/exclusive output, HDR tone mapping, playback speed,
  aspect/zoom, subtitle delay/style, chapters, previous/next episode, the
  total-duration and inline end-time display, buffered ranges, Skip
  intro/credits, auto-skip, repeat/shuffle queues, media-source selection,
  audio output devices, remote subtitle search/download, and the 20-second Up
  Next prompt, and reports
  `/Sessions/Playing`, `/Progress`, `/Stopped` with the PlaySessionId,
  MediaSourceId and PlayMethod.
  Stream/subtitle/transcode auth goes through mpv `http-header-fields`, never
  query parameters; an `api_key` in a server transcode URL is stripped.
- `src/core/playbackprofiles.*` — quality presets, DeviceProfile construction,
  direct/direct-stream/transcode selection and transcode URL sanitisation.
- `src/core/playbackoptions.*` — audio passthrough/HDR/aspect/speed/subtitle
  mappings, HDR range detection and player option lists.
- `src/core/chapters.*` — chapter parsing from item JSON and chapter lookup.
- The player overlay is a `Loader` that only instantiates while playback is
  active, so mpv and the hardware decoder are not created at startup.

### QML

- `qml/Theme.qml` — the single design-token singleton. Colours come from the
  resolved theme palette; spacing (4/8/12/16/24/32/48), radii, type sizes,
  motion durations/easings, layout sizes, player sizes and scroll steps are all
  tokens. Theme/accent/appearance changes apply live.
- `qml/Main.qml` — window, shell, active section routing, Detail/Person and
  player overlay layering, focus reclamation.
- `qml/screens/` — Home, Library, Detail, Person, Search, Favorites, Playlists,
  Playlist, Settings, Login. Collections/box sets reuse Library and Detail.
- `qml/components/` — NavRail, MediaRow/MediaTile/MediaGrid, HeroBanner,
  PlayerOverlay, SeekBar, TrackMenus, dialogs, skeletons and shared inputs.
- The seek bar keeps its accent fill and handle on the real playback position;
  hovering only draws a thin pointer marker, time bubble and trickplay
  thumbnail. The fill follows the pointer only while dragging, and a release
  seeks once.

### Test control channel and suites

When `RILFIN_TEST_CONTROL=1`, Rilfin listens on
`$XDG_RUNTIME_DIR/rilfin-test-<pid>.sock` and answers one-line commands:
`key`, `text`, `click`, `hover`, `pointer <action> <item> <x> <y>`,
`screenshot`, `state`, `resize`, `wheel`, `wheelRaw <angleX> <angleY> <pixelX>
<pixelY> [count] [phase]`, `frameStats`, `render`,
`framePump`, `frameStatsReset`, `memoryTrim`, `accessibility <objectName>`,
`play <itemId>`, `queue <id>,<id>`, `source <index>`, `seek <seconds>`,
`segments <json>`, `rect <objectName>` and `logout`. `state` returns screen/focus,
player state, open menus, seek-bar
fractions, Home/grid scroll, themes, libraries, settings, image-cache counters,
Home tile image counts and RSS/PSS. `key` accepts modifiers such as
`Shift+Tab`, `Ctrl+A` and `Ctrl+V`. Test instances get the Wayland app id
`rilfin-test`; the Python harness polls `hyprctl clients -j` for that class and
PID, moves the window to workspace 9 silently (five attempts) and fails if it
cannot.

C++ suites (`nix develop -c bash -c 'cmake -B build -G Ninja
-DRILFIN_BUILD_TESTS=ON && cmake --build build'`):

| Binary | Needs live server |
| --- | --- |
| `build/rilfin_auth_live_test` | yes |
| `build/rilfin_home_live_test` | yes |
| `build/rilfin_detail_live_test` | yes |
| `build/rilfin_features_live_test` | yes |
| `build/rilfin_person_live_test` | yes |
| `build/rilfin_segments_test` | no |
| `build/rilfin_trickplay_test` | no |
| `build/rilfin_theme_test` | no |
| `build/rilfin_playback_test` | no |
| `build/rilfin_playback_live_test` | yes |
| `build/rilfin_playlists_live_test` | yes |
| `build/rilfin_liveupdates_test` | no |
| `build/rilfin_liveupdates_live_test` | yes |

Live C++ tests require a throwaway Jellyfin account in `RILFIN_TEST_USER` and
`RILFIN_TEST_PASS` (exported in the environment, never echoed). They reuse the
device id in `$RILFIN_TEST_DIR/rilfin-test-device-id`, send
`Device="Rilfin test"`, use temporary XDG config/cache directories and log out
in an RAII guard. `RILFIN_TEST_DIR` defaults to `/tmp/opencode` when that
directory exists and otherwise to the system temp directory.

```bash
export RILFIN_TEST_USER='...'   # throwaway account, never the real user
export RILFIN_TEST_PASS='...'
nix develop -c build/rilfin_auth_live_test
nix develop -c build/rilfin_home_live_test
nix develop -c build/rilfin_detail_live_test
nix develop -c build/rilfin_features_live_test
nix develop -c build/rilfin_person_live_test
nix develop -c build/rilfin_segments_test
nix develop -c build/rilfin_trickplay_test
nix develop -c build/rilfin_theme_test
nix develop -c build/rilfin_playback_test
nix develop -c build/rilfin_playback_live_test
nix develop -c build/rilfin_playlists_live_test
nix develop -c build/rilfin_liveupdates_test
nix develop -c build/rilfin_liveupdates_live_test
```

UI suite (fresh XDG config/cache, logs in with the test account, logs out in
`finally`):

```bash
nix develop -c python3 tests/ui_live.py <section> --binary result/bin/rilfin
```

Sections: `library`, `search`, `settings`, `player`, `seekbar`, `scroll`,
`focus`, `mpris`, `favorites`, `milestone3`, `milestone32`, `memory`, `ux`,
`images`, `playbackParity`, `playlists`, `collections`, `refresh`, `upNext`,
`skip`, `queueModes`, `remoteSubtitles`, `filters` and `ratings`. Some sections
need a session D-Bus
(`mpris`) or live trickplay/segment data for their full path. `upNext` uses
real episodes and queued movies; `skip` injects synthetic segments through the
control channel because this server has no segment provider. `queueModes`
checks repeat/shuffle and automatic wrapping; `remoteSubtitles` checks the
provider-unavailable path on this server; `filters` exercises genre and
minimum-rating filters at 1920 and 960; `ratings` exercises like/dislike/clear
and the narrow Detail action row. `memory` checks the image-cache caps and a 20 s idle PSS
growth bound. `ux` checks accessibility roles/names, tab order, text editing,
copy/paste and the hero/detail controls.

`tests/mem_profile.py` samples `/proc/<pid>/smaps` at a fixed schedule,
aggregates PSS/RSS by mapping category, writes raw snapshots and JSON under
`$RILFIN_TEST_DIR/mem`, and can optionally scroll Home once to load row artwork.

Never read or copy `~/.config/rilfin/config.json`. Never use synthetic input or
screenshot tools; drive the app through `tests/rilfinctl.py` only.

## Known issues

- **Home idle memory is over target.** The latest Milestone 7 measurement is a
  raw median of PSS 226,631 kB (221.3 MiB) and RSS 260,376 kB (254.3 MiB) over
  three runs at a Hyprland tiled size of 1900×1032 (1920×1080 requested).
  The budget is PSS ≤ 200 MB. This is raw, measured and not normalised.
  Remaining cost is mostly Qt Quick scene-graph/swapchain and NVIDIA driver
  memory; further gains would need structural changes such as lazy-loading the
  libmpv/FFmpeg plugin or removing SVG/Effects dependencies.
- **Keep depth 24 / stencil 8.** Removing depth/stencil, and even keeping only
  stencil 8, rendered all artwork black on Hyprland/NVIDIA. The conventional
  pair is required. `tests/ui_live.py images` samples rendered tile pixels via
  `artworkStats`, but skips when the window is not exposed/focused because
  `grabWindow` on the hidden workspace is unreliable.
- **Post-playback mappings stay resident.** After the first playback some
  libcuda/NVIDIA gpucomp/ffmpeg mappings remain until process exit, leaving PSS
  roughly 45 MB above the Home baseline. Decoder buffers are freed and the
  value is stable (no growing leak).
- **No trickplay or MediaSegments data on the current server.** Seek-preview
  thumbnails and Skip intro/credits are implemented and unit-tested. The UI
  suite now injects synthetic segments through the test control channel to
  verify the skip button, auto-skip and manual seek; the empty-server fallback
  is still what a real run shows here. Up Next itself is time-based and does
  not require segment data.
- **Transcoding depends on the server.** Quality presets ask Jellyfin for an
  HLS transcode when the file is above the limit or incompatible. Direct play
  only mode refuses those items. The test server has no multi-version items, so
  the media-source/version picker could not be exercised live.
- **Audio passthrough needs a compatible output.** It passes AC3/E-AC3/DTS/
  TrueHD bitstreams to an HDMI receiver. On this test machine (PipeWire, no
  receiver) an AC3 item does not start with passthrough on; the setting is off
  by default and the UI tells the user to turn it off in that case. Exclusive
  output has the same caveat.
- **HDR is tone-mapped, not passed through.** Qt Quick's OpenGL surface is SDR,
  so HDR10/HLG/Dolby Vision content is tone-mapped to SDR. The test server has
  HDR items and the selected mapping is applied and reported in stats.
- **Mini player is not a compositor PiP window.** It shrinks the main window to
  480×270 and shows a compact control bar. Wayland/Hyprland does not guarantee
  always-on-top, so Rilfin does not force it. Pressing `P` in fullscreen exits
  fullscreen first.
- **Remote subtitle search requires permission and a provider.** Rilfin uses
  `/Items/{id}/RemoteSearch/Subtitles/{language}` and its download counterpart,
  then refreshes and selects the downloaded track. In Jellyfin 10.11 the
  endpoint requires the user's `EnableSubtitleManagement` permission; the test
  account receives HTTP 403, so the live test verifies the clear denied-state
  message instead of results. The server also needs a configured subtitle
  provider (for example the Open Subtitles plugin). Results now include the
  provider language, hash-match indicator, framerate, rating and downloads and
  are sorted with hash matches first. Language input is normalized to ISO
  639-3 (`en`/`English` → `eng`). Local, embedded and external subtitles work.
- **Subtitle sync.** The subtitles menu has “Sync subtitles…” with offset
  earlier/later 0.1/1/10 s and drift speed ±1%/reset. Offset range is ±300 s.
  `Z` = earlier, `X` = later, `Shift+Z` = reset. Burned-in subtitles cannot be
  moved; if the movie/episode already has an embedded English track (common in
  CR WEB-DL anime releases), select that instead of downloading one. Preferred
  language matching now understands aliases (`en`/`CR_English` for `eng`) and
  auto-selects a matching external track when no embedded track matches.
- **Remote trailers.** Web-page trailer URLs need an external resolver such as
  yt-dlp in mpv; direct video URLs work. Credentials are never sent to
  external hosts.
- **Library filter facets.** Filters use the legacy `/Items/Filters` endpoint,
  which exposes genres, tags, official ratings and years but not studios. Filter
  selections are session state and reset when switching libraries; the tag list
  is created only while the filter panel is open.
- **Mixed or empty libraries** (for example `Anime Movies` on this server)
  keep the neutral fallback icon; libraries the user hides stay hidden even if
  they later gain items.
- **Playlist images.** Jellyfin reports a Primary image tag for playlists on
  this server but returns HTTP 404 for the image endpoint. Rilfin shows a playlist
  placeholder icon instead of requesting a broken image.
- **Server administration is unsupported by design.** No library scan or
  refresh, metadata editing, user/key management, server settings or collection
  create/delete; see README. Collections are browse-only and playlists are
  limited to the signed-in user's own content.
- **Refresh cannot force a Jellyfin scan.** `R`, the Library refresh button,
  window-focus refresh, WebSocket events and the 30 s polling fallback only
  reload Rilfin's view. Files copied into a library folder still need a Jellyfin
  scan before any client can show them.
- **Live updates use header authentication.** The socket connects with the
  normal `Authorization` header and `?deviceId=` only. If a server rejects that,
  Rilfin stays on the focus/manual/30 s polling fallback rather than putting a
  token in a URL. UserDataChanged is verified live; this server emits
  LibraryChanged during scans, which the parser and tests cover but the test
  account cannot trigger without an admin scan.
- **Hidden-workspace rendering.** Workspace 9 does not render frames while
  unfocused, so scroll timings were measured under a private Xvfb/llvmpipe
  display with the test frame pump; production rendering is the NVIDIA GPU.
  On the hidden workspace mpv may not initialise video output even though audio
  and the clock advance, so the player UI test checks hardware decode only when
  the window is exposed.
- **MPRIS tests** need a session D-Bus and `busctl`; the service is registered
  only while the Settings toggle is on. Test instances use a PID-specific
  service name.
- **Test credentials** must come from `RILFIN_TEST_USER` / `RILFIN_TEST_PASS`.
  Agents must stop rather than work around missing credentials.

## Prioritised roadmap

1. **Memory reduction (continued)** — the low-risk pass is done (depth/stencil
   buffers removed, NVIDIA-only EGL vendor selection, QtQuick.Controls removed,
   smaller atlas and image cache, allocator tuning), reducing Home idle PSS by
   about 39 MB in the same environment. The remaining gap to 200 MB is mostly
   Qt Quick scene-graph/swapchain and NVIDIA driver memory. Next structural
   candidates: move libmpv/mpvqt behind a lazily loaded QML plugin (about
   4–6 MB), drop the Svg/QuickEffects dependencies, and stop fontconfig from
   loading the static Inter TTC.
2. **Music library** — audio items, albums/artists, queue and a now-playing
   surface; reuse the existing API client, image cache and player reporting.
3. **Multiple servers and profiles** — per-server configs, quick account
   switching and isolated caches, without mixing tokens or artwork.
4. **Offline downloads** — queue direct-play files, track progress and play
   downloaded media without the server, then sync playback position.
5. **Playback parity** — transcoding/quality, audio passthrough, HDR tone
   mapping, speed, aspect/zoom, subtitles, chapters, time display, buffered
   ranges, episode navigation, mini player, remote subtitle search/download,
   media-source/version selection, audio output devices and repeat/shuffle are
   implemented. Remaining: cast/remote-player control and a persistent queue
   across launches.
6. **Android and remote control** — a companion remote/second-screen path
   (network control of an existing session), keeping the desktop client the
   source of truth and avoiding a second player stack.

Also worth doing along the way: make the cast-row horizontal wheel gesture
asserted in tests, improve pill contrast on very bright artwork, and add a
scrim behind the library sort menu.
