## Was ändert dieser Pull Request?

<!-- Kurze Beschreibung der Änderung. -->

## Warum?

<!-- Problem oder Auslöser; ggf. Issue verlinken (z. B. Fixes #123). -->

## Prüfung

- [ ] Build läuft ohne neue Fehler/Warnungen
- [ ] `ctest --test-dir build/release --output-on-failure` läuft fehlerfrei
- [ ] QML-Smoke-Test (`tests/qml_smoke.sh`) läuft fehlerfrei
- [ ] `clang-format` angewandt und Formatprüfung läuft durch
- [ ] Regressionstest ergänzt (falls Fehlerkorrektur)
- [ ] Sichtbare Texte auf Deutsch und Englisch ergänzt (falls nötig)
- [ ] Dokumentation/Tastenkürzel/Screenshots aktualisiert (falls nötig)

## Sicherheit & Daten

- [ ] Keine Zugangsdaten, Nutzerdaten oder privaten Musikdateien im Diff
- [ ] Tests verwenden ausschließlich temporäre Datenbanken/Verzeichnisse
- [ ] Keine neuen Netzwerkzugriffe ohne ausdrückliche Nutzeraktion
