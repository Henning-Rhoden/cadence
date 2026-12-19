#!/usr/bin/env bash
# Builds a self-contained AppImage. Requires network access (linuxdeploy) and Qt 6.8+.
#
# The linuxdeploy tools are downloaded binaries that end up in the shipped AppImage, so the
# download is pinned and verified:
#   * tools are fetched over HTTPS into a temporary file and moved into place only afterwards
#   * every download must match a SHA-256 sum, otherwise the build stops
#   * pass the sums for the release you use:
#       LINUXDEPLOY_SHA256=<sum> LINUXDEPLOY_PLUGIN_QT_SHA256=<sum> ./packaging/build-appimage.sh
#     or put them in packaging/tool-sums.env (LINUXDEPLOY_SHA256=..., LINUXDEPLOY_PLUGIN_QT_SHA256=...;
#     a template is packaging/tool-sums.env.example)
#   * CADENCE_ALLOW_UNVERIFIED_TOOLS=1 skips the check (not recommended; prints a warning)
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${BUILD_DIR:-$root/build/release}"
appdir="${APPDIR:-$root/build/AppDir}"
tools="${TOOLS_DIR:-$root/build/tools}"
arch="${ARCH:-x86_64}"
tag="${LINUXDEPLOY_TAG:-continuous}"
plugin_tag="${LINUXDEPLOY_PLUGIN_QT_TAG:-$tag}"

# Optional sums file so the hashes survive shell history.
if [[ -f "$root/packaging/tool-sums.env" ]]; then
    # shellcheck disable=SC1091
    source "$root/packaging/tool-sums.env"
fi
linuxdeploy_sum="${LINUXDEPLOY_SHA256:-}"
plugin_sum="${LINUXDEPLOY_PLUGIN_QT_SHA256:-}"

die() {
    echo "error: $*" >&2
    exit 1
}

verify_sum() {
    local file="$1" expected="${2:-}"
    if [[ -z "$expected" ]]; then
        if [[ "${CADENCE_ALLOW_UNVERIFIED_TOOLS:-0}" == "1" ]]; then
            echo "warning: no SHA-256 for $(basename "$file") - continuing unverified" >&2
            return 0
        fi
        die "no SHA-256 for $(basename "$file"). Set LINUXDEPLOY_SHA256 / LINUXDEPLOY_PLUGIN_QT_SHA256,
     put them in packaging/tool-sums.env (see packaging/tool-sums.env.example), or set
     CADENCE_ALLOW_UNVERIFIED_TOOLS=1 to skip the check."
    fi
    local actual
    actual="$(sha256sum "$file" | cut -d' ' -f1)"
    if [[ "$actual" != "$expected" ]]; then
        die "SHA-256 mismatch for $(basename "$file"): expected $expected, got $actual"
    fi
}

download_tool() {
    local name="$1" url="$2" sum="${3:-}"
    local dest="$tools/$name-$arch.AppImage" tmp
    tmp="$(mktemp "$tools/.$name-XXXXXX")"
    echo "downloading $url"
    curl -fL --retry 3 --proto '=https' --tlsv1.2 -o "$tmp" "$url" ||
        { rm -f "$tmp"; die "download failed: $url"; }
    verify_sum "$tmp" "$sum"
    mv "$tmp" "$dest"
    chmod +x "$dest"
}

cmake -S "$root" -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$build_dir"
rm -rf "$appdir"
DESTDIR="$appdir" cmake --install "$build_dir" --prefix /usr

mkdir -p "$tools"
linuxdeploy="$tools/linuxdeploy-$arch.AppImage"
plugin="$tools/linuxdeploy-plugin-qt-$arch.AppImage"

# Cached tools are re-verified so a tampered cache cannot slip into the bundle.
if [[ -x "$linuxdeploy" ]]; then
    verify_sum "$linuxdeploy" "$linuxdeploy_sum"
else
    download_tool linuxdeploy \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/$tag/linuxdeploy-$arch.AppImage" \
        "$linuxdeploy_sum"
fi

if [[ -x "$plugin" ]]; then
    verify_sum "$plugin" "$plugin_sum"
else
    download_tool linuxdeploy-plugin-qt \
        "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/$plugin_tag/linuxdeploy-plugin-qt-$arch.AppImage" \
        "$plugin_sum"
fi

# The Qt plugin deploys whichever qmake it finds first. Prefer Qt 6 explicitly so a Qt 5 qmake
# installed alongside Qt 6 (for example /usr/bin/qmake) cannot leak Qt 5 libraries into the bundle.
qt_qmake="${QMAKE:-}"
if [[ -n "$qt_qmake" ]]; then
    qt_qmake="$(readlink -f "$qt_qmake" 2>/dev/null || printf '%s' "$qt_qmake")"
else
    for candidate in qmake6 qmake /usr/lib/qt6/bin/qmake; do
        resolved="$(command -v "$candidate" 2>/dev/null || true)"
        [[ -n "$resolved" ]] && resolved="$(readlink -f "$resolved" 2>/dev/null || printf '%s' "$resolved")"
        if [[ -n "$resolved" ]] &&
            [[ "$("$resolved" -query QT_VERSION 2>/dev/null || true)" == 6.* ]]; then
            qt_qmake="$resolved"
            break
        fi
    done
fi
if [[ -z "$qt_qmake" ]] || [[ "$("$qt_qmake" -query QT_VERSION 2>/dev/null || true)" != 6.* ]]; then
    die "Qt 6 qmake not found. Install Qt 6.8+ or set QMAKE=/path/to/qmake6."
fi
qt_bin_dir="$(dirname "$qt_qmake")"
export PATH="$qt_bin_dir:$PATH"
export QMAKE="$qt_qmake"
export QML_SOURCES_PATHS="$root/qml"
export EXTRA_QT_MODULES="quick;qml;dbus"
cd "$tools"
# Run the Qt plugin as a linuxdeploy plugin (not standalone before linuxdeploy): it needs the
# deployed Qt libraries to select platform plugins and Qt resources.
./linuxdeploy-$arch.AppImage --appdir "$appdir" \
    --desktop-file "$appdir/usr/share/applications/cadence.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/scalable/apps/cadence.svg" \
    --plugin qt \
    --output appimage

echo "AppImage written to $tools"
