<h1 align="center">Cadence</h1>

<p align="center">
  <strong>Deutsch</strong> · <a href="README.en.md">English</a>
</p>

<p align="center">
  <a href="#technik">C++23</a> · <a href="#technik">Qt 6.8</a> · <a href="#bauen">Linux</a> · <a href="#lizenz">GPL-3.0-or-later</a>
</p>

<p align="center">
  <strong>Ein ruhiger, schneller Musikplayer für den Linux-Desktop.</strong><br>
  Eigene Audio-Engine mit lock-freiem Echtzeit-Pfad (Audio-Callback ohne Locks), schnelle lokale
  Bibliothek, echte Wellenform und ein
  aufgeräumtes Interface im Studio-Dark-Look – dazu Lyrics, Internetradio, Podcasts und
  optionale Online-Metadaten, ohne die Kontrolle über die lokale Bibliothek abzugeben.
</p>

<p align="center">Von <strong>Henning Rhoden (Henne)</strong> – Design &amp; Entwicklung.</p>

<p align="center">
  <a href="https://github.com/Henning-Rhoden/cadence/releases/latest">Download</a>
  · <a href="https://github.com/Henning-Rhoden/cadence">GitHub-Repository</a>
  · <a href="https://github.com/Henning-Rhoden/cadence/issues">Issues</a>
  · <a href="CHANGELOG.md">Changelog</a>
</p>

<p align="center">
  <a href="docs/screenshots/now-playing.png"><img src="docs/screenshots/thumbs/now-playing.png" width="800" alt="Wiedergabe"></a>
</p>

<br>

## Inhalt

- [Was Cadence ausmacht](#was-cadence-ausmacht)
- [Einblick](#einblick)
- [Funktionen](#funktionen)
- [Bedienung](#bedienung)
- [Technik](#technik)
- [Bauen](#bauen)
- [Installieren und paketieren](#installieren-und-paketieren)
- [Projektstruktur](#projektstruktur)
- [Tests und Smoke-Checks](#tests-und-smoke-checks)
- [Bewusste Grenzen](#bewusste-grenzen)
- [Mitwirken](#mitwirken)
- [Changelog](#changelog)
- [Lizenz](#lizenz)

## Was Cadence ausmacht

- **Gapless-Engine** – Der nächste Titel wird im selben Audiostrom vorbereitet: ohne Lücke,
  ohne Aussetzer, sample-genau.
- **Echte Wellenform** – Aus der Datei dekodierte Peaks statt Zufallsbalken. Klick oder Zug
  spult direkt an die gewünschte Stelle.
- **Schnelle Bibliothek** – SQLite mit FTS5, Suche über Titel, Künstler und Album, Ansichten
  für Titel, Alben und Künstler, Sortierung nach Titel, Künstler, Album, Dauer,
  Hinzufügedatum, Bewertung, Wiedergaben oder Jahr, Pagination und Hintergrund-Scan.
  Die Wiedergabe aus der Bibliothek holt die Titelliste im Hintergrund.
- **Playlists, die bleiben** – Anlegen, umbenennen, duplizieren, löschen, per Griff umsortieren,
  Queue übernehmen, M3U/M3U8 und CUE importieren, als M3U8 exportieren und in der Playlist
  suchen.
- **Bibliothek mit Tiefe** – Alben und Künstler öffnen ihre exakte Trackliste in Disc-/Track-
  Reihenfolge. Root-Chips filtern die Ansicht, Mehrfachauswahl erlaubt Batch-Tags, Queue- und
  Playlist-Ziele, und „Eigenschaften“ zeigt Format, Bitrate, Pfad und Hörstatistik.
- **Mehr als lokale Dateien** – Internetradio aus dem Radio-Browser-Verzeichnis mit Suche nach
  Name, Genre und Land (deutsche Ländernamen wie „Deutschland“ werden erkannt), Favoriten zum
  Abspielen und Entfernen und automatischem Neuverbinden bei Abbrüchen, Podcast-Suche über
  iTunes mit Covern plus RSS-Folgen, Lyrics aus `.lrc`/`.txt` oder LRCLIB und
  MusicBrainz/Cover Art Archive für Metadaten und Cover.
- **Dein Desktop** – Drei Themes (Dunkel, Hell, Kontrast), skalierbare Schrift mit
  mitwachsender Sidebar, frei belegbare Tastenkürzel, Sleep-Timer, Tray-Menü mit
  Benachrichtigungen, eine einzige Instanz für alle Dateiübergaben und wiederhergestellte
  Fenstergröße und -position.
- **Weiter, wo du aufgehört hast** – Warteschlange, aktueller Titel und Position werden beim
  Beenden gesichert und beim nächsten Start wiederhergestellt. `CADENCE_NO_QUEUE_RESTORE=1`
  schaltet das ab.
- **Alles im Blick** – Die Wiedergabeseite zeigt die nächsten Titel als eigene Spalte. Queue
  und Playlists lassen sich per Griff neu ordnen, Listen reagieren auf die Tastatur.
- **Studio Dark** – Warmes Schwarzbraun, Pergament-Text, Amber/Kupfer-Akzente, maskierte Cover,
  weiche Schatten und ruhige Typografie. Alle Tokens liegen zentral in `qml/Theme.qml`.
- **Lokal und offen** – Keine Konten, kein Tracking, keine Cloud. GPL-3.0-or-later.

## Einblick

<h3 align="center">Wiedergabe & Warteschlange</h3>

<p align="center">Die Wiedergabeseite zeigt Cover, Titelinfos, Wellenform und „Als Nächstes“. Daneben die Warteschlange mit allen kommenden Titeln.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/now-playing.png"><img src="docs/screenshots/thumbs/now-playing.png" width="440" alt="Wiedergabe"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/queue.png"><img src="docs/screenshots/thumbs/queue.png" width="440" alt="Warteschlange"></a>
</p>

---

<h3 align="center">Bibliothek: Titel & Alben</h3>

<p align="center">Die Titelansicht mit Suche, Sortierung und Spalten; daneben dieselbe Bibliothek als Cover-Raster.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/library.png"><img src="docs/screenshots/thumbs/library.png" width="440" alt="Bibliothek, Titelansicht"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/albums.png"><img src="docs/screenshots/thumbs/albums.png" width="440" alt="Bibliothek, Albenansicht"></a>
</p>

---

<h3 align="center">Bibliothek: Künstler & Album-Detail</h3>

<p align="center">Die Künstlerübersicht mit runden Porträts; daneben ein geöffnetes Album mit seiner Trackliste in Disc-/Track-Reihenfolge.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/artists.png"><img src="docs/screenshots/thumbs/artists.png" width="440" alt="Bibliothek, Künstleransicht"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/album-detail.png"><img src="docs/screenshots/thumbs/album-detail.png" width="440" alt="Album-Detail"></a>
</p>

---

<h3 align="center">Playlists & Radio</h3>

<p align="center">Die Playlists mit Titelliste und Aktionen; daneben die Radioseite mit der Suche im Radio-Browser-Verzeichnis.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/playlists.png"><img src="docs/screenshots/thumbs/playlists.png" width="440" alt="Playlists"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/radio.png"><img src="docs/screenshots/thumbs/radio.png" width="440" alt="Radio"></a>
</p>

---

<h3 align="center">Podcasts & Einstellungen</h3>

<p align="center">Die Podcastseite mit Suche und Abos; daneben die Einstellungen für Wiedergabe, Darstellung und Bibliothek.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/podcasts.png"><img src="docs/screenshots/thumbs/podcasts.png" width="440" alt="Podcasts"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/settings.png"><img src="docs/screenshots/thumbs/settings.png" width="440" alt="Einstellungen"></a>
</p>

---

<h3 align="center">Über Cadence & Leere Bibliothek</h3>

<p align="center">Der Dialog „Über Cadence“ mit Funktionen und Lizenz; daneben die leere Bibliothek mit dem Einstieg „Musikordner hinzufügen“.</p>

<p align="center">
  <br>
  <a href="docs/screenshots/about.png"><img src="docs/screenshots/thumbs/about.png" width="440" alt="Über Cadence"></a>
  &nbsp;&nbsp;&nbsp;
  <a href="docs/screenshots/empty.png"><img src="docs/screenshots/thumbs/empty.png" width="440" alt="Leere Bibliothek"></a>
</p>

<p align="center"><ins><u>Die Screenshots zeigen eine Demo-Bibliothek mit eigens erzeugten Covern. Die Bilder sind nicht Teil der Anwendung.</u></ins></p>

## Funktionen

| Bereich | Umfang |
|---|---|
| Wiedergabe | Play, Pause, Stop, sample-genauer Seek, perzeptuelle Lautstärke, Mute, ReplayGain, 10-Band-EQ mit eigenen Presets (Umschalten ohne Aussetzer), Crossfade (Equal-Power, bis 6 s), Sleep-Timer |
| Formate | MP3, FLAC, WAV, AAC, OGG/Opus, M4A, WavPack, AIFF, WMA, APE, Musepack, DSF/DFF (FFmpeg); HTTP(S)-Streams |
| Gapless | Look-ahead im Ringpuffer, Übergang ohne Lücke |
| Ausgabe | Gerätewahl, Hotplug, Wiederherstellung nach Geräteverlust, Pegelanzeige |
| Warteschlange | Shuffle ohne Wiederholung, Repeat aus/alle/eins, Verlauf, Drag-Umsortieren, Leeren mit Rückfrage, Wiederherstellung nach Neustart, Gesamt- und Restdauer, hervorgehobener aktueller Titel |
| Bibliothek | FTS5-Suche (inkl. Genre, Albuminterpret und Kommentar), Alben/Künstler mit Drilldown, Ordneransicht (Unterordner mit Covern, ganzen Ordner abspielen), Dubletten-Suche, Root-Filter, Mehrfachauswahl, Batch-Tags/-Rating, Eigenschaften, Sortiermenü (Titel, Künstler, Album, Dauer, Hinzugefügt, Bewertung, Wiedergaben, Jahr), Watcher, Scan-Fortschritt/-Abbruch, Cleanup, Pagination in SQL |
| Playlists | Anlegen, Umbenennen, Duplizieren, Löschen, Drag-Umsortieren, Tracks hinzufügen/entfernen, Suche, M3U/M3U8- und CUE-Import, M3U8-Export |
| Smart Playlists | Regel-Engine (verschachtelte AND/OR-Gruppen), Vorlagen, vollständiger Regel-Editor, Limit und Sortierung, Live-Auswertung, JSON-Import/-Export |
| Up next | Spalte mit den nächsten drei Titeln, direkter Sprung in die Queue |
| Visualisierung | Live-Spektrum aus dem Audio-Callback: 32 logarithmische Bänder, Krone aus Balken um das Cover, Ambient-Farben aus der Cover-Palette |
| Online | MusicBrainz-Suche + Cover Art Archive, Lyrics lokal und via LRCLIB, Radio-Browser mit Name-/Genre-/Ländersuche und Favoriten (max. 200), iTunes-Podcastsuche mit Covern + RSS-Abos mit Fortschritt und Gehört-Markierung, optionales ListenBrainz-Scrobbling (fehlgeschlagene Scrobbles werden offline gespeichert, max. 100, und automatisch nachgesendet) |
| Import/Export | M3U/M3U8- und CUE-Import, Playlist- und Queue-Export als M3U8, Smart-Playlist-Import/-Export als JSON |
| Integration | MPRIS, Media-Tasten, Sperrbildschirm, `playerctl`, Tray mit Benachrichtigungen, Single-Instance-Dateiübergabe |
| Metadaten | TagLib lesen **und schreiben** (im Hintergrund-Thread mit Fortschritt, die UI bleibt bedienbar; atomar über eine temporäre Kopie und Umbenennen); Genre, Jahr, Track/Disc, Kommentar, Albuminterpret; ReplayGain-Tags; Cover ersetzen/entfernen; Cover aus ID3v2, FLAC, MP4, OGG/Opus, WAV und Ordnerdateien; Online-Vorschläge |
| Oberfläche | Studio-Dark-Theme plus Hell/Kontrast, UI-Skalierung mit mitwachsender Sidebar, zentrale Farb-Tokens, maskierte Cover, Wellenform mit Zeitvorschau, Animationen, Kontextmenüs (Rechtsklick), frei belegbare Tastenkürzel, Tastaturfokus inkl. Space/Enter, A11y-Rollen/Namen, vollständiger englischer Katalog; einklappbare Sammlungsaktionen, einheitliche Leerzustände, klebende Einstellungs-Navigation mit aktivem Abschnitt, Regler-Endwerte, Lautstärkeprozent |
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
| `↑` / `↓` | Liste: Auswahl | `Enter` | Auswahl abspielen |
| `Esc` | Suche leeren / Fokus zurück | | |

Alle Tasten sind frei belegbar: Im Dialog „Tastenkürzel“ (`?`) genügt ein Klick auf die Taste,
danach drückst du die neue Kombination. `Esc` bricht ab, „Alle zurücksetzen“ stellt die
Standards wieder her. Eine Kombination, die schon vergeben ist, wandert zum neuen Befehl. Die
Belegung wird in `QSettings` gespeichert und überlebt den Neustart.

Dateien und Ordner lassen sich per Drag & Drop auf das Fenster ziehen (Ordner werden eingelesen).
Doppelklick in Bibliothek, Queue oder Playlist startet einen Titel; `Enter` spielt die per
Tastatur gewählte Zeile. Ein Rechtsklick auf Titel, Alben, Künstler, Queue-Zeilen, Playlists
oder Smart-Playlist-Zeilen öffnet ein Kontextmenü mit Abspielen, Queue-/Playlist-Zielen,
Bewertung, Umbenennen/Löschen und „Im Ordner zeigen“. Am Griff lassen sich Queue- und
Playlist-Titel ziehen. Das Sortiermenü neben der Suche ordnet die Bibliothek nach Titel,
Künstler, Album, Dauer, zuletzt hinzugefügt, Bewertung, Wiedergaben oder Jahr – auf- oder
absteigend und gespeichert über Neustarts. Ein Klick auf ein Album oder einen Künstler öffnet
dessen exakte Titel; der Chip links neben der Ansichtswahl führt zurück. Root-Chips filtern auf
einen Ordner (das × entfernt ihn), die Checkbox startet die Mehrfachauswahl mit Batch-Aktionen,
und der Kontextmenüpunkt „Eigenschaften“ zeigt technische Daten und Hörstatistik. Beim Überfahren
der Wellenform zeigt eine Einblendung die Zielzeit. Beim Überfahren einer Album- oder
Künstlerkarte erscheint ein Abspielen-Knopf; ein Equalizer- oder Pause-Symbol markiert die
laufende Gruppe. Die Warteschlange zeigt Gesamt- und Restdauer und wird erst nach einer
Rückfrage geleert. In den Einstellungen bleiben die Abschnittspills oben stehen; die
Sammlungsaktionen der Sidebar lassen sich über „Sammlung“ ein- und ausklappen, und in der
schmalen Sidebar erklären Tooltips die Icons. Cover werden asynchron geladen, auf Plausibilität
geprüft und gecacht.

Radio und Podcasts liegen unter eigenen Seiten in der Sidebar (Tasten `6` und `7`). Radio sucht
nach Name, Genre und Land (deutsche Ländernamen wie „Deutschland“ oder „Österreich“ werden auf
ISO-Codes abgebildet) und weicht bei Serverproblemen auf Ausweichserver aus. Ein Sender lässt
sich direkt abspielen; Favoriten bleiben lokal gespeichert und lassen sich in der Favoritenleiste
über das „×“ wieder entfernen. Bricht ein Live-Stream ab, versucht Cadence es bis zu dreimal
erneut. Podcast-Abos werden als RSS-URLs in den Einstellungen gehalten, und die Suchtreffer
zeigen ihre Cover (ohne Netz bleibt ein Podcast-Symbol). Die Lyrics-Schaltfläche in der Player-Leiste öffnet den
Lyrics-Dialog und markiert bei zeitgesteuerten `.lrc`- oder LRCLIB-Texten die aktuelle Zeile.
Online-Funktionen sind optional und blockieren die lokale Wiedergabe nie.

## Technik

- **C++23**, **Qt 6.8** (QML/Quick, QuickControls2, Concurrent, Network, Widgets, DBus)
- **FFmpeg** für Dekodierung und Wellenform, **TagLib** für Metadaten
- **QtKeychain** für den ListenBrainz-Token im System-Schlüsselbund (Fallback auf `QSettings` mit Besitzer-Rechten 0600)
- **SQLite ≥ 3.35** mit FTS5, WAL und einer Verbindung pro Thread (die Version wird beim Öffnen
  geprüft, weil die Bibliothek `INSERT … RETURNING` nutzt)
- **miniaudio** für die Ausgabe; UI→Engine-Kommandos und Events laufen über kurze,
  mutexgeschützte Deques
- Eigene **SPSC-Ring-Engine** mit Segment-Tabelle, Flush-Protokoll und Fade-in
- **Übersetzungen** über Qt Linguist: `translations/cadence_en.ts` als Katalog, `lrelease` läuft
  im Build, die Quelltexte sind deutsch
- Tests mit **Catch2**; CI mit `-Werror`, ASan/UBSan (inklusive App-Schicht) **und
  ThreadSanitizer** (Qt-freier Kern), clang-format und clang-tidy
- **Begrenzte Netzantworten** über `readBounded()`; FFmpeg bricht Lesevorgänge nach 15 s ohne
  Fortschritt ab, auch bei lokalen Dateien; Tag-Schreiben arbeitet atomar

Mehr zur Architektur: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Bauen

**Voraussetzungen:** CMake ≥ 3.28, Ninja, GCC ≥ 13 oder Clang ≥ 17, Qt 6.8 (Quick,
QuickControls2, Concurrent, DBus) sowie die Entwicklungspakete von FFmpeg, TagLib, libsecret-1
und **SQLite ≥ 3.35** (ältere Versionen werden beim Start abgelehnt).

```bash
# Debian/Ubuntu – Qt 6.8 z. B. über den Qt Online Installer oder aqtinstall
sudo apt install build-essential cmake ninja-build pkg-config \
  libavformat-dev libavcodec-dev libswresample-dev libavutil-dev \
  libtag1-dev libsqlite3-dev libsecret-1-dev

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

| Preset | Zweck |
|---|---|
| `release` | Optimierter Release-Build |
| `dev` | Debug mit ASan/UBSan |
| `tsan` | ThreadSanitizer (benötigt Clang) |
| `vcpkg` | vcpkg-Toolchain (Qt weiterhin vom System oder aus `CMAKE_PREFIX_PATH`) |

miniaudio, Catch2, ECM und QtKeychain werden per `FetchContent` auf feste
Commits gepinnt; FFmpeg, TagLib, libsecret-1 und SQLite kommen aus dem System.

### Build-Optionen

| Option | Default | Zweck |
|---|---|---|
| `CADENCE_BUILD_APP` | `ON` | Qt-App bauen |
| `CADENCE_BUILD_TESTS` | `ON` | Catch2-Tests bauen |
| `CADENCE_ENABLE_MPRIS` | `ON` | D-Bus/MPRIS unter Linux |
| `CADENCE_ENABLE_HARDENING` | `ON` | FORTIFY, Stack-Protector, PIE/RELRO |
| `CADENCE_ENABLE_SANITIZERS` | `OFF` | ASan + UBSan |
| `CADENCE_ENABLE_TSAN` | `OFF` | ThreadSanitizer, benötigt Clang 19+ (nicht mit ASan kombinieren) |
| `CADENCE_ENABLE_LTO` | `OFF` | Link-Time-Optimization, falls die Toolchain sie unterstützt |
| `CADENCE_BUNDLE_QT` | `OFF` | Qt-Runtime und QML-Plugins beim Install mitkopieren |
| `CADENCE_WARNINGS_AS_ERRORS` | `OFF` | Warnungen als Fehler behandeln |
| `CADENCE_ENABLE_TEST_HOOKS` | `OFF` | Test- und Screenshot-Hooks (Smoke/CI) einbauen |

## Installieren und paketieren

Auf der [Release-Seite](https://github.com/Henning-Rhoden/cadence/releases/latest) liegen zwei
Dateien für x86_64 bereit:

- `Cadence-<Version>-x86_64.AppImage` – enthält Qt 6 und die benötigten Bibliotheken.
- `cadence-<Version>-linux-x86_64` – Release-Binary; benötigt Qt 6.8+ und die
  Systembibliotheken (FFmpeg, TagLib, SQLite, QtKeychain).

AppImage herunterladen, ausführbar machen und starten:

```bash
chmod +x Cadence-<Version>-x86_64.AppImage
./Cadence-<Version>-x86_64.AppImage
```

Selbst bauen und paketieren:

```bash
DESTDIR=/tmp/cadence-root cmake --install build/release --prefix /usr
packaging/build-appimage.sh
```

Für ein vollständig gebündeltes Verzeichnis (offizielles Qt statt Distro-Qt)
`-DCADENCE_BUNDLE_QT=ON` setzen. Distro-Pakete lassen die Option aus und hängen an System-Qt.
Das AppImage-Skript nutzt `linuxdeploy --plugin qt` und wählt ausdrücklich Qt 6 (`qmake6` bzw.
`QMAKE=/pfad/zum/qmake`), damit eine parallele Qt-5-Installation nicht dazwischenfunkt.

Die beiden `linuxdeploy`-Werkzeuge landen im fertigen AppImage, deshalb prüft das Skript ihren
SHA-256 und bricht bei Abweichung ab. Die Summen kommen aus der Umgebung oder aus
`packaging/tool-sums.env` (eine Vorlage liegt in `packaging/tool-sums.env.example`):

```bash
LINUXDEPLOY_SHA256=<summe> LINUXDEPLOY_PLUGIN_QT_SHA256=<summe> packaging/build-appimage.sh
```

Ohne Summen bricht das Skript ab; `CADENCE_ALLOW_UNVERIFIED_TOOLS=1` überspringt die Prüfung
mit Warnung. `LINUXDEPLOY_TAG` / `LINUXDEPLOY_PLUGIN_QT_TAG` pinnen die Release-Tags.

## Projektstruktur

```
Cadence/
├── CMakeLists.txt        # Build-Definition und Optionen
├── LICENSE               # GPL-3.0-or-later, vollständiger Lizenztext
├── README.md             # Diese Datei
├── src/
│   ├── core/             # Qt-freie Engine: AudioEngine, Decoder, SQLite, Metadaten, M3U/CUE
│   └── app/              # Qt-Schicht: main.cpp, PlayerController, Modelle, MPRIS, Tray, Controller
├── qml/
│   ├── Main.qml          # Einstieg; dazu Theme.qml, Keymap.qml, UiState.qml
│   └── components/       # AppHeader, Sidebar, PlayerBar, NowPlayingView, LibraryView, …,
│                         # library/, playlists/, smart/
├── resources/            # SVG-Icons
├── translations/         # .ts-Katalog (Quellsprache Deutsch)
├── cmake/                # Dependencies.cmake
├── packaging/            # Desktop-Datei und AppImage-Skript
├── docs/                 # ARCHITECTURE.md und Screenshots
└── tests/                # Catch2-Tests und qml_smoke.sh
```

## Tests und Smoke-Checks

```bash
ctest --test-dir build/release --output-on-failure

cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DCADENCE_BUILD_APP=ON -DCADENCE_ENABLE_TEST_HOOKS=ON -DCADENCE_ENABLE_SANITIZERS=ON
cmake --build build/asan && ctest --test-dir build/asan

# ThreadSanitizer (deckt den Qt-freien Kern ab: Engine-Queues, Gleichgewicht, Decoder, EQ)
cmake --preset tsan && cmake --build --preset tsan && ctest --test-dir build/tsan
```

Aktuell sind es 159 Catch2-Testfälle; sie decken Kern, App-Schicht und QML-nahe Controller ab.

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

**Smoke- und Doku-Hooks:** `CADENCE_START_PAGE` (0–7), `CADENCE_LIBRARY_VIEW` (0–3),
`CADENCE_SHOW_ABOUT`, `CADENCE_SHOW_SHORTCUTS`, `CADENCE_SCREENSHOT`,
`CADENCE_SCREENSHOT_DELAY`, `CADENCE_SMOKE_CLICK` (x,y; mehrere Klicks mit `;` getrennt,
Rechtsklick als `x,y,right`), `CADENCE_SMOKE_KEYS` (Tastenliste wie `Tab,Space`; `Pause` fügt eine längere Pause ein),
`CADENCE_SMOKE_SETTLE` (Abstand zwischen letzter Eingabe und Screenshot),
`CADENCE_NO_QUEUE_RESTORE=1` und
`CADENCE_NO_AUTO_SCAN=1` werden nur
mit `-DCADENCE_ENABLE_TEST_HOOKS=ON` einkompiliert (die CI setzt das, der Standard-Build nicht).
`CADENCE_DEBUG`, `CADENCE_THEME` (0–2), `CADENCE_UI_SCALE`, `CADENCE_SCAN_ROOT` und
`CADENCE_OPEN_PLAYLIST` sind immer verfügbar. `CADENCE_AUDIO_BACKEND=null` nutzt miniaudios
getaktetes Null-Ausgabegerät für Tests ohne Soundkarte.
`qml_smoke.sh` prüft zusätzlich, dass jeder Screenshot ein gültiges PNG mit sichtbarem Inhalt
ist und die acht Seiten sich voneinander unterscheiden. Acht Interaktionspaare decken den
Sammlungskopf, „Neue Playlist“ im Leerzustand, „Bibliothek öffnen“ in der leeren Warteschlange,
das Sortiermenü und den Smart-Playlist-Editor (Tastendrücke über `CADENCE_SMOKE_KEYS`), den
Duplikate-Dialog (Tab+Leertaste öffnet, Escape schließt), das Geräte-Popup (Klick, dreimal
Pfeil runter, Leertaste) und die Playlist-Auswahl ab (Rechtsklick auf eine Test-WAV, Kontextmenü
per Tastatur, Auswahl der zweiten Playlist; geprüft wird auch die Datenbank). Das Bild muss sich
jeweils sichtbar ändern; der Test nennt die geänderten Pixel je Paar.

## Bewusste Grenzen

- Gapless bei MP3 hängt von Encoder-Delay-Metadaten (LAME/Xing) ab.
- Der Datei-Watcher überwacht rekursiv alle Unterordner (Limit 10 000). Das Einsammeln der
  Verzeichnisse läuft im Hintergrund; Bäume jenseits des Limits werden beim nächsten manuellen
  Scan erfasst.
- Radio, Podcasts, Lyrics und Online-Metadaten brauchen Internet; ohne Verbindung bleiben die
  lokalen Funktionen vollständig nutzbar. ListenBrainz ist nur mit eigenem Token aktiv; der Token
liegt im System-Schlüsselbund (QtKeychain) und fällt nur ohne Schlüsselbund-Dienst auf
`QSettings` zurück (nur für den Besitzer lesbar; die Einstellungen zeigen dann einen Hinweis).
- CUE wird als Playlist mit Verweisen auf die referenzierten Albumdateien importiert, nicht in
  sample-genaue virtuelle Einzeltitel zerlegt. Formate wie WMA, APE oder DSD hängen von den
  FFmpeg-Codecs der Installation ab.
- Tag-Schreiben arbeitet atomar (temporäre Kopie im selben Ordner, danach Umbenennen). Der
  Tag-Editor wartet beim Schließen höchstens 10 s; danach läuft ein blockierter Schreibvorgang im
  Thread-Pool weiter, ohne die Oberfläche anzufassen (der Prozess kann beim Beenden dennoch auf
  den Thread-Pool warten). Der Scanner joint seinen Thread.
- Netzantworten (JSON, Feeds, Cover, Lyrics) sind größenbegrenzt; zu große Antworten werden mit
  Meldung abgelehnt. FFmpeg bricht Lesevorgänge nach 15 s ohne Fortschritt ab, auch bei lokalen
  Netzlaufwerken.
- Fehlgeschlagene ListenBrainz-Listens werden lokal gespeichert (max. 100, älteste fliegen zuerst)
  und nachgesendet, sobald Verbindung und Token da sind; „playing now“ wird nicht gespeichert.
- Wellenform-Peaks liegen zusätzlich im Nutzer-Cache (`waveforms/*.wfp`); die Dateien lassen sich
  jederzeit löschen. Podcast-Fortschritt und eigene EQ-Presets stehen in `QSettings`.
- Live-Radio-Streams werden weder fortgesetzt noch mit der Warteschlange gespeichert; nach einem
  Neustart ist die Warteschlange leer (Favoriten bleiben). Podcast-Folgen behalten ihren
  Fortschritt. Den Radio-Browser-Suchfilter für Länder erwartet englische Namen oder ISO-Codes;
  gängige deutsche Namen werden automatisch übersetzt.
- Crossfade mischt die letzten Frames anhand des tatsächlichen Decoder-Endes (Lookahead), nicht
  anhand der Container-Dauer. Sehr kurze Folgetitel begrenzen die Überblendung auf 40 % ihrer
  Länge. `PlayerController` bleibt eine breite QML-Fassade (in `player_*.cpp` geteilt); die
  Bibliotheksüberwachung liegt in einem eigenen `LibraryWatcher`.
- Übersetzt ist bisher nur Englisch (`translations/cadence_en.ts`); andere Sprachen fallen auf
  die deutsche Quellsprache zurück. Neue Kataloge lassen sich mit `lupdate` anlegen.
- Alben- und Künstleransicht laden seitenweise nach; sehr große Sammlungen profitieren, brauchen
  aber für den ersten Voll-Durchlauf weiterhin einen vollständigen Scan.
- Die Wiedergabe aus der Bibliothek (Titel, Ordner, alles einreihen) holt die Treffer in einer
  eigenen Datenbank-Verbindung im Hintergrund, statt die Oberfläche zu blockieren. Ein zweiter
  Klick während der Abfrage ersetzt den ersten Auftrag.
- Der MPRIS-Cover-Cache hält die 128 zuletzt genutzten Cover; ältere Dateien unter `mpris/`
  entfernt Cadence beim nächsten Start.

## Mitwirken

Beiträge sind willkommen. Bitte lies vor einem Pull Request die kurzen Richtlinien:

- [CONTRIBUTING.md](CONTRIBUTING.md) – Beitragsrichtlinien und Entwicklungskonventionen
- [SECURITY.md](SECURITY.md) – Sicherheitsmeldungen
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) – Verhaltenskodex

## Changelog

Alle veröffentlichten Versionen und ihre Änderungen stehen in [CHANGELOG.md](CHANGELOG.md).

## Lizenz

Cadence steht unter der **GNU General Public License v3.0 oder neuer**
(`GPL-3.0-or-later`). Der vollständige Text liegt in [LICENSE](LICENSE); Copyright- und
SPDX-Hinweise stehen in [NOTICE.md](NOTICE.md).

## Autor

**Henning Rhoden (Henne)** – Idee, Design und Entwicklung.
