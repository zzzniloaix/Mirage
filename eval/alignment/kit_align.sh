#!/bin/sh
# mirage_hlscheck --align-only over the HLS master playlist of every pair of a pairs.tsv (id, hls, ...).
# Usage: kit_align.sh <mirage_hlscheck> <pairs.tsv> <out dir>      Writes <id>.json, <id>.txt, index.tsv (id, exit).
set -u
mkdir -p "$3"; printf 'id\texit\n' > "$3/index.tsv"
tail -n +2 "$2" | while IFS="$(printf '\t')" read -r id hls rest; do
  "$1" --align-only --quiet --json "$3/$id.json" "$hls" > "$3/$id.txt" 2>&1; printf '%s\t%s\n' "$id" "$?" >> "$3/index.tsv"
done
