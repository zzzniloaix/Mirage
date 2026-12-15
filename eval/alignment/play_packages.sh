#!/bin/sh
# The player itself across each fault: it opens a package from a local HTTP server, seeks to shortly
# before the fault two seconds in and writes its playback report (--av-report: per presented frame the
# picture's timestamp less the audible sound's, underruns, silence) over the seconds given.
# Usage: play_packages.sh <root> <out> <mirage> [port]     Opens windows; the sound is the packages' tone.
set -u
ROOT=$1; OUT=$2; M=$3; PORT=${4:-18769}
mkdir -p "$OUT"
( cd "$ROOT" && exec python3 -I -m http.server $PORT --bind 127.0.0.1 ) > "$OUT/http.log" 2>&1 &
SERVER=$!
sleep 1
curl -s -o /dev/null -f "http://127.0.0.1:$PORT/control/master.m3u8" || { echo "the local server did not start on port $PORT" >&2; exit 2; }
play() {   # package, seek to, seconds
  "$M" "http://127.0.0.1:$PORT/$1/master.m3u8" --window 960x540 --speed-seq "1@0,seek:$2@2" --av-report "$OUT/$1.json" "$3" > "$OUT/$1.log" 2>&1 &
  P=$!
  n=0; while [ ! -s "$OUT/$1.json" ] && [ $n -lt $(($3 + 30)) ]; do perl -e 'select(undef,undef,undef,1)'; n=$((n + 1)); done
  perl -e 'select(undef,undef,undef,1)'; kill $P 2>/dev/null
  echo "$1: seek to $2 s, $3 s"
}
play control 150 40
play audio-short 150 40          # the hole is 160 s in
mv "$OUT/control.json" "$OUT/control-from150.json"; mv "$OUT/control.log" "$OUT/control-from150.log"
play control 105 30
play marker-early 105 30         # the audio's break is 116 s in, the video's 120 s
play marker-only 105 30
kill $SERVER
