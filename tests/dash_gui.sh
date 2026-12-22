#!/bin/sh
# What the player does with MPEG-DASH in its window, as a check: it plays a
# fixed list of public streams (tests/dash_gui_streams.txt: one HLS stream as
# the control, and MPDs of several kinds), one after another, and compares
# what happened with what the list expects of each. A known limit of DASH
# playback is an expected outcome in the list, so the check passes when every
# stream behaves as listed, and fails when one plays that should not, or the
# other way round. tests/dash_gui.py makes the runs and says what each one
# leaves.
#
# Usage: tests/dash_gui.sh [build dir] [output dir] [run ids, comma-separated]
#        Defaults: build/macos-release, a new temporary directory (kept),
#        every run of the list.
#
# It needs a display, the network and the streams' servers, so its result
# belongs to the day it ran: a server that is slow or gone makes a stream
# differ. Every run opens the player's window; --qa-no-focus keeps it from
# taking the keyboard, and the player is driven by its command line only
# (--speed-seq for snapshots and a seek, --qa-switch for a video switch,
# --av-report and --net-report for its own reports). The pictures are the
# player's own captures of its window (--ui-snapshot); nothing else of the
# screen is captured.
#
# The player plays sound. The script reads the system's output volume and
# mute state, sets the volume to 0 and mutes, and puts both back when it
# ends, however it ends (volume.txt).
#
# The player gets a HOME of its own, <output dir>.home, so the user's
# preferences and recent list are neither read nor written; the full-size
# captures go to <output dir>.full. The output directory holds
# environment.txt, the list, a directory per run, table.txt (a line per run)
# and result.txt; its local paths are replaced by <out>, <build>, <repo> and
# <home>, and search.txt says whether any is left.
#
# A player that ends by a signal crashed. macOS writes its crash report to
# ~/Library/Logs/DiagnosticReports; the script reads the one of its own
# process, keeps the stacks (crash.txt) and leaves the report there.
#
# Exit status: 0 every run as listed, 1 a run differs, 2 the check could not
# run, 3 the volume was not put back or a local path is left in the output.

set -u

die() {
    echo "dash_gui.sh: $*" >&2
    exit 2
}

here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P) || die "can't find the script's directory"
repo=$(CDPATH='' cd -- "$here/.." && pwd -P) || die "can't find the repository"
build=${1:-$repo/build/macos-release}
[ -x "$build/mirage" ] || die "no mirage in $build; build first: cmake --build --preset macos-release"
build=$(CDPATH='' cd -- "$build" && pwd -P) || die "can't enter $build"
out=${2:-$(mktemp -d "${TMPDIR:-/tmp}/dash_gui.XXXXXX")}
only=${3:-}

# A new or empty directory, never one a run has used.
fresh() {
    if [ -e "$1" ]; then
        [ -d "$1" ] || die "$1 isn't a directory"
        [ -z "$(ls -A -- "$1")" ] || die "$1 isn't empty: the script doesn't reuse a directory"
    fi
}
fresh "$out"
mkdir -p -- "$out" || die "can't make $out"
out=$(CDPATH='' cd -- "$out" && pwd -P) || die "can't enter $out"
case $out in "$repo" | "$repo"/*) die "$out is inside the repository" ;; esac
fresh "$out.home"
fresh "$out.full"
mkdir -p -- "$out.home" "$out.full" || die "can't make $out.home or $out.full"

# The FFmpeg the player links: its ffprobe is the control, its ffmpeg downsizes the captures.
avformat=$(otool -L "$build/mirage" | awk '/libavformat/ { print $1; exit }')
[ -n "$avformat" ] || die "$build/mirage links no libavformat"
ffprefix=$(CDPATH='' cd -- "$(dirname -- "$avformat")/.." && pwd -P) || die "can't find the prefix of $avformat"
for prog in ffmpeg ffprobe; do
    [ -x "$ffprefix/bin/$prog" ] || die "no $ffprefix/bin/$prog"
done
command -v osascript > /dev/null || die "no osascript: the output volume can't be read"

# The paths of this machine, as the output shows them (-l: line by line, for the runs' progress).
shown() {
    sed "$@" -e "s#$out#<out>#g" -e "s#$build#<build>#g" -e "s#$repo#<repo>#g" -e "s#$ffprefix#<ffmpeg>#g" -e "s#$HOME#<home>#g"
}

# ── the output volume: read, silenced, and put back at the end ──────────────
vol_before=$(osascript -e 'output volume of (get volume settings)')
muted_before=$(osascript -e 'output muted of (get volume settings)')
case $vol_before in '' | *[!0-9]*) die "the output volume reads \"$vol_before\": this output has no volume to set" ;; esac
case $muted_before in true | false) ;; *) die "the output's mute state reads \"$muted_before\"" ;; esac
{
    echo "before: output volume $vol_before, output muted $muted_before"
} > "$out/volume.txt"
restored=0
restore_volume() {
    [ "$restored" -eq 0 ] || return 0
    restored=1
    osascript -e "set volume output volume $vol_before" > /dev/null
    osascript -e "set volume output muted $muted_before" > /dev/null
    vol_after=$(osascript -e 'output volume of (get volume settings)')
    muted_after=$(osascript -e 'output muted of (get volume settings)')
    echo "after: output volume $vol_after, output muted $muted_after" >> "$out/volume.txt"
    if [ "$vol_after" = "$vol_before" ] && [ "$muted_after" = "$muted_before" ]; then
        echo "put back as it was" >> "$out/volume.txt"
    else
        echo "NOT as it was before" >> "$out/volume.txt"
        echo "dash_gui.sh: the output volume is $vol_after, muted $muted_after; it was $vol_before, muted $muted_before" >&2
        volume_wrong=1
    fi
}
volume_wrong=0
trap 'restore_volume' EXIT
trap 'restore_volume; exit 2' INT TERM HUP
osascript -e 'set volume output volume 0' > /dev/null
osascript -e 'set volume output muted true' > /dev/null
vol_now=$(osascript -e 'output volume of (get volume settings)')
muted_now=$(osascript -e 'output muted of (get volume settings)')
echo "during the runs: output volume $vol_now, output muted $muted_now" >> "$out/volume.txt"
[ "$vol_now" = 0 ] && [ "$muted_now" = true ] || die "the output could not be silenced (volume $vol_now, muted $muted_now)"

# ── the environment ──────────────────────────────────────────────────────────
# A command as the record shows it, its output, and its exit status.
rec() {
    printf '$ %s\n' "$*" | shown
    "$@" 2>&1 | shown
    printf '\n'
}
{
    echo "# The environment of tests/dash_gui.sh's run: <repo> is the checkout, <build> the build"
    echo "# directory, <out> the output directory, <ffmpeg> the prefix of the FFmpeg the player links."
    rec date '+%Y-%m-%d %H:%M:%S %z'
    rec git -C "$repo" rev-parse HEAD
    rec git -C "$repo" status --porcelain
    rec sw_vers
    rec uname -srm
    rec sysctl -n hw.model machdep.cpu.brand_string hw.ncpu vm.loadavg
    rec otool -L "$build/mirage"
    rec shasum -a 256 "$build/mirage"
    echo "\$ <ffmpeg> is $(printf '%s' "$ffprefix" | sed "s#$HOME#<home>#g"), where the player's libavformat is"
    echo
    echo '$ <ffmpeg>/bin/ffmpeg -version   (its first two lines: the version and the configuration)'
    "$ffprefix/bin/ffmpeg" -version 2>&1 | sed -n '1p;/^configuration:/p' | shown
    echo
    echo '$ <ffmpeg>/bin/ffmpeg -hide_banner -demuxers | grep -i dash'
    "$ffprefix/bin/ffmpeg" -hide_banner -demuxers 2>&1 | grep -i dash
    echo
    rec python3 -I -B --version
    echo '$ ioreg -n Root -d1 -a | plutil -extract IOConsoleUsers xml1 -o - - | grep -A1 CGSSessionScreenIsLocked'
    ioreg -n Root -d1 -a | plutil -extract IOConsoleUsers xml1 -o - - 2> /dev/null | grep -A1 CGSSessionScreenIsLocked \
        || echo "(no such key: the screen is not locked)"
    echo
    rec pmset -g batt
} > "$out/environment.txt"
cp "$here/dash_gui_streams.txt" "$out/streams.txt" || die "can't copy the list"

# ── the runs ─────────────────────────────────────────────────────────────────
set -- --build "$build" --out "$out" --list "$here/dash_gui_streams.txt" \
    --ffprobe "$ffprefix/bin/ffprobe" --ffmpeg "$ffprefix/bin/ffmpeg"
[ -z "$only" ] || set -- "$@" --only "$only"
caffeinate -i python3 -I -B "$here/dash_gui.py" "$@" 2>&1 | shown -l | tee "$out/run.txt"
# The pipeline's status is tee's; the runs' own is in result.txt.
if [ -s "$out/result.txt" ]; then
    case $(sed -n 1p "$out/result.txt") in PASS*) status=0 ;; *) status=1 ;; esac
else
    status=2
fi

restore_volume
{
    rec date '+%Y-%m-%d %H:%M:%S %z'
    rec git -C "$repo" rev-parse HEAD
    rec git -C "$repo" status --porcelain
    rec sysctl -n vm.loadavg
} >> "$out/environment.txt"

# No player of this script's may be left, and nothing local in what it wrote.
if grep -rl 'process gone after the wait: NO' "$out/runs" > /dev/null 2>&1; then
    echo "dash_gui.sh: a player process was still there after its run (outcome.txt)" >&2
    status=2
fi
{
    echo "\$ grep -rIlF -e <home> -e <the user's name> -e <the machine's name> <out>"
    if grep -rIlF -e "$HOME" -e "$(id -un)" -e "$(hostname -s)" "$out" | shown | grep .; then
        echo "LOCAL PATHS OR NAMES LEFT in the files above"
    else
        echo "nothing local left"
    fi
    echo "\$ grep -rIlE <an e-mail address> <out>"
    if grep -rIlE '[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}' "$out" | shown | grep .; then
        echo "E-MAIL ADDRESSES LEFT in the files above"
    else
        echo "no e-mail address"
    fi
} > "$out/search.txt"
{ grep -q '^nothing local left$' "$out/search.txt" && grep -q '^no e-mail address$' "$out/search.txt"; } || { echo "dash_gui.sh: see $out/search.txt" >&2; [ "$status" -ne 0 ] || status=3; }
[ "$volume_wrong" -eq 0 ] || { [ "$status" -ne 0 ] || status=3; }

echo "output: $out"
exit "$status"
