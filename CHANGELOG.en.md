# Changelog

[Deutsch](CHANGELOG.md) · **English**

All released versions of Cadence and their changes, newest first.

## 0.9.13
- **Maintenance release**: version number raised to 0.9.13; no functional changes compared to
  0.9.12.
- **Docs and tests**: screenshots show version number 0.9.13; test count remains 166.

## 0.9.12
- **Bug fixes**:
  - ListenBrainz: listens added while a flush request is in flight stay queued even when the
    queue limit evicted older entries.
  - Podcasts: episode and subscription URLs must be HTTP(S); invalid feed items and stored
    subscriptions are dropped.
  - Radio: favourites require a valid HTTP(S) stream URL; damaged entries are removed on load.
  - EQ: a newly saved custom preset is immediately persisted as the active preset, even without
    applying it afterwards.
  - Settings: NaN/infinity values from a damaged configuration fall back to safe defaults.
  - Cover download: covers are stored in the user cache and written atomically instead of using
    a predictable name in the shared temp directory.
  - Tag writing: symlinked files edit the target and keep the symlink in place.
  - Library watcher: removed roots are not re-watched after a background collection finishes.
- **Docs and tests**: test count in README and architecture corrected to 166; new tests for the
  queue acknowledgement, URL validation, preset persistence, non-finite settings and symlink tags.
  Screenshots show version number 0.9.12.

## 0.9.11
- **Interaction**:
  - Duplicates dialog: the entries are reachable with Tab; Up/Down moves to the next row,
    Space/Enter toggles the selection, Escape closes.
  - Device popup and playlist picker: the keyboard cursor starts on the first entry after
    opening, even while the opening animation is still running.
  - More dialogs: the EQ preset tiles and the “Inhalt der Warteschlange übernehmen” checkbox
    are reachable with Tab and react to Space/Enter. The tag editor focuses the title field
    once loaded; info, shortcuts and confirmation dialogs work with Tab and Escape.
- **Tests**: the QML smoke test is reliable under xcb: clicks and keys arrive late in the time
  window, mouse move, press and release are separate steps, and keys follow after the click.
  Two new interaction pairs cover the duplicates dialog (Tab+Space opens, Escape closes) and the
  device popup (click, then Down three times and Space change ReplayGain/Crossfade); the test
  reports “all 8 pages and 8 interactions ok”. One more pair checks the playlist picker with a
  generated test WAV, two seeded playlists and a database check (the track lands in the second
  playlist). The test prints the changed pixel count per pair. `CADENCE_SMOKE_CLICK` accepts
  several clicks (`x,y;x,y`) and right clicks (`x,y,right`); `CADENCE_SMOKE_KEYS` understands
  `Pause`; `CADENCE_SMOKE_SETTLE` extends the gap between the last input and the screenshot.
- **Docs**: all screenshots (German and English) and the 800-pixel thumbnails were recreated
  with a demo library and cover art.

## 0.9.10
- **Interaction**:
  - Keyboard: the new-rule button, the template tiles, the play pill, the AND/OR toggle and the
    sort direction toggle in Smart Playlists are reachable with Tab and react to Space and
    Enter. The library sort menu can be used with the arrow keys plus Enter/Space; so can the
    playlist picker and the device popup.
- **Bug fixes**:
  - Import: M3U/CUE and smart-playlist imports read with a fixed read limit instead of relying
    on `size()`. If an imported playlist already uses an existing name, it gets a suffix such
    as " (2)" instead of a duplicate name.
  - Smart playlists: limit (at most 1,000,000) and sort field (unknown becomes `title`) are
    now also checked when creating and editing by hand, not only on import.
- **Tests**: the QML smoke test sends key presses (`CADENCE_SMOKE_KEYS`) and checks that Tab
  and Space open the sort menu and the smart-playlist editor. The controller test covers the
  name suffix, the limit clamp and the read limit.

## 0.9.9
- **Interface**:
  - Radio and podcasts: search has its own wrapping row; the radio fields carry short labels.
    The favourites bar shows arrows when not all stations fit.
  - Library: the play button on album and artist cards starts the group. An equalizer or pause
    symbol marks the loaded album or artist. The cover grid uses larger cards without an empty
    right-hand column.
  - Queue: the header shows total and remaining duration. The current track stands out more
    (border, wider bar, stronger type, divider before the next tracks).
  - Player bar: thin dividers group playback, volume and extra controls; hit areas are larger,
    and the volume slider shows its percentage while dragging or hovering.
  - Settings: the section pills stay at the top while scrolling and mark the active section.
    Sliders show their end values; the About dialog scrolls when space is short so the close
    button stays visible.
  - Shared empty states for radio, podcasts, playlists and queue with icon, title, text and
    actions. The sidebar's collection actions expand and collapse via “Sammlung” by click or
    Space (collapsed by default). Empty lists read “No playlists” and “No smart playlists”
    instead of “0 …”.
  - Font sizes increased by 1 px; sidebar widened to 252 px.
  - Keyboard: custom controls (buttons, icon buttons, sort and focus surfaces) keep the Space
    key; the global play/pause shortcut no longer intercepts it. The focus order through the
    sidebar and empty-state actions was checked under Xvfb.
- **Improvements**:
  - Smart playlists: JSON import and export (single playlist from the context menu or all via
    “Export”), with validation and a 1 MiB limit. Name, rules, limit and sorting are kept;
    invalid entries are skipped.
  - Packaging: the AppImage script explicitly selects Qt 6 (`qmake6`, or `QMAKE=/path`) and
    runs the Qt plugin through `linuxdeploy --plugin qt`. A parallel Qt 5 installation can no
    longer pull Qt 5 libraries into the bundle, and the platform plugin (`libqxcb.so`) is
    included in the AppImage.
  - Tests: 162 cases including the queue's remaining duration and the smart-playlist JSON
    round trip; the QML smoke test covers all eight pages plus clicks on the collection header
    and empty-state actions. Screenshots show 0.9.9.

## 0.9.8
- **Bug fixes**:
  - MPRIS: the executable now registers the D-Bus interface too. `CADENCE_HAS_MPRIS` was
    missing there, so `org.mpris.MediaPlayer2.cadence` never appeared on the session bus and
    media keys did nothing. Library and executable now share the define and link `Qt6::DBus`.
  - Context menus: the overlay had no height of its own, so entries were drawn over the page
    without a background. The `contentItem` now takes the column height, making the
    background, click areas and window-edge clamping line up again.
  - Queue and playlists: drag handles lost the drag to the scrolling list (missing
    `preventStealing`); mouse reordering works again. `onPositionChanged` uses the declared
    `mouse` parameter, so the QML warning is gone.
  - ListenBrainz: token validation checks the `valid` field. An HTTP 200 answer with
    `{"valid": false}` now reports “Token ungültig” instead of wrongly saying “Token gültig”.
  - Player bar and device popup: the right-hand control group is wider (268 px, 224 px in
    narrow mode); lyrics, queue, level, mute, volume, EQ and device stay visible, and the
    device popup is no longer clipped at the window edge.
  - UI scaling: the sidebar grows with `Theme.scale`, so navigation and collection actions
    are no longer cut off at 135.6 %; elide protects the labels as well.
  - EQ: deleting the active custom preset clears `audio/eqPreset` through the scheduled
    settings save; after a restart no deleted preset is active any more.
  - Podcasts: search results now show artwork as a 52 px thumbnail (podcast icon as fallback)
    instead of empty cards.
- **Improvements**:
  - Tests: new cases for the ListenBrainz `valid` check and clearing `audio/eqPreset` on
    delete; 159 test cases in total. MPRIS was checked against a session bus, the UI fixes
    under Xvfb.
  - Docs: updated README, architecture, known limits, About (podcast artwork, scaled sidebar,
    D-Bus pill) and translation catalogue. All screenshots show 0.9.8.

## 0.9.7
- **Bug fixes**:
  - Radio: the genre search now sends tags in lower case to Radio-Browser. “Jazz” and
    “classical” return results again; before, the case-sensitive tag filter always returned 0.
  - Radio: a search starts from any single field (name, genre or country), not only from a
    name. The new country field understands German country names (e.g. “Deutschland”,
    “Österreich”, “Türkei”) and ISO codes; unknown names go to the API as `country`.
  - Radio: only `http(s)` stations are accepted now; if `url_resolved` is missing, `url` is
    used. URLs are trimmed and the scheme is lower-cased. Invalid JSON answers report
    “Invalid response from Radio-Browser” instead of “No stations found”.
  - Radio favourites: every chip has an “×” to remove it, and the bar scrolls horizontally
    instead of running out of the window with many favourites.
  - Radio: when a live stream drops, Cadence retries after 2 s up to 3 times (with a notice
    and counter) and then stops cleanly. A stable run of 10 s resets the retries. Before, the
    station stayed paused and silently opened a new connection.
  - Podcasts/radio: live streams no longer go into the podcast progress store, are not resumed
    and are not saved with the queue. Radio therefore opens no network connection on the next
    start. Podcast episodes keep their progress and resume behaviour.
- **Improvements**:
  - Radio-Browser: the search falls back to `all`, `de1` and `de2` when a host is unreachable;
    the single hard-coded server is gone. Response size stays bounded.
  - Tests: new cases for the search URL (lower-case genre, country mapping, ISO codes), host
    order, favourite removal and cap (200), and skipping live streams in the session; 157 test
    cases in total.
  - Docs: updated README, architecture, known limits, About feature list and translation
    catalogue. All screenshots (German/English, twelve views plus thumbnails) show 0.9.7 and
    the new radio page.

## 0.9.6
- **Bug fixes**:
  - Engine: events (errors, "queue ended") go through a short mutex-guarded deque instead of a
    fixed `ReaderWriterQueue`. The decode thread never waits on a full buffer and no event is
    lost. The `readerwriterqueue` dependency is removed.
  - Library: starting with `CADENCE_SCAN_ROOT` scans the folder only once. Previously the
    automatic rescan right after adding the root aborted the first scan.
  - MPRIS: cover cache and art files are bounded (128 entries, LRU); older files under `mpris/`
    are removed on startup.
  - Cover palette: errors in the background computation are logged instead of being swallowed
    silently.
  - UI: keyboard detection for text fields uses only `TextInput` and `TextEdit` instead of a
    `hasOwnProperty` hack on Qt internals.
- **Improvements**:
  - Library: `playLibraryRow`, `playLibraryFolder` and `enqueueAllLibrary` fetch the result on
    a dedicated database connection in the background; the UI no longer blocks. A new click
    while a query runs replaces the old request.
  - Tests: new cases for `PlaybackSettings` (round trip, clamping), `describeEngineError`,
    radio favourites (save/load), `LibraryModel::runQuery` against `allMatching`, and playing
    a library track after the background query.
  - Packaging: template `packaging/tool-sums.env.example`; `packaging/tool-sums.env` is in
    `.gitignore`.
  - Docs: removed `readerwriterqueue` from README, architecture and NOTICE; updated architecture,
    known limits, test count and the About feature list. All screenshots (German/English, twelve
    views each plus thumbnails) now show version 0.9.6; the album detail shows the real track
    list again instead of the album grid.

## 0.9.5
- **Bug fixes**:
  - Playlist: the search filter survives moving or removing tracks in the same playlist. It is
    only cleared when switching to a different playlist.
  - Tag editor: the destructor waits at most 10 s; after that a blocked write keeps running in
    the thread pool without touching the object (progress is posted through a guarded sink).
  - Cover palette: workers hand their result to the UI thread via `QFutureWatcher`; the
    `QPointer` race on shutdown is gone.
  - Podcasts: removed the duplicate `episodesChanged` after loading a feed.
- **Improvements**:
  - Queue: the periodic position save (every 10 s) only writes `queue/positionMs`. Queue JSON
    and settings are saved only when they actually changed.
  - Duplicate search: the database now loads only tracks that really are duplicates, in bounded
    chunks; grouping runs in two passes.
  - MPRIS: `Metadata` uses a stamped cover cache and writes the art file atomically only for a
    new cover version.
  - ListenBrainz: the QSettings fallback restricts the settings file to owner-only permissions
    (0600), and the settings page shows a notice when no keychain is available.
  - Spectrum: ring masks are dedicated sample constants with a `static_assert`; the nested
    `kInputMask * 2` logic is gone.
  - Docs: “lock-free engine” wording made precise (lock-free real-time path, commands briefly
    mutex-protected), limits and the 10 s timeout description match the code.

## 0.9.4
- **GUI polish**: shortcut, settings and dialog lists have visible scrollbars and jump links; the
  playlist picker opens at the clicked track, duplicate uses its own icon, small labels are easier
  to read and focus rings are consistent. Dialogs share spacing and radii; radio and podcasts have
  clear empty states with actions, including a feed URL dialog. “Up next” links directly to the
  full queue, and the player bar fits narrow windows.
- **Popups & context menus**: context-menu entries no longer trigger an action on the row below.
  The context menu, playlist picker, sort menu and device popup are modal, close with Escape and
  block clicks on the page behind them. The playlist picker closes before adding and avoids a
  `ReferenceError` when the playlist list refreshes. Dialog buttons likewise no longer trigger
  clicks on tracks underneath.
- **Library & tag editor**: QML warnings about undefined owner lists in track, folder, playlist
  and group delegates and about implicit signal parameters in the tag editor are gone. The folder
  view now shows the correct folder and track counts inside subfolders.
- **Screenshot hook**: `CADENCE_START_PAGE=0` is respected even when another page is stored.
- **Documentation**: all screenshots (German/English) and thumbnails were recreated with a new
  synthetic demo library.

## 0.9.3
- **Stability & data integrity**: crossfade open failures are consumed cleanly, decoders handle
  more than 8 channels and recover after seek errors, and device callbacks use atomic shared
  pointers. The library checks the actual changed-row count on update/delete, groups duplicates
  exactly and case-insensitively in C++, matches folder prefixes exactly and drops temporary
  tables even on errors.
- **Metadata & parsing**: ReplayGain/R128 tags are parsed more robustly, property fallbacks and
  cover stamps are case-insensitive, M3U accepts URIs without a length limit and rejects empty
  targets and NUL; smart-playlist names replace broken surrogates and reject NUL.
- **Playback**: a track is counted as played at most once per start; queue switches finalize the
  current track first. Folders play as a whole subtree. Ratings refresh even without a DB change,
  and the output device selection survives restarts (with a notice when the device is missing).
- **Library & playlists**: the watcher tracks new subfolders recursively, root removals are
  queued, and scans continue afterwards. Playlists keep the exact duplicate entry when playing;
  filters reset on playlist switches and tag updates refresh cover and duration. Imports are
  limited to 8 MB.
- **Online & integrations**: MusicBrainz queries are assembled correctly with Lucene escaping,
  release IDs validated and covers written atomically; the cover cache strips the cache-buster
  before percent-decoding. Podcast failures/progress, radio favourites (max. 200), ListenBrainz
  pending retries and MPRIS (`mpris:artUrl`, µs→ms, clean unregistration) are fixed. Single
  instance uses a lock file and waits reliably for the primary server (Base64 protocol, proper
  URL/path detection).
- **UI & accessibility**: modal dialogs disable global shortcuts; the window also restores on
  negative monitor coordinates. Keyboard support for chips, context menus, sorting, the play
  button, sliders and navigation; focusable icon buttons are disabled correctly. Tag-editor and
  online-dialog fields keep their bindings, status colours separate errors from progress, empty
  playlist selections show hints, and radio/podcast chips fit their text.
- **Documentation & version**: version 0.9.3, updated README, architecture docs, security policy,
  changelog and About features.

## 0.9.2
- **Quit on close**: closing the window now ends the process even when the tray icon is visible.
  Qt 6 holds a `QEventLoopLocker` for the tray registration that blocks the automatic quit after
  the last window; without “close to tray”, `Main.qml` therefore calls `Qt.quit()` explicitly.
- **Custom equalizer presets**: the current curve can be saved under a name in the EQ dialog,
  applied again and deleted; the list lives in `QSettings` (`eq/customPresets`). Built-in presets
  stay unchanged and protected.
- **Waveform cache on disk**: `computeWaveform()` also stores peaks in the cache directory
  (`waveforms/*.wfp`) and reads them back after a restart; files are written atomically and
  discarded when damaged.
- **Podcast progress**: every episode remembers its position and “heard” state (keyed by URL,
  max. 500 entries). Playing resumes where the listener stopped; hearing 95 % marks it done; the
  podcast view shows progress, “Resume at” and a toggle.
- **Folder view**: fourth library view with subfolders, covers and the tracks of the open folder;
  “Play folder” and the queue take the whole subtree.
- **Duplicate finder**: a dialog groups tracks with the same title and artist and removes selected
  entries from the library without touching any files.
- **Tests**: new cases for folder queries and model, duplicates, podcast duration/progress, custom
  EQ presets and the waveform cache; now 142.
- **Crossfade lookahead**: the last frames of the current track are held back until its decoder
  really reports EOF. The fade is anchored to the audible end instead of the container duration,
  so no tail frames are lost with missing or wrong length headers.
- **Non-blocking engine commands**: `AudioEngine::send()` pushes commands into a mutex-guarded
  `std::deque` and wakes the decode thread instead of polling for up to ~3 ms on the UI thread.
- **Library watcher extracted**: the new testable `LibraryWatcher` owns recursive directory
  collection, the 10,000-folder cap, debouncing and mapping changes to the nearest root, making
  `LibraryModel` smaller. `PlayerController` is split further by topic (`player_library.cpp`).
- **CI compatibility**: DSD tags (DSF/DFF) are guarded with `__has_include`; Ubuntu 24.04 ships
  TagLib 1.13 without `dsdifffile.h`, the other formats still build there. Two new tests
  (watcher, crossfade), now 135. The QML smoke test falls back to `/usr/bin/python3` when the
  default `python3` lacks Pillow. The TSan job covers the Qt-free core again
  (`CADENCE_BUILD_APP=OFF`) because Qt's own thread pools and `QNetworkAccessManager` report
  races inside uninstrumented Qt libraries under TSan; the app layer runs under ASan/UBSan.

## 0.9.1
- **Safe tag writing**: `writeTrackTags` copies the file to a temporary sibling in the same folder,
  writes the tags there and renames it over the original atomically. A crash, power loss or full
  disk while TagLib writes leaves the original file intact. New error code `TempFailed` when the
  copy cannot be created.
- **Offline scrobbles**: failed ListenBrainz listens are stored with their original timestamp in
  `QSettings` (max. 100, oldest dropped first) and resent later as an `imported` batch – on start,
  when enabling or setting the token, after the next successful scrobble and via a 10-minute
  timer. The status shows how many listens are queued.
- **Network limits**: responses from MusicBrainz, LRCLIB, Radio-Browser, podcast search, podcast
  feeds and cover downloads are read with size caps (`src/app/net_util.*`); oversized responses
  show a message instead of using memory. Local lyrics files are capped too.
- **Decoder timeout for local files too**: the FFmpeg interrupt callback now applies to every
  file (15 s per open/read), so a hung FUSE/SMB mount cannot block the decode thread forever.
- **Equalizer and level**: toggling the EQ resets the filter state on the audio thread (no click);
  the level meter measures the actually audible, clamped signal.
- **Smart playlists**: an invalid rule no longer zeroes the whole query, only its own branch;
  `peekKey` understands JSON escapes including `\uXXXX`.
- **MPRIS**: `xesam:url` returns the http(s) address for streams, `OpenUri` plays http/https URLs
  as a stream, and `SupportedUriSchemes` lists `file`, `http` and `https`.
- **Podcasts**: HTML stripping respects quotes inside attributes (`<a title="a > b">`).
- **QML**: queue and playlist dragging auto-scrolls when the pointer is near the top or bottom
  edge.
- **Tests and CI**: the AIFF tag test uses its own subfolder (a `cover.png` from another test had
  turned it red) and checks that no temporary file is left behind. New tests for `readBounded`,
  the scrobbler queue and smart-playlist rules (133 test cases). ASan/UBSan now builds with
  `CADENCE_BUILD_APP=ON` and `CADENCE_ENABLE_TEST_HOOKS=ON`, so the app layer is covered; TSan
  stays limited to the Qt-free core.
- **Docs and About**: README, README.en, ARCHITECTURE and the About dialog describe atomic tag
  writing, offline scrobbles, size limits and the remaining wait limits; the English catalogue
  was updated.

## 0.9.0
- **Stability and data**: the controller now shares the library's UI database connection
  (`LibraryModel::db()`) instead of opening a second one on the same file; duplicate rating and
  tag writes are gone. A restored paused track no longer accidentally starts the next track when
  its file is missing. Device hotplug (`DeviceManager`) and the sleep timer (`SleepTimer`) are
  separate classes with clear signals.
- **ListenBrainz**: `duration_ms` is now sent in `additional_info`. The token lives in the
  system keychain (QtKeychain, service “Cadence”); a legacy plaintext token in `QSettings` is
  migrated on start, and the old fallback applies when no keychain service is available.
- **Music metadata**: MusicBrainz searches escape `\` and `"` in Lucene queries so titles like
  `Say "Hello"` no longer come back empty. Temporary cover files are cleaned up on replacement
  and on exit.
- **Podcasts**: the RSS/Atom parser handles nested HTML in descriptions, named and numeric
  entities (`&#39;`, `&#x26;`), and Atom feeds with `<entry>`, `<link href>` and
  `<published>/<updated>/<summary>`. Feed URLs are restricted to `http`/`https`.
- **Calmer UI thread**: the recursive folder watcher collects directories off the UI thread and
  adds paths in chunks on the UI thread. The cover palette is computed asynchronously
  (`Palette.revision`) and no longer blocks the now-playing page.
- **Smaller fixes**: playlist export encodes path segments correctly and replaces `/` and `\` in
  the name. The tray menu has an owner and is released on exit. Test and screenshot hooks are
  compiled in only with `CADENCE_ENABLE_TEST_HOOKS=ON`. The feature list in the About dialog
  comes from `PlayerController::features()`.
- **Tests and CI**: new tests for the scrobbler payload, MusicBrainz escaping and the podcast
  parser (RSS/Atom); flaky `waitMs` spots in the controller test now wait for state. `tests/qml_
  smoke.sh` checks screenshot content and that pages differ. CI installs `libsecret-1-dev` and
  `python3-pil` and builds with `CADENCE_ENABLE_TEST_HOOKS=ON`.
- **Docs and translations**: README, README.en, ARCHITECTURE and NOTICE describe QtKeychain, the
  build option and the hooks; the English catalogue was updated.

## 0.8.0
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
  sentences replaced by full ones, plural forms added for albums/tracks,   629 strings, no open
  translations.
- **Tests and CI**: 116 test cases (new: schema migration, parser robustness with randomly
  damaged M3U/CUE/rule files, nesting limit, playback across preset switches, EQ persistence and
  the audibility of every preset). Time-based loops share one `waitUntil` helper.
  `tests/qml_smoke.sh` loads all eight pages offscreen and fails on QML errors; CI uses it.
- **Screenshots**: every page re-shot (German and English) from a fresh demo library with the
  current build; Radio and Podcasts show the empty starting state.

## 0.7.0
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

## 0.6.0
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

## 0.5.0
- **Tag editing**: dialog for title, artist, album, album artist, genre, year, track #, disc,
  comment; replace or remove cover art (TagLib, cross-format)
- Batch-aware: mixed values show a placeholder and only changed fields are written;
  right-click → “Edit tags…”
- **Full directory watcher**: recursively watches every subfolder under library roots
  (debounce, 10 000-folder limit); newly created subfolders are added automatically
- Schema: `album_artist`, `track_num`, `disc_num`, `comment` with migration

## 0.4.0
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

## 0.3.3
- Scanner no longer follows directory symlinks (no import loops)
- Failed playlist remove/move releases the SQLite savepoint
- Library folders whose path contains `%`, `#` or `?` can be removed again
- Device/flush errors no longer skip the track that is being loaded
- Opus R128 is converted by +5 dB onto the ReplayGain −18 LUFS reference
- Tests covering engine, library, queue, playlists, scanner and more core paths without a GUI

## 0.3.2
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

## 0.3.1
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

## 0.3.0
- Build repaired: duplicate QML property removed, missing QML types registered, `-Werror` warnings fixed
- Smart playlists: placeholder order fixed, invalid numbers no longer throw, LIKE wildcards match literally, old databases migrate their FTS column
- Crossfade no longer drops frames; ReplayGain reads Opus R128 tags correctly (Q7.8)
- Equalizer: data race between UI and audio callback removed (bank handshake, no lock in the callback)
- Device selection survives hotplug; lost engine commands and loads no longer freeze the UI
- Scanner aborts cleanly on transaction failures; shared cover/waveform caches avoid duplicate work
- MPRIS reports `CanGoNext`/`CanGoPrevious` correctly; full smart-playlist editor
- Docs, About and architecture updated to match the code

## 0.2.0
- ReplayGain (track/album + preamp, peak protection)
- 10-band equalizer with presets
- Smart playlists (rule engine + templates)
- Star ratings in library and now-playing
- Extended metadata (genre, year, bitrate, RG tags, play count)
