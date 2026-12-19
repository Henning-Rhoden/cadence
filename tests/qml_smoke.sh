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

run_interaction() {
    name="$1"
    page="$2"
    click="$3"
    for variant in plain click; do
        log="$tmp/interaction-$name-$variant.log"
        shot="$tmp/interaction-$name-$variant.png"
        extra=""
        [ "$variant" = click ] && extra="$click"
        XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
            CADENCE_START_PAGE="$page" \
            CADENCE_SCREENSHOT="$shot" \
            CADENCE_SCREENSHOT_DELAY=1400 \
            CADENCE_SMOKE_CLICK="$extra" \
            CADENCE_NO_AUTO_SCAN=1 \
            CADENCE_NO_QUEUE_RESTORE=1 \
            QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
            "$app" >"$log" 2>&1
        code=$?
        if [ "$code" -ne 0 ]; then
            echo "qml-smoke: interaction $name ($variant) exited with code $code" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if [ ! -s "$shot" ]; then
            echo "qml-smoke: interaction $name ($variant) produced no screenshot" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if grep -Eq "$pattern" "$log"; then
            echo "qml-smoke: interaction $name ($variant) logged QML errors:" >&2
            grep -E "$pattern" "$log" >&2
            failed=1
            return
        fi
    done
    [ -n "$outdir" ] && cp "$tmp/interaction-$name-click.png" "$outdir/interaction-$name.png"
    echo "qml-smoke: interaction $name ok"
}

# Keyboard interaction: same camera as run_interaction, but sends CADENCE_SMOKE_KEYS instead of a click.
run_key_interaction() {
    name="$1"
    page="$2"
    keys="$3"
    for variant in plain keys; do
        log="$tmp/interaction-$name-$variant.log"
        shot="$tmp/interaction-$name-$variant.png"
        extra=""
        [ "$variant" = keys ] && extra="$keys"
        XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
            CADENCE_START_PAGE="$page" \
            CADENCE_SCREENSHOT="$shot" \
            CADENCE_SCREENSHOT_DELAY=1400 \
            CADENCE_SMOKE_KEYS="$extra" \
            CADENCE_NO_AUTO_SCAN=1 \
            CADENCE_NO_QUEUE_RESTORE=1 \
            QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
            "$app" >"$log" 2>&1
        code=$?
        if [ "$code" -ne 0 ]; then
            echo "qml-smoke: interaction $name ($variant) exited with code $code" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if [ ! -s "$shot" ]; then
            echo "qml-smoke: interaction $name ($variant) produced no screenshot" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if grep -Eq "$pattern" "$log"; then
            echo "qml-smoke: interaction $name ($variant) logged QML errors:" >&2
            grep -E "$pattern" "$log" >&2
            failed=1
            return
        fi
    done
    [ -n "$outdir" ] && cp "$tmp/interaction-$name-keys.png" "$outdir/interaction-$name.png"
    echo "qml-smoke: interaction $name ok"
}

# Click opens a menu; both variants click, the first sends keys_open and the second keys_act.
# The check compares the menu opened with keys_open against the state after keys_act.
run_click_key_pair_interaction() {
    name="$1"
    page="$2"
    click="$3"
    keys_open="$4"
    keys_act="$5"
    settle="${6:-}"
    delay="${7:-1600}"
    for variant in open act; do
        log="$tmp/interaction-$name-$variant.log"
        shot="$tmp/interaction-$name-$variant.png"
        extra="$keys_open"
        [ "$variant" = act ] && extra="$keys_act"
        XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
            CADENCE_START_PAGE="$page" \
            CADENCE_SCREENSHOT="$shot" \
            CADENCE_SCREENSHOT_DELAY="$delay" \
            CADENCE_SMOKE_SETTLE="$settle" \
            CADENCE_SMOKE_CLICK="$click" \
            CADENCE_SMOKE_KEYS="$extra" \
            CADENCE_NO_AUTO_SCAN=1 \
            CADENCE_NO_QUEUE_RESTORE=1 \
            QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
            "$app" >"$log" 2>&1
        code=$?
        if [ "$code" -ne 0 ]; then
            echo "qml-smoke: interaction $name ($variant) exited with code $code" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if [ ! -s "$shot" ]; then
            echo "qml-smoke: interaction $name ($variant) produced no screenshot" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if grep -Eq "$pattern" "$log"; then
            echo "qml-smoke: interaction $name ($variant) logged QML errors:" >&2
            grep -E "$pattern" "$log" >&2
            failed=1
            return
        fi
    done
    [ -n "$outdir" ] && cp "$tmp/interaction-$name-act.png" "$outdir/interaction-$name.png"
    echo "qml-smoke: interaction $name ok"
}

# Click opens a popup; the keys variant sends keys after the click. The check compares the
# opened popup against the popup after the keys, so the keys must change something.
run_click_key_interaction() {
    name="$1"
    page="$2"
    click="$3"
    keys="$4"
    settle="${5:-}"
    delay="${6:-1600}"
    for variant in open keys; do
        log="$tmp/interaction-$name-$variant.log"
        shot="$tmp/interaction-$name-$variant.png"
        extra=""
        [ "$variant" = keys ] && extra="$keys"
        XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
            CADENCE_START_PAGE="$page" \
            CADENCE_SCREENSHOT="$shot" \
            CADENCE_SCREENSHOT_DELAY="$delay" \
            CADENCE_SMOKE_SETTLE="$settle" \
            CADENCE_SMOKE_CLICK="$click" \
            CADENCE_SMOKE_KEYS="$extra" \
            CADENCE_NO_AUTO_SCAN=1 \
            CADENCE_NO_QUEUE_RESTORE=1 \
            QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
            "$app" >"$log" 2>&1
        code=$?
        if [ "$code" -ne 0 ]; then
            echo "qml-smoke: interaction $name ($variant) exited with code $code" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if [ ! -s "$shot" ]; then
            echo "qml-smoke: interaction $name ($variant) produced no screenshot" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if grep -Eq "$pattern" "$log"; then
            echo "qml-smoke: interaction $name ($variant) logged QML errors:" >&2
            grep -E "$pattern" "$log" >&2
            failed=1
            return
        fi
    done
    [ -n "$outdir" ] && cp "$tmp/interaction-$name-keys.png" "$outdir/interaction-$name.png"
    echo "qml-smoke: interaction $name ok"
}

# Keyboard pair: both variants send keys; the second adds a step that must change the screen
# (for example Escape closing a dialog that the first variant opened with the keyboard).
run_key_pair_interaction() {
    name="$1"
    page="$2"
    keys_open="$3"
    keys_act="$4"
    for variant in open act; do
        log="$tmp/interaction-$name-$variant.log"
        shot="$tmp/interaction-$name-$variant.png"
        extra="$keys_open"
        [ "$variant" = act ] && extra="$keys_act"
        XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
            CADENCE_START_PAGE="$page" \
            CADENCE_SCREENSHOT="$shot" \
            CADENCE_SCREENSHOT_DELAY=1600 \
            CADENCE_SMOKE_KEYS="$extra" \
            CADENCE_NO_AUTO_SCAN=1 \
            CADENCE_NO_QUEUE_RESTORE=1 \
            QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
            "$app" >"$log" 2>&1
        code=$?
        if [ "$code" -ne 0 ]; then
            echo "qml-smoke: interaction $name ($variant) exited with code $code" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if [ ! -s "$shot" ]; then
            echo "qml-smoke: interaction $name ($variant) produced no screenshot" >&2
            sed -n '1,40p' "$log" >&2
            failed=1
            return
        fi
        if grep -Eq "$pattern" "$log"; then
            echo "qml-smoke: interaction $name ($variant) logged QML errors:" >&2
            grep -E "$pattern" "$log" >&2
            failed=1
            return
        fi
    done
    [ -n "$outdir" ] && cp "$tmp/interaction-$name-act.png" "$outdir/interaction-$name.png"
    echo "qml-smoke: interaction $name ok"
}

# A click on the collection header must expand its actions; the empty-state buttons must react.
run_interaction "collection" 2 "120,821"
run_interaction "empty-playlist" 3 "426,554"
run_interaction "empty-queue" 1 "828,529"

# Keyboard: 10x Tab lands on the library sort button, 11x Tab on "Neue Regel" in Smart Playlists;
# Space must open the popup / editor. This guards the acceptsSpaceKey focus path.
tab10="Tab,Tab,Tab,Tab,Tab,Tab,Tab,Tab,Tab,Tab"
tab11="$tab10,Tab"
run_key_interaction "sort-menu" 2 "$tab10,Space"
run_key_interaction "smart-new-rule" 4 "$tab11,Space"
# 11x Tab on the Library page opens the duplicates dialog; Escape must close it again.
run_key_pair_interaction "duplicate-dialog" 2 "$tab11,Space" "$tab11,Space,Escape"
# Click the output-device button in the player bar, then move with the arrow keys and choose
# with Space. Depending on the machine's device count this changes ReplayGain or Crossfade.
run_click_key_interaction "device-popup" 0 "1367,821" "Down,Down,Down,Space"

# Playlist picker: scan one generated WAV into a fresh library, add two stored playlists, then
# right-click the song row, pick "Zu Playlist hinzufügen" in the context menu and choose the
# second playlist with Down+Space. The DB check below confirms it landed in Beta, not Alpha.
mkdir -p "$tmp/media"
python3 - "$tmp/media/silence.wav" <<'PY'
import sys, wave
with wave.open(sys.argv[1], "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(8000)
    w.writeframes(b"\x00\x00" * 8000)
PY
XDG_DATA_HOME="$tmp/data" XDG_CONFIG_HOME="$tmp/config" \
    CADENCE_START_PAGE=2 \
    CADENCE_SCREENSHOT="$tmp/playlist-picker-seed.png" \
    CADENCE_SCREENSHOT_DELAY=1800 \
    CADENCE_SCAN_ROOT="$tmp/media" \
    CADENCE_NO_QUEUE_RESTORE=1 \
    QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}" \
    "$app" >"$tmp/playlist-picker-seed.log" 2>&1
if [ $? -ne 0 ] || [ ! -s "$tmp/playlist-picker-seed.png" ]; then
    echo "qml-smoke: playlist-picker seed run failed" >&2
    sed -n '1,40p' "$tmp/playlist-picker-seed.log" >&2
    failed=1
fi
python3 - "$tmp/data" <<'PY'
import pathlib, sqlite3, sys
root = pathlib.Path(sys.argv[1])
db = next(root.rglob("library.db"), None)
if db is None:
    sys.exit("playlist-picker: no library.db after the seed scan")
con = sqlite3.connect(db)
cur = con.cursor()
if cur.execute("SELECT count(*) FROM tracks").fetchone()[0] != 1:
    sys.exit("playlist-picker: seed scan did not add the WAV track")
cur.execute("INSERT INTO playlists(name, created_ms) VALUES(?, ?)", ("Alpha", 0))
cur.execute("INSERT INTO playlists(name, created_ms) VALUES(?, ?)", ("Beta", 0))
con.commit()
PY
if [ $? -ne 0 ]; then failed=1; fi
run_click_key_pair_interaction "playlist-picker" 2 "800,274,right" "Down,Down,Down,Down,Return" \
    "Down,Down,Down,Down,Return,Pause,Down,Space" 500 3000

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

# Minimum changed pixels per pair. The device popup can legitimately change just one small
# toggle or ReplayGain label (few hundred pixels), so it uses a lower threshold than the rest.
pairs = (
    ("collection", "plain", "click", 500),
    ("empty-playlist", "plain", "click", 500),
    ("empty-queue", "plain", "click", 500),
    ("sort-menu", "plain", "keys", 500),
    ("smart-new-rule", "plain", "keys", 500),
    ("duplicate-dialog", "open", "act", 500),
    ("device-popup", "open", "keys", 100),
    ("playlist-picker", "open", "act", 500),
)
for name, before, after, min_diff in pairs:
    try:
        with Image.open(tmp / f"interaction-{name}-{before}.png") as img:
            plain = img.convert("RGB")
        with Image.open(tmp / f"interaction-{name}-{after}.png") as img:
            clicked = img.convert("RGB")
        if plain.size != clicked.size:
            raise ValueError(f"size changed: {plain.size} -> {clicked.size}")
        diff = sum(1 for a, b in zip(plain.getdata(), clicked.getdata()) if a != b)
        print(f"qml-smoke: pair {name} changed {diff} pixels (min {min_diff})")
        if diff < min_diff:
            raise ValueError(f"interaction did not change the screen ({diff} pixels)")
    except Exception as exc:
        print(f"qml-smoke: interaction {name} invalid: {exc}", file=sys.stderr)
        sys.exit(1)

# The picker's keyboard choice must have added the track to "Beta" (the second playlist), not
# "Alpha". Both playlists were seeded in the same DB the interaction runs used.
try:
    import sqlite3

    db = next((tmp / "data").rglob("library.db"), None)
    if db is None:
        raise ValueError("library.db not found")
    con = sqlite3.connect(db)
    counts = dict(con.execute(
        "SELECT p.name, COUNT(i.path) FROM playlists p "
        "LEFT JOIN playlist_items i ON i.playlist_id = p.id GROUP BY p.id"))
    if counts.get("Alpha") != 0 or counts.get("Beta") != 1:
        raise ValueError(f"expected Alpha=0 Beta=1, got {counts}")
    print("qml-smoke: playlist-picker stored Beta=1, Alpha=0")
except Exception as exc:
    print(f"qml-smoke: playlist-picker result invalid: {exc}", file=sys.stderr)
    sys.exit(1)
PY
fi

if [ "$failed" -ne 0 ]; then
    echo "qml-smoke: FAILED" >&2
    exit 1
fi
echo "qml-smoke: all 8 pages and 8 interactions ok"
