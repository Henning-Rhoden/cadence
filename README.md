# Cadence

**Deutsch** · [English](README.en.md)

Ein moderner, ruhiger Musikplayer für den Linux-Desktop. Cadence verbindet eine eigene
lock-freie Audio-Engine mit einer schnellen lokalen Bibliothek, echter Wellenform und einer
aufgeräumten Oberfläche im **Studio-Dark**-Look – dazu Lyrics, Internetradio, Podcasts und
optionale Online-Metadaten, ohne die lokale Bibliothek aus der Hand zu geben.

Von **Henning Rhoden (Henne)** – Design & Entwicklung.

![Wiedergabe](docs/screenshots/now-playing.png)

Die englische Fassung nutzt die englischen Screenshots unter `docs/screenshots/en/`.

## Was Cadence ausmacht

- **Gapless-Engine**: Der nächste Titel wird im selben Audiostrom vorbereitet – ohne Lücke,
  ohne Aussetzer, sample-genau.
- **Echte Wellenform**: Aus der Datei dekodierte Peaks statt Zufallsbalken. Klick oder Zug
  spult direkt an die gewünschte Stelle.
- **Schnelle Bibliothek**: SQLite mit FTS5, Suche über Titel, Künstler und Album, Ansichten
  für Titel, Alben und Künstler, Sortierung nach Titel, Künstler, Album, Dauer,
  Hinzufügedatum, Bewertung, Wiedergaben oder Jahr, Pagination und Hintergrund-Scan.
- **Playlists, die bleiben**: Anlegen, umbenennen, duplizieren, löschen, per Griff umsortieren,
  Queue übernehmen, M3U/M3U8 und CUE importieren, als M3U8 exportieren und in der Playlist
  suchen.
- **Bibliothek mit Tiefe**: Alben und Künstler öffnen ihre exakte Trackliste in Disc-/Track-
  Reihenfolge; Root-Chips filtern die Ansicht, Mehrfachauswahl erlaubt Batch-Tags, Queue und
  Playlist-Ziele, und „Eigenschaften“ zeigt Format, Bitrate, Pfad und Hörstatistik.
- **Mehr als lokale Dateien**: Internetradio aus dem Radio-Browser-Verzeichnis mit Favoriten,
  Podcast-Suche über iTunes plus RSS-Folgen, Lyrics aus `.lrc`/`.txt` oder LRCLIB und
  MusicBrainz/Cover Art Archive für Metadaten und Cover.
- **Dein Desktop**: drei Themes (Dunkel, Hell, Kontrast), skalierbare Schrift, frei belegbare
  Tastenkürzel, Sleep-Timer, Tray-Menü mit Benachrichtigungen, eine einzige Instanz für alle
  Dateiübergaben und wiederhergestellte Fenstergröße/-position.
- **Weiter, wo du aufgehört hast**: Warteschlange, aktueller Titel und Position werden beim
  Beenden gesichert und beim nächsten Start wiederhergestellt. `CADENCE_NO_QUEUE_RESTORE=1`
  schaltet das ab.
- **Alles im Blick**: Die Wiedergabeseite zeigt die nächsten Titel als eigene Spalte; Queue
  und Playlists lassen sich per Drag am Griff neu ordnen, Listen reagieren auf die Tastatur.
- **Studio Dark**: Warmes Schwarzbraun, Pergament-Text, Amber/Kupfer-Akzente, maskierte Cover,
  weiche Schatten und ruhige Typografie – alle Tokens zentral in `qml/Theme.qml`.
- **Lokal und offen**: Keine Konten, kein Tracking, keine Cloud. GPL-3.0.

## Einblick

### Wiedergabe

![Wiedergabe](docs/screenshots/now-playing.png)

### Warteschlange

![Warteschlange](docs/screenshots/queue.png)

### Bibliothek – Titel

![Bibliothek, Titelansicht](docs/screenshots/library.png)

### Bibliothek – Alben

![Bibliothek, Albenansicht](docs/screenshots/albums.png)

### Bibliothek – Künstler

![Bibliothek, Künstleransicht](docs/screenshots/artists.png)

### Album-Detail

![Album-Detail](docs/screenshots/album-detail.png)

### Playlists

![Playlists](docs/screenshots/playlists.png)

### Radio

![Radio](docs/screenshots/radio.png)

### Podcasts

![Podcasts](docs/screenshots/podcasts.png)

### Einstellungen

![Einstellungen](docs/screenshots/settings.png)

### Über Cadence

![Über Cadence](docs/screenshots/about.png)

### Leere Bibliothek

![Leere Bibliothek](docs/screenshots/empty.png)

> Die Screenshots zeigen eine Demo-Bibliothek mit eigens erzeugten Covern. Die Bilder sind
> nicht Teil der Anwendung.

## Funktionen

| Bereich | Umfang |
|---|---|
| Wiedergabe | Play, Pause, Stop, sample-genauer Seek, perzeptuelle Lautstärke, Mute, ReplayGain, 10-Band-EQ (Umschalten ohne Aussetzer), Crossfade (Equal-Power, bis 6 s), Sleep-Timer |
| Formate | MP3, FLAC, WAV, AAC, OGG/Opus, M4A, WavPack, AIFF, WMA, APE, Musepack, DSF/DFF (FFmpeg); HTTP(S)-Streams |
| Gapless | Look-ahead im Ringpuffer, Übergang ohne Lücke |
| Ausgabe | Gerätewahl, Hotplug, Wiederherstellung nach Geräteverlust, Pegelanzeige |
| Warteschlange | Shuffle ohne Wiederholung, Repeat aus/alle/eins, Verlauf, Drag-Umsortieren, Leeren mit Rückfrage, Wiederherstellung nach Neustart |
| Bibliothek | FTS5-Suche (inkl. Genre, Albuminterpret und Kommentar), Alben/Künstler mit Drilldown, Root-Filter, Mehrfachauswahl, Batch-Tags/-Rating, Eigenschaften, Sortiermenü (Titel, Künstler, Album, Dauer, Hinzugefügt, Bewertung, Wiedergaben, Jahr), Watcher, Scan-Fortschritt/-Abbruch, Cleanup, Pagination in SQL |
| Playlists | Anlegen, Umbenennen, Duplizieren, Löschen, Drag-Umsortieren, Tracks hinzufügen/entfernen, Suche, M3U/M3U8- und CUE-Import, M3U8-Export |
| Smart Playlists | Regel-Engine (verschachtelte AND/OR-Gruppen), Vorlagen, vollständiger Regel-Editor, Limit und Sortierung, Live-Auswertung |
| Up next | Spalte mit den nächsten drei Titeln, direkter Sprung in die Queue |
| Visualisierung | Live-Spektrum aus dem Audio-Callback: 32 logarithmische Bänder, Krone aus Balken um das Cover, Ambient-Farben aus der Cover-Palette |
| Online | MusicBrainz-Suche + Cover Art Archive, Lyrics lokal und via LRCLIB, Radio-Browser mit Favoriten, iTunes-Podcastsuche + RSS-Abos, optionales ListenBrainz-Scrobbling |
| Import/Export | M3U/M3U8- und CUE-Import, Playlist- und Queue-Export als M3U8 |
| Integration | MPRIS, Media-Tasten, Sperrbildschirm, `playerctl`, Tray mit Benachrichtigungen, Single-Instance-Dateiübergabe |
| Metadaten | TagLib lesen **und schreiben** (im Hintergrund-Thread mit Fortschritt, die UI bleibt bedienbar); Genre, Jahr, Track/Disc, Kommentar, Albuminterpret; ReplayGain-Tags; Cover ersetzen/entfernen; Cover aus ID3v2, FLAC, MP4, OGG/Opus, WAV und Ordnerdateien; Online-Vorschläge |
| Oberfläche | Studio-Dark-Theme plus Hell/Kontrast, UI-Skalierung, zentrale Farb-Tokens, maskierte Cover, Wellenform mit Zeitvorschau, Animationen, Kontextmenüs (Rechtsklick), frei belegbare Tastenkürzel, Tastaturfokus inkl. Space/Enter, A11y-Rollen/Namen, vollständiger englischer Katalog |
| Packaging | Desktop-Datei, Icon, CMake-Install, AppImage-Skript, Qt-Bundle-Option |

## Bedienung

| Taste | Aktion | Taste | Aktion |
|---|---|---|---|
| `Space` | Play/Pause | `←` / `→` | ±5 Sekunden |
| `N` / `P` | Nächster / Vorheriger | `↑` / `↓` | Lautstärke |
| `S` / `R` | Shuffle / Repeat | `M` | Stumm |
| `Ctrl+O` | Dateien öffnen | `Ctrl+F` | Bibliothek durchsuchen |
| `Ctrl+Shift+R` | Bibliothek neu einlesen | `F1` | Über Cadence |
| `1`–`8` | Wiedergabe / Warteschlange / Bibliothek / Playlists / Smart Playlists / Radio / Podcasts / Einstellungen | `?` | Tastenkürzel |

Alle Tasten sind frei belegbar: Im Dialog „Tastenkürzel“ (`?`) genügt ein Klick auf die Taste,
danach drückst du die neue Kombination. `Esc` bricht ab, „Alle zurücksetzen“ stellt die
Standards wieder her. Eine Kombination, die schon vergeben ist, wandert zum neuen Befehl; die
Belegung wird in `QSettings` gespeichert und überlebt den Neustart.
| `↑` / `↓` | Liste: Auswahl | | |
| `Enter` | Auswahl abspielen | `Esc` | Suche leeren / Fokus zurück |

Dateien und Ordner lassen sich per Drag & Drop auf das Fenster ziehen (Ordner werden eingelesen).
Doppelklick in Bibliothek, Queue
oder Playlist startet einen Titel; `Enter` spielt die per Tastatur gewählte Zeile. Ein Rechtsklick
auf Titel, Alben, Künstler, Queue-Zeilen, Playlists oder Smart-Playlist-Zeilen öffnet ein
Kontextmenü mit Abspielen, Queue/Playlist-Zielen, Bewertung, Umbenennen/Löschen und
„Im Ordner zeigen“. Am Griff
lassen sich Queue- und Playlist-Titel ziehen. Das Sortiermenü neben der Suche ordnet die
Bibliothek nach Titel, Künstler, Album, Dauer, zuletzt hinzugefügt, Bewertung, Wiedergaben oder
Jahr – auf- oder absteigend, gespeichert über Neustarts. Ein Klick auf ein Album oder einen Künstler öffnet dessen exakte Titel;
der Chip links neben der Ansichtswahl führt zurück. Root-Chips filtern auf einen Ordner (das ×
entfernt ihn), die Checkbox startet die Mehrfachauswahl mit Batch-Aktionen, und der
Kontextmenüpunkt „Eigenschaften“ zeigt technische Daten und Hörstatistik. Beim Überfahren der
Wellenform zeigt eine kleine Einblendung die Zielzeit. Die Warteschlange wird erst nach einer
Rückfrage geleert, und in der schmalen Sidebar erklären Tooltips die Icons. Cover werden
asynchron geladen, auf Plausibilität geprüft und gecacht.

Radio und Podcasts liegen unter eigenen Seiten in der Sidebar (Tasten `6` und `7`). Radio sendet
direkt aus dem Verzeichnis, Favoriten bleiben lokal gespeichert; Podcast-Abos werden als RSS-URLs
in den Einstellungen gehalten. Die Lyrics-Schaltfläche in der Player-Leiste öffnet den
Lyrics-Dialog und markiert bei zeitgesteuerten `.lrc`- oder LRCLIB-Texten die aktuelle Zeile.
Online-Funktionen sind optional und blockieren die lokale Wiedergabe nie.

## Technik

- **C++23**, Qt **6.8** (QML/Quick, QuickControls2, Concurrent, Network, Widgets, DBus)
- **FFmpeg** für Decoding und Wellenform, **TagLib** für Metadaten
- **SQLite ≥ 3.35** mit FTS5, WAL und einer Verbindung pro Thread (die Version wird beim
  Öffnen geprüft, weil die Bibliothek `INSERT … RETURNING` nutzt)
- **miniaudio** für die Ausgabe, **readerwriterqueue** für die UI→Engine-Kommandos
- **Übersetzungen** über Qt Linguist: `translations/cadence_en.ts` als Katalog, `lrelease`
  läuft im Build, die Quelltexte sind deutsch
- Eigene **SPSC-Ring-Engine** mit Segment-Tabelle, Flush-Protokoll und Fade-in
- Tests mit **Catch2**, CI mit `-Werror`, ASan/UBSan **und ThreadSanitizer**, clang-format und clang-tidy

Mehr zur Architektur: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Bauen

Voraussetzungen: CMake ≥ 3.28, Ninja, GCC ≥ 13 oder Clang ≥ 17, Qt 6.8 inklusive
Quick, QuickControls2, Concurrent und DBus sowie die Entwicklungspakete von FFmpeg, TagLib
und **SQLite ≥ 3.35** (ältere Versionen werden beim Start abgelehnt).

```bash
# Debian/Ubuntu – Qt 6.8 z. B. über den Qt Online Installer oder aqtinstall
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

Alternativ mit Presets:

```bash
cmake --preset release
cmake --build --preset release
```

`dev` aktiviert Debug und ASan/UBSan, `tsan` baut für den ThreadSanitizer, `vcpkg` nutzt den
vcpkg-Toolchain (Qt kommt weiterhin vom System bzw. aus `CMAKE_PREFIX_PATH`). miniaudio, readerwriterqueue und Catch2 werden
per `FetchContent` auf feste Commits gepinnt; FFmpeg, TagLib und SQLite kommen aus dem System.

### Build-Optionen

| Option | Default | Zweck |
|---|---|---|
| `CADENCE_BUILD_APP` | `ON` | Qt-App bauen |
| `CADENCE_BUILD_TESTS` | `ON` | Catch2-Tests bauen |
| `CADENCE_ENABLE_MPRIS` | `ON` | D-Bus/MPRIS unter Linux |
| `CADENCE_ENABLE_HARDENING` | `ON` | FORTIFY, Stack-Protector, PIE/RELRO |
| `CADENCE_ENABLE_SANITIZERS` | `OFF` | ASan + UBSan |
| `CADENCE_ENABLE_TSAN` | `OFF` | ThreadSanitizer, benötigt Clang (nicht mit ASan kombinieren) |
| `CADENCE_ENABLE_LTO` | `OFF` | Link-Time-Optimization, falls der Toolchain sie unterstützt |
| `CADENCE_BUNDLE_QT` | `OFF` | Qt-Runtime und QML-Plugins beim Install mitkopieren |
| `CADENCE_WARNINGS_AS_ERRORS` | `OFF` | Warnungen als Fehler behandeln |

## Installieren und paketieren

```bash
DESTDIR=/tmp/cadence-root cmake --install build/release --prefix /usr
packaging/build-appimage.sh
```

Für ein vollständig gebündeltes Verzeichnis (offizielles Qt statt Distro-Qt)
`-DCADENCE_BUNDLE_QT=ON` setzen. Distro-Pakete lassen die Option aus und hängen an System-Qt.
Das AppImage-Skript nutzt `linuxdeploy` und das Qt-Plugin.

Die beiden `linuxdeploy`-Werkzeuge landen im fertigen AppImage, deshalb prüft das Skript ihren
SHA-256 und bricht bei Abweichung ab. Die Summen kommen aus der Umgebung oder aus
`packaging/tool-sums.env`:

```bash
LINUXDEPLOY_SHA256=<summe> LINUXDEPLOY_PLUGIN_QT_SHA256=<summe> packaging/build-appimage.sh
```

Ohne Summen bricht das Skript ab; `CADENCE_ALLOW_UNVERIFIED_TOOLS=1` überspringt die Prüfung
mit Warnung. `LINUXDEPLOY_TAG` / `LINUXDEPLOY_PLUGIN_QT_TAG` pinnen die Release-Tags.

## Projektstruktur

```
src/core/   Qt-freie Engine: AudioEngine, DeviceOutput, Decoder, FrameRing,
            Crossfade-Mixer, SegmentTable, Waveform, Metadaten, SQLite, M3U, CUE, Logging
src/app/    Qt-Schicht: PlayerController (QML-Singleton „Player“) mit player_playlists.cpp
            (Playlists, Smart Rules, M3U/CUE), Modelle, TagEditor (asynchron), SessionState,
            QueueNavigator, CoverProvider, WaveformItem, MPRIS, LyricsController,
            OnlineMetadata, Scrobbler, RadioController, PodcastController, TrayController,
            EngineErrors (Fehlertexte), PlaybackSettings (QSettings-Schlüssel)
qml/        Theme.qml, Keymap.qml (Tastenkürzel), UiState.qml, Main.qml und Komponenten
            (AppHeader, Sidebar, PlayerBar, NowPlaying, Queue, Library, Playlists,
            ShortcutsDialog, Radio, Podcasts, Settings, About …)
resources/  SVG-Icons
tests/      Catch2-Tests für Ring, Decoder, M3U, CUE, SQLite/FTS/Paging, Schema-
            Migration, Alben-Gruppierung, Tag-Schreiben inkl. Cover, Cover, Smart Rules
            (inkl. Verschachtelungsgrenze), Parser-Robustheit, EQ (inkl. Thread-Stress),
            Crossfade-Mixer, Queue-Persistenz, TagEditor und Navigation.
            `tests/qml_smoke.sh` lädt alle acht Seiten offscreen und bricht bei QML-Fehlern ab.
translations/ .ts-Katalog (Quellsprache Deutsch) für Qt Linguist
docs/       Architektur und Screenshots
packaging/  Desktop-Datei und AppImage-Skript
```

## Tests und Smoke-Checks

```bash
ctest --test-dir build/release --output-on-failure

cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DCADENCE_BUILD_APP=OFF -DCADENCE_ENABLE_SANITIZERS=ON
cmake --build build/asan && ctest --test-dir build/asan

# ThreadSanitizer (deckt den EQ-Bankwechsel und die Engine-Queues ab)
cmake --preset tsan && cmake --build --preset tsan && ctest --test-dir build/tsan
```

Die Oberfläche lässt sich ohne Display laden:

```bash
XDG_DATA_HOME=/tmp/cadence-data XDG_CONFIG_HOME=/tmp/cadence-config \
CADENCE_START_PAGE=2 QT_QPA_PLATFORM=offscreen \
./build/release/src/app/cadence
```

Alle acht Seiten inklusive QML-Fehlerprüfung:

```bash
tests/qml_smoke.sh build/release/src/app/cadence
```

Smoke-/Doku-Hooks: `CADENCE_START_PAGE` (0–7), `CADENCE_LIBRARY_VIEW` (0–2),
`CADENCE_OPEN_PLAYLIST`, `CADENCE_SCAN_ROOT`, `CADENCE_SHOW_ABOUT`, `CADENCE_SHOW_SHORTCUTS`,
`CADENCE_SCREENSHOT`, `CADENCE_SCREENSHOT_DELAY`, `CADENCE_DEBUG`, `CADENCE_THEME` (0–2),
`CADENCE_UI_SCALE`.
`CADENCE_NO_QUEUE_RESTORE=1` startet mit leerer Warteschlange, `CADENCE_NO_AUTO_SCAN=1`
überspringt den Start-Abgleich (für reproduzierbare Läufe).

## Bewusste Grenzen

- Die Screenshots wurden unter Xvfb aufgenommen; ein letzter Blick auf einem echten Display
  mit Hardware-Rendering bleibt sinnvoll.
- Gapless bei MP3 hängt von Encoder-Delay-Metadaten (LAME/Xing) ab.
- Der Datei-Watcher überwacht rekursiv alle Unterordner (Limit 10 000). Sehr tiefe Bäume
  jenseits des Limits werden beim nächsten manuellen Scan erfasst.
- Radio, Podcasts, Lyrics und Online-Metadaten brauchen Internet; ohne Verbindung bleiben die
  lokalen Funktionen vollständig nutzbar. ListenBrainz ist nur mit eigenem Token aktiv.
- CUE wird als Playlist mit Verweisen auf die referenzierten Albumdateien importiert, nicht in
  sample-genaue virtuelle Einzeltitel zerlegt. Formate wie WMA, APE oder DSD hängen von den
  FFmpeg-Codecs der Installation ab.
- Übersetzt ist bisher nur Englisch (`translations/cadence_en.ts`); andere Sprachen fallen
  auf die deutsche Quellsprache zurück. Neue Kataloge lassen sich mit `lupdate` anlegen.
- Alben- und Künstleransicht laden seitenweise nach; sehr große Sammlungen profitieren,
  brauchen aber für den ersten Voll-Durchlauf weiterhin einen vollständigen Scan.
- Windows-/macOS-System-Controls (SMTC, MediaRemote) stehen auf der Roadmap.


## Changelog

### 0.8.0
- **Hörbare Equalizer-Presets**: Einige Kurven lagen nur 1–2 dB neben „Flat“ (Jazz, Classical) und
  klangen, als wäre nichts passiert. Alle Presets sind jetzt deutlich abgestimmt, der Preamp gibt
  den Headroom der Anhebungen zurück, „Pop“ ist neu. Das gerade aktive Preset ist im Dialog
  markiert; ein eigener Test prüft, dass jedes Preset den Klang messbar ändert und kein zweites
  Preset dasselbe Ergebnis liefert.
- **Audit-Nachbesserungen**: Der Tastenkürzel-Dialog schließt jetzt mit Escape (er hatte keinen
  Fokus und ließ sich nur über das × beenden). Alle Netzanfragen senden einen User-Agent mit der
  echten Programmversion statt der fest eingebauten 0.6.
- **Spektrum ohne Last im Audio-Callback**: Die FFT läuft jetzt in einem eigenen Thread. Der
  Callback kopiert nur noch in eine kleine SPSC-Warteschlange (8000 Frames, verwerfen statt
  warten) – kein Rechenaufwand mehr im Echtzeitpfad, damit auch auf schwacher Hardware keine
  Aussetzer durch den Visualizer.
- **Schemaversion statt Spaltenraten**: `library_db.cpp` kennt eine Schemaversion (jetzt 5) und
  migriert gebündelt über `PRAGMA user_version`. Ein aktueller Bestand wird beim Start nur noch
  gelesen, nicht mehr Schritt für Schritt geprüft. Die Track-Spalten stehen einmal in einem
  Katalog (`kTrackFields`), aus dem alle SELECT-Listen entstehen; `trackFromRow` und die
  Abfragen können nicht mehr auseinanderlaufen.
- **Absturz im Regel-Parser behoben**: Verschachtelte Smart-Playlist-Regeln hatten keine
  Tiefenbegrenzung – ein manipuliertes oder kaputtes `rules_json` konnte den Stack sprengen.
  Parser, Serialisierung und SQL-Builder stoppen jetzt bei 32 Ebenen (`kMaxGroupDepth`).
- **Keine UI-Blockade mehr**: Beim Ablegen unbekannter Dateien werden Tags in einem Worker
  gelesen (bekannte Dateien kommen weiter sofort aus der Bibliothek); Wünsche werden in einer
  Warteschlange abgearbeitet. Das Entfernen eines Bibliotheksordners, dessen Scan noch läuft,
  wartet nicht mehr auf den Verzeichnisdurchlauf, sondern beendet ihn und räumt danach auf.
- **Ruhigerer UI-Thread bei Engpässen**: Die Kommando-Warteschlange der Engine fasst 256 statt
  64 Einträge, und das Senden wartet mit `yield` statt mit `sleep`.
- **Aufgeräumter Controller**: Playlists, Smart Playlists und der M3U/CUE-Import liegen in
  `player_playlists.cpp` (dieselbe Klasse, eigene Datei). Danach folgen `player_transport.cpp`
  (Wiedergabe), `player_queue.cpp` (Warteschlange) und `player_settings.cpp` (Einstellungen,
  Geräte, ReplayGain, Equalizer, Crossfade) – `player_controller.cpp` schrumpft von 1788 auf
  366 Zeilen und enthält nur noch Konstruktion, Signale und Bibliotheks-Weiterleitung. Fehlertexte liegen in `engine_errors.*` (gleicher Übersetzungskontext),
  alle `QSettings`-Schlüssel in `playback_settings.*`, und die Bibliotheksverbindung heißt jetzt
  `db_` statt irreführend `playlistDb_`.
- **Tastenkürzel frei belegbar**: Neuer `Keymap`-Singleton mit Speicherung in `QSettings`; der
  Dialog „Tastenkürzel“ (`?`) ist Editor und Übersicht zugleich. Eine belegte Kombination
  wandert zum neuen Befehl, „Alle zurücksetzen“ stellt die Standards her. Während des Belegens
  sind die globalen Kürzel aus, damit der Tastendruck nicht im Fenster verschwindet.
- **Saubere Tipp-Erkennung**: Globale Kürzel pausieren jetzt über `instanceof TextInput/TextEdit`
  statt über einen Namensvergleich.
- **i18n**: Katalog mit `lupdate -no-obsolete` neu erzeugt (9 veraltete Einträge entfernt),
  zusammengeklebte Sätze durch ganze Sätze ersetzt, Pluralformen für Alben/Titel ergänzt,
  589 Strings, keine offenen Übersetzungen.
- **Tests und CI**: 115 Testfälle (neu: Schema-Migration, Parser-Robustheit mit zufällig
  beschädigten M3U/CUE/Regel-Dateien, Verschachtelungsgrenze, Wiedergabe unter Preset-Wechseln,
  EQ-Persistenz und Hörbarkeit jedes Presets). Zeitbasierte Schleifen laufen über einen
  gemeinsamen Helfer `waitUntil`. `tests/qml_smoke.sh` lädt alle acht Seiten offscreen und bricht
  bei QML-Fehlern ab; die CI nutzt genau dieses Skript.
- **Screenshots**: Alle Seiten neu erzeugt (Deutsch und Englisch) mit einer frischen
  Demo-Bibliothek und dem aktuellen Build; Radio und Podcasts zeigen den leeren Ausgangszustand.

### 0.7.0
- **Bibliothek mit Drilldown**: Alben und Künstler öffnen ihre exakte Trackliste in Disc-/Track-
  Reihenfolge, inklusive Kopfzeile, Play/Shuffle/Enqueue und Zurück-Chip. Root-Chips filtern
  statt zu löschen; das × entfernt einen Ordner weiterhin separat.
- **Mehrfachauswahl**: Checkbox-Modus mit Batch-Tags, Batch-Rating, Queue- und Playlist-Zielen,
  „Alle auswählen“ und einem Eigenschaften-Dialog für technische Daten und Hörstatistik.
- **Schnellere Bibliothek**: FTS indexiert jetzt auch Albuminterpret und Kommentar (Migration auf
  `user_version=4`); der Start gleicht die Bibliothek automatisch ab (abschaltbar), der Scan
  lässt sich abbrechen.
- **Online, aber optional**: MusicBrainz + Cover Art Archive für Metadaten/Cover, Lyrics aus
  `.lrc`/`.txt` und LRCLIB mit Sync-Zeile, Radio-Browser mit Favoriten, iTunes-Podcastsuche mit
  RSS-Abos sowie ListenBrainz-Scrobbling per optionalem Token. Alles läuft über eigene
  Controller, Netzwerkfehler blockieren die Wiedergabe nicht.
- **Streams und Formate**: HTTP(S)-Streams mit Reconnect und User-Agent, `.aif`, `.aiff`, `.wma`,
  `.ape`, `.mpc`, `.dsf`, `.dff`; CUE-Import als Playlist.
- **Playlists**: Suche in der geöffneten Playlist, Duplizieren und M3U8-Export; M3U-Import legt
  eine echte Playlist an, Inline-Erstellung direkt im Picker.
- **Desktop**: drei Themes (Dunkel/Hell/Kontrast), UI-Skalierung, Sleep-Timer, Tray-Menü mit
  Benachrichtigungen, Close-to-Tray, Single-Instance-Dateiübergabe und gespeicherte
  Fenstergröße/-position.
- **Härtere Wiedergabe**: periodische Queue-/Positionssicherung gegen harte Abbrüche,
  Stream-Weiterleitung an die Queue, Batch-Einfügen und robuste Netzwerk-Abbrüche.
- **i18n/Doku**: englischer Katalog auf 578 Strings erweitert, About, README, Architektur und
  Screenshots aktualisiert; neue Tests für Drilldown, Root-Filter, Albuminterpret-Suche und
  Playlist-Suche.

### 0.6.0
- **Tags ohne Blockade**: Laden und Schreiben laufen über einen eigenen `TagEditor` im
  Thread-Pool; der Dialog zeigt „Lade …“ bzw. „Speichere … x/y“, Fortschritt pro Datei und
  meldet Fehler pro Datei. Batch-Schreiben aktualisiert Bibliothek, Playlists, Queue und die
  laufende Anzeige weiterhin ohne Rescan.
- **Stabile Fehlercodes**: Die Engine meldet `EngineError` (DecodeOpen, NoAudioStream,
  DeviceLost, …) plus technisches Detail statt fertiger deutscher Sätze; der Controller
  übersetzt sie mit `tr()`. Auch Tag-Schreibfehler sind Codes und damit übersetzbar.
- **Aufgeräumter Kern**: Equal-Power-Crossfade als freie Funktion in `src/core/crossfade.*`
  (unit-getestet), `FrameRing` mit `std::span`-Überladungen, `writeTrackTags` liefert
  `std::expected`, Queue-Persistenz in `session_state.*`.
- **Alben nach Albuminterpret**: Die Albenansicht gruppiert nach
  `COALESCE(NULLIF(album_artist,''), artist)` – Compilations erscheinen als ein Album, und die
  Suche findet auch den Albuminterpreten.
- **Import-Preload repariert**: Nach einem Batch-Import wird der Gapless-Nachfolger wieder
  vorgeladen (bisher übersprungen, weil das Einfügen als Bulk-Load läuft).
- **Kein Einfrieren mehr**: Bestätigt die Engine einen Ladevorgang nicht innerhalb von 3 s,
  räumt die UI den optimistischen Zustand auf, statt auf einem falschen Titel zu bleiben.
  „Im Ordner zeigen“ baut die URL in C++ (`QUrl::fromLocalFile`) und funktioniert damit auch
  bei `#`, `?` und `%` im Pfad.
- **QML/A11y**: gemeinsamer `AppButton` für Dialoge und CTAs; `IconButton` ist per Tab
  erreichbar und reagiert auf Space/Enter; der Slider lässt sich per Pfeiltasten und Wheel
  bedienen. Fehlende Farben sind als Theme-Tokens ergänzt (keine Hex-Literale mehr in
  Komponenten).
- **EQ-Rennen behoben**: Der ThreadSanitizer hat ein Datenrennen zwischen Koeffizienten-Update und
  Audio-Callback nachgewiesen. Der Equalizer nutzt jetzt einen echten Triple-Buffer (privater
  Back-/Front-Slot, audio-private Filterzustände); der Thread-Stress-Test ist Teil der Suite.
- **i18n**: 369 Strings, englischer Katalog vollständig; neue Engine-/Tag-Meldungen übersetzt.
- **Build/CI**: Optionen `CADENCE_ENABLE_TSAN` und `CADENCE_ENABLE_LTO`, zusätzliche
  Warnungen (`-Wshadow`, `-Wdouble-promotion`, `-Wformat=2`, `-Wundef`), TSan-Preset und
  CI-Job.
- Neue Tests: Crossfade-Mixer (Equal-Power, Chunking, Clipping), WAV-Tag-Schreiben inkl.
  Cover, Alben-Gruppierung nach Albuminterpret, `FrameRing`-Spans, EQ-Thread-Stress,
  Session-Roundtrip, Engine-Fehlercodes und asynchroner TagEditor (95 Tests).

### 0.5.0
- **Tag-Editing**: Dialog zum Bearbeiten von Titel, Interpret, Album, Albuminterpret, Genre,
  Jahr, Titel-Nr., Disc, Kommentar; Cover ersetzen oder entfernen (TagLib, formatübergreifend)
- Batch-fähig: gemischte Werte werden als Platzhalter angezeigt und nur geänderte Felder
  geschrieben; Rechtsklick → „Tags bearbeiten…“
- **Vollständiger Verzeichnis-Watcher**: rekursives Watching aller Unterordner unter den
  Library-Roots (Debounce, Limit 10 000 Ordner), neue Unterordner werden automatisch ergänzt
- Schema-Erweiterung: `album_artist`, `track_num`, `disc_num`, `comment` inkl. Migration

### 0.4.0
- **Warteschlange bleibt**: Queue, aktueller Titel und Position werden beim Beenden in
  `QSettings` gesichert und beim Start wiederhergestellt (`CADENCE_NO_QUEUE_RESTORE=1` schaltet ab)
- **Suche repariert**: Der LIKE-Fallback nutzte eine ungültige `ESCAPE`-Klausel; gefilterte
  Alben-/Künstleransichten und die Suche ohne FTS liefern wieder Treffer, Wildcards bleiben wörtlich
- **Große Bibliotheken**: Alben und Künstler filtern, zählen und blättern in SQL (`LIMIT/OFFSET`),
  statt alle Zeilen zu laden; `fetchMore()` für alle Ansichten
- **Equalizer ohne Warten**: drei Koeffizientenbänke, `publish()` blockiert den UI-Thread nicht
  mehr, der Filterzustand wandert über den Bankwechsel
- **Crossfade**: `setNext` während eines laufenden Fades startet den Übergang nicht neu
- **Engine/Decoder**: kürzere Retry-Zeit beim Command-Versand, EAGAIN-Schleife im Decoder
  begrenzt (kein Busy-Spin), Segment-Lookup per Binärsuche, Geräteliste blockiert nicht mehr
  an `ma_device_init`
- **UI**: Wellenform lädt asynchron ohne `waitForFinished()`, Cover werden verkleinert dekodiert,
  QML in eigene Komponenten zerlegt (Bibliothek, Playlists, Smart-Rule-Zeile), der Suchplatzhalter
  bleibt auch bei Fokus sichtbar
- **Härtung**: SQLite ≥ 3.35 wird beim Start erzwungen, `removeMissing` prüft die Keep-List-Inserts,
  die AppImage-Werkzeuge werden per SHA-256 geprüft, clang-tidy prüft wieder Optional-Zugriffe und
  Narrowing
- **i18n**: `translations/cadence_en.ts` vollständig englisch (299 Strings) und `lrelease` im
  Build; der Translator wird bei nicht-deutscher Locale geladen
- Neue Screenshots für Deutsch (`docs/screenshots/`) und Englisch (`docs/screenshots/en/`) mit
  einer frischen Demo-Bibliothek
- Neue Tests: SQL-Paging/-Filter, EQ-Bankwechsel, `removeMissing`-Sweep, `setNext` im Crossfade

### 0.3.3
- Scanner folgt keinen Verzeichnis-Symlinks (keine Endlosschleifen beim Einlesen)
- Fehlgeschlagenes Entfernen/Verschieben in Playlists gibt den SQLite-Savepoint wieder frei
- Bibliotheksordner mit `%`, `#` oder `?` im Pfad lassen sich wieder entfernen
- Geräte- und Flush-Fehler überspringen nicht den gerade geladenen Titel
- Opus-R128 wird um +5 dB auf die ReplayGain-Referenz (−18 LUFS) umgerechnet
- Tests für Engine, Bibliothek, Queue, Playlists, Scanner und weitere Kernfälle ohne GUI

### 0.3.2
- Doku, About und Architektur beschreiben den tatsächlichen Studio-Dark-Look (Amber/Kupfer)
- Play-Count nutzt die offene Datenbankverbindung statt bei jedem Titel neu zu öffnen
- Aktuellen Queue-Eintrag entfernen spielt den nächsten Titel weiter
- Cover fällt auf `cover.jpg` / `folder.png` / `front.webp` im Ordner zurück; Cache achtet auf deren mtime
- ReplayGain-Anzeige zeigt den nach Peak-Schutz wirklich angewendeten Pegel
- Smart-Playlist-Editor: Dauer in Minuten (intern weiter Millisekunden); `mm:ss` möglich
- Bibliothek sortiert zusätzlich nach Bewertung, Wiedergaben und Jahr
- Playlist-Titel übernehmen Rating und ReplayGain aus der Bibliothek
- Queue-Verlauf ist auf 128 Einträge begrenzt; Wellenform bricht den vorherigen Decode ab
- MPRIS-Mime-Typen um Opus, M4A und WavPack ergänzt; Offscreen-Smoke-Test erkennt Abstürze

### 0.3.1
- Smart-Playlist-Editor: Auswahl in Feld-/Operator-/Sortier-Comboboxen wird wieder übernommen; Werte werden beim Typwechsel zurückgesetzt
- Root-Ordner entfernen fragt jetzt nach, statt Bewertungen und Wiedergabezähler sofort zu verwerfen
- Crossfade-Segmentposition berücksichtigt noch nicht geschriebene Puffer (Trackposition stimmt nach der Überblendung)
- Equalizer wird nur bei gestopptem Gerät zurückgesetzt (kein Zugriff auf laufende Filterzustände)
- Datei-Watcher wird beim Start für bestehende Bibliotheksordner wieder eingerichtet
- Ordner per Drag-and-drop werden eingelesen; nur lokale Dateien/Ordner werden akzeptiert
- M3U: `file://`-URIs und groß geschriebene Schemes; Export atomar über `QSaveFile`
- Cover-Cache berücksichtigt Änderungszeit, Scanner-/Import-Tempfiles sind parallel-test-sicher
- Opus-R128, `in_last_days`-Overflow, nicht-endliche ReplayGain-Werte und JSON-Unicode gehärtet
- Equalizer- und `hasHistory`-Regressionstests ergänzt

### 0.3.0
- Build repariert: doppelte QML-Property entfernt, fehlende QML-Typen registriert, `-Werror`-Warnungen beseitigt
- Smart Playlists: Platzhalter-Reihenfolge korrigiert, ungültige Zahlen werfen nicht mehr, LIKE-Wildcards wörtlich, Alt-Datenbanken migrieren ihre FTS-Spalte
- Crossfade verliert keine Frames mehr; ReplayGain liest Opus-R128-Tags korrekt (Q7.8)
- Equalizer: Datenrennen zwischen UI und Audio-Callback beseitigt (Bank-Handshake ohne Lock im Callback)
- Gerätewahl bleibt bei Hotplug erhalten; verlorene Engine-Kommandos und Ladevorgänge hängen die UI nicht mehr auf
- Scanner bricht bei Transaktionsfehlern sauber ab, gecachte Cover/Wellenformen sparen doppelte Arbeit
- MPRIS meldet `CanGoNext`/`CanGoPrevious` korrekt; vollständiger Smart-Playlist-Editor
- Doku, About und Architektur an den tatsächlichen Stand angepasst

### 0.2.0
- ReplayGain (Track/Album + Preamp, Peak-Schutz)
- 10-Band-Equalizer mit Presets
- Smart Playlists (Regel-Engine + Vorlagen)
- Sterne-Bewertung in Bibliothek und Wiedergabe
- Erweiterte Metadaten (Genre, Jahr, Bitrate, RG-Tags, Play-Count)

## Roadmap

1. Windows SMTC und macOS MediaRemote, plattformspezifische CI-Jobs
2. Flatpak, AppStream-Metainfo
3. Sample-genaue virtuelle Tracks aus CUE-Sheets

## Lizenz

Cadence steht unter der **GNU General Public License v3.0**. Der vollständige Text liegt in
[License.md](License.md).

## Autor

**Henning Rhoden (Henne)** – Idee, Design und Entwicklung.
