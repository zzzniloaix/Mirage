#!/bin/sh
# Every tool over every package of <root>: mirage_hlscheck (the conformance check, the markers with
# EXT-X-CUE-MARKER, --align), mirage_crosscheck where the package has an MPD, and Apple's
# mediastreamvalidator and hlsreport of two releases, over a local HTTP server started and stopped here.
# Usage: run_packages.sh <root> <out> <mirage build dir> <old tools dir> <new tools dir>
set -u
ROOT=$1; OUT=$2; BUILD=$3; OLD=$4; NEW=$5; PORT=8765
mkdir -p "$OUT"
( cd "$ROOT" && exec python3 -I -m http.server $PORT --bind 127.0.0.1 ) > "$OUT/http.log" 2>&1 &
SERVER=$!
sleep 1
for p in control marker-early marker-only audio-short cmaf-control cmaf-audio-short; do
  D=$OUT/$p; mkdir -p "$D"
  ( cd "$ROOT/$p" && "$BUILD/mirage_hlscheck" --align --marker-tag EXT-X-CUE-MARKER --json "$D/hlscheck.json" master.m3u8 > "$D/hlscheck.txt" 2>&1; echo "hlscheck $?" > "$D/exit.txt" )
  if [ -f "$ROOT/$p/manifest.mpd" ]; then
    ( cd "$ROOT/$p" && "$BUILD/mirage_crosscheck" --json "$D/crosscheck.json" master.m3u8 manifest.mpd > "$D/crosscheck.txt" 2>&1; echo "crosscheck $?" >> "$D/exit.txt" )
  fi
  U=http://127.0.0.1:$PORT/$p/master.m3u8
  "$OLD/mediastreamvalidator" -t 300 -O "$D/msv-old.json" "$U" > "$D/msv-old.log" 2>&1; echo "msv-old $?" >> "$D/exit.txt"
  "$OLD/hlsreport" -o "$D/hlsreport-old.html" "$D/msv-old.json" > "$D/hlsreport-old.log" 2>&1
  "$NEW/mediastreamvalidator" -t 300 --compatible-output=full -O "$D/msv-new.json" "$U" > "$D/msv-new.log" 2>&1; echo "msv-new $?" >> "$D/exit.txt"
  "$NEW/hlsreport" -o "$D/hlsreport-new.html" "$D/msv-new.json" > "$D/hlsreport-new.log" 2>&1
  echo "$p: $(tr '\n' ' ' < "$D/exit.txt")"
done
kill $SERVER
