# Cadence – Architektur

## Grundprinzip: UI und Audio strikt getrennt

```
 ┌────────────── UI-Thread (Qt) ──────────────┐        ┌──── Decode-Thread ────┐      ┌─ Audio-Callback (RT) ─┐
 │ QML ⇄ PlayerController ──Commands────────────────▶ │ AudioEngine::run()    │      │ DeviceOutput          │
 │        ▲ Timer (16/50/250 ms) · Poll                │  • Decoder (FFmpeg)   │ ring │  • liest FrameRing    │
 │        └── Snapshot ◀── atomics + SegmentTable ────│  • Gapless-Übergang   │─────▶│  • Volume/Fade/Peak   │
 │        ◀── Events (Error, QueueEnded) ◀────────────│  • Flush/Seek         │      │  • keine Locks/Allocs │
 └────────────────────────────────────────────┘        └───────────────────────┘      └───────────────────────┘
```

* **Commands** (UI → Engine): `std::variant` in einem `std::deque`, das ein kurzer Mutex schützt.
  Nur der UI-Thread produziert, der Decode-Thread konsumiert. Anders als eine feste Queue blockiert
  oder verwirft das Senden nie (auch nicht, wenn der Decode-Thread beim Öffnen auf einem
  Netzlaufwerk hängt); der Audio-Callback berührt die Queue nicht.
* **Snapshots** (Engine → UI): `AudioEngine::snapshot()` wird vom Timer gepollt. Die Position wird
  nicht gezählt, sondern aus dem **Ring-Buffer-Lesezähler** abgeleitet
  (`readCount − segment.startAbs`) – dadurch sample-genau, auch über Gapless-Grenzen und Seeks.
* **Events**: Fehler (inkl. Decoder-Lesefehler und Geräteverlust) und „Queue zu Ende“ laufen über
  eine zweite, kurz mutexgeschützte Deque zurück; der Decode-Thread wartet nie auf einen vollen
  Puffer, und kein Event geht verloren. Ein Fehler trägt einen stabilen `EngineError`-Code plus
  technisches Detail (`std::string`), keinen fertigen UI-Satz; die Qt-Schicht übersetzt ihn mit
  `tr()` (siehe `describeEngineError` in `src/app/engine_errors.cpp`). Alles landet zusätzlich im Log
  (`src/core/logging.cpp`).
* **Audio-Callback** berührt nur `FrameRing`, Atomics (Volume, Mute, ReplayGain-Linear, State, Peak-Level, Flush) und den Equalizer (Biquad-Bank).
* **Equalizer**: 10-Band Graphic EQ (31…16 kHz) + Preamp. Korrekter Triple-Buffer (ein Writer, ein Reader): der UI-Thread beschreibt nur seinen privaten Back-Slot und tauscht ihn per `exchange` gegen den Middle-Slot; der Callback liest ausschließlich seinen privaten Front-Slot und übernimmt beim Blockanfang eine neue Bank. Der Filterzustand (`z1/z2`) liegt audio-privat und nicht in den Bänken, damit der Writer keinen Speicher überschreibt, den der Callback noch liest (dieses Rennen hat TSan gefunden und der Test `Equalizer processes safely …` deckt es ab). Kein Lock im RT-Pfad, keine Warteschleife im UI-Thread. Presets: Flat, Pop, Bass/Treble Boost, Vocal, Rock, Electronic, Classical, Soft, Loudness, Acoustic, Metal, Jazz. Die Kurven sind bewusst deutlich (mehrere dB, Preamp gibt den Headroom zurück) – flache Kurven wirkten im Test wie „nichts passiert“. `test_equalizer.cpp` prüft mit rosa Rauschen, dass jedes Preset den Klang messbar ändert und kein zweites Preset dasselbe Audio liefert. Eigene Presets gehören zur App-Schicht: `PlayerController` speichert Name, Preamp und zehn Bänder als JSON unter `eq/customPresets` in `QSettings` (max. 30, Namen eingebauter Presets sind belegt) und wendet sie über `AudioEngine::setEqGains` an, ohne den Kern zu erweitern.
* **Crossfade**: Optional (default off), equal-power sin/cos, 0,5–6 s. Der Mixer selbst ist eine
  freie, RT-sichere Funktion in `src/core/crossfade.*` (ohne Engine-Zustand, unit-getestet). Ring ≈ 11 s Look-ahead. Decode-Thread hält die letzten `xfWant` Frames von A zurück, bis der Decoder tatsächlich EOF meldet, und mischt erst dann die letzten Frames von A mit den ersten von B – so stimmt die Überblendung auch bei falscher oder fehlender Container-Dauer, und es gehen keine Samples verloren. Nicht gemischte Restframes beider Seiten bleiben in Carry-Puffern erhalten. Beim Übergang wird die Segmentposition um die noch nicht geschriebenen Pufferframes
korrigiert, damit die Anzeige nach der Überblendung stimmt. Callback bleibt allokationsfrei.
* **ReplayGain**: Mode (Off/Track/Album), Preamp (−15…+15 dB) und Track/Album-Gain+Peak sind atomar. Der UI-Thread ruft `recomputeReplayGain()` auf; der Callback multipliziert `volume² × rgLinear`. Album-Gain wird bevorzugt, fehlt er, fällt auf Track-Gain zurück. Bekannte Peaks begrenzen den Linearfaktor (Clipping-Schutz); `appliedRgDb` ist der danach tatsächlich angewendete Pegel. Opus `R128_TRACK_GAIN`/`R128_ALBUM_GAIN` werden als Q7.8-Ganzzahl (1/256 dB) gelesen, nicht als Dezimal-dB.

## Ring-Puffer und Flush-Protokoll

`FrameRing` ist ein SPSC-Ring mit zwei `memcpy`-Blöcken pro Transfer und monotonen 64-Bit-Zählern.
Thread-Regeln:

1. `write()` nur Decode-Thread.
2. `read()` / `discardAll()` nur Audio-Callback.
3. Der Decode-Thread verwirft **nie**, solange das Gerät läuft.

Seek/Load: Decode-Thread leert `pending`, setzt `flushReq`; der Callback verwirft den Ring, setzt
`fadeInReq` und bestätigt mit `flushAck`. Erst danach schreibt der Decode-Thread weiter. Kommt nach
500 ms keine Bestätigung, gilt das Gerät als hängend: Log + Error-Event, Gerät stoppen (das joint
den Callback), dann sicher `discardAll()` und Neustart. Ein 10-ms-Fade-in beim nächsten Block
verhindert Klicks nach Flush/Seek/Gerätewechsel.

## Geräte (miniaudio)

`DeviceOutput` kapselt Context + Device und alle Listen-/Startoperationen unter einem Mutex.
`notificationCallback` meldet `stopped`/`interruption`/`rerouted`; der Decode-Thread prüft das Flag
in `pump()`, meldet den Verlust und startet das zuletzt gewählte Gerät neu. Die UI pollt die
Geräteliste (500 ms) und entdoppelt das Default-Gerät über „Systemstandard“. Hotplug-Refresh läuft
als Command über den Decode-Thread, damit Context-Zugriffe serialisiert bleiben.

## Gapless Playback

Der Decode-Thread füllt den Ring (2^19 Frames ≈ 10,9 s @ 48 kHz) kontinuierlich. Ist ein Track zu
Ende und der Controller hat per `setNext()` einen Nachfolger vorgemerkt, wird dieser **im selben
Strom** weitergedecodet. Pro Track existiert ein `Segment {uid, startAbs, durationFrames}` in einer
eigenen, mutexgeschützten `SegmentTable`; der Snapshot ermittelt den aktuell hörbaren Track aus dem
Lesezähler. Der Controller erkennt den Wechsel an der UID, schreibt Verlauf/Shuffle-Status fort und
lädt den nächsten Vorschlag nach. Kommt `setNext` verspätet, wird der Nachfolger angehängt, solange
der Ring nicht leer gelaufen ist; sonst greift der Fallback `QueueEnded` → normaler Load.

## Decoder und Metadaten

`Decoder` nutzt FFmpeg, resampelt nach f32/stereo/48 kHz und liefert `Ok`, `Eof` oder `Error` plus
`lastError()`/`lastErrorCode()`. `Decoder::open()` gibt `std::expected<unique_ptr<Decoder>,
DecodeFailure>` zurück; `DecodeFailure` bündelt `EngineError` und Detailtext, damit die UI
Fehlerfälle übersetzen kann, ohne deutsche Strings aus dem Kern zu übernehmen. Für lokale
Dateien gilt `protocol_whitelist=file,pipe`; nur der explizite Stream-Pfad erlaubt zusätzlich
`http,https`, damit eine Playlist oder ein Drag-&-Drop-URL FFmpeg nicht zu beliebigen
Netzwerk-/Pseudo-Protokollen überredet. Streams erhalten einen User-Agent und werden nach
Verbindungsabbruch mit begrenztem Backoff neu geöffnet. Allokationen werden geprüft,
`av_read_frame`-Fehler nicht mehr als EOF verschluckt. Der Interrupt-Callback gilt für **alle**
Öffnungs- und Lesevorgänge (15 s ohne Fortschritt): Ein hängender FUSE-/SMB-Mount beendet den
Versuch mit einem Fehler, statt den Decode-Thread dauerhaft zu blockieren.

Cover kommen aus ID3v2 (MPEG/WAV), FLAC-Pictures, MP4-`covr` und Xiph-Pictures (OGG/Opus). Fehlt
ein eingebettetes Bild, sucht Cadence im selben Ordner nach `cover.jpg`/`folder.png`/`front.webp`
(Groß/Kleinschreibung egal). Der `CoverProvider` prüft die Bildgröße vor dem Dekodieren (max. 40 MP),
skaliert auf 768 px und hält bis zu 64 MB dekodierter Bilder im Cache; der Key enthält die
Änderungszeit der Datei und des Ordner-Covers. `computeWaveform`
cacht seine Peak-Serie pro Datei und Änderungszeit im Speicher, damit PlayerBar und Wiedergabeseite dieselbe
Datei nicht doppelt dekodieren. Zusätzlich legt der Qt-freie Kern jede Serie atomar als `waveforms/<hash>.wfp`
(Header + `float`-Peaks) in `setWaveformCacheDir()` ab – `main.cpp` setzt das Nutzer-Cache-Verzeichnis –
und liest sie nach einem Neustart wieder ein; defekte oder fremde Dateien werden verworfen.

## Datenbank

SQLite im WAL-Modus, **eine Verbindung pro Thread**: Auf dem UI-Thread besitzt `LibraryModel`
die Verbindung und stellt sie über `LibraryModel::db()` bereit (auch `PlayerController` nutzt sie,
statt eine zweite auf derselben Datei zu öffnen); der Scanner-Thread hat eine eigene. Schema
(`user_version=6`):

```sql
tracks(
  id, path UNIQUE, title, artist, album, album_artist, duration_ms, mtime, root,
  genre, year, track_num, disc_num, comment, bitrate, sample_rate, channels, format,
  rg_track_gain, rg_track_peak, rg_album_gain, rg_album_peak,  -- REAL, NULL = missing
  rating,          -- 0 = unset, 1–5
  play_count, last_played_ms, added_ms
)
tracks_fts USING fts5(title, artist, album, album_artist, genre, comment,
                     content='tracks', content_rowid='id')
roots(path PRIMARY KEY, added_ms)
playlists(id, name, created_ms)
playlist_items(playlist_id, position, path, title, artist, album, duration_ms,
               PRIMARY KEY(playlist_id, position))
smart_playlists(id, name, rules_json, match_all, limit_count, sort_field, sort_desc,
                created_ms, updated_ms)
```

* Die Schemaversion steht in `PRAGMA user_version` (`kSchemaVersion` = 6). `migrateSchema()`
  führt alle Schritte aus, solange der Bestand älter ist; jeder Schritt ist idempotent
  (`CREATE … IF NOT EXISTS`, Spaltenprüfung vor `ALTER TABLE … ADD COLUMN`), damit auch eine
  Datenbank ohne Versionsstempel konvergiert. Ist die Version aktuell, wird nur noch geprüft,
  ob die Tabellen existieren – der Start prüft dann keine Spalte mehr einzeln.
* Die Track-Spalten stehen **einmal** als Katalog (`kTrackFields` in `library_db.cpp`);
  `trackSelect()` baut daraus jede SELECT-Liste, und `trackFromRow()` bildet dieselbe Reihenfolge
  ab. Eine neue Spalte wird damit an einer Stelle ergänzt, nicht an dreien.
* `upsert` überschreibt **nie** `rating`, `play_count` oder `last_played_ms`.
* Play-Count wird erhöht, wenn ein Titel ≥ 50 % gehört wurde (PlayerController).
* FTS5 hält sich per Triggern synchron; schlägt die FTS-Erstellung fehl, fällt die Suche auf
  `LIKE` zurück (Trigger werden dann entfernt). Genre, Albuminterpret und Kommentar sind in FTS
  und LIKE enthalten. Beim Wechsel auf `user_version=4` wird der FTS-Index mit den neuen
  Spalten neu aufgebaut, damit bestehende Bibliotheken ohne Rescan durchsuchbar bleiben.
  Version 6 legt den Ausdrucksindex `idx_tracks_album_artist_title` an, der die
  `albums()`-Abfrage ohne Tabellenscan bedient.
* Suchanfragen werden tokenweise gequotet (`"token"*`), damit weder FTS-Syntax noch SQL-Muster
  injizierbar sind.
* Alben/Künstler sind Aggregatabfragen; sie liefern zusätzlich den Pfad eines repräsentativen
  Tracks als Cover, damit Karten und Playlists echte Ordnerkunst zeigen. Alben gruppieren nach
  `COALESCE(NULLIF(album_artist,''), artist)`, damit Compilations ein Album bleiben; der Filter
  durchsucht Album, Künstler und Albuminterpret. Filter (`LIKE`, `%`/`_` escaped), `COUNT(*)`
  und `LIMIT/OFFSET` laufen in SQL, damit auch große
  Sammlungen nur die sichtbare Seite laden. Titellisten sind ebenfalls paginiert (300 Zeilen pro
  Seite, `fetchMore` für alle drei Ansichten).
* Der Album-/Künstler-Drilldown nutzt **exakte** Gleichheitsfilter auf Album + Albuminterpret
  bzw. Künstler (kein Suchtext-LIKE) und sortiert nach Disc, Track, Titel. Ein optionaler
  Root-Filter wird als zusätzliche `root = ?`-Bedingung an Suche, Alben, Künstler und alle
  `COUNT(*)`-Abfragen gehängt; die UI hält ihn nur im Modell, nicht in der Datenbank.
* `LibraryDb::albumTracks()` / `artistTracks()` liefern die vollständige, exakt gefilterte
  Trackliste für die Detailansicht; `LibraryModel` hält Drilldown-Titel/-Untertitel und Duration
  als Properties und fällt beim Zurückgehen auf die vorherige Ansicht zurück.
* Das Schema nutzt `INSERT … RETURNING`; beim Öffnen wird `sqlite3_libversion_number()` geprüft
  und alles unter 3.35 mit einer klaren Meldung abgelehnt (CMake verlangt dieselbe Version).
* `LibraryDb::search()` sortiert über eine feste Whitelist (`TrackSort`: Titel, Künstler, Album,
  Dauer, Hinzugefügt, Rating, PlayCount, Year) plus Richtung; die Sortierklausel wird nie aus
  Nutzereingaben gebaut. `LibraryModel` bietet alle acht Schlüssel in der UI und speichert sie per `QSettings`.
*   Die Ordneransicht nutzt `subfolders()` (direkte Unterordner mit rekursiver Titelzahl und Cover-Track),
  `folderTracks()` (direkt bzw. rekursiv per `LIKE`-Präfix mit exakter Präfixprüfung, weil SQLite `LIKE`
  Groß-/Kleinschreibung ignoriert) und `folderInfo()` für die Wurzelkarten. `duplicateTracks()` liefert
  Gruppen mit gleichem, getrimmtem Titel und Künstler (case-insensitiv); leere Titel bleiben außen vor.
  Die Suche läuft in zwei Durchgängen: Zuerst werden nur `id`, Titel und Artist gelesen (der Schlüssel
  entsteht wie bei `lowerTrimmed()` in C++, weil SQLites `lower()`/`trim()` Tabs und Unicode anders
  behandelt). Danach werden nur die Datensätze echter Dubletten in Blöcken zu 200 geladen; nicht
  mehr die ganze Bibliothek.
* Die Wiedergabe aus der Bibliothek (`playLibraryRow`, `playLibraryFolder`, `enqueueAllLibrary`)
  führt die Abfrage nicht auf dem UI-Thread aus: `LibraryModel::querySnapshot()` hält die
  Ansichtsparameter fest, und `LibraryModel::runQuery()` öffnet dafür im Qt-Thread-Pool eine
  eigene Datenbank-Verbindung. Ein während der Abfrage neuer Klick ersetzt den laufenden
  Auftrag; die alte Antwort wird verworfen.
* Playlist-Positionen werden bei Insert/Move/Remove kontiguierlich und 0-basiert neu geschrieben;
  Move/Remove laden die Liste und ersetzen die Zeilen in einer Transaktion. So bleiben auch
  ältere, 1-basierte Bestände konsistent. Item-Metadaten sind Snapshots (Pfad, Titel, Artist,
  Album, Dauer); Rating, ReplayGain und technische Tags werden beim Lesen per `LEFT JOIN` aus
  `tracks` ergänzt, solange die Datei noch in der Bibliothek liegt.

## Scanner

Der Scanner läuft in einem `std::jthread` mit eigener DB-Verbindung. Er benutzt einen expliziten
Verzeichnis-Stack statt eines rekursiven Iterators: ein unlesbares Unterverzeichnis wird
übersprungen, der Rest läuft weiter. Fortschritt wird alle 200 Dateien gemeldet, Transaktionen
werden gebatcht. Aufräumen gelöschter Einträge (`root` + Keep-Liste) passiert nur, wenn der Scan
vollständig war – ein Berechtigungsfehler darf keine gültigen Zeilen löschen. Ein fehlgeschlagener
`COMMIT` bricht den Scan ab, statt ohne Transaktion weiterzulaufen. Roots sind persistent und werden **rekursiv** von `QFileSystemWatcher` überwacht (Debounce 1,5 s,
Soft-Limit 10 000 Ordner). Beim ersten Hinzufügen eines Roots wird der gesamte Baum registriert;
bei `directoryChanged` nur der geänderte Ordner plus direkte Kinder. Entfernte Roots droppen alle
Watches unter dem Präfix. Die Watcher werden beim Start aus der Datenbank wieder eingerichtet.
Parallele Scan-Wünsche landen in einer Queue statt verworfen zu werden.

Wird ein Root entfernt, während genau dieser Root gescannt wird, setzt `removeRoot()` nur
`pendingRootRemoval_` und fordert den Stop an. Die eigentliche Arbeit (Zeilen löschen, Watches
abziehen, Modell neu laden) erledigt `finishScan()` in `dropRoot()` – der UI-Thread wartet damit
nie auf einen Verzeichnisdurchlauf, der bei einem abgezogenen Netzlaufwerk Minuten dauern kann.

## Tag-Editing

`writeTrackTags` (TagLib PropertyMap + klassisches Tag-Interface) schreibt nur gesetzte Felder
zurück und kann Cover ersetzen oder entfernen (ID3v2 APIC, FLAC/Xiph PICTURE, MP4 covr, WAV-ID3;
das WAV-ID3-Chunk wird beim Speichern angelegt). Geschrieben wird **atomar**: Die Datei wird in
eine versteckte temporäre Kopie mit gleicher Endung im selben Ordner kopiert (die Rechte werden
übernommen), TagLib schreibt in die Kopie, und erst nach erfolgreichem `save()` benennt
`std::filesystem::rename` sie über das Original. Schlägt ein Schritt fehl, wird die Kopie
entfernt und das Original bleibt unverändert. Es liefert
`std::expected<void, TagWriteError>` mit Code (`NotFound`, `OpenFailed`, `TempFailed`,
`CoverFailed`, `SaveFailed`) und Detailpfad.

`TagEditor` (`src/app/tag_editor.*`) führt Laden und Schreiben im Qt-Thread-Pool aus. Der
Controller reicht nur Pfade und Felder durch; `fieldsLoaded` liefert gemischte Werte als `null`,
`saveProgress(done,total)` aktualisiert den Dialog, `recordWritten` bringt jede geschriebene Datei
zurück. So bleiben QML und SQLite im UI-Thread: `PlayerController::onTagsRecordWritten` schreibt
Library-DB, Playlist-Verbindung, Queue-Kopien und die Now-Playing-Metadaten fort – ohne Rescan.
Der Destruktor wartet höchstens 10 s auf laufende Batches. Vorher setzt er unter dem Mutex eines
`ProgressSink` den Objektzeiger auf `nullptr`; ein noch laufender Worker kann danach keinen
Fortschritt mehr posten und beendet sich im Thread-Pool, ohne das zerstörte Objekt anzufassen.

## Navigation

`QueueNavigator` kapselt Reihenfolge, Shuffle ohne Wiederholung, Repeat-Logik und Verlauf (max. 128
Einträge) – ohne Qt, damit testbar. Der Controller cached den einmal gewählten Shuffle-Nachfolger, solange er gültig
bleibt, und lädt ihn per `setNext()` vor. `Play` nach `Stop` lädt den aktuellen Eintrag neu, weil
die Engine ihren Decoder beim Stop freigegeben hat. Seeks werden im Controller 25 ms lang
koalesziert, damit Waveform-Dragging keine Command-Flut erzeugt; die UI zeigt das Ziel sofort
(optimistisch, 400 ms Guard).

Abgelegte oder aus dem Kontextmenü eingereihte Pfade laufen über `requestPaths()`: Bekannte
Dateien beantwortet die Bibliothek sofort per Indexabfrage, nur unbekannte Pfade werden in einem
`QtConcurrent`-Worker per TagLib gelesen. Wünsche landen in einer geordneten Liste, damit zwei
schnelle Aktionen nicht vertauscht werden; ein Netzlaufwerk blockiert damit nie die Oberfläche.
Engine-Kommandos liegen in einem `std::deque` hinter einem Mutex (UI-Thread als einziger
Producer, Decode-Thread als Consumer). `AudioEngine::send()` legt das Kommando ab und weckt den
Decode-Thread; es wartet nie, pollt nicht und verwirft nichts – auch wenn der Decode-Thread
gerade in einem langsamen Öffnen (Netzlaufwerk) steckt.

## Online-Dienste und Streams

Jeder Dienst liegt in einem eigenen Controller mit `QNetworkAccessManager` und eigenem
Reply-Zeiger; ein Wechsel des Titels/Senders bricht den alten Request ab (`disconnect` **vor**
`abort`/`deleteLater`), damit ein verspätetes `finished` keinen dangling Pointer mehr sieht.
Antworten werden über `readBounded()` (`src/app/net_util.*`) mit festen Obergrenzen gelesen
(JSON 2 MB, Feed 8 MB, Cover 12 MB, Lyrics 1 MB); deklariert eine Antwort eine zu große
`Content-Length` oder überschreitet sie das Limit beim Lesen, wird sie abgelehnt und der Nutzer
bekommt eine Meldung. So kann ein fehlerhafter oder bösartiger Server den Speicher nicht füllen.

* `LyricsController`: sucht zuerst neben der Audiodatei nach `.lrc`/`.txt`, parst `[mm:ss.xx]`
  und fragt sonst LRCLIB (`/api/get`) mit Titel, Künstler, Album und Dauer. Ein Treffer mit
  Zeitmarken wird für die Sync-Zeile im Dialog aufbereitet; `lyricsChanged` kommt auch beim
  lokalen Treffer.
* `OnlineMetadata`: MusicBrainz-Release-Suche (User-Agent Pflicht, Lucene-Sonderzeichen
  `\\` und `"` werden maskiert) und anschließender Cover-Art-Archive-Download; temporäre
  Cover-Dateien werden vor einem neuen Download und beim Beenden gelöscht. Der Dialog übernimmt
  Titel, Albuminterpret, Jahr und Cover in den Tag-Editor, gespeichert wird erst mit „Speichern“.
* `RadioController`: Radio-Browser-Suche nach Name, Genre und Land. Tags werden klein
  geschrieben, weil der Server die Tag-Suche case-sensitiv filtert; deutsche Ländernamen (und
  ISO-Codes) werden auf `countrycode` abgebildet, unbekannte Namen gehen als `country` an die
  API. Ein Suchlauf probiert nacheinander `all.api.radio-browser.info`, `de1` und `de2`;
  übernommen werden nur `http(s)`-Sender (`url_resolved`, sonst `url`), getrimmt und mit
  normalisiertem Schema. Favoriten liegen als JSON in `radio/favorites` (max. 200, älteste
  fallen heraus) und lassen sich in der Favoritenleiste direkt entfernen.
* `PodcastController`: iTunes-Suche (Treffer enthalten `artworkUrl600`, sonst `artworkUrl100`),
  Abos als RSS-URLs in `podcasts/subscriptions`, Laden und
  Parsen des Feeds (RSS 2.0 und Atom) inklusive Episodentitel, Dauer und Enclosure-URL. Die
  Suchkarten in `PodcastView` zeigen das Cover als 52-px-Thumbnail mit Podcast-Icon als
  Fallback, solange das Bild lädt oder fehlt. Der
  Parser versteht verschachteltes HTML und numerische Entities; `stripTags()` beachtet dabei
  Anführungszeichen in Attributen; Feed-URLs sind auf `http` und `https` begrenzt. Die Dauer
  (`HH:MM:SS`, `MM:SS` oder Sekunden) wird nach `durationMs` umgerechnet. Fortschritt und
  „gehört“-Status jeder Folge liegen URL-basiert unter `podcasts/progress` in `QSettings` (max. 500,
  die ältesten fallen heraus); `recordProgress()` speichert die Position gedrosselt (Änderungen ab
  1 s) und markiert ab 95 % als gehört. `PlayerController::loadIndex()` setzt Podcast-Folgen an
  der gespeicherten Position fort, `tick()` meldet die Position alle 5 s und beim Titelwechsel,
  Pause und Stop. Live-Radio-Streams tragen `TrackRecord::liveStream = true` und sind davon
  ausgenommen: Sie schreiben keinen Podcast-Fortschritt, werden nicht fortgesetzt und nicht in
  der Sitzung gespeichert. Fällt ein Live-Stream aus, versucht `handleLiveStreamLost()` es nach
  2 s bis zu dreimal erneut (`reconnectLiveStream()`), ein stabiler Lauf von 10 s setzt den Zähler
  zurück; danach stoppt Cadence sauber.
* `Scrobbler`: ListenBrainz `playing-now` und `single`-Import mit `duration_ms` in
  `additional_info`; `validateToken()` wertet die Antwort über `parseTokenValidation()` aus und
  prüft das Feld `valid` – auch HTTP 200 mit `{"valid": false}` gilt als ungültig. Der Token
  liegt im System-Schlüsselbund (QtKeychain, Service „Cadence“),
  ein alter `scrobble/token`-Wert in `QSettings` wird migriert, und ohne Schlüsselbund-Dienst
  greift dieser Fallback. Er setzt die QSettings-Datei auf Besitzer-Rechte (0600) und meldet über
  `secureStorage=false` einen Hinweis in den Einstellungen. Optionaler Verbindungstest; Fehler landen als Statusmeldung in der
  UI, nie als Blockade. Fehlgeschlagene `single`-Listens landen mit ihrem `listened_at` in der
  Warteschlange `scrobble/pending` (JSON in `QSettings`, max. 100, älteste fliegen zuerst) und
  werden als `listen_type: "imported"` nachgesendet – beim Start, beim Aktivieren/Token-Setzen,
  nach dem nächsten Erfolg und per 10-Minuten-Timer. `playing_now` wird nicht gespeichert.
* `TrayController`: QSystemTrayIcon mit Menü (Fenster, Wiedergabe, nächster/vorheriger Titel,
  Beenden) und Track-Benachrichtigungen; das Menü gehört dem Controller und wird im Destruktor
  freigegeben. Das Icon kommt aus der Qt-Ressource `:/qt/qml/Cadence/icons/cadence.svg`.

Die App läuft als **Single Instance**: `QLocalServer`/`QLocalSocket` leiten Dateipfade an die
bereits laufende Instanz weiter und holen deren Fenster nach vorn; der Screenshot-Modus
überspringt den IPC-Server. Ein HTTP(S)-Stream wird über `Player.playStream()` bzw.
`enqueueStream()` als Track mit dem Pseudo-Album „Stream“ geführt.

## Warteschlange über Neustarts

`session::saveQueue()` (`src/app/session_state.*`) schreibt beim Beenden Queue-Pfade, aktuellen
Index und Position als kompaktes JSON nach `QSettings`. Einträge mit `liveStream` werden dabei
übersprungen und der aktuelle Index entsprechend angepasst; enthält die Queue nur einen
Live-Stream, entfernt `saveQueue()` die gespeicherten Schlüssel. `saveQueuePosition()` schreibt
für Live-Streams keine Position. `PlayerController` unterscheidet dabei drei
Anlässe: Strukturänderungen (Queue, Index, Titel) schreiben die volle Queue, reine
Einstellungsänderungen nur `PlaybackSettings`, und die periodische Positionsspeicherung (alle 10 s)
nutzt `session::saveQueuePosition()`, das nur `queue/positionMs` setzt. So wird eine große Queue
nicht alle 10 s serialisiert. `session::loadQueue()` validiert Index
und Position gegen die geladene Liste und verwirft kaputtes JSON. Beim Start baut
`restoreQueueState()` die `QueueModel`-Zeilen wieder auf, setzt den `QueueNavigator` und lädt den Titel **pausiert** an die
gespeicherte Position – kein Autoplay, fehlende Dateien werden übersprungen. Das Flag
`restorePending_` sorgt dafür, dass ein Ladefehler während der Wiederherstellung nicht den
nächsten Titel startet. `CADENCE_NO_QUEUE_RESTORE=1` (nur mit `CADENCE_ENABLE_TEST_HOOKS=ON`)
schaltet das Feature ab.

## Darstellung und Desktop

`Theme.qml` hält drei Paletten (Dunkel, Hell, Kontrast); `Player.theme` und `Player.uiScale`
werden in `appearance/theme` bzw. `appearance/scale` gespeichert und von `CADENCE_THEME` /
`CADENCE_UI_SCALE` für Tests überschrieben. `Main.qml` stellt Fenstergröße, Position und letzte
Seite aus `QSettings` wieder her und versteckt das Fenster beim Schließen nur, wenn
`closeToTray` **und** `trayAvailable` gelten. Sonst beendet es die App ausdrücklich per `Qt.quit()`:
Die Tray-Registrierung hält in Qt 6 einen `QEventLoopLocker`, der das automatische Beenden nach dem
letzten Fenster sonst ignoriert. Der Sleep-Timer ist eine eigene Klasse
(`SleepTimer`) und stoppt die Engine über ihr `expired`-Signal; `DeviceManager` kapselt die
Geräteauswahl und den Hotplug-Abgleich im Sekundentakt. Die Queue-/Positionssicherung wird bei
Änderungen und periodisch während der Wiedergabe angestoßen (Debounce), damit ein harter
Abbruch höchstens wenige Sekunden kostet.

## Bibliotheks-Drilldown in der UI

`LibraryView` hält `drilldown`-Zustand und -Titel aus dem Modell, zeigt im geöffneten Album die
Trackliste mit Disc-/Track-Reihenfolge und bietet Play/Shuffle/Enqueue. Der Zurück-Chip ruft
`closeDrilldown()`. Root-Chips setzen `rootFilter` (Filter) und haben ein separates × zum Entfernen. Die vierte Ansicht
„Ordner“ browst über `folderPath` durch die Bibliothekswurzeln und Unterordner; `LibraryFolderRow`
zeigt Ordnerkarten mit Cover, Titelzahl und Abspielen-Knopf, `openFolderRow()` öffnet die per
Tastatur gewählte Karte. `allMatching()` nimmt in dieser Ansicht den ganzen Unterbaum, damit
„Ordner abspielen“ und „Einreihen“ rekursiv wirken. Der Knopf „Dubletten“ öffnet `DuplicateDialog`:
`Player.findDuplicates()` liefert Gruppen (Titel, Künstler, Album, Dauer, Format, Bitrate, Dateigröße),
`Player.removeLibraryPaths()` löscht nur die markierten Datenbankzeilen. Die Einträge sind per Tab
erreichbar; Pfeil hoch/runter wechselt die Zeile, Space/Enter schaltet die Auswahl um, Escape schließt.
Die Mehrfachauswahl lebt in der View, nicht im Modell: Checkbox-Modus, „Alle“, Batch-
Tags über `TagEditDialog`, Batch-Rating über `Player.setPathsRating`, Queue/Playlist über
`enqueuePaths` bzw. den Picker.

## Übersetzungen

Quellsprache ist Deutsch: alle UI-Strings laufen durch `qsTr()` bzw. `tr()`.
`translations/cadence_en.ts` entsteht mit `lupdate` aus `qml/` und `src/`, `lrelease` läuft über
`qt_add_lrelease` im Build und legt die `.qm`-Dateien unter `:/i18n` ab. `main.cpp` installiert
einen `QTranslator` nur dann, wenn die Systemsprache nicht Deutsch ist und ein Katalog vorhanden
ist – Deutsch bleibt die Referenzsprache. Die Engine- und Tag-Fehlercodes werden erst hier
übersetzt; der Core enthält keine UI-Sätze.

## UI-Schicht

* `Player` (QML-Singleton) kapselt Engine, `QueueModel`, `LibraryModel`, `PlaylistModel` und
  `PlaylistTracksModel`. QML kennt keine Engine-Interna. Die Tastenkürzel liegen im
  `Keymap`-Singleton, der reine Oberflächenzustand (fokussierte Liste, Tastenaufnahme) in
  `UiState`.
* Jeder Queue-Eintrag hat eine eindeutige `TrackUid`; dieselbe UID meldet die Engine zurück.
* Bibliothek: Ansichten Titel/Alben/Künstler, Root-Chips, Sortiermenü, Scan-Fortschritt,
  Pagination über `canFetchMore`/`fetchMore`. Das Menü setzt `sortKey`/`sortDescending` am
  `LibraryModel`; jede Suche bekommt die Sortierung mit.
* `Player.upNext` liefert die nächsten drei Queue-Einträge als `QVariantList`; die
  Wiedergabeseite rendert daraus die Up-next-Spalte und springt per Klick in die Queue.
* Queue und Playlist-Tracks ordnen per Griff neu: ein `MouseArea` am Griff übersetzt die
  Zeigerposition in einen Zielindex, markiert die Zielzeile und ruft beim Loslassen
  `QueueModel::move` bzw. `Player.movePlaylistItem` auf. Tastatur-Navigation läuft über
  `ListView.currentIndex`; das `UiState`-Singleton teilt der globalen Tastensteuerung mit, wenn
  eine Liste fokussiert ist, damit `↑`/`↓` nicht gleichzeitig die Lautstärke ändern. Sidebar,
  Playlist-Liste und die Track-Listen sind per Tab erreichbar; `Esc` in der Suche leert sie und
  gibt den Fokus an die aktive Liste zurück.
* `WaveformItem` rendert echte Peaks (FFmpeg-Decode im Thread-Pool, abbrechbar per
  `std::stop_token`), Reveal-Animation, Hover-Vorschau mit Zeit-Einblendung, Click/Drag-Seek.
* `MPRIS` veröffentlicht UID-basierte Track-IDs, echte `CanSeek`/`CanGoNext`-Werte und sendet
  `PropertiesChanged` nur bei Änderungen. Die Cover-Datei für `mpris:artUrl` wird pro Pfad und
  Cover-Cache-Stempel zwischengespeichert und nur bei neuer Version atomar (`QSaveFile`) geschrieben.
  CMake definiert `CADENCE_HAS_MPRIS` und linkt `Qt6::DBus` für Bibliothek **und** Executable;
  `main.cpp` registriert `MprisService` deshalb auch im ausgelieferten Programm.
* Design-Tokens (Farben inkl. Alpha-Varianten, Radien, Typo-Skala) liegen ausschließlich in
  `qml/Theme.qml` (Studio Dark: warmes Schwarzbraun, Pergament-Text, Amber/Kupfer); Komponenten
  enthalten keine Farb-Literale mehr, nur `"transparent"` als Keyword und berechnete
  Palette-Interpolationen. Die Schriftfamilie wird zur Laufzeit aus dem
  Stack der installierten Fonts gewählt. `textTertiary` erfüllt auf allen Flächen ≥ 4,5:1 (WCAG AA).
  Wichtige Controls tragen `Accessible`-Rollen/Namen.
* Wiederverwendbare Bausteine: `AppHeader` (schmale Kontextleiste + About-Button), `PageTitle`,
  `Pill`, `PlayButton`, `AppButton` (ein Button für Dialoge und CTAs, inkl. Fokusring und
  Space/Enter), `EqBars`, `ContextMenu` und `RoundedImage`. `ContextMenu` ist ein
  Overlay-Popup, das Einträge als JS-Liste (`item`/`sep`/`rating`) bekommt, an
  Fensterkoordinaten öffnet, sich im Fenster klemmt und beim Schließen die Aktion ausführt;
  die Views bauen die Einträge lokal, damit `openGroup()`, Umbenennen/Löschen und der
  Playlist-Picker ohne Umweg über globale Zustände erreichbar bleiben. `RoundedImage` maskiert Cover per
  `MultiEffect`-Alpha, weil `clip` keine Ecken rundet. Die Listen wurden in eigene Komponenten
  zerlegt: `components/library/` (`LibrarySortMenu`, `LibraryRootChips`, `LibraryEmptyState`,
  `LibrarySongRow`, `LibraryGroupCard`), `components/playlists/` (`PlaylistListRow`,
  `PlaylistTrackRow`) und `components/smart/SmartRuleRow`. Die Delegates greifen auf
  `ListView.view`/`GridView.view` erst nach der Konstruktion zu (Guards), weil das Attached
  Property beim ersten Binden noch `null` ist. `ContextMenu` gibt seinem `contentItem` die
  Spaltenhöhe als `implicitHeight`, damit Popup-Hintergrund, Klickflächen und Klemmen am
  Fensterrand zur Eintragsliste passen. Queue- und Playlist-Drag-Griffe setzen
  `preventStealing: true` und nutzen den formalen `mouse`-Parameter in `onPositionChanged`;
  sonst stiehlt die Flickable den Zug oder Qt warnt über den undeklarierten Parameter.
  `Theme.sidebarWidth` wächst mit `Theme.scale` (252 px bei 100 %), Sidebar-Texte eliden;
  die rechte PlayerBar-Gruppe hat 300 px (schmal 252 px), damit alle Regler sichtbar bleiben
  und das Geräte-Popup innerhalb des Fensters öffnet. `DevicePopup` und `PlaylistPicker` setzen den
  Tastaturzeiger in `onAboutToShow` auf den ersten Eintrag, damit er nach der Öffnungsanimation
  nicht mehr zurückgesetzt wird. Im Equalizer sind die Preset-Kacheln per Tab erreichbar und
  reagieren auf Space/Enter; die Checkbox „Inhalt der Warteschlange übernehmen“ im
  Playlist-Dialog ist ebenfalls per Tab/Space/Enter schaltbar. `TagEditDialog` setzt den Fokus
  nach dem Laden ins Titelfeld.
* Die acht Seiten (Wiedergabe, Queue, Bibliothek, Playlists, Smart Playlists, Radio, Podcasts,
  Einstellungen) teilen sich Seitenränder, Header-Hierarchie und Hover-/Fokus-Sprache.
  Bibliothek und Playlists nutzen Karten bzw. Listen mit echten Covern; Queue, Bibliothek und
  die geöffnete Playlist markieren den laufenden Titel mit Akzentfläche, Rand und animierten
  Pegelbalken. Ein Klick auf Album/Künstler öffnet die Titel, ein Zurück-Chip stellt die
  vorherige Ansicht wieder her. Die Kompakt-Sidebar zeigt bei Hover Tooltips; Warteschlangen
  werden erst nach einer Bestätigung geleert. Die Einstellungsseite bündelt Audio, Darstellung,
  Bibliothek, Desktop, Scrobbling und About; `ShortcutsDialog` dokumentiert die Tasten, der
  Lyrics-Dialog markiert die aktuelle Zeile, Radio/Podcast-Ansichten zeigen Lade- und
  Fehlerzustände statt leerer Flächen.
* `CADENCE_SCREENSHOT` rendert das Fenster nach einer Verzögerung und beendet die App; die
  Dokumentationsbilder entstehen so reproduzierbar unter Xvfb (GL) bzw. offscreen.

## Threading-Invarianten

1. Control-Methoden von `AudioEngine` nur vom UI-Thread aufrufen.
2. Im Audio-Callback: keine Allocation, keine Locks, kein I/O, keine FFT (das Spektrum läuft in
   einem eigenen Thread, der Callback kopiert nur).
3. `FrameRing::discardAll()` nie vom Producer, solange das Gerät läuft.
4. SQLite: eine Verbindung pro Thread (WAL). UI-Thread teilt `LibraryModel::db()` mit dem
   Controller; der Scanner-Thread hat seine eigene Verbindung.
5. Snapshot-Zustand ist atomar, Events und Kommandos sind kurz mutexgeschützt; nie im RT-Pfad.

## Visualizer

`SpectrumAnalyzer` (`src/core/spectrum.*`) rechnet **nicht** im Audio-Callback: Die FFT (1024
Punkte, Hann-Fenster, 960-Frame-Hop ≈ 50 Updates/s, 32 logarithmische Bänder von 40 Hz bis
16 kHz) läuft in einem eigenen `std::jthread`.

Der Callback ruft nur noch `feed()`, das die interleaved Frames per `memcpy` in eine SPSC-
Warteschlange von 8192 Frames (≈ 170 ms) kopiert. Die Ringgröße ist eine Zweierpotenz
(`static_assert`); Masken beziehen sich auf Samples (`kInputSamples`, `kSampleMask`), nicht auf
Frames. Ist die Schlange voll, werden Frames
verworfen – ein Visualizer darf die Ausgabe nie bremsen. Der Analyse-Thread leert die Schlange
alle 10 ms, faltet auf Mono, rechnet bei Hop-Grenzen, glättet Attack/Release und veröffentlicht
die Bänder als `std::atomic<float>`-Array. Kommen keine Frames (Pause, Stop), läuft `idle()` und
die Balken laufen aus.

`AudioEngine::snapshot()` kopiert die Bänder nach `Snapshot::spectrum`; `PlayerController` reicht
sie als `QVariantList` weiter und feuert `spectrumChanged` nur, wenn sich ein Band um mehr als
0.01 bewegt. `push()`/`idle()`/`publish()` bleiben als synchroner Pfad für Tests und Werkzeuge
erhalten.

Die Farben liefert das QML-Singleton `Palette` (`CoverPalette`): Es dekodiert die Cover-Bytes aus
dem Metadaten-Cache auf 48 px, gewichtet ein Hue-Histogramm nach Sättigung/Helligkeit und hält bis
zu drei nutzbare Farben in einem `QCache` (Schlüssel: Pfad + Cover-Cache-Stempel). Die Berechnung
läuft in einem Worker, der nur das Ergebnis zurückliefert; ein `QFutureWatcher` übernimmt es im
UI-Thread (kein Objektzeiger aus dem Worker), und ein `revision`-Zähler aktualisiert das
QML-Binding. `NowPlayingView` zeichnet damit die Spektrum-Krone aus 28 Balken über dem Cover und
färbt die Ambient-Kreise ein.

## Tastenkürzel

`Keymap` (`qml/Keymap.qml`, Singleton) hält die Aktionen in einer Liste `{ id, label, def }` und
die Abweichungen als JSON in `QSettings` (`shortcuts/overrides`). `Main.qml` bindet jede
`Shortcut`-Sequenz an `Keymap.sequence(id)`; weil die Funktion die Property `bindings` liest,
aktualisieren sich alle Bindings, sobald eine Taste geändert wird. `Keymap.setBinding()`
löst eine bereits vergebene Kombination beim alten Befehl, damit kein Kürzel tot wird.

Der Dialog `ShortcutsDialog` ist Übersicht und Editor: Klick auf die Taste, dann die neue
Kombination drücken; `Keymap.sequenceForEvent()` baut aus `event.key`, `event.modifiers` und
`event.text` den Qt-Namen („Ctrl+Shift+R“). Während des Belegens setzt der Dialog
`UiState.capturingKeys`, und `Main.qml` schaltet alle globalen Kürzel ab – sonst würde das
Fenster genau die Taste abfangen, die zugewiesen werden soll.

## Module und Verantwortlichkeiten

`PlayerController` ist die QML-Fassade; vier Dinge sind bewusst ausgelagert, weil sie sonst in
derselben Datei mitwachsen:

* `src/app/player_playlists.cpp` – dieselbe Klasse, andere Übersetzungseinheit: Playlists,
  Smart Playlists (inklusive JSON-Import/-Export) und der M3U/CUE-Import.
* `src/app/player_transport.cpp` – Wiedergabe: `tick()`, Engine-Events, Gapless-Preload,
  Play/Pause/Stop/Seek, Lautstärke, Shuffle/Repeat, Streams und die Warteschlangen-Navigation
  (`canGoNext`/`canGoPrevious`).
* `src/app/player_queue.cpp` – Warteschlangen-Inhalt: `upNext()`, Nachladen aus der Bibliothek,
  Verzeichnis-Wünsche, Entfernen und Leeren.
* `src/app/player_settings.cpp` – alles Gespeicherte: `QSettings`-Laden/Speichern, Theme/Scale,
  Sleep-Timer-Weiterleitung, ReplayGain, Equalizer und Crossfade. Geräte liegen in
  `device_manager.*`, der Sleep-Timer in `sleep_timer.*`, die Cover-Palette in `cover_palette.*`.
* `src/app/player_library.cpp` – Bibliotheks- und Import-Fassade: Bewertungen, `trackInfo`,
  Streams, Ordner-Wurzeln, Datei-Import, `revealInFolder` und die Reaktion auf Tag-Schreibvorgänge.
* `src/app/library_watcher.*` – eigener, testbarer Watcher für Bibliothekswurzeln
  (rekursives Einsammeln der Verzeichnisse im Worker-Thread, begrenzt auf 10 000, Debounce und
  Zuordnung zum nächsten Root). `LibraryModel` hält ihn als Member.
* `player_controller.cpp` selbst enthält nur noch Konstruktion, Signale, `version()`,
  `features()` und `withDb()`. Alle Player-Dateien definieren dieselbe Klasse, jede Funktion steht
  genau einmal.
* `src/app/engine_errors.*` – übersetzt `EngineError`-Codes in Sätze. Kontext ist
  `cadence::PlayerController` (so schreibt lupdate ihn für namensraumgebundene QObjects), und
  jeder Aufruf übergibt den Quelltext als Literal – sonst würde lupdate die Texte nicht finden.
* `src/app/playback_settings.*` – alle `QSettings`-Schlüssel für Wiedergabe und Darstellung an
  einer Stelle, inklusive Klemmung der Werte beim Laden.
* `src/app/session_state.*` – Queue-Persistenz (unverändert).

## Tests

Catch2 deckt ab: Ring (inkl. SPSC-Stress und `std::span`-Überladungen), Decoder (generierte WAV,
Seek, Fehler), M3U, SQLite (Upsert, FTS inkl. Migration alter Schemata, Sortierung,
Alben/Künstler inkl. Gruppierung nach Albuminterpret, Roots, Cleanup, Playlists, Smart-Limit/Join),
Tag-Schreiben inkl. eingebettetem Cover und Fehlercodes, Cover-Fallback auf Ordnerdateien,
TagEditor asynchron (Laden, Batch-Schreiben, Fortschritt), Queue-Persistenz (Roundtrip, kaputtes
JSON), Crossfade-Mixer (Equal-Power-Kreis, Chunking, Nullpuffer), Engine-Fehlercodes,
Smart-Playlist-Queries (gemischte Typen, ungültige Zahlen, LIKE-Escaping, `in_last_days`),
Equalizer (Flat-Passthrough, Presets, Band-Boost, Bankwechsel unter Last), Waveform-Reduktion,
`SegmentTable` und `QueueNavigator` (inkl. History-Cap), der Spektrum-Analyzer (Sinus im
erwarteten Band, Bass vor Höhen, Auslaufen in Stille) und das Veröffentlichen der Bänder aus
`AudioEngine::snapshot()`. Dazu kommen Paging/Filter in SQL
(`LIMIT/OFFSET`, Wildcard-Escaping), der `removeMissing`-Sweep mit Keep-Liste und ein
Crossfade-Fall, in dem `setNext` einen laufenden Übergang nicht neu startet. Dazu kommen der
exakte Album-/Künstler-Drilldown samt Disc-/Track-Reihenfolge, die Albuminterpret-/Kommentar-
Suche, Root-Filter in allen Aggregaten, die Playlist-Suche, der CUE-Parser (quoted/unquoted FILE, relative Pfade, Dedupe, Track-Titel-Abgrenzung) und ein CUE-Import als echte Playlist. Insgesamt 166 Testfälle. Dazu kommen Tests für die Ordnerabfragen und die Ordneransicht des Modells,
die Dubletten-Gruppierung, Podcast-Dauerformate und Fortschritt/Gehört-Status, eigene EQ-Presets
(inklusive Neustart-Persistenz) und den Wellenform-Cache auf Datenträger. Neu sind Tests für den `LibraryWatcher` (verschachtelte Ordner,
Symlink-Schleifen) und den Crossfade-Übergang vor dem Titelende. Neu in 0.9.1 sind Tests für die
Größengrenze von `readBounded`, die
Scrobbler-Warteschlange (`imported`-Payload, Kappung) und die Smart-Playlist-Regeln (eine
ungültige Regel wirkt nur auf ihren Zweig, JSON-Escapes in Schlüsseln); der AIFF-Tag-Test nutzt
einen eigenen Unterordner und prüft, dass keine Temp-Datei zurückbleibt. Neu in 0.9.0 sind die
Schemamigration (Version wird gestempelt, ein Bestand ohne
Versionsstempel wird ohne Datenverlust nachgezogen), die Parser-Robustheit (M3U, CUE und Regel-JSON
mit zufällig abgeschnittenen oder veränderten Bytes), die Verschachtelungsgrenze der
Smart-Playlist-Regeln, der ListenBrainz-Payload mit `duration_ms`, das MusicBrainz-Escaping,
der Podcast-Parser (RSS mit verschachteltem HTML sowie Atom), der Sleep-Timer, das
Cover-Schreiben für AIFF sowie die Schutzfälle für Stream-Waveform, ungültige Podcast-URLs,
veraltete Tag-Editor-Antworten und fehlende Bibliothekspfade. Zeitbasierte Warteschleifen laufen über `tests/wait_until.hpp`, damit
Timeouts nicht pro Test anders ausfallen; der Controller-Test wartet auf Zustände statt auf feste
Schlafzeiten. Neu in 0.9.7 sind Tests für die Radio-Such-URL (Genre klein geschrieben,
Länderzuordnung, ISO-Codes), die Server-Reihenfolge, das Entfernen und die Grenze der Favoriten
sowie das Überspringen von Live-Streams in der Sitzung. Neu in 0.9.8 sind ein Test für die
`valid`-Prüfung der ListenBrainz-Token-Antwort (inklusive HTTP 200 mit `valid: false`) und ein
Test für das sofortige Leeren von `audio/eqPreset` beim Löschen des aktiven EQ-Presets.
Neu in 0.9.9 sind Tests für die Restdauer der Warteschlange ab dem aktuellen Titel sowie ohne aktuellen Titel und mit geklemmter Position, außerdem der JSON-Roundtrip für Smart Playlists (einzeln und als Sammlung) sowie ungültige Dateien.

CI baut mit `-Werror` und prüft clang-format/clang-tidy. Der ASan/UBSan-Job baut mit
`CADENCE_BUILD_APP=ON` und `CADENCE_ENABLE_TEST_HOOKS=ON`, deckt also neben dem Kern auch
Scanner-Thread, Cover-Palette und Controller-Modelle ab. Der TSan-Job baut mit
`CADENCE_BUILD_APP=OFF` und prüft den Qt-freien Kern: Qt-eigene Thread-Pools und
`QNetworkAccessManager` melden unter TSan Races in uninstrumentierten Qt-Bibliotheken, die
nicht aus Cadence stammen.

Für die Oberfläche gibt es `tests/qml_smoke.sh`: Es startet die App achtmal (eine Seite pro Lauf)
offscreen, lässt sie über `CADENCE_SCREENSHOT` genau ein Bild rendern, prüft mit Pillow, dass
es ein gültiges PNG mit sichtbarem Inhalt ist und die Seiten sich unterscheiden, und durchsucht
das Log nach QML-Fehlern (`is not a type`, `ReferenceError`, `Binding loop`, …). Damit ist jede
Seite und jede Karte mindestens einmal instanziiert. Dazu kommen acht Interaktionspaare:
Drei klicken mit `CADENCE_SMOKE_CLICK` auf den Sammlungskopf (ohne/mit Klick), auf „Neue Playlist“
im Leerzustand und auf „Bibliothek öffnen“ in der leeren Warteschlange; zwei Paare senden
Tastendrücke über `CADENCE_SMOKE_KEYS` (zehnmal Tab bis zum Sortierknopf bzw. elfmal Tab bis
„Neue Regel“, dann Space) und öffnen damit Sortiermenü und Smart-Playlist-Editor; ein Paar prüft
den Duplikate-Dialog (Tab+Leertaste öffnet, Escape schließt), ein weiteres das Geräte-Popup
(Klick, dreimal Pfeil runter, Leertaste ändert ReplayGain/Crossfade), und das achte die
Playlist-Auswahl: Der Test erzeugt eine kleine WAV-Datei, liest sie in eine frische Bibliothek
ein, legt die Playlists „Alpha“ und „Beta“ an, öffnet per Rechtsklick und Tastatur das
Kontextmenü, wählt die zweite Playlist mit Pfeil runter und Leertaste und prüft in der
Datenbank, dass der Titel in „Beta“ und nicht in „Alpha“ gelandet ist. Klicks und Tasten landen
spät im Zeitfenster, Mausbewegung, Druck und Loslassen sind getrennte Schritte, und Tasten
folgen nach dem Klick, damit die Eingaben unter xcb zuverlässig ankommen; `CADENCE_SMOKE_KEYS`
kennt dafür `Pause` (400 ms Pause, etwa für ein Popup, das per Taste öffnet und erst Fokus
bekommen muss). Pillow prüft, dass sich das Bild sichtbar ändert, und nennt die Pixelzahl je
Paar, damit die Schwellen nicht knapp werden. Auf dem CI-Renderer (Stand 0.9.13) lagen die Werte
bei etwa 9.500 (Sammlungskopf), 68.500 (leere Warteschlange), 84.700 (Sortiermenü), 121.300
(Playlist-Auswahl), 1,17 Mio. (Neue Playlist) und 1,23 Mio. (Smart-Regel, Duplikate-Dialog); das
Geräte-Popup änderte auf dem Runner ohne Audiogeräte nur rund 290 Pixel (Schwelle 50, sonst
500). Die CI
nutzt dasselbe Skript, die Screenshots für die Doku entstehen weiterhin über
`CADENCE_START_PAGE`, `CADENCE_LIBRARY_VIEW` und `CADENCE_SCREENSHOT`.
`docs/screenshots` (deutsch) und `docs/screenshots/en` (englisch, `LANG=en_US.UTF-8`) entstehen
über den Screenshot-Hook unter Xvfb; eine Demo-Bibliothek mit selbst erzeugten Covern und die
Hooks `CADENCE_START_PAGE`, `CADENCE_LIBRARY_VIEW`, `CADENCE_OPEN_PLAYLIST` und
`CADENCE_SHOW_ABOUT` liefern reproduzierbare Bilder; das geöffnete Album (Screenshot
`album-detail`) entsteht über zwei Hook-Klicks (`CADENCE_SMOKE_CLICK`: Albumkarte, dann
Abspielen), `CADENCE_SMOKE_SETTLE` verlängert dort den Vorlauf für die geladenen Cover.
`CADENCE_SMOKE_CLICK` erlaubt mehrere Klicks (`x,y;x,y`) und Rechtsklicks (`x,y,right`).
Die Smoke-/Doku-Hooks werden nur mit `-DCADENCE_ENABLE_TEST_HOOKS=ON` einkompiliert (die CI
setzt das); `CADENCE_OPEN_PLAYLIST`, `CADENCE_SCAN_ROOT`, `CADENCE_THEME` und
`CADENCE_UI_SCALE` sind immer verfügbar.


## Stabilität und Einzelinstanz (0.9.3)

Die Einzelinstanz wird über eine `QLockFile` im Runtime-Verzeichnis entschieden, bevor ein
Prozess den lokalen Socket prüft oder öffnet. Ein Zweitstart wartet bis zu drei Sekunden auf
den Ersterserver und sendet Argumente base64-kodiert zeilenweise, damit Zeilenumbrüche und
Sonderzeichen erhalten bleiben. Dateipfade werden vor der URL-Erkennung gegen das Dateisystem
geprüft, sodass Pfade mit `://` nicht fälschlich als URL gelten.

Die QML-Schicht blendet globale Tastenkürzel aus, solange ein modaler Dialog geöffnet ist
(`UiState.modalCount`), und speichert Fensterpositionen auch für Monitore mit negativen
Koordinaten, solange ein Teil des Fensters sichtbar bleibt. Formulare im Tag-Editor halten
ihren Zustand in Eigenschaften statt in TextField-Bindungen, Cover werden im Worker gelesen
(16-MB-Limit, MIME aus Signatur) und Radio-/Podcast-Favoriten hängen von einer Revisionszahl ab,
damit sich Schaltflächen nach Änderungen sicher aktualisieren.

## Smart Playlists

Regelbaum (`SmartGroup` / `SmartCondition`) wird als JSON in `smart_playlists.rules_json` gespeichert
und zur Laufzeit in parametrisierte SQL-WHERE-Klauseln übersetzt (`buildSmartQuery`).
Verschachtelte AND/OR-Gruppen, Whitelist für Felder und Sortierung. Bind-Werte bleiben in
Platzhalter-Reihenfolge (`SmartQuery::binds`), LIKE-Metazeichen werden escaped, ungültige Zahlen
liefern bewusst „kein Treffer“ statt einer Exception. Auswertung über
`LibraryDb::evaluateSmartPlaylist`. Der QML-Editor (`SmartPlaylistEditor`) bearbeitet beliebig
verschachtelte Gruppen, Limit und Sortierung; gespeichert wird dasselbe JSON-Format. Eine
ungültige Regel setzt nur ihren eigenen Zweig auf `0` (bei AND kein Treffer, bei OR bleiben die
übrigen Regeln wirksam); die ganze Abfrage wird nur dann `0`, wenn keine Regel gültig ist.
`peekKey()` erkennt Gruppen auch bei JSON-escapten Schlüsseln (`\uXXXX`).

Für den Austausch exportiert `PlayerController` eine Smart Playlist als JSON-Objekt
(`format`, `version`, `name`, `rules`, `limit`, `sortField`, `sortDesc`) oder alle zusammen
in einem Objekt mit `playlists`-Liste. Der Import akzeptiert auch ein einzelnes Objekt oder
eine rohe Liste, prüft Name und Regeln über `smartRulesFromJson`, begrenzt Dateien auf 1 MiB
und Limits auf 1 000 000; unbekannte Sortierfelder fallen auf `title` zurück. Gültige Einträge
werden angelegt, ungültige gezählt und übersprungen. Importe (auch M3U/CUE) lesen mit festem
Leselimit statt sich auf `QFile::size()` zu verlassen, und ein bereits vorhandener Name bekommt
statt eines Duplikats einen Zusatz wie „ (2)“ (Groß-/Kleinschreibung egal). Dieselbe
Limit-Klemmung und Sortierfeld-Ersetzung gilt auch für `createSmartPlaylist` und
`updateSmartPlaylist` aus dem Editor.

## Equalizer und Pegel

Der EQ schaltet zwischen Bänken ohne Lock im Audio-Callback (Triple-Buffer). Beim Ein-/Ausschalten
setzt ein Atomic-Flag die Filterzustände (`z1/z2`) beim nächsten Audioblock zurück, damit der
Signalpfadwechsel kein Knacken erzeugt. Die Pegelanzeige in `AudioEngine` wird nach dem Clamping
gemessen, zeigt also das tatsächlich hörbare Signal. Wird das aktive eigene Preset gelöscht,
leert `deleteEqPreset()` `eqPreset_` und plant sofort den Settings-Save, damit
`audio/eqPreset` nicht veraltet in `QSettings` stehen bleibt.

## Bekannte Grenzen (Stand 0.9.13)

- `PlayerController` bleibt eine breite QML-Fassade (nach Themen in `player_*.cpp` geteilt); die
  vielen `Q_INVOKABLE`-Methoden sind Teil der QML-API.
- Tag-Editor wartet beim Schließen höchstens 10 s; danach läuft ein blockierter Schreibvorgang im
  Thread-Pool weiter, ohne das Objekt anzufassen (der Thread-Pool kann den Prozess beim Beenden
  dennoch aufhalten). Der Scanner joint seinen Thread.
- Sehr kurze Folgetitel begrenzen den Crossfade auf 40 % ihrer Länge; Frames des laufenden Titels
  jenseits dieses Fensters werden nicht mehr gemischt. DSD-Tags (DSF/DFF) brauchen TagLib 2.x.
- Der MPRIS-Cover-Cache hält höchstens 128 Einträge (LRU); die zugehörigen Art-Dateien liegen
  unter `mpris/` im Cache und werden beim Start auf dieses Limit aufgeräumt.
