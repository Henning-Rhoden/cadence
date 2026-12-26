# Changelog

**Deutsch** · [English](CHANGELOG.en.md)

Alle veröffentlichten Versionen von Cadence mit ihren Änderungen, neueste zuerst.

## 0.9.13
- **Wartungsrelease**: Versionsnummer auf 0.9.13 angehoben; keine funktionalen Änderungen
  gegenüber 0.9.12.
- **Doku und Tests**: Screenshots zeigen die Versionsnummer 0.9.13; Testanzahl unverändert 166.

## 0.9.12
- **Fehlerbehebungen**:
  - ListenBrainz: Beim Nachsenden bleiben Listens erhalten, die während der laufenden Anfrage
    hinzukamen, auch wenn das Queue-Limit ältere Einträge verdrängt hat.
  - Podcasts: Folgen- und Abo-Adressen werden nur noch als HTTP(S)-URLs akzeptiert; ungültige
    Feed-Einträge und gespeicherte Abos werden verworfen.
  - Radio: Favoriten erfordern eine gültige HTTP(S)-Stream-Adresse; beschädigte Einträge werden
    beim Laden entfernt.
  - EQ: Ein neu gespeichertes eigenes Preset wird sofort als aktives Preset gespeichert, auch
    ohne anschließendes Anwenden.
  - Einstellungen: NaN/Infinity-Werte aus beschädigter Konfiguration fallen auf sichere
    Standardwerte zurück.
  - Cover-Download: Cover landen im Benutzer-Cache und werden atomar geschrieben, nicht mehr
    unter vorhersehbarem Namen im gemeinsamen Temp-Verzeichnis.
  - Tag-Schreiben: Bei symbolisch verlinkten Dateien wird das Ziel bearbeitet und der Symlink
    bleibt erhalten.
  - Bibliotheks-Watcher: Entfernte Wurzelordner werden nach einem laufenden Hintergrund-Scan
    nicht erneut überwacht.
- **Doku und Tests**: Testanzahl in README und Architektur auf 166 korrigiert; neue Tests für
  Queue-Ack, URL-Prüfung, Preset-Persistenz, nicht-endliche Einstellungen und Symlink-Tags.
  Screenshots zeigen die Versionsnummer 0.9.12.

## 0.9.11
- **Bedienung**:
  - Duplikate-Dialog: Die Einträge sind per Tab erreichbar; Pfeil hoch/runter wechselt die Zeile,
    Leertaste/Enter schaltet die Auswahl um, Escape schließt.
  - Geräte-Popup und Playlist-Auswahl: Der Tastaturzeiger steht nach dem Öffnen auf dem ersten
    Eintrag, auch wenn die Öffnungsanimation noch läuft.
  - Weitere Dialoge: Die EQ-Preset-Kacheln und die Checkbox „Inhalt der Warteschlange
    übernehmen“ sind per Tab erreichbar und reagieren auf Leertaste/Enter. Der Tag-Editor setzt
    den Fokus nach dem Laden ins Titelfeld; Info-, Tastenkürzel- und Bestätigungsdialoge sind
    mit Tab und Escape bedienbar.
- **Tests**: Der QML-Smoke-Test ist unter xcb zuverlässig: Klicks und Tasten kommen spät im
  Zeitfenster, Mausbewegung, Druck und Loslassen sind getrennt, Tasten folgen nach dem Klick.
  Neu sind zwei Interaktionspaare für den Duplikate-Dialog (Tab+Leertaste öffnet, Escape schließt)
  und das Geräte-Popup (Klick, dann dreimal Pfeil runter und Leertaste ändern ReplayGain/Crossfade);
  der Test meldet „all 8 pages and 8 interactions ok“. Ein weiteres Paar prüft die
  Playlist-Auswahl mit einer erzeugten Test-WAV, zwei angelegten Playlists und einer
  Datenbankkontrolle (Titel landet in der zweiten Playlist). Der Test nennt die geänderten
  Pixel je Paar. `CADENCE_SMOKE_CLICK` erlaubt mehrere Klicks (`x,y;x,y`) und Rechtsklicks
  (`x,y,right`), `CADENCE_SMOKE_KEYS` kennt `Pause`, `CADENCE_SMOKE_SETTLE` verlängert den
  Abstand zwischen letzter Eingabe und Screenshot.
- **Doku**: Alle Screenshots (deutsch und englisch) und die 800-Pixel-Vorschaubilder wurden mit
  Demobibliothek und Coverbildern neu erstellt.

## 0.9.10
- **Bedienung**:
  - Tastatur: „Neue Regel“, die Vorlagen-Kacheln, „Abspielen“, der UND/ODER-Schalter und der
    Schalter für die Sortierrichtung in Smart Playlists sind per Tab erreichbar und reagieren
    auf Leertaste und Enter. Das Sortiermenü der Bibliothek lässt sich mit Pfeiltasten sowie
    Enter/Space bedienen; ebenso das Playlist-Auswahl- und das Geräte-Popup.
- **Fehlerbehebungen**:
  - Import: M3U/CUE- und Smart-Playlist-Importe lesen mit festem Leselimit, statt sich auf
    `size()` zu verlassen. Heißt eine importierte Playlist schon wie eine vorhandene, bekommt
    sie einen Zusatz wie „ (2)“ statt eines doppelten Namens.
  - Smart Playlists: Limit (höchstens 1 000 000) und Sortierfeld (unbekannt wird `title`)
    werden jetzt auch beim manuellen Anlegen und Bearbeiten geprüft, nicht nur beim Import.
- **Tests**: Der QML-Smoke-Test sendet Tastendrücke (`CADENCE_SMOKE_KEYS`) und prüft, dass
  Tab und Space das Sortiermenü und den Smart-Playlist-Editor öffnen. Der Controller-Test deckt
  Namenszusatz, Limit-Klemmung und das Leselimit ab.

## 0.9.9
- **Oberfläche**:
  - Radio und Podcasts: Die Suche steht in einer eigenen, umbruchfähigen Zeile; Radio-Felder
    haben kurze Labels. Die Favoritenleiste zeigt Pfeile zum Blättern, wenn nicht alle Sender
    hineinpassen.
  - Bibliothek: Der Abspielen-Knopf auf Album- und Künstlerkarten startet die Gruppe. Ein
    Equalizer- bzw. Pause-Symbol markiert das gerade geladene Album oder den Künstler. Das
    Cover-Raster nutzt größere Karten ohne leere rechte Spalte.
  - Warteschlange: Der Kopf zeigt Gesamtdauer und Restdauer. Der aktuelle Titel hebt sich
    stärker ab (Rahmen, breiter Balken, kräftigere Schrift, Trennlinie zu den nächsten Titeln).
  - Player-Leiste: Dünne Trennlinien gruppieren Wiedergabe, Lautstärke und Zusatzfunktionen;
    die Klickflächen sind größer, und beim Lautstärkeregler erscheint der Prozentwert.
  - Einstellungen: Die Abschnitts-Pills bleiben beim Scrollen oben stehen und markieren den
    aktiven Abschnitt. Regler zeigen ihre Endwerte; der Info-Dialog scrollt bei Platzmangel,
    damit der Schließen-Knopf sichtbar bleibt.
  - Einheitliche Leerzustände für Radio, Podcasts, Playlists und Warteschlange mit Icon, Titel,
    Text und Aktionen. Die Sammlungsaktionen der Seitenleiste lassen sich über „Sammlung“
    per Klick oder Leertaste ein- und ausklappen (standardmäßig eingeklappt). Leere Listen
    heißen „Keine Playlists“ bzw. „Keine Smart Playlists“ statt „0 …“.
  - Schriftgrößen um 1 px erhöht; die Seitenleiste ist auf 252 px verbreitert.
  - Tastatur: Eigene Steuerelemente (Buttons, Icon-Buttons, Sortier- und Fokusflächen) behalten
    die Leertaste; das globale Play/Pause-Kürzel greift nicht mehr dazwischen. Die
    Fokusreihenfolge durch Seitenleiste und Leerzustand-Aktionen wurde unter Xvfb geprüft.
- **Verbesserungen**:
  - Smart Playlists: Import und Export als JSON (einzeln per Kontextmenü oder alle über
    „Exportieren“). Die Regeldatei wird geprüft und auf 1 MiB begrenzt; Name, Regeln, Limit und
    Sortierung bleiben erhalten, ungültige Einträge werden übersprungen.
  - Packaging: Das AppImage-Skript wählt ausdrücklich Qt 6 (`qmake6`, sonst `QMAKE=/pfad`) und
    ruft das Qt-Plugin über `linuxdeploy --plugin qt` auf. So bringt eine parallele
    Qt-5-Installation keine Qt-5-Bibliotheken ins Bundle, und das Plattform-Plugin
    (`libqxcb.so`) landet im AppImage.
  - Tests: 162 Testfälle inklusive Restdauer der Warteschlange und JSON-Roundtrip für Smart
    Playlists; der QML-Smoke-Test deckt alle acht Seiten sowie Klicks auf Sammlungskopf und
    Leerzustand-Aktionen ab. Die Screenshots zeigen 0.9.9.

## 0.9.8
- **Fehlerbehebungen**:
  - MPRIS: Die D-Bus-Schnittstelle wird jetzt auch vom Executable registriert. Dort fehlte
    `CADENCE_HAS_MPRIS`, deshalb erschien `org.mpris.MediaPlayer2.cadence` nie auf dem
    Session-Bus und Medien-Tasten blieben wirkungslos. Die Bibliothek und das Executable
    definieren das Flag jetzt gemeinsam und linken `Qt6::DBus`.
  - Kontextmenüs: Das Overlay hatte keine eigene Höhe; Einträge lagen ohne Hintergrund über
    der Seite. Der `contentItem` übernimmt jetzt die Höhe der Spalte, damit stimmen
    Hintergrund, Klickflächen und das Klemmen am Fensterrand.
  - Queue und Playlists: Die Drag-Griffe verloren den Zug an die scrollende Liste
    (`preventStealing` fehlte); Umsortieren per Maus funktioniert wieder. `onPositionChanged`
    nutzt den deklarierten Parameter `mouse`, die QML-Warnung ist weg.
  - ListenBrainz: Die Token-Prüfung wertet das Feld `valid` aus. Eine HTTP-200-Antwort mit
    `{"valid": false}` meldet jetzt „Token ungültig“ statt fälschlich „Token gültig“.
  - Player-Leiste und Geräte-Popup: Die rechte Steuergruppe ist breiter (268 px, schmal
    224 px); Lyrics, Queue, Pegel, Mute, Lautstärke, EQ und Geräte bleiben sichtbar, und das
    Geräte-Popup wird nicht mehr am Fensterrand abgeschnitten.
  - UI-Skalierung: Die Sidebar wächst mit `Theme.scale`, damit Navigation und Sammlungsbefehle
    bei 135,6 % nicht mehr abgeschnitten werden; zusätzlich schützt Elide die Texte.
  - EQ: Beim Löschen des aktiven eigenen Presets wird `audio/eqPreset` über den geplanten
    Settings-Save sofort geleert; nach einem Neustart ist kein gelöschtes Preset mehr aktiv.
  - Podcasts: Suchtreffer zeigen jetzt ihr Cover als 52-px-Thumbnail (mit Podcast-Icon als
    Fallback), statt leere Karten ohne Bild anzuzeigen.
- **Verbesserungen**:
  - Tests: neue Fälle für die `valid`-Prüfung der ListenBrainz-Antwort und das Leeren von
    `audio/eqPreset` beim Löschen; insgesamt 159 Testfälle. MPRIS lief mit Session-Bus, die
    Oberflächen-Fixes wurden unter Xvfb geprüft.
  - Doku: README, Architektur, bekannte Grenzen, About (Podcast-Cover, skalierte Sidebar,
    D-Bus-Pill) und Übersetzungskatalog aktualisiert. Alle Screenshots zeigen 0.9.8.

## 0.9.7
- **Fehlerbehebungen**:
  - Radio: Die Genre-Suche schickt Tags jetzt klein geschrieben an Radio-Browser. „Jazz“ und
    „Klassik“ liefern wieder Treffer; vorher kam wegen Groß-/Kleinschreibung immer 0 zurück.
  - Radio: Die Suche startet mit jedem einzelnen Feld (Name, Genre oder Land), nicht mehr nur
    mit einem Namen. Das neue Land-Feld versteht deutsche Ländernamen (z. B. „Deutschland“,
    „Österreich“, „Türkei“) und ISO-Codes; unbekannte Namen gehen als `country` an die API.
  - Radio: Übernommen werden nur noch `http(s)`-Sender; fehlt `url_resolved`, greift `url`.
    URLs werden getrimmt und das Schema klein geschrieben. Ungültige JSON-Antworten melden
    „Ungültige Antwort von Radio-Browser“ statt „Keine Sender gefunden“.
  - Radio-Favoriten: Jeder Chip hat ein „×“ zum Entfernen, und die Leiste scrollt horizontal,
    statt bei vielen Favoriten aus dem Fenster zu laufen.
  - Radio: Bricht ein Live-Stream ab, versucht Cadence es nach 2 s bis zu 3-mal erneut (mit
    Hinweis und Zähler) und stoppt danach sauber. Ein stabiler Lauf von 10 s setzt die Versuche
    zurück. Vorher blieb der Sender pausiert und baute still eine neue Verbindung auf.
  - Podcasts/Radio: Live-Streams landen nicht mehr im Podcast-Fortschritt, werden nicht
    fortgesetzt und nicht in der Warteschlange gespeichert. Beim nächsten Start öffnet Radio
    damit keine Netzverbindung. Podcast-Folgen behalten Fortschritt und Fortsetzen.
- **Verbesserungen**:
  - Radio-Browser: Die Suche weicht bei einem Ausfall auf `all`, `de1` und `de2` aus; der fest
    verdrahtete Einzelserver ist entfernt. Die Antwortgröße bleibt begrenzt.
  - Tests: Neue Fälle für die Such-URL (Genre klein, Länderzuordnung, ISO-Codes), die
    Server-Reihenfolge, Favoriten-Entfernen und -Grenze (200) sowie das Überspringen von
    Live-Streams in der Sitzung; insgesamt 157 Testfälle.
  - Doku: README, Architektur, bewusste Grenzen, About-Funktionsliste und Übersetzungskatalog
    aktualisiert. Alle Screenshots (Deutsch/Englisch, zwölf Ansichten plus Thumbs) zeigen 0.9.7
    und die neue Radioseite.

## 0.9.6
- **Fehlerbehebungen**:
  - Engine: Events (Fehler, „Queue zu Ende“) laufen über eine kurze mutexgeschützte Deque statt
    über eine feste `ReaderWriterQueue`. Der Decode-Thread wartet nie mehr auf einen vollen
    Puffer, und kein Event geht verloren. Die Abhängigkeit `readerwriterqueue` ist entfernt.
  - Bibliothek: Der Start mit `CADENCE_SCAN_ROOT` scannt den Ordner nur noch einmal. Bisher
    brach der automatische Rescan direkt nach dem Hinzufügen den ersten Scan ab.
  - MPRIS: Cover-Cache und Art-Dateien sind begrenzt (128 Einträge, LRU); ältere Dateien unter
    `mpris/` entfernt Cadence beim Start.
  - Cover-Palette: Fehler in der Hintergrundberechnung werden geloggt, statt still verworfen zu
    werden.
  - Oberfläche: Die Tastatur-Erkennung für Textfelder nutzt nur noch `TextInput` und `TextEdit`
    statt eines `hasOwnProperty`-Hacks auf Qt-Interna.
- **Verbesserungen**:
  - Bibliothek: `playLibraryRow`, `playLibraryFolder` und `enqueueAllLibrary` holen die Treffer
    in einer eigenen Datenbank-Verbindung im Hintergrund; die Oberfläche blockiert nicht mehr.
    Ein neuer Klick während der Abfrage ersetzt den alten Auftrag.
  - Tests: Neue Fälle für `PlaybackSettings` (Roundtrip, Clamping), `describeEngineError`,
    Radio-Favoriten (Speichern/Laden), `LibraryModel::runQuery` gegen `allMatching` sowie die
    Wiedergabe eines Bibliothekstitels nach der Hintergrundabfrage.
  - Paketierung: Vorlage `packaging/tool-sums.env.example`; `packaging/tool-sums.env` steht in
    `.gitignore`.
  - Doku: `readerwriterqueue` aus README, Architektur und NOTICE entfernt; Architektur,
    bewusste Grenzen, Testanzahl und About-Funktionsliste aktualisiert. Alle Screenshots
    (Deutsch/Englisch, jeweils zwölf Ansichten plus Thumbs) zeigen jetzt Version 0.9.6; das
    Album-Detail zeigt wieder die echte Trackliste statt der Albumübersicht.

## 0.9.5
- **Fehlerbehebungen**:
  - Playlist: Der Suchfilter bleibt beim Umsortieren oder Entfernen von Titeln in derselben
    Playlist erhalten. Er wird nur noch beim Wechsel zu einer anderen Playlist geleert.
  - Tag-Editor: Der Destruktor wartet höchstens 10 s; danach läuft ein blockierter Schreibvorgang
    im Thread-Pool weiter, ohne das Objekt anzufassen (Fortschritt wird über einen geschützten
    Sink gepostet).
  - Cover-Palette: Worker liefern ihr Ergebnis über `QFutureWatcher` an den UI-Thread; das
    `QPointer`-Rennen beim Beenden ist beseitigt.
  - Podcasts: Doppeltes `episodesChanged` nach dem Laden eines Feeds entfernt.
- **Verbesserungen**:
  - Warteschlange: Die periodische Positionsspeicherung (alle 10 s) schreibt nur noch
    `queue/positionMs`. Queue-JSON und Einstellungen werden nur bei echten Änderungen gesichert.
  - Dubletten-Suche: Die Datenbank lädt nur noch Titel, die wirklich Dubletten sind, in
    begrenzten Blöcken; die Gruppenbildung läuft in zwei Durchgängen.
  - MPRIS: `Metadata` nutzt einen Cover-Cache mit Stempel und schreibt die Art-Datei atomar nur
    bei neuer Cover-Version.
  - ListenBrainz: Der QSettings-Fallback setzt die Konfigurationsdatei auf Besitzer-Rechte
    (0600) und die Einstellungen zeigen einen Hinweis, wenn kein Schlüsselbund verfügbar ist.
  - Spektrum: Ringmasken als eigene Sample-Konstanten mit `static_assert`; die verschachtelte
    `kInputMask * 2`-Logik ist beseitigt.
  - Doku: „lock-freie Engine“ präzisiert (lock-freier Echtzeitpfad, Kommandos kurz
    mutexgeschützt), Grenzen und die 10-s-Timeout-Beschreibung an den Code angepasst.

## 0.9.4
- **GUI-Feinschliff**: Tastenkürzel-, Einstellungen- und Dialoglisten haben sichtbare Scrollbars und
  Sprungmarken; die Playlist-Auswahl öffnet am angeklickten Titel, Duplizieren nutzt ein eigenes
  Symbol, kleine Labels sind besser lesbar und Fokus-Rahmen einheitlich. Dialoge teilen sich
  Abstände und Radien; Radio und Podcasts haben klare Leerzustände mit Aktionen, inklusive
  Feed-URL-Dialog. „Als Nächstes“ verlinkt direkt auf die ganze Warteschlange, und die Player-Leiste
  passt in schmale Fenster.
- **Popups & Kontextmenüs**: Einträge in Kontextmenüs lösen keine Aktion der darunterliegenden
  Zeile mehr aus. Kontextmenü, Playlist-Auswahl, Sortier- und Geräte-Popup sind modal, schließen
  mit Escape und blockieren Klicks auf die Seite dahinter. Die Playlist-Auswahl schließt vor
  dem Hinzufügen und vermeidet damit einen `ReferenceError` beim Neuladen der Playlists.
  Dialog-Schaltflächen lösen ebenfalls keine Klicks auf darunterliegende Titel mehr aus.
- **Bibliothek & Tag-Editor**: QML-Warnungen wegen undefinierter Besitzer-Listen in Titel-,
  Ordner-, Playlist- und Gruppen-Delegates sowie wegen impliziter Signalparameter im Tag-Editor
  sind beseitigt. Die Ordneransicht zeigt in Unterordnern die Anzahl Ordner und Titel korrekt an.
- **Screenshot-Hook**: `CADENCE_START_PAGE=0` wird auch dann beachtet, wenn eine andere Seite
  gespeichert ist.
- **Dokumentation**: Alle Screenshots (Deutsch/Englisch) und Thumbs wurden mit einer neuen
  synthetischen Demo-Bibliothek erstellt.

## 0.9.3
- **Stabilität & Datenintegrität**: Crossfade-Startfehler werden sauber verworfen, Decoder mit
  mehr als 8 Kanälen und nach Seek-Fehlern funktionieren zuverlässig, Geräte-Callbacks nutzen
  atomare Shared-Pointer. Die Bibliothek prüft bei Update/Delete die tatsächliche Zeilenzahl,
  gruppiert Dubletten in C++ (exakt, case-insensitiv), filtert Ordnerpräfixe exakt und räumt
  temporäre Tabellen auch bei Fehlern auf.
- **Konfiguration & Zeitpunkte**: ReplayGain/R128-Tags werden robuster gelesen, Property-Fallbacks
  und Cover-Stempel sind case-insensitiv, M3U erkennt URIs ohne Längenlimit und lehnt leere
  Ziele sowie NUL ab; Smart-Playlist-Namen ersetzen kaputte Surrogate und lehnen NUL ab.
- **Wiedergabe**: Ein Titel wird pro Start höchstens einmal als „gehört“ gezählt; Queue-Wechsel
  schreiben vorher den aktuellen Titel gut. Ordner lassen sich als ganzer Unterbaum abspielen.
  Bewertungen aktualisieren sich auch ohne DB-Änderung, und die Geräteauswahl bleibt über
  Neustarts erhalten (mit Hinweis, wenn das Gerät fehlt).
- **Bibliothek & Playlists**: Watcher verfolgt neue Unterordner rekursiv, Wurzeln werden als
  Warteschlange entfernt, und Scans laufen danach weiter. Playlists behalten beim Abspielen
  doppelte Pfade exakt bei; Filter werden beim Playlist-Wechsel zurückgesetzt, Update-Tags
  aktualisieren Abdeckung und Dauer. Importe sind auf 8 MB begrenzt.
- **Online & Integrationen**: MusicBrainz-Abfragen werden korrekt zusammengesetzt und Lucene-
  Sonderzeichen escaped, Release-IDs validiert, Cover atomar geschrieben; Cover-Cache entfernt
  Cache-Buster vor dem Prozent-Dekodieren. Podcast-Fehler und -Fortschritt, Radio-Favoriten
  (max. 200), ListenBrainz-Nachsendung und MPRIS (`mpris:artUrl`, µs→ms, sauberes Abmelden)
  sind korrigiert. Die Einzelinstanz nutzt eine Lock-Datei plus zuverlässiges Warten auf den
  Ersterserver (Base64-Protokoll, korrekte URL/Pfad-Erkennung).
- **Oberfläche & Accessibility**: Modale Dialoge deaktivieren globale Kürzel; die Einzelinstanz
  stellt Fenster auch auf negativen Monitorpositionen wieder her. Tastaturbedienung für
  Chips, Kontextmenüs, Sortierung, Play-Button, Slider und Navigation; fokussierbare
  IconButtons sind korrekt deaktiviert. Formularfelder im Tag-Editor und Online-Dialog behalten
  ihre Bindungen, Statusfarben unterscheiden Fehler von Fortschritt, leere Playlist-Auswahlen
  zeigen Hinweise und die Radio-/Podcast-Chips passen ihre Breite an.
- **Dokumentation & Version**: Version 0.9.3, aktualisierte README, Architekturdoku, Security-
  Richtlinie, Changelog und About-Features.

## 0.9.2
- **Beenden beim Schließen**: Das Schließen des Fensters beendet den Prozess jetzt auch dann,
  wenn das Tray-Symbol sichtbar ist. Qt 6 hält für die Tray-Registrierung einen
  `QEventLoopLocker`, der das automatische Beenden nach dem letzten Fenster blockiert; ohne
  „In den Tray schließen“ ruft `Main.qml` deshalb ausdrücklich `Qt.quit()` auf.
- **Eigene Equalizer-Presets**: Die aktuelle Kurve lässt sich im EQ-Dialog unter einem Namen
  sichern, wieder anwenden und löschen; die Liste steht in `QSettings` (`eq/customPresets`).
  Eingebaute Presets bleiben unverändert und sind geschützt.
- **Wellenform-Cache auf Datenträger**: `computeWaveform()` legt Peaks zusätzlich unter dem
  Cache-Verzeichnis (`waveforms/*.wfp`) ab und liest sie nach einem Neustart wieder ein; die
  Dateien werden atomar geschrieben und bei defektem Inhalt verworfen.
- **Podcast-Fortschritt**: Jede Folge merkt sich Position und „gehört“-Status (URL-basiert,
  max. 500 Einträge). Abspielen setzt an der letzten Stelle fort, 95 % Hören markiert als gehört;
  die Podcast-Ansicht zeigt Fortschritt, „Weiter bei“ und einen Umschalter.
- **Ordneransicht**: Vierte Bibliotheksansicht mit Unterordnern, Covern und Titeln des offenen
  Ordners; „Ordner abspielen“ und die Warteschlange nehmen den ganzen Unterbaum auf.
- **Dubletten-Suche**: Ein Dialog gruppiert Titel mit gleichem Namen und Künstler und entfernt
  markierte Einträge aus der Bibliothek, ohne Dateien anzufassen.
- **Tests**: Neue Fälle für Ordnerabfragen und -modell, Dubletten, Podcast-Dauer/Fortschritt,
  eigene EQ-Presets und den Wellenform-Cache; jetzt 142.
- **Crossfade mit Lookahead**: Die letzten Frames des laufenden Titels werden zurückgehalten, bis
  der Decoder tatsächlich EOF meldet. Die Überblendung richtet sich damit nach dem hörbaren
  Ende statt nach der Container-Dauer – auch bei fehlenden oder falschen Längenangaben gehen
  keine Restframes verloren.
- **Engine-Kommandos ohne Warten**: `AudioEngine::send()` legt Kommandos in eine Mutex-geschützte
  `std::deque` und weckt den Decode-Thread, statt auf dem UI-Thread bis ~3 ms zu pollen.
- **Bibliotheks-Watcher ausgelagert**: Neuer, testbarer `LibraryWatcher` übernimmt das rekursive
  Einsammeln, Begrenzen (10 000 Ordner), Entprellen und Zuordnen von Verzeichnisänderungen;
  `LibraryModel` wird dadurch kleiner. `PlayerController` ist nach Themen in weitere
  Übersetzungseinheiten geteilt (`player_library.cpp`).
- **CI-Kompatibilität**: DSD-Tags (DSF/DFF) sind mit `__has_include` abgesichert; Ubuntu 24.04
  liefert TagLib 1.13 ohne `dsdifffile.h`, die übrigen Formate bauen dort weiter. Zwei neue Tests
  (Watcher, Crossfade), jetzt 135. Der QML-Smoke-Test fällt auf `/usr/bin/python3` zurück, wenn
  das Standard-`python3` kein Pillow hat. Der TSan-Job prüft wieder den Qt-freien Kern
  (`CADENCE_BUILD_APP=OFF`), weil Qt-eigene Thread-Pools und `QNetworkAccessManager` unter TSan
  Races in uninstrumentierten Qt-Bibliotheken melden; die App-Schicht läuft unter ASan/UBSan.

## 0.9.1
- **Sicheres Tag-Schreiben**: `writeTrackTags` kopiert die Datei zuerst in eine temporäre Datei
  im selben Ordner, schreibt die Tags dorthin und benennt sie danach atomar um. Ein Absturz,
  Stromausfall oder eine volle Platte während TagLib schreibt, lässt die Originaldatei intakt.
  Neuer Fehlercode `TempFailed`, wenn die Kopie nicht angelegt werden kann.
- **Offline-Scrobbles**: Fehlgeschlagene ListenBrainz-Listens werden mit ihrem Ursprungszeitpunkt
  in `QSettings` gespeichert (max. 100, älteste zuerst) und später als `imported`-Paket
  nachgesendet – beim Start, beim Aktivieren oder Token-Setzen, nach dem nächsten erfolgreichen
  Scrobble und per 10-Minuten-Timer. Der Status zeigt die Anzahl gespeicherter Listens.
- **Netz-Limits**: Antworten von MusicBrainz, LRCLIB, Radio-Browser, Podcast-Suche, Podcast-Feeds
  und Cover-Downloads werden größenbegrenzt gelesen (`src/app/net_util.*`); zu große Antworten
  ergeben eine Meldung statt Speicherlast. Auch lokale Lyrics-Dateien sind begrenzt.
- **Decoder-Timeout auch lokal**: Der FFmpeg-Interrupt-Callback gilt jetzt für alle Dateien
  (15 s pro Öffnen/Lesen), damit ein hängender FUSE-/SMB-Mount den Decode-Thread nicht ewig
  blockiert.
- **Equalizer & Pegel**: Beim Ein-/Ausschalten des EQ wird der Filterzustand im Audio-Thread
  zurückgesetzt (kein Knacken); die Pegelanzeige misst das tatsächlich hörbare, geclampte Signal.
- **Smart Playlists**: Eine ungültige Regel setzt nicht mehr die ganze Abfrage auf 0, sondern nur
  ihren eigenen Zweig; `peekKey` versteht JSON-Escapes inklusive `\uXXXX`.
- **MPRIS**: `xesam:url` liefert für Streams die http(s)-Adresse, `OpenUri` spielt http/https-URLs
  als Stream ab, `SupportedUriSchemes` nennt `file`, `http` und `https`.
- **Podcasts**: Die HTML-Entfernung beachtet Anführungszeichen in Attributen
  (`<a title="a > b">`).
- **QML**: Queue- und Playlist-Drag scrollen automatisch, wenn der Zeiger nahe am oberen oder
  unteren Rand ist.
- **Tests und CI**: Der AIFF-Tag-Test nutzt einen eigenen Unterordner (war durch ein `cover.png`
  aus einem anderen Test rot) und prüft, dass keine temporäre Datei zurückbleibt. Neue Tests für
  `readBounded`, die Scrobbler-Warteschlange und Smart-Playlist-Regeln (133 Testfälle).
  ASan/UBSan baut jetzt mit `CADENCE_BUILD_APP=ON` und `CADENCE_ENABLE_TEST_HOOKS=ON`, also
  inklusive App-Schicht; TSan bleibt auf den Qt-freien Kern begrenzt.
- **Doku und About**: README, README.en, ARCHITECTURE und der About-Dialog beschreiben atomares
  Tag-Schreiben, Offline-Scrobbles, Größengrenzen und die bekannten Wartegrenzen; der englische
  Katalog wurde aktualisiert.

## 0.9.0
- **Stabilität und Daten**: Der Controller teilt sich jetzt die UI-Datenbankverbindung der
  Bibliothek (`LibraryModel::db()`) statt eine zweite auf derselben Datei zu öffnen; doppelte
  Schreibvorgänge für Rating und Tags entfallen. Ein wiederhergestellter Pausen-Titel startet
  nicht mehr versehentlich den nächsten Titel, wenn seine Datei fehlt. Geräte-Hotplug
  (`DeviceManager`) und Sleep-Timer (`SleepTimer`) sind eigene Klassen mit klaren Signalen.
- **ListenBrainz**: `duration_ms` steht jetzt in `additional_info`. Der Token liegt im
  System-Schlüsselbund (QtKeychain, Service „Cadence“); ein alter Klartext-Token aus `QSettings`
  wird beim Start migriert, ohne Schlüsselbund-Dienst greift der bisherige Fallback.
- **Musik-Metadaten**: MusicBrainz-Suchen maskieren `\` und `"` in Lucene-Abfragen, damit
  Titel wie `Say "Hello"` nicht mehr leer ausgehen. Temporäre Cover-Dateien werden beim
  Herunterladen und beim Beenden aufgeräumt.
- **Podcasts**: Der RSS/Atom-Parser versteht verschachteltes HTML in Beschreibungen,
  Benannte und numerische Entities (`&#39;`, `&#x26;`) sowie Atom-Feeds mit `<entry>`,
  `<link href>` und `<published>/<updated>/<summary>`. Feed-Adressen sind auf `http`/`https`
  begrenzt.
- **Ruhigerer UI-Thread**: Der rekursive Ordner-Watcher sammelt Verzeichnisse im Hintergrund
  und trägt die Pfade in Blöcken auf dem UI-Thread nach. Die Cover-Palette wird asynchron
  berechnet (`Palette.revision`) und blockiert die Wiedergabeseite nicht mehr.
- **Kleinere Korrekturen**: Playlist-Export kodiert Pfadsegmente richtig und ersetzt `/` bzw.
  `\` im Namen. Das Tray-Menü bekommt einen Besitzer und wird beim Beenden freigegeben.
  Test- und Screenshot-Hooks werden nur mit `CADENCE_ENABLE_TEST_HOOKS=ON` einkompiliert.
  Die Feature-Liste im About-Dialog kommt aus `PlayerController::features()`.
- **Tests und CI**: Neue Tests für Scrobbler-Payload, MusicBrainz-Escaping und den
  Podcast-Parser mit RSS/Atom; die flaky `waitMs`-Stellen im Controller-Test warten jetzt
  auf Zustände. `tests/qml_smoke.sh` prüft Screenshot-Inhalt und Unterschiede zwischen den
  Seiten. CI installiert `libsecret-1-dev` und `python3-pil` und baut mit
  `CADENCE_ENABLE_TEST_HOOKS=ON`.
- **Doku und Übersetzungen**: README, README.en, ARCHITECTURE und NOTICE beschreiben
  QtKeychain, die Build-Option und die Hooks; der englische Katalog wurde aktualisiert.

## 0.8.0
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
  629 Strings, keine offenen Übersetzungen.
- **Tests und CI**: 116 Testfälle (neu: Schema-Migration, Parser-Robustheit mit zufällig
  beschädigten M3U/CUE/Regel-Dateien, Verschachtelungsgrenze, Wiedergabe unter Preset-Wechseln,
  EQ-Persistenz und Hörbarkeit jedes Presets). Zeitbasierte Schleifen laufen über einen
  gemeinsamen Helfer `waitUntil`. `tests/qml_smoke.sh` lädt alle acht Seiten offscreen und bricht
  bei QML-Fehlern ab; die CI nutzt genau dieses Skript.
- **Screenshots**: Alle Seiten neu erzeugt (Deutsch und Englisch) mit einer frischen
  Demo-Bibliothek und dem aktuellen Build; Radio und Podcasts zeigen den leeren Ausgangszustand.

## 0.7.0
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

## 0.6.0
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

## 0.5.0
- **Tag-Editing**: Dialog zum Bearbeiten von Titel, Interpret, Album, Albuminterpret, Genre,
  Jahr, Titel-Nr., Disc, Kommentar; Cover ersetzen oder entfernen (TagLib, formatübergreifend)
- Batch-fähig: gemischte Werte werden als Platzhalter angezeigt und nur geänderte Felder
  geschrieben; Rechtsklick → „Tags bearbeiten…“
- **Vollständiger Verzeichnis-Watcher**: rekursives Watching aller Unterordner unter den
  Library-Roots (Debounce, Limit 10 000 Ordner), neue Unterordner werden automatisch ergänzt
- Schema-Erweiterung: `album_artist`, `track_num`, `disc_num`, `comment` inkl. Migration

## 0.4.0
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

## 0.3.3
- Scanner folgt keinen Verzeichnis-Symlinks (keine Endlosschleifen beim Einlesen)
- Fehlgeschlagenes Entfernen/Verschieben in Playlists gibt den SQLite-Savepoint wieder frei
- Bibliotheksordner mit `%`, `#` oder `?` im Pfad lassen sich wieder entfernen
- Geräte- und Flush-Fehler überspringen nicht den gerade geladenen Titel
- Opus-R128 wird um +5 dB auf die ReplayGain-Referenz (−18 LUFS) umgerechnet
- Tests für Engine, Bibliothek, Queue, Playlists, Scanner und weitere Kernfälle ohne GUI

## 0.3.2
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

## 0.3.1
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

## 0.3.0
- Build repariert: doppelte QML-Property entfernt, fehlende QML-Typen registriert, `-Werror`-Warnungen beseitigt
- Smart Playlists: Platzhalter-Reihenfolge korrigiert, ungültige Zahlen werfen nicht mehr, LIKE-Wildcards wörtlich, Alt-Datenbanken migrieren ihre FTS-Spalte
- Crossfade verliert keine Frames mehr; ReplayGain liest Opus-R128-Tags korrekt (Q7.8)
- Equalizer: Datenrennen zwischen UI und Audio-Callback beseitigt (Bank-Handshake ohne Lock im Callback)
- Gerätewahl bleibt bei Hotplug erhalten; verlorene Engine-Kommandos und Ladevorgänge hängen die UI nicht mehr auf
- Scanner bricht bei Transaktionsfehlern sauber ab, gecachte Cover/Wellenformen sparen doppelte Arbeit
- MPRIS meldet `CanGoNext`/`CanGoPrevious` korrekt; vollständiger Smart-Playlist-Editor
- Doku, About und Architektur an den tatsächlichen Stand angepasst

## 0.2.0
- ReplayGain (Track/Album + Preamp, Peak-Schutz)
- 10-Band-Equalizer mit Presets
- Smart Playlists (Regel-Engine + Vorlagen)
- Sterne-Bewertung in Bibliothek und Wiedergabe
- Erweiterte Metadaten (Genre, Jahr, Bitrate, RG-Tags, Play-Count)
