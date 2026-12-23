#!/bin/sh
# The eight-thread open of one MPD, five runs without the lock and five with
# it: the exit status of each run of mirage_tests. Without the lock the
# process is expected to end by a signal (128 + its number); macOS writes a
# crash report for each such run to ~/Library/Logs/DiagnosticReports.
#
# Usage: race.sh [build dir]     (default: build/macos-release of this checkout)
set -u
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P) || exit 2
repo=$(CDPATH='' cd -- "$here/../../.." && pwd -P) || exit 2
t=${1:-$repo/build/macos-release}/mirage_tests
[ -x "$t" ] || { echo "race.sh: no $t; build first" >&2; exit 2; }
echo "# $(git -C "$repo" rev-parse HEAD), tree $(git -C "$repo" status --porcelain | wc -l | tr -d ' ') changed file(s); $(date '+%Y-%m-%d %H:%M:%S %z')"
# The shell's own "Abort trap" lines for the runs that end by a signal are dropped (2> /dev/null).
{
    printf 'without the lock ([.dash_race]):'
    for i in 1 2 3 4 5; do "$t" '[.dash_race]' > /dev/null 2>&1; printf ' %s' "$?"; done; echo
    printf 'with the lock:'
    for i in 1 2 3 4 5; do "$t" 'dashgate::open_input — one MPD opened from eight threads at once' > /dev/null 2>&1; printf ' %s' "$?"; done; echo
} 2> /dev/null
