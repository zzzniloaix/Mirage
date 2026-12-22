#!/bin/sh
# A JSON MPD in the player's window, as a check with a record
# (docs/JSON_MPD.md, "The player"). It plays one public static MPD three
# times, each for a set time, and tries one that must be refused:
#   xml_public    the MPD as its server has it, from its own address;
#   xml_local     the same MPD with a BaseURL of its server's directory, as
#                 XML, from this script's server on 127.0.0.1 (the control:
#                 the text the JSON MPD is made from, not converted);
#   json_local    that XML converted by mirage_mpdjson to-json, from the same
#                 server: the segments still come from the public server,
#                 through the BaseURL;
#   json_dynamic  the JSON MPD with its type made "dynamic": no media is
#                 asked for, the launch screen says why.
# For each it keeps the player's log, its --av-report and --net-report, the
# player's own snapshot of its window (--ui-snapshot) and one capture of that
# window from outside, and writes record.txt: the first picture, the frames
# presented, the audio clock, the A/V difference, the exit status.
# Passes when the three play (a first picture, frames presented, exit status
# 0), the JSON run says in its log that it converted a JSON MPD and the
# others do not, the three have the same streams and duration, and the
# dynamic one is refused with its reason.
#
# IT DEPENDS ON A PUBLIC SERVER AND ON THE NETWORK OF ITS DAY: what it
# records of frames, clocks and times is of one run, and a rerun can differ
# or fail for reasons outside this repository.
#
# Usage: tests/jsonmpd_gui.sh [build dir] [output dir]
#        Defaults: build/macos-release, a new temporary directory (kept).
#        JSONMPD_GUI_MPD   the public MPD (default: a DASH-IF test vector);
#                          static, and without a BaseURL in its MPD element
#        JSONMPD_GUI_SECS  the seconds of playback each run reports (20)
# Requires a display, the network, curl, python3 and osascript; swiftc for
# the capture from outside (without it the player's own snapshot remains).
#
# What it does to the machine, and undoes:
# - the system's output volume is read, set to 0 and muted before the first
#   window, and set back to what was read when the script ends, however it
#   ends; gui_run.py starts no player otherwise;
# - the player runs with HOME in a temporary directory, so the user's
#   preferences and recent list are neither read nor written;
# - --qa-no-focus keeps the window from taking the keyboard; no key and no
#   click is sent; only the player's own window is captured;
# - each player has a hard time limit and is stopped by its own process id;
#   the script's server is stopped by its own.
# The output directory holds the record; the MPD as fetched, the texts made
# from it and the temporary HOME are in a work directory beside the system's
# temporary files, which is named at the end and is not part of the record.
# Local paths appear in the record as <out>, <work>, <build> and <repo>.

set -eu

BUILD=${1:-build/macos-release}
OUT=${2:-$(mktemp -d "${TMPDIR:-/tmp}/jsonmpd_gui.XXXXXX")}
MPD_URL=${JSONMPD_GUI_MPD:-https://dash.akamaized.net/dash264/TestCases/1c/qualcomm/2/MultiRate.mpd}
SECS=${JSONMPD_GUI_SECS:-20}
LIMIT=$((SECS + 100))   # the open, the playback reported, and the report's own fallback

if [ ! -x "$BUILD/mirage" ] || [ ! -x "$BUILD/mirage_mpdjson" ]; then
    echo "error: mirage and mirage_mpdjson not found in $BUILD; build first: cmake --build --preset macos-release" >&2
    exit 2
fi
BUILD=$(cd "$BUILD" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
mkdir -p "$OUT/runs" "$OUT/snapshots"
OUT=$(cd "$OUT" && pwd)
WORK=$(mktemp -d "${TMPDIR:-/tmp}/jsonmpd_gui_work.XXXXXX")
WORK=$(cd "$WORK" && pwd)
mkdir -p "$WORK/home" "$WORK/mpd" "$WORK/served"
cd "$OUT"

scrub() {   # local paths out of a text file, and the terminal's colour codes
    esc=$(printf '\033')
    sed -i '' -e "s#$OUT#<out>#g" -e "s#$WORK#<work>#g" -e "s#$BUILD#<build>#g" -e "s#$REPO#<repo>#g" \
        -e "s/$esc\\[[0-9;]*m//g" "$1"
}

# ── The inputs ───────────────────────────────────────────────────────────────

BASE=${MPD_URL%/*}/
curl -sS -m 60 -D "$WORK/mpd/headers.txt" -o "$WORK/mpd/public.mpd" "$MPD_URL"
python3 -I - "$WORK/mpd/public.mpd" "$WORK/mpd/with_base.mpd" "$BASE" <<'EOF'
import re, sys
import xml.etree.ElementTree as ET
src, dst, base = sys.argv[1:4]
text = open(src, encoding="utf-8-sig").read()
root = ET.fromstring(text.encode("utf-8"))
if not root.tag.endswith("}MPD"):
    sys.exit("error: the root element is not an MPD of the DASH namespace")
if root.get("type", "static") != "static":
    sys.exit("error: the MPD is not static")
if any(c.tag.endswith("}BaseURL") for c in root):
    sys.exit("error: the MPD element has a BaseURL already; this check wants one without")
m = re.search(r"<MPD\b[^>]*>", text)
open(dst, "w", encoding="utf-8").write(text[:m.end()] + "\n  <BaseURL>" + base + "</BaseURL>" + text[m.end():])
EOF
cp "$WORK/mpd/with_base.mpd" "$WORK/served/control.mpd"
"$BUILD/mirage_mpdjson" to-json -o "$WORK/served/manifest.json" "$WORK/mpd/with_base.mpd" > "$OUT/to_json.txt" 2>&1
set +e
"$BUILD/mirage_mpdjson" check --compare both "$WORK/mpd/with_base.mpd" "$WORK/served/manifest.json" > "$OUT/check.txt" 2>&1
check_rc=$?
set -e
echo "exit status: $check_rc" >> "$OUT/check.txt"
python3 -I - "$WORK/served/manifest.json" "$WORK/served/dynamic.json" <<'EOF'
import sys
text = open(sys.argv[1], encoding="utf-8").read()
made = text.replace('"type": "static"', '"type": "dynamic"', 1)
if made == text:
    sys.exit("error: the JSON MPD has no \"type\": \"static\" to change")
open(sys.argv[2], "w", encoding="utf-8").write(made)
EOF

# ── The environment ──────────────────────────────────────────────────────────

# The working tree's state, without the output directory where that is inside it.
case $OUT/ in
    "$REPO"/*) changed=$(git -C "$REPO" status --porcelain -- . ":(exclude)$OUT" 2>/dev/null | wc -l | tr -d ' ') ;;
    *)         changed=$(git -C "$REPO" status --porcelain 2>/dev/null | wc -l | tr -d ' ') ;;
esac
[ "$changed" = 0 ] && tree=clean || tree="$changed paths changed or untracked"
FFLIB=$(otool -L "$BUILD/mirage" | awk '/libavformat/ { print $1 }')
FFBIN=${FFLIB%/lib/*}/bin/ffmpeg
[ -x "$FFBIN" ] || FFBIN=$(command -v ffmpeg || true)
{
    echo "The JSON MPD in the player's window: the environment of the run"
    echo
    echo "date: $(date -u '+%Y-%m-%d %H:%M:%S UTC')"
    echo "script: tests/jsonmpd_gui.sh"
    echo "repository commit: $(git -C "$REPO" rev-parse HEAD 2>/dev/null || echo unknown)"
    echo "working tree, this output directory apart: $tree"
    echo "build directory: <build> ($(basename "$BUILD"))"
    echo "system: $(sw_vers -productName) $(sw_vers -productVersion) ($(sw_vers -buildVersion)), $(sysctl -n machdep.cpu.brand_string), $(sysctl -n hw.ncpu) cores"
    echo "mirage links:"
    otool -L "$BUILD/mirage" | grep -E 'libav|libsw|libxml' | sed 's/^[[:space:]]*/  /'
    if [ -n "$FFBIN" ]; then
        echo "ffmpeg of that prefix ($FFBIN):"
        "$FFBIN" -hide_banner -version | sed -n '1p;3p' | sed 's/^/  /'
        echo "its DASH demuxer: $("$FFBIN" -hide_banner -demuxers 2>/dev/null | grep -E '^ *D[^ ]* +dash ' || echo 'NOT LISTED')"
    fi
    echo
    echo "the public MPD: $MPD_URL"
    echo "  fetched: $(wc -c < "$WORK/mpd/public.mpd" | tr -d ' ') bytes, SHA-256 $(shasum -a 256 "$WORK/mpd/public.mpd" | cut -d' ' -f1)"
    grep -i -E '^(HTTP/|last-modified:|etag:|content-type:)' "$WORK/mpd/headers.txt" | tr -d '\r' | sort -u | sed 's/^/  /'
    echo "the BaseURL given to the local copies: $BASE"
    echo "the XML with that BaseURL (xml_local): $(wc -c < "$WORK/served/control.mpd" | tr -d ' ') bytes, SHA-256 $(shasum -a 256 "$WORK/served/control.mpd" | cut -d' ' -f1)"
    echo "the JSON MPD made from it (json_local): $(wc -c < "$WORK/served/manifest.json" | tr -d ' ') bytes, SHA-256 $(shasum -a 256 "$WORK/served/manifest.json" | cut -d' ' -f1)"
    echo "  mirage_mpdjson check --compare both of the two: exit status $check_rc (check.txt)"
    echo "seconds of playback each run reports: $SECS; hard time limit of a run: $LIMIT s"
    echo
    echo "THIS RECORD DEPENDS ON A PUBLIC SERVER AND ON THE NETWORK OF ITS DAY. The MPD and every"
    echo "media segment came from the server named above, over the network this machine had at the"
    echo "time; neither is under the repository's control. The frames, clocks and times recorded are"
    echo "of this one run. None of the MPD's or the media's bytes are in the record."
} > "$OUT/environment.txt"

# ── The volume, the server, the window finder ────────────────────────────────

vol_before=$(osascript -e 'output volume of (get volume settings)')
muted_before=$(osascript -e 'output muted of (get volume settings)')
SERVER_PID=
cleanup() {
    trap - EXIT INT TERM
    [ -n "$SERVER_PID" ] && kill "$SERVER_PID" 2>/dev/null || true
    osascript -e "set volume output volume $vol_before" || true
    if [ "$muted_before" = true ]; then osascript -e 'set volume with output muted' || true
    else osascript -e 'set volume without output muted' || true; fi
    {
        echo "output volume before: $vol_before, muted: $muted_before"
        echo "output volume during the runs: 0, muted: true"
        echo "output volume after: $(osascript -e 'output volume of (get volume settings)'), muted: $(osascript -e 'output muted of (get volume settings)')"
    } > "$OUT/volume.txt"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
osascript -e 'set volume output volume 0' -e 'set volume with output muted'

PORT=$(python3 -I -c 'import socket; s = socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
python3 -I -m http.server "$PORT" --bind 127.0.0.1 --directory "$WORK/served" > "$WORK/server.log" 2>&1 &
SERVER_PID=$!
LOCAL=http://127.0.0.1:$PORT
i=0
until curl -s -o /dev/null -m 2 "$LOCAL/manifest.json"; do
    i=$((i + 1))
    [ "$i" -lt 50 ] || { echo "error: the local server did not answer" >&2; exit 2; }
    sleep 0.1
done

WINID=
if command -v swiftc > /dev/null 2>&1 && swiftc -O "$HERE/gui_winid.swift" -o "$WORK/winid" > "$WORK/swiftc.log" 2>&1; then
    WINID=$WORK/winid
else
    echo "note: swiftc not found or failed; no capture from outside the player" | tee -a "$OUT/environment.txt"
fi

# ── The runs ─────────────────────────────────────────────────────────────────

run_player() {   # <run name> <shots> <player arguments...>
    name=$1; shots=$2; shift 2
    mkdir -p "$OUT/runs/$name"
    uptime > "$OUT/runs/$name/uptime.txt"
    python3 -I "$HERE/gui_run.py" --bin "$BUILD/mirage" --home "$WORK/home" --dir "$OUT/runs/$name" \
        --limit "$LIMIT" --winid "$WINID" --shots "$shots" -- "$@" > /dev/null
}

# One input played; a run that ends without a report of frames presented (the
# known defects of DASH playback, docs/JSON_MPD.md: a crash at the open among
# them) stays in the record under its name and is made again, four times at
# most. gui_run.py keeps what the system's crash report says of the thread
# that crashed.
play() {   # <run name> <address>
    for attempt in 1 2 3 4 5; do
        name=$1
        [ "$attempt" -eq 1 ] || name=$1_retry$((attempt - 1))
        run_player "$name" f+10 --qa-no-focus --window 1280x720 --ui-net tab=manifest \
            --ui-snapshot snap.png 1 --speed-seq snap@8 --av-report av.json "$SECS" --net-report net.json 600 "$2"
        if grep -q '^exit status: 0$' "$OUT/runs/$name/outcome.txt" \
           && grep -q '"started": true' "$OUT/runs/$name/av.json" 2>/dev/null; then
            return 0
        fi
        echo "run $name did not end with a report of playback; see runs/$name" >&2
    done
    return 0
}

play xml_public "$MPD_URL"
play xml_local "$LOCAL/control.mpd"
play json_local "$LOCAL/manifest.json"
run_player json_dynamic - --qa-no-focus --window 1280x720 --ui-snapshot launcher.png 30 "$LOCAL/dynamic.json"

kill "$SERVER_PID" 2>/dev/null || true
wait "$SERVER_PID" 2>/dev/null || true
SERVER_PID=
cp "$WORK/server.log" "$OUT/server_requests.txt"

# ── The record ───────────────────────────────────────────────────────────────

# The captures at half size (FFmpeg's lanczos scaler); the full-size ones go.
for png in "$OUT"/runs/*/*.png; do
    [ -f "$png" ] || continue
    small=$OUT/snapshots/$(basename "$(dirname "$png")")_$(basename "$png")
    if [ -n "$FFBIN" ] && "$FFBIN" -hide_banner -loglevel error -y -i "$png" -vf 'scale=iw/2:ih/2:flags=lanczos' "$small"; then
        rm -f "$png"
    else
        mv "$png" "$small"
    fi
done
for f in "$OUT"/runs/*/*.txt "$OUT"/runs/*/*.log "$OUT"/runs/*/*.json "$OUT"/*.txt; do
    [ -f "$f" ] && scrub "$f"
done
sed -i '' -e "s#$LOCAL#http://127.0.0.1:<port>#g" "$OUT/environment.txt"

cleanup
set +e
python3 -I "$HERE/jsonmpd_gui_record.py" "$OUT" "$SECS"
rc=$?
set -e
scrub "$OUT/record.txt"
tail -n 12 "$OUT/record.txt"
echo "output: $OUT"
echo "work directory (not part of the record): $WORK"
exit "$rc"
