#!/bin/sh
# Scores a ladder made by make_ladder.py in both reference modes, builds each
# timeline with detection and asks for its drops.
# usage: sh run_modes.sh <mirage_vmaf> <ladder dir> [T [W [N]]]
set -u
M=$1; D=$2; T=${3:-6}; WIN=${4:-50}; N=${5:-12}
cd "$D" || exit 2
for mode in top mezz; do
  mkdir -p "run-$mode" && cd "run-$mode" || exit 2
  if [ "$mode" = top ]; then
    "$M" --ladder ../master.m3u8 --jobs 3 --out report.json > ladder.log 2>&1
  else
    "$M" --ladder ../master.m3u8 --mezzanine ../mezzanine.mkv --jobs 3 --out report.json > ladder.log 2>&1
  fi
  echo "$D $mode ladder exit $?"
  "$M" timeline --report report.json --out timeline.json --threshold "$T" --window "$WIN" --min-points "$N" > timeline.log 2>&1
  echo "$D $mode timeline exit $?"
  "$M" attribute --timeline timeline.json --auto --threshold "$T" --window "$WIN" --min-points "$N" --out drops.txt > attribute.log 2>&1
  "$M" attribute --timeline timeline.json --auto --threshold "$T" --window "$WIN" --min-points "$N" --format json --out drops.json > attribute-json.log 2>&1
  echo "$D $mode attribute exit $?"
  cd ..
done
