# Sicherheitsrichtlinie

## Unterstützte Versionen

Sicherheitsupdates werden für die aktuelle Hauptversion bereitgestellt:

| Version | Unterstützt |
| :--- | :---: |
| 0.8.x | ✅ |
| Älter | ❌ |

## Sicherheitslücke melden

Bitte melde Sicherheitsprobleme **vertraulich** über GitHub Security Advisories:

https://github.com/Henning-Rhoden/cadence/security/advisories/new

Bitte öffne für Sicherheitslücken **kein öffentliches Issue**. Falls GitHub Security Advisories nicht verfügbar ist, kontaktiere den Entwickler über das GitHub-Profil.

Hilfreiche Angaben:

- Cadence-Version und Distribution
- Betroffene Funktion (z. B. Bibliotheks-Scan, Tag-Bearbeitung, Playlist-/CUE-Import, Decoder, Online-Metadaten, Radio, Podcasts, MPRIS)
- Schritte zum Reproduzieren und mögliche Auswirkungen
- Ggf. ein minimales Konzept oder einen Hinweis auf die betroffene Stelle

Bitte keine echten Zugangsdaten, privaten Musikdateien oder persönlichen Daten mitschicken; für Beispiele genügen synthetische Daten.

## Umfang

Besonders relevant sind:

- Speicherfehler, Datenrennen oder Abstürze mit Sicherheitsauswirkung in Audio-Engine, Decoder, Metadaten- oder Dateiverarbeitung
- Einschleusen von Argumenten oder Pfaden bei externen Aufrufen oder beim Schreiben von Tags und Covern
- Schwächen bei TLS-Prüfung, URL-Validierung oder der SHA-256-Verifikation von AppImage-Werkzeugen
- Unbeabsichtigte Netzwerkzugriffe, Telemetrie oder Preisgabe lokaler Daten
- Umgehung von Pfad- oder Dateiprüfungen, etwa bei Import, Export oder Cover-Cache
- Ausführung von Inhalten aus Metadaten, Lyrics, Covern oder QML-Texten

Kein Sicherheitsproblem im Sinne dieser Richtlinie sind:

- Fehler, die nur mit manipulierten lokalen Dateien und ohne Sicherheitsgrenze auftreten
- Abstürze ohne Sicherheitsauswirkung (bitte als normales Issue melden)
- Probleme in externen Bibliotheken oder Werkzeugen wie Qt, FFmpeg, TagLib, SQLite, miniaudio oder linuxdeploy (bitte dort melden)

## Ablauf

Wir bemühen uns um eine Bestätigung innerhalb von 72 Stunden und halten dich während der Klärung auf dem Laufenden. Nach der Behebung wird die Lücke – nach Absprache – im Changelog genannt.
