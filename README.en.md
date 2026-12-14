# Cadence

[Deutsch](README.md) · **English**

A modern, calm music player for the Linux desktop. Cadence pairs a custom lock-free audio
engine with a fast local library, a real waveform and a focused **Studio Dark** interface –
plus lyrics, internet radio, podcasts and optional online metadata without giving up the local
library.

Created by **Henning Rhoden (Henne)** – design & development.

![Now playing](docs/screenshots/en/now-playing.png)

## What makes Cadence different

- **Gapless engine**: the next track is prepared inside the same audio stream – no gap, no
  stutter, sample-accurate.
- **Real waveform**: peaks decoded from the file instead of random bars. Click or drag to
  seek exactly where you want.
- **Fast library**: SQLite with FTS5, search across titles, artists and albums, views for
  songs, albums and artists, sorting by title, artist, album, duration, date added, rating,
  play count or year, pagination and background scanning.
- **Playlists that persist**: create, rename, duplicate, delete, reorder by grip, save the
  queue, import M3U/M3U8 and CUE, export as M3U8 and search inside a playlist.
- **A library with depth**: albums and artists open their exact track list in disc/track order;
  root chips filter the view, multi-select enables batch tags, queue and playlist targets, and
  “Properties” shows format, bitrate, path and listening stats.
- **More than local files**: internet radio from the Radio-Browser directory with favourites,
  podcast search via iTunes plus RSS episodes, lyrics from `.lrc`/`.txt` or LRCLIB, and
  MusicBrainz/Cover Art Archive for metadata and artwork.
- **Your desktop**: three themes (dark, light, contrast), scalable type, freely assignable
  keyboard shortcuts, sleep timer, tray menu with notifications, a single instance for file
  hand-offs and restored window size/position.
- **Pick up where you left off**: the queue, current track and position are stored on exit and
  restored on the next start. `CADENCE_NO_QUEUE_RESTORE=1` turns that off.
- **Everything in view**: the playing page shows the next tracks in their own column; queue
  and playlists reorder with a drag on the grip, and lists respond to the keyboard.
- **Studio Dark**: warm near-black browns, parchment text, amber/copper accents, masked
  artwork, soft shadows and calm typography – every token lives in `qml/Theme.qml`.
- **Local and open**: no accounts, no tracking, no cloud. GPL-3.0.

## A look inside

### Now playing

![Now playing](docs/screenshots/en/now-playing.png)

### Queue

![Queue](docs/screenshots/en/queue.png)

### Library – songs

![Library, song view](docs/screenshots/en/library.png)

### Library – albums

![Library, album view](docs/screenshots/en/albums.png)

### Library – artists

![Library, artist view](docs/screenshots/en/artists.png)

### Album detail

![Album detail](docs/screenshots/en/album-detail.png)

### Playlists

![Playlists](docs/screenshots/en/playlists.png)

### Radio

![Radio](docs/screenshots/en/radio.png)

### Podcasts

![Podcasts](docs/screenshots/en/podcasts.png)

### Settings

![Settings](docs/screenshots/en/settings.png)

### About

![About](docs/screenshots/en/about.png)

### Empty library

![Empty library](docs/screenshots/en/empty.png)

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

Every key can be reassigned: open the shortcuts dialog (`?`), click a key and press the new
combination. `Esc` cancels and “Reset all” restores the defaults. A combination that is already
in use moves to the new command. The bindings are stored in `QSettings` and survive a restart.
| `↑` / `↓` | List selection | | |
| `Enter` | Play selection | `Esc` | Clear search / return focus |

Drag and drop files or folders onto the window (folders are added to the library).
Double-click a row in the library, queue
or a playlist to start it; `Enter` plays the row selected with the keyboard. Right-click a
track, album, artist, queue row, playlist or smart-playlist row for a context menu with play,
queue/playlist targets, rating, rename/delete and "Show in folder". Drag a queue or
playlist row by its grip to reorder it. The sort menu next to the search field orders the
library by title, artist, album, duration, date added, rating, play count or year – ascending
or descending, persisted across restarts. Clicking an album or artist opens its exact tracks;
the chip left of the view switch takes you back. Root chips filter to one folder (the × removes
it), the checkbox starts multi-select with batch actions, and the context menu's “Properties”
shows technical data and listening stats. Hovering the waveform shows the target time. Clearing
the queue asks for confirmation, and tooltips explain the icons in the narrow sidebar. Artwork
is loaded asynchronously, validated and cached.

Radio and podcasts live on their own sidebar pages (keys `6` and `7`). Radio plays straight from
the directory and keeps favourites locally; podcast subscriptions are stored as RSS URLs in the
settings. The lyrics button in the player bar opens the lyrics dialog and highlights the current
line for timed `.lrc` or LRCLIB text. Online features are optional and never block local
playback.

## Technical foundation

- **C++23**, Qt **6.8** (QML/Quick, QuickControls2, Concurrent, Network, Widgets, DBus)
- **FFmpeg** for decoding and waveform data, **TagLib** for metadata
- **SQLite ≥ 3.35** with FTS5, WAL and one connection per thread (the version is checked on
  open because the library uses `INSERT … RETURNING`)
- **miniaudio** for output, **readerwriterqueue** for UI→engine commands
- **Translations** via Qt Linguist: `translations/cadence_en.ts` as the catalogue, `lrelease`
  runs during the build, source strings are German
- Custom **SPSC ring engine** with segment table, flush protocol and fade-in
- Tests with **Catch2**, CI with `-Werror`, ASan/UBSan **and ThreadSanitizer**, clang-format and clang-tidy

More detail: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Building

Requirements: CMake ≥ 3.28, Ninja, GCC ≥ 13 or Clang ≥ 17, Qt 6.8 including Quick,
QuickControls2, Concurrent and DBus, plus the development packages for FFmpeg, TagLib and
**SQLite ≥ 3.35** (older versions are rejected at startup).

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

`dev` enables Debug plus ASan/UBSan, `tsan` builds for the ThreadSanitizer, and `vcpkg` uses
the vcpkg toolchain (Qt still comes from the system or `CMAKE_PREFIX_PATH`). miniaudio, readerwriterqueue and Catch2 are pinned to
fixed commits via `FetchContent`; FFmpeg, TagLib and SQLite come from the system.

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
src/core/   Qt-free engine: AudioEngine, DeviceOutput, Decoder, FrameRing,
            crossfade mixer, SegmentTable, Waveform, metadata, SQLite, M3U, CUE, logging
src/app/    Qt layer: PlayerController (QML singleton "Player") with player_playlists.cpp
            (playlists, smart rules, M3U/CUE), models, TagEditor (async), SessionState,
            QueueNavigator, CoverProvider, WaveformItem, MPRIS, LyricsController,
            OnlineMetadata, Scrobbler, RadioController, PodcastController, TrayController,
            EngineErrors (error texts), PlaybackSettings (QSettings keys)
qml/        Theme.qml, Keymap.qml (shortcuts), UiState.qml, Main.qml and components
            (AppHeader, Sidebar, PlayerBar, NowPlaying, Queue, Library, Playlists,
            ShortcutsDialog, Radio, Podcasts, Settings, About …)
resources/  SVG icons
tests/      Catch2 tests for ring, decoder, M3U, CUE, SQLite/FTS/paging, schema
            migration, album grouping, tag writing incl. artwork, artwork, smart rules
            (incl. nesting limit), parser robustness, EQ (incl. thread stress),
            crossfade mixer, queue persistence, TagEditor and navigation.
            `tests/qml_smoke.sh` loads all eight pages offscreen and fails on QML errors.
translations/ .ts catalogue (source language German) for Qt Linguist
docs/       Architecture and screenshots
packaging/  Desktop file and AppImage script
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

Smoke/docs hooks: `CADENCE_START_PAGE` (0–7), `CADENCE_LIBRARY_VIEW` (0–2),
`CADENCE_OPEN_PLAYLIST`, `CADENCE_SCAN_ROOT`, `CADENCE_SHOW_ABOUT`, `CADENCE_SHOW_SHORTCUTS`,
`CADENCE_SCREENSHOT`, `CADENCE_SCREENSHOT_DELAY`, `CADENCE_DEBUG`, `CADENCE_THEME` (0–2),
`CADENCE_UI_SCALE`. `CADENCE_NO_QUEUE_RESTORE=1` starts with an empty queue and
`CADENCE_NO_AUTO_SCAN=1` skips the startup sync for reproducible runs.

All eight pages plus a QML error check:

```bash
tests/qml_smoke.sh build/release/src/app/cadence
```

## Known limits

- Screenshots were taken under Xvfb; a final look on a real display with hardware rendering
  is still worthwhile.
- Gapless MP3 depends on encoder delay metadata (LAME/Xing).
- The file watcher observes all subfolders recursively (10,000-folder limit); deeper trees
  beyond the limit are picked up by the next manual scan.
- Radio, podcasts, lyrics and online metadata need internet; without a connection the local
  features remain fully usable. ListenBrainz is only active with your own token.
- CUE is imported as a playlist that references the album files, not split into sample-accurate
  virtual tracks. Formats such as WMA, APE or DSD depend on the installed FFmpeg codecs.
- Only English is translated so far (`translations/cadence_en.ts`); other languages fall back
  to the German source language. New catalogues can be created with `lupdate`.
- Album and artist views fetch page by page; very large collections still need a full initial
  scan before they feel instant.
- Windows/macOS system controls (SMTC, MediaRemote) are on the roadmap.


## Changelog

### 0.8.0
- **Audible equalizer presets**: several curves sat only 1–2 dB away from flat (Jazz, Classical)
  and sounded as if nothing had happened. Every preset now has a clear curve, the preamp gives the
  headroom of the boosts back, and "Pop" is new. The dialog marks the applied preset; a test checks
  that each preset changes the sound measurably and that no two presets render the same audio.
- **Audit follow-ups**: the shortcuts dialog now closes with Escape (it had no focus and only the
  × button worked). Every network request sends a User-Agent with the real program version instead
  of the hard-coded 0.6.
- **Spectrum without audio-thread load**: the FFT now runs on its own thread. The callback only
  copies into a small SPSC queue (8000 frames, drop instead of wait) – no DSP work in the
  real-time path, so weak hardware cannot underrun because of the visualizer.
- **Schema version instead of column probing**: `library_db.cpp` knows a schema version (now 5)
  and migrates through `PRAGMA user_version`. An up-to-date library is simply read at start.
  Track columns live in one catalogue (`kTrackFields`) that all SELECT lists are built from, so
  `trackFromRow` and the queries cannot drift apart.
- **Parser crash fixed**: nested smart-playlist rules had no depth limit – a damaged
  `rules_json` could overflow the stack. Parser, serialiser and SQL builder now stop at 32
  levels (`kMaxGroupDepth`).
- **No more UI stalls**: dropping unknown files reads tags on a worker (known files still come
  straight from the library) and requests are queued in order. Removing a library folder whose
  scan is running no longer waits for the directory walk; it stops the scan and cleans up after.
- **Calmer UI thread under load**: the engine command queue holds 256 entries instead of 64, and
  sending yields instead of sleeping.
- **Tidier controller**: playlists, smart playlists and the M3U/CUE import live in
  `player_playlists.cpp` (same class, own file), then `player_transport.cpp` (playback),
  `player_queue.cpp` (queue) and `player_settings.cpp` (settings, devices, ReplayGain, equalizer,
  crossfade) – `player_controller.cpp` drops from 1788 to 366 lines and now holds only
  construction, signals and library forwarding. Error texts moved to `engine_errors.*` (same translation context), all `QSettings` keys
  to `playback_settings.*`, and the library connection is `db_` instead of the misleading
  `playlistDb_`.
- **Assignable shortcuts**: new `Keymap` singleton persisted in `QSettings`; the shortcuts dialog
  (`?`) is reference and editor at once. A combination already in use moves to the new command,
  “Reset all” restores the defaults. Global shortcuts are off while capturing a key.
- **Clean typing detection**: global shortcuts pause via `instanceof TextInput/TextEdit`
  instead of a name comparison.
- **i18n**: catalogue rebuilt with `lupdate -no-obsolete` (9 stale entries removed), glued
  sentences replaced by full ones, plural forms added for albums/tracks, 589 strings, no open
  translations.
- **Tests and CI**: 115 test cases (new: schema migration, parser robustness with randomly
  damaged M3U/CUE/rule files, nesting limit, playback across preset switches, EQ persistence and
  the audibility of every preset). Time-based loops share one `waitUntil` helper.
  `tests/qml_smoke.sh` loads all eight pages offscreen and fails on QML errors; CI uses it.
- **Screenshots**: every page re-shot (German and English) from a fresh demo library with the
  current build; Radio and Podcasts show the empty starting state.

### 0.7.0
- **Library drill-down**: albums and artists open their exact track list in disc/track order with
  a header, play/shuffle/enqueue and a back chip. Root chips filter instead of deleting; the ×
  still removes a folder separately.
- **Multi-select**: checkbox mode with batch tags, batch rating, queue and playlist targets,
  “select all” and a properties dialog for technical data and listening stats.
- **Faster library**: FTS now indexes album artist and comment (migration to `user_version=4`);
  startup sync can run automatically (opt-out), and scans can be cancelled.
- **Online, but optional**: MusicBrainz + Cover Art Archive for metadata/artwork, lyrics from
  `.lrc`/`.txt` and LRCLIB with a synced line, Radio-Browser with favourites, iTunes podcast
  search with RSS subscriptions and ListenBrainz scrobbling with an optional token. Dedicated
  controllers keep network failures away from playback.
- **Streams and formats**: HTTP(S) streams with reconnect and a user agent, `.aif`, `.aiff`,
  `.wma`, `.ape`, `.mpc`, `.dsf`, `.dff`; CUE import as a playlist.
- **Playlists**: search the open playlist, duplicate and export as M3U8; M3U import creates a real
  playlist, with inline creation in the picker.
- **Desktop**: three themes (dark/light/contrast), UI scaling, sleep timer, tray menu with
  notifications, close-to-tray, single-instance file hand-off and restored window size/position.
- **Hardier playback**: periodic queue/position persistence against hard kills, stream enqueue,
  batch insertion and resilient network cancellation.
- **i18n/docs**: English catalogue grown to 578 strings, About, README, architecture and
  screenshots updated; new tests for drill-down, root filters, album-artist search and playlist
  search.

### 0.6.0
- **Non-blocking tags**: loading and writing go through a dedicated `TagEditor` in the thread
  pool; the dialog shows "Loading …" / "Saving … x/y" with per-file progress and per-file
  errors. Batch writes still update library, playlists, queue and the playing track without a
  rescan.
- **Stable error codes**: the engine reports `EngineError` (DecodeOpen, NoAudioStream,
  DeviceLost, …) plus a technical detail instead of finished German sentences; the controller
  translates them with `tr()`. Tag write errors are codes as well and therefore translatable.
- **Tidier core**: equal-power crossfade as a free function in `src/core/crossfade.*`
  (unit-tested), `FrameRing` span overloads, `writeTrackTags` returns `std::expected`, queue
  persistence in `session_state.*`.
- **Albums by album artist**: the album view groups by
  `COALESCE(NULLIF(album_artist,''), artist)`, so compilations stay one album and album
  artists are searchable.
- **Import preload fixed**: after a batch import the gapless follow-up track is scheduled
  again (the bulk insert used to skip it).
- **No stale UI**: if the engine does not confirm a load within 3 s, the optimistic state is
  cleared instead of freezing on a track that is not playing. "Show in folder" builds the URL
  in C++ (`QUrl::fromLocalFile`) and works with `#`, `?` and `%` in paths.
- **QML/a11y**: shared `AppButton` for dialogs and CTAs; `IconButton` is tabbable and reacts
  to Space/Enter; the slider supports arrow keys and the wheel. Missing colours became theme
  tokens (no hex literals left in components).
- **EQ race fixed**: ThreadSanitizer proved a data race between coefficient updates and the
  audio callback. The equalizer now uses a real triple buffer (private back/front slots,
  audio-private filter state); the thread-stress test is part of the suite.
- **i18n**: 369 strings, English catalogue complete, including the new engine/tag messages.
- **Build/CI**: `CADENCE_ENABLE_TSAN` and `CADENCE_ENABLE_LTO`, extra warnings (`-Wshadow`,
  `-Wdouble-promotion`, `-Wformat=2`, `-Wundef`), a TSan preset and CI job.
- New tests: crossfade mixer (equal power, chunking, clipping), WAV tag writing incl. cover,
  album grouping by album artist, `FrameRing` spans, EQ thread stress, session round-trip,
  engine error codes and the async TagEditor (95 tests).

### 0.5.0
- **Tag editing**: dialog for title, artist, album, album artist, genre, year, track #, disc,
  comment; replace or remove cover art (TagLib, cross-format)
- Batch-aware: mixed values show a placeholder and only changed fields are written;
  right-click → “Edit tags…”
- **Full directory watcher**: recursively watches every subfolder under library roots
  (debounce, 10 000-folder limit); newly created subfolders are added automatically
- Schema: `album_artist`, `track_num`, `disc_num`, `comment` with migration

### 0.4.0
- **Queue survives restarts**: queue, current track and position are stored in `QSettings` on
  exit and restored on start (`CADENCE_NO_QUEUE_RESTORE=1` opts out)
- **Search fixed**: the LIKE fallback used an invalid `ESCAPE` clause; filtered album/artist
  views and non-FTS search return hits again, wildcards stay literal
- **Large libraries**: albums and artists filter, count and page in SQL (`LIMIT/OFFSET`)
  instead of loading every row; `fetchMore()` for all views
- **Equalizer without waiting**: three coefficient banks, `publish()` no longer blocks the UI
  thread, and the filter state carries across bank switches
- **Crossfade**: `setNext` during a running fade no longer restarts the transition
- **Engine/decoder**: shorter command retry budget, bounded EAGAIN loop (no busy spin), binary
  search for segment lookup, device list no longer blocks on `ma_device_init`
- **UI**: waveform loads asynchronously without `waitForFinished()`, artwork is decoded scaled,
  QML split into dedicated components (library, playlists, smart rule row), search placeholder
  stays visible while focused
- **Hardening**: SQLite ≥ 3.35 enforced at startup, `removeMissing` checks its keep-list inserts,
  AppImage tools are SHA-256 verified, clang-tidy checks optional access and narrowing again
- **i18n**: `translations/cadence_en.ts` fully translated (299 strings) plus `lrelease` in the
  build; the translator loads on non-German locales
- New screenshots for German (`docs/screenshots/`) and English (`docs/screenshots/en/`) shot
  from a fresh demo library
- New tests: SQL paging/filtering, EQ bank switching, `removeMissing` sweep, `setNext` mid-fade

### 0.3.3
- Scanner no longer follows directory symlinks (no import loops)
- Failed playlist remove/move releases the SQLite savepoint
- Library folders whose path contains `%`, `#` or `?` can be removed again
- Device/flush errors no longer skip the track that is being loaded
- Opus R128 is converted by +5 dB onto the ReplayGain −18 LUFS reference
- Tests covering engine, library, queue, playlists, scanner and more core paths without a GUI

### 0.3.2
- Docs, About and architecture describe the actual Studio Dark look (amber/copper)
- Play counts reuse the open database connection instead of reopening it per track
- Removing the current queue row continues with the next track
- Artwork falls back to `cover.jpg` / `folder.png` / `front.webp` beside the file; cache keys include their mtime
- ReplayGain readout shows the gain actually applied after peak protection
- Smart-playlist editor: duration in minutes (still milliseconds internally); `mm:ss` accepted
- Library sorting also covers rating, play count and year
- Playlist tracks pick up rating and ReplayGain from the library
- Queue history is capped at 128 entries; waveform decode of the previous track is cancelled
- MPRIS mime types include Opus, M4A and WavPack; offscreen smoke test fails on crashes

### 0.3.1
- Smart-playlist editor: field/operator/sort combo selections now apply; values reset when the field type changes
- Removing a library root asks for confirmation instead of instantly dropping ratings and play counts
- Crossfade segment position accounts for frames still in the pending buffer (position is correct after a transition)
- Equalizer state is reset only while the device is stopped (no access to live filter state)
- File watchers for existing library roots are restored on startup
- Folders dropped onto the window are added to the library; only local files/folders are accepted
- M3U: `file://` URIs and case-insensitive schemes; atomic export via `QSaveFile`
- Cover cache respects modification time; scanner/import temp files are safe under parallel tests
- Hardened Opus R128, `in_last_days` overflow, non-finite ReplayGain values and JSON unicode
- Added equalizer and `hasHistory` regression tests

### 0.3.0
- Build repaired: duplicate QML property removed, missing QML types registered, `-Werror` warnings fixed
- Smart playlists: placeholder order fixed, invalid numbers no longer throw, LIKE wildcards match literally, old databases migrate their FTS column
- Crossfade no longer drops frames; ReplayGain reads Opus R128 tags correctly (Q7.8)
- Equalizer: data race between UI and audio callback removed (bank handshake, no lock in the callback)
- Device selection survives hotplug; lost engine commands and loads no longer freeze the UI
- Scanner aborts cleanly on transaction failures; shared cover/waveform caches avoid duplicate work
- MPRIS reports `CanGoNext`/`CanGoPrevious` correctly; full smart-playlist editor
- Docs, About and architecture updated to match the code

### 0.2.0
- ReplayGain (track/album + preamp, peak protection)
- 10-band equalizer with presets
- Smart playlists (rule engine + templates)
- Star ratings in library and now-playing
- Extended metadata (genre, year, bitrate, RG tags, play count)

## Roadmap

1. Windows SMTC and macOS MediaRemote, platform-specific CI jobs
2. Flatpak, AppStream metadata
3. Sample-accurate virtual tracks from CUE sheets

## License

Cadence is released under the **GNU General Public License v3.0**. The full text is in
[License.md](License.md).

## Author

**Henning Rhoden (Henne)** – idea, design and development.
