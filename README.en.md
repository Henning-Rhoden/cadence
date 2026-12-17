<h1 align="center">Cadence</h1>

<p align="center">
  <a href="README.md">Deutsch</a> · <strong>English</strong>
</p>

<p align="center">
  <a href="#technical-foundation"><img src="https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus&logoColor=white" alt="C++23"></a>
  <a href="#technical-foundation"><img src="https://img.shields.io/badge/Qt-6.8-41CD52?logo=qt&logoColor=white" alt="Qt 6.8"></a>
  <a href="#building"><img src="https://img.shields.io/badge/Platform-Linux-1f2937?logo=linux&logoColor=white" alt="Platform: Linux"></a>
  <a href="#license"><img src="https://img.shields.io/badge/License-GPL--3.0--or--later-amber" alt="License: GPL-3.0-or-later"></a>
</p>

<p align="center">
  <strong>A calm, fast music player for the Linux desktop.</strong><br>
  A custom lock-free audio engine, a fast local library, a real waveform and a focused
  Studio Dark interface – plus lyrics, internet radio, podcasts and optional online metadata
  without giving up control over the local library.
</p>

<p align="center">Created by <strong>Henning Rhoden (Henne)</strong> – design &amp; development.</p>

<p align="center">
  <a href="docs/screenshots/en/now-playing.png"><img src="docs/screenshots/thumbs/en/now-playing.png" width="800" alt="Now playing"></a>
</p>

## Contents

- [What makes Cadence different](#what-makes-cadence-different)
- [A look inside](#a-look-inside)
- [Features](#features)
- [Controls](#controls)
- [Technical foundation](#technical-foundation)
- [Building](#building)
- [Install and package](#install-and-package)
- [Project layout](#project-layout)
- [Tests and smoke checks](#tests-and-smoke-checks)
- [Known limits](#known-limits)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [Changelog](#changelog)
- [License](#license)

## What makes Cadence different

- **Gapless engine** – the next track is prepared inside the same audio stream: no gap, no
  stutter, sample-accurate.
- **Real waveform** – peaks decoded from the file instead of random bars. Click or drag to
  seek exactly where you want.
- **Fast library** – SQLite with FTS5, search across titles, artists and albums, views for
  songs, albums and artists, sorting by title, artist, album, duration, date added, rating,
  play count or year, pagination and background scanning.
- **Playlists that persist** – create, rename, duplicate, delete, reorder by grip, save the
  queue, import M3U/M3U8 and CUE, export as M3U8 and search inside a playlist.
- **A library with depth** – albums and artists open their exact track list in disc/track
  order. Root chips filter the view, multi-select enables batch tags, queue and playlist
  targets, and “Properties” shows format, bitrate, path and listening stats.
- **More than local files** – internet radio from the Radio-Browser directory with favourites,
  podcast search via iTunes plus RSS episodes, lyrics from `.lrc`/`.txt` or LRCLIB, and
  MusicBrainz/Cover Art Archive for metadata and artwork.
- **Your desktop** – three themes (dark, light, contrast), scalable type, freely assignable
  keyboard shortcuts, sleep timer, tray menu with notifications, a single instance for file
  hand-offs and restored window size/position.
- **Pick up where you left off** – the queue, current track and position are stored on exit and
  restored on the next start. `CADENCE_NO_QUEUE_RESTORE=1` turns that off.
- **Everything in view** – the playing page shows the next tracks in their own column. Queue
  and playlists reorder with a drag on the grip, and lists respond to the keyboard.
- **Studio Dark** – warm near-black browns, parchment text, amber/copper accents, masked
  artwork, soft shadows and calm typography. Every token lives in `qml/Theme.qml`.
- **Local and open** – no accounts, no tracking, no cloud. GPL-3.0-or-later.

## A look inside

<h3 align="center">Now playing & Queue</h3>

<p align="center">The playing page with cover, track info, waveform and “Up next”. Next to it the queue with all upcoming tracks.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/en/now-playing.png"><img src="docs/screenshots/thumbs/en/now-playing.png" width="440" alt="Now playing"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/en/queue.png"><img src="docs/screenshots/thumbs/en/queue.png" width="440" alt="Queue"></a>
</p>

---

<h3 align="center">Library: songs & albums</h3>

<p align="center">The song view with search, sorting and columns; next to it the same library as a cover grid.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/en/library.png"><img src="docs/screenshots/thumbs/en/library.png" width="440" alt="Library, song view"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/en/albums.png"><img src="docs/screenshots/thumbs/en/albums.png" width="440" alt="Library, album view"></a>
</p>

---

<h3 align="center">Library: artists & album detail</h3>

<p align="center">The artist overview with round portraits; next to it an opened album with its track list in disc/track order.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/en/artists.png"><img src="docs/screenshots/thumbs/en/artists.png" width="440" alt="Library, artist view"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/en/album-detail.png"><img src="docs/screenshots/thumbs/en/album-detail.png" width="440" alt="Album detail"></a>
</p>

---

<h3 align="center">Playlists & Radio</h3>

<p align="center">The playlists with track list and actions; next to it the radio page with search in the Radio-Browser directory.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/en/playlists.png"><img src="docs/screenshots/thumbs/en/playlists.png" width="440" alt="Playlists"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/en/radio.png"><img src="docs/screenshots/thumbs/en/radio.png" width="440" alt="Radio"></a>
</p>

---

<h3 align="center">Podcasts & Settings</h3>

<p align="center">The podcast page with search and subscriptions; next to it the settings for playback, appearance and library.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/en/podcasts.png"><img src="docs/screenshots/thumbs/en/podcasts.png" width="440" alt="Podcasts"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/en/settings.png"><img src="docs/screenshots/thumbs/en/settings.png" width="440" alt="Settings"></a>
</p>

---

<h3 align="center">About Cadence & Empty library</h3>

<p align="center">The “About Cadence” dialog with features and license; next to it the empty library with the “Add music folder” entry point.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/en/about.png"><img src="docs/screenshots/thumbs/en/about.png" width="440" alt="About"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/en/empty.png"><img src="docs/screenshots/thumbs/en/empty.png" width="440" alt="Empty library"></a>
</p>

> The screenshots use a demo library with purpose-made cover art. Those images are not
> shipped with the application.

## Features

| Area | Scope |
|---|---|
| Playback | Play, pause, stop, sample-accurate seek, perceptual volume, mute, ReplayGain, 10-band EQ (switching without dropouts), crossfade (equal-power, up to 6 s), sleep timer |
| Formats | MP3, FLAC, WAV, AAC, OGG/Opus, M4A, WavPack, AIFF, WMA, APE, Musepack, DSF/DFF (FFmpeg); HTTP(S) streams |
| Gapless | Ring-buffer look-ahead, seamless track transitions |
| Output | Device picker, hotplug, recovery after device loss, level meter |
| Queue | Shuffle without repeats, repeat off/all/one, history, drag reordering, clear with confirmation, restored across restarts |
| Library | FTS5 search (incl. genre, album artist and comment), albums/artists with drill-down, root filters, multi-select, batch tags/rating, properties, sort menu (title, artist, album, duration, date added, rating, play count, year), watcher, scan progress/cancel, cleanup, SQL-side pagination |
| Playlists | Create, rename, duplicate, delete, drag reordering, add/remove tracks, search, M3U/M3U8 and CUE import, M3U8 export |
| Smart Playlists | Rule engine (nested AND/OR groups), templates, full rule editor, limit and sorting, live evaluation |
| Up next | Column with the next three tracks, jump straight to the queue |
| Visualization | Live spectrum from the audio callback: 32 logarithmic bands as a crown of bars around the cover, ambient colours taken from the cover palette |
| Online | MusicBrainz search + Cover Art Archive, local and LRCLIB lyrics, Radio-Browser with favourites, iTunes podcast search + RSS subscriptions, optional ListenBrainz scrobbling |
| Import/export | M3U/M3U8 and CUE import, playlist and queue export as M3U8 |
| Integration | MPRIS, media keys, lock screen, `playerctl`, tray with notifications, single-instance file hand-off |
| Metadata | TagLib read **and write** (in a worker thread with progress, the UI stays responsive); genre, year, track/disc, comment, album artist; ReplayGain tags; replace/remove cover; artwork from ID3v2, FLAC, MP4, OGG/Opus, WAV and folder files; online suggestions |
| Interface | Studio Dark theme plus light/contrast, UI scaling, central colour tokens, masked covers, waveform with time preview, animation, context menus (right click), keyboard focus incl. Space/Enter, a11y roles and names, complete English catalogue |
| Packaging | Desktop file, icon, CMake install, AppImage script, Qt bundle option |

## Controls

| Key | Action | Key | Action |
|---|---|---|---|
| `Space` | Play/pause | `←` / `→` | ±5 seconds |
| `N` / `P` | Next / previous | `↑` / `↓` | Volume |
| `S` / `R` | Shuffle / repeat | `M` | Mute |
| `Ctrl+O` | Open files | `Ctrl+F` | Search the library |
| `Ctrl+Shift+R` | Rescan library | `F1` | About Cadence |
| `1`–`8` | Playback / queue / library / playlists / smart playlists / radio / podcasts / settings | `?` | Keyboard shortcuts |
| `↑` / `↓` | List selection | `Enter` | Play selection |
| `Esc` | Clear search / return focus | | |

Every key can be reassigned: open the shortcuts dialog (`?`), click a key and press the new
combination. `Esc` cancels and “Reset all” restores the defaults. A combination that is already
in use moves to the new command. The bindings are stored in `QSettings` and survive a restart.

Drag and drop files or folders onto the window (folders are added to the library). Double-click
a row in the library, queue or a playlist to start it; `Enter` plays the row selected with the
keyboard. Right-click a track, album, artist, queue row, playlist or smart-playlist row for a
context menu with play, queue/playlist targets, rating, rename/delete and “Show in folder”. Drag
a queue or playlist row by its grip to reorder it. The sort menu next to the search field orders
the library by title, artist, album, duration, date added, rating, play count or year – ascending
or descending, persisted across restarts. Clicking an album or artist opens its exact tracks; the
chip left of the view switch takes you back. Root chips filter to one folder (the × removes it),
the checkbox starts multi-select with batch actions, and the context menu's “Properties” shows
technical data and listening stats. Hovering the waveform shows the target time. Clearing the
queue asks for confirmation, and tooltips explain the icons in the narrow sidebar. Artwork is
loaded asynchronously, validated and cached.

Radio and podcasts live on their own sidebar pages (keys `6` and `7`). Radio plays straight from
the directory and keeps favourites locally; podcast subscriptions are stored as RSS URLs in the
settings. The lyrics button in the player bar opens the lyrics dialog and highlights the current
line for timed `.lrc` or LRCLIB text. Online features are optional and never block local
playback.

## Technical foundation

- **C++23**, **Qt 6.8** (QML/Quick, QuickControls2, Concurrent, Network, Widgets, DBus)
- **FFmpeg** for decoding and waveform data, **TagLib** for metadata
- **SQLite ≥ 3.35** with FTS5, WAL and one connection per thread (the version is checked on open
  because the library uses `INSERT … RETURNING`)
- **miniaudio** for output, **readerwriterqueue** for UI→engine commands
- Custom **SPSC ring engine** with segment table, flush protocol and fade-in
- **Translations** via Qt Linguist: `translations/cadence_en.ts` as the catalogue, `lrelease`
  runs during the build, source strings are German
- Tests with **Catch2**; CI with `-Werror`, ASan/UBSan **and ThreadSanitizer**, clang-format and
  clang-tidy

More detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Building

**Requirements:** CMake ≥ 3.28, Ninja, GCC ≥ 13 or Clang ≥ 17, Qt 6.8 (Quick, QuickControls2,
Concurrent, DBus) plus the development packages for FFmpeg, TagLib and **SQLite ≥ 3.35** (older
versions are rejected at startup).

```bash
# Debian/Ubuntu – Qt 6.8 e.g. from the Qt Online Installer or aqtinstall
sudo apt install build-essential cmake ninja-build pkg-config \
  libavformat-dev libavcodec-dev libswresample-dev libavutil-dev \
  libtag1-dev libsqlite3-dev

cmake -S . -B build/release -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$HOME/Qt/6.8.2/gcc_64"
cmake --build build/release -j"$(nproc)"
ctest --test-dir build/release
./build/release/src/app/cadence
```

Or use the presets:

```bash
cmake --preset release
cmake --build --preset release
```

| Preset | Purpose |
|---|---|
| `release` | Optimised release build |
| `dev` | Debug with ASan/UBSan |
| `tsan` | ThreadSanitizer (requires Clang) |
| `vcpkg` | vcpkg toolchain (Qt still from the system or `CMAKE_PREFIX_PATH`) |

miniaudio, readerwriterqueue and Catch2 are pinned to fixed commits via `FetchContent`; FFmpeg,
TagLib and SQLite come from the system.

### Build options

| Option | Default | Purpose |
|---|---|---|
| `CADENCE_BUILD_APP` | `ON` | Build the Qt app |
| `CADENCE_BUILD_TESTS` | `ON` | Build Catch2 tests |
| `CADENCE_ENABLE_MPRIS` | `ON` | D-Bus/MPRIS on Linux |
| `CADENCE_ENABLE_HARDENING` | `ON` | FORTIFY, stack protector, PIE/RELRO |
| `CADENCE_ENABLE_SANITIZERS` | `OFF` | ASan + UBSan |
| `CADENCE_ENABLE_TSAN` | `OFF` | ThreadSanitizer, requires Clang (do not combine with ASan) |
| `CADENCE_ENABLE_LTO` | `OFF` | Link-time optimization when the toolchain supports it |
| `CADENCE_BUNDLE_QT` | `OFF` | Copy Qt runtime and QML plugins on install |
| `CADENCE_WARNINGS_AS_ERRORS` | `OFF` | Treat warnings as errors |

## Install and package

```bash
DESTDIR=/tmp/cadence-root cmake --install build/release --prefix /usr
packaging/build-appimage.sh
```

For a fully bundled tree (official Qt instead of distro Qt), pass
`-DCADENCE_BUNDLE_QT=ON`. Distribution packages leave it off and link against system Qt.
The AppImage script uses `linuxdeploy` and the Qt plugin.

Both `linuxdeploy` tools end up inside the shipped AppImage, so the script verifies their
SHA-256 and aborts on a mismatch. The sums come from the environment or from
`packaging/tool-sums.env`:

```bash
LINUXDEPLOY_SHA256=<sum> LINUXDEPLOY_PLUGIN_QT_SHA256=<sum> packaging/build-appimage.sh
```

Without sums the script stops; `CADENCE_ALLOW_UNVERIFIED_TOOLS=1` skips the check with a
warning, and `LINUXDEPLOY_TAG` / `LINUXDEPLOY_PLUGIN_QT_TAG` pin the release tags.

## Project layout

```
src/core/     Qt-free engine: AudioEngine, DeviceOutput, Decoder, FrameRing, crossfade mixer,
              SegmentTable, Waveform, metadata, SQLite, M3U, CUE, logging
src/app/      Qt layer: PlayerController (QML singleton "Player") with player_playlists.cpp
              (playlists, smart rules, M3U/CUE), models, TagEditor (async), SessionState,
              QueueNavigator, CoverProvider, WaveformItem, MPRIS, LyricsController,
              OnlineMetadata, Scrobbler, RadioController, PodcastController, TrayController,
              EngineErrors (error texts), PlaybackSettings (QSettings keys)
qml/          Theme.qml, Keymap.qml (shortcuts), UiState.qml, Main.qml and components
              (AppHeader, Sidebar, PlayerBar, NowPlaying, Queue, Library, Playlists,
              ShortcutsDialog, Radio, Podcasts, Settings, About …)
resources/    SVG icons
tests/        Catch2 tests for ring, decoder, M3U, CUE, SQLite/FTS/paging, schema migration,
              album grouping, tag writing incl. artwork, artwork, smart rules (incl. nesting
              limit), parser robustness, EQ (incl. thread stress), crossfade mixer, queue
              persistence, TagEditor and navigation.
              `tests/qml_smoke.sh` loads all eight pages offscreen and fails on QML errors.
translations/ .ts catalogue (source language German) for Qt Linguist
docs/         Architecture and screenshots
packaging/    Desktop file and AppImage script
```

## Tests and smoke checks

```bash
ctest --test-dir build/release --output-on-failure

cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DCADENCE_BUILD_APP=OFF -DCADENCE_ENABLE_SANITIZERS=ON
cmake --build build/asan && ctest --test-dir build/asan

# ThreadSanitizer (covers the EQ bank handshake and the engine queues)
cmake --preset tsan && cmake --build --preset tsan && ctest --test-dir build/tsan
```

The UI can load without a display:

```bash
XDG_DATA_HOME=/tmp/cadence-data XDG_CONFIG_HOME=/tmp/cadence-config \
CADENCE_START_PAGE=2 QT_QPA_PLATFORM=offscreen \
./build/release/src/app/cadence
```

All eight pages plus a QML error check:

```bash
tests/qml_smoke.sh build/release/src/app/cadence
```

**Smoke and docs hooks:** `CADENCE_START_PAGE` (0–7), `CADENCE_LIBRARY_VIEW` (0–2),
`CADENCE_OPEN_PLAYLIST`, `CADENCE_SCAN_ROOT`, `CADENCE_SHOW_ABOUT`, `CADENCE_SHOW_SHORTCUTS`,
`CADENCE_SCREENSHOT`, `CADENCE_SCREENSHOT_DELAY`, `CADENCE_DEBUG`, `CADENCE_THEME` (0–2),
`CADENCE_UI_SCALE`. `CADENCE_NO_QUEUE_RESTORE=1` starts with an empty queue and
`CADENCE_NO_AUTO_SCAN=1` skips the startup sync for reproducible runs.

## Known limits

- Screenshots were taken under Xvfb; a final look on a real display with hardware rendering is
  still worthwhile.
- Gapless MP3 depends on encoder delay metadata (LAME/Xing).
- The file watcher observes all subfolders recursively (10,000-folder limit); deeper trees beyond
  the limit are picked up by the next manual scan.
- Radio, podcasts, lyrics and online metadata need internet; without a connection the local
  features remain fully usable. ListenBrainz is only active with your own token.
- CUE is imported as a playlist that references the album files, not split into sample-accurate
  virtual tracks. Formats such as WMA, APE or DSD depend on the installed FFmpeg codecs.
- Only English is translated so far (`translations/cadence_en.ts`); other languages fall back to
  the German source language. New catalogues can be created with `lupdate`.
- Album and artist views fetch page by page; very large collections still need a full initial
  scan before they feel instant.
- Windows/macOS system controls (SMTC, MediaRemote) are on the roadmap.

## Roadmap

1. Windows SMTC and macOS MediaRemote, platform-specific CI jobs
2. Flatpak, AppStream metadata
3. Sample-accurate virtual tracks from CUE sheets

## Contributing

Contributions are welcome. Please read the short guidelines before opening a pull request:

- [CONTRIBUTING.en.md](CONTRIBUTING.en.md) – contribution guidelines and development conventions
- [SECURITY.en.md](SECURITY.en.md) – security reports
- [CODE_OF_CONDUCT.en.md](CODE_OF_CONDUCT.en.md) – code of conduct

## Changelog

All released versions and their changes are listed in [CHANGELOG.en.md](CHANGELOG.en.md).

## License

Cadence is released under the **GNU General Public License v3.0 or later**
(`GPL-3.0-or-later`). The full text is in [LICENSE](LICENSE); copyright and SPDX notices are in
[NOTICE.md](NOTICE.md).

## Author

**Henning Rhoden (Henne)** – idea, design and development.
