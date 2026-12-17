# Contributing to Cadence

Thank you for your interest! Cadence is a local music player for Linux built with C++23 and Qt 6 / QML. Contributions are welcome — issues and pull requests may be written in German or English.

## Reporting bugs

- Use [GitHub Issues](https://github.com/Henning-Rhoden/cadence/issues) and the bug template if possible.
- Include the Cadence version, distribution, desktop environment (Wayland/X11), and steps to reproduce.
- Do not attach credentials, personal data, or private music files.
- Do **not** report security vulnerabilities publicly — see [SECURITY.en.md](SECURITY.en.md).

## Development environment

Prerequisites are CMake 3.28+, Ninja, a C++23 compiler (GCC 13+ or Clang 17+), Qt 6.8 including Quick, QuickControls2, Concurrent and DBus, and the development packages for FFmpeg, TagLib and SQLite ≥ 3.35. Details are in [README.en.md](README.en.md#building).

```sh
cmake --preset release
cmake --build --preset release
ctest --test-dir build/release --output-on-failure
tests/qml_smoke.sh build/release/src/app/cadence
```

Before committing:

```sh
clang-format -i $(git ls-files '*.cpp' '*.hpp')
bash -n packaging/build-appimage.sh
desktop-file-validate packaging/cadence.desktop
```

Key points:

- Keep changes small and focused; change public APIs only when necessary.
- Add a regression test for each bug fix where possible.
- Tests use only temporary databases and directories — never the real library or user data.
- Add all new visible text in German and English; keep shortcuts synchronized in `README.md`, `README.en.md`, and `ShortcutsDialog.qml`.
- Custom interactive controls need keyboard focus (`Tab`, `Enter`/`Space`), a visible focus ring, and suitable `Accessible` metadata.
- No telemetry and no network access without an explicit user action.
- Private music files are modified only after an explicit user action; tests and scripts must never change them.

## Pull requests

1. In the PR template, briefly describe **what** you change and **why**.
2. Keep the PR small and focused on one topic.
3. Add tests and documentation when behavior or the interface changes.
4. Make sure the build, tests, QML smoke test and format check run locally without new errors or warnings.
5. For visible changes, update screenshots only with real app captures and label demo data as fictional.

## License

By contributing, you agree that your contribution is published under the **GNU GPL-3.0-or-later** (see [LICENSE](LICENSE)).
