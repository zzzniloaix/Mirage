#!/bin/sh
# Copies ladder runs of ladders.py into a record: steps.tsv and the logs as they are (a log
# of more than 64 kB compressed with xz), report.json, timeline.json, drops.json and
# drops.txt compressed with xz.
#
# usage: sh stage_ladders.sh <run dir> <record dir> <id> [<id> ...]
#
# A ladder is copied only when its four steps ended with status 0; a failed attempt's
# directory (failed-attempt-<k>/) is not copied: it records this machine's network.
set -eu
src=$1; dst=$2; shift 2
for id in "$@"; do
    steps="$src/$id/steps.tsv"
    [ -f "$steps" ] || { echo "$id: no steps.tsv" >&2; exit 1; }
    bad=$(awk -F'\t' 'NR>1 && $2!="0"' "$steps" | wc -l | tr -d ' ')
    rows=$(awk 'NR>1' "$steps" | wc -l | tr -d ' ')
    [ "$bad" = "0" ] && [ "$rows" = "4" ] || { echo "$id: not four steps with status 0" >&2; exit 1; }
    mkdir -p "$dst/$id"
    cp "$steps" "$dst/$id/"
    for f in "$src/$id"/*.log; do
        if [ "$(wc -c < "$f")" -gt 65536 ]; then
            xz -9 -T1 -c "$f" > "$dst/$id/$(basename "$f").xz"
            rm -f "$dst/$id/$(basename "$f")"
        else
            cp "$f" "$dst/$id/"
        fi
    done
    for f in report.json timeline.json drops.json drops.txt; do
        xz -9 -T1 -c "$src/$id/$f" > "$dst/$id/$f.xz"
    done
    echo "$id: staged"
done
