#!/usr/bin/env bash
# Loads every page of the application offscreen and fails on QML errors.
#
# The unit tests cannot reach the QML layer, so this script is the cheapest real check: each page
# is created, rendered once (screenshot hook) and its log is searched for QML failures. It needs
# no display and no audio hardware.
#
# Usage: tests/qml_smoke.sh [path/to/cadence] [output-dir]
set -uo pipefail

app="${1:-build/release/src/app/cadence}"
outdir="${2:-}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
[ -n "$outdir" ] && mkdir -p "$outdir"

# QML errors that must never appear. Plain "error" is too broad: a machine without an audio
# device logs an engine error and that is not a UI failure.
pattern='is not a type|ReferenceError|TypeError|Binding loop|Cannot assign|Unable to assign|Cannot read property|Cannot call method|QQmlApplicationEngine failed|Cannot instantiate|non-existent|qrc:/qt/qml/.*\.qml'

if [ ! -x "$app" ]; then
    echo "qml-smoke: '$app' is not executable" >&2
    exit 2
fi

failed=0
for page in 0 1 2 3 4 5 6 7; do
    log="$tmp/page-$page.log"
    shot="$tmp/page-$page.png"
    XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
        CADENCE_START_PAGE="$page" \
        CADENCE_SCREENSHOT="$shot" \
        CADENCE_SCREENSHOT_DELAY=900 \
        CADENCE_NO_AUTO_SCAN=1 \
        CADENCE_NO_QUEUE_RESTORE=1 \
        QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
        "$app" >"$log" 2>&1
    code=$?

    if [ "$code" -ne 0 ]; then
        echo "qml-smoke: page $page exited with code $code" >&2
        sed -n '1,40p' "$log" >&2
        failed=1
        continue
    fi
    if [ ! -s "$shot" ]; then
        echo "qml-smoke: page $page produced no screenshot" >&2
        sed -n '1,40p' "$log" >&2
        failed=1
        continue
    fi
    if grep -Eq "$pattern" "$log"; then
        echo "qml-smoke: page $page logged QML errors:" >&2
        grep -E "$pattern" "$log" >&2
        failed=1
        continue
    fi
    [ -n "$outdir" ] && cp "$shot" "$outdir/page-$page.png"
    echo "qml-smoke: page $page ok"
done

if [ "$failed" -eq 0 ]; then
    # CI installs python3-pil for the system interpreter; another python3 earlier in PATH
    # (for example from a tool cache) may not have Pillow. Fall back to /usr/bin/python3.
    PYTHON_BIN=python3
    if ! "$PYTHON_BIN" -c 'import PIL' >/dev/null 2>&1 && [ -x /usr/bin/python3 ] &&
        /usr/bin/python3 -c 'import PIL' >/dev/null 2>&1; then
        PYTHON_BIN=/usr/bin/python3
    fi
    # A screenshot that exists is not enough: it must be a real PNG with visible content and
    # the pages must look different from each other.
    "$PYTHON_BIN" - "$tmp" <<'PY' || failed=1
import hashlib, pathlib, sys
from PIL import Image

tmp = pathlib.Path(sys.argv[1])
hashes = {}
for page in range(8):
    path = tmp / f"page-{page}.png"
    try:
        with Image.open(path) as img:
            img.verify()
        with Image.open(path) as img:
            img = img.convert("RGB")
            if img.width < 200 or img.height < 150:
                raise ValueError(f"too small: {img.size}")
            colors = img.getcolors(maxcolors=100000)
            if colors is None or len(colors) < 10:
                raise ValueError("blank or single-colour screenshot")
            digest = hashlib.sha256(img.tobytes()).hexdigest()
            if digest in hashes:
                raise ValueError(f"identical to page {hashes[digest]}")
            hashes[digest] = page
    except Exception as exc:
        print(f"qml-smoke: page {page} screenshot invalid: {exc}", file=sys.stderr)
        sys.exit(1)
PY
fi

if [ "$failed" -ne 0 ]; then
    echo "qml-smoke: FAILED" >&2
    exit 1
fi
echo "qml-smoke: all 8 pages ok"
