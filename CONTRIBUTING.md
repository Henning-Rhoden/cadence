# Mitwirken bei Cadence

Danke für dein Interesse! Cadence ist ein lokaler Musikplayer für Linux in C++23 und Qt 6 / QML. Beiträge sind willkommen – Issues und Pull Requests dürfen auf Deutsch oder Englisch geschrieben werden.

## Fehler melden

- Nutze die [GitHub-Issues](https://github.com/Henning-Rhoden/cadence/issues) und möglichst das Bug-Template.
- Nenne Cadence-Version, Distribution, Desktop-Umgebung (Wayland/X11) und die Schritte zum Reproduzieren.
- Hänge keine Zugangsdaten, persönlichen Daten oder privaten Musikdateien an.
- Sicherheitslücken bitte **nicht** öffentlich melden – siehe [SECURITY.md](SECURITY.md).

## Entwicklungsumgebung

Voraussetzungen sind CMake 3.28+, Ninja, ein C++23-Compiler (GCC 13+ oder Clang 17+), Qt 6.8 inklusive Quick, QuickControls2, Concurrent und DBus sowie die Entwicklungspakete von FFmpeg, TagLib und SQLite ≥ 3.35. Details stehen in [README.md](README.md#bauen).

```sh
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release --output-on-failure
tests/qml_smoke.sh build/release/src/app/cadence
```

Vor dem Commit:

```sh
clang-format -i $(git ls-files '*.cpp' '*.hpp')
bash -n packaging/build-appimage.sh
desktop-file-validate packaging/cadence.desktop
```

Wichtige Punkte:

- Kleine, fokussierte Änderungen; öffentliche APIs nur bei Bedarf ändern.
- Jede Fehlerkorrektur erhält nach Möglichkeit einen Regressionstest.
- Tests arbeiten ausschließlich mit temporären Datenbanken und Verzeichnissen – niemals mit der echten Bibliothek oder Nutzerdaten.
- Neue sichtbare Texte auf Deutsch und Englisch ergänzen; Tastenkürzel in `README.md`, `README.en.md` und `ShortcutsDialog.qml` synchron halten.
- Eigene bedienbare Controls brauchen Tastaturfokus (`Tab`, `Enter`/`Leertaste`), sichtbaren Fokusrahmen und passende `Accessible`-Metadaten.
- Keine Telemetrie und keine Netzwerkzugriffe ohne ausdrückliche Nutzeraktion.
- Private Musikdateien werden nur nach ausdrücklicher Nutzeraktion bearbeitet; Tests und Skripte dürfen sie niemals verändern.

## Pull Requests

1. Beschreibe in der PR-Vorlage kurz **was** du änderst und **warum**.
2. Halte den PR möglichst klein und thematisch fokussiert.
3. Ergänze Tests und Dokumentation, wenn sich Verhalten oder Oberfläche ändern.
4. Stelle sicher, dass Build, Tests, QML-Smoke-Test und Formatprüfung lokal ohne neue Fehler oder Warnungen laufen.
5. Aktualisiere bei sichtbaren Änderungen die Screenshots nur mit echten App-Aufnahmen und weise Demo-Daten als fiktiv aus.

## Lizenz

Mit einem Beitrag stimmst du zu, dass dein Beitrag unter der **GNU GPL-3.0-or-later** veröffentlicht wird (siehe [LICENSE](LICENSE)).
