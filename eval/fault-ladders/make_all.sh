#!/bin/sh
# Encodes the paper's four ladders (D-133 (b)) from the two sources, one fault each on the 540p rung.
# usage: sh scripts/make_all.sh <out dir>      (run from the e3 directory; paths stay relative)
# The mezzanine is the same program for all four: it is made once, with the fault-free ladder.
set -u
OUT=$1
MAIN=src-bbb/bbb_1080p24_first7200.y4m
AD=src/sintel_trailer_2k_1080p24.y4m
COMMON="--main $MAIN --main-seconds 300 --ad $AD --ad-start 10 --ad-seconds 32 --ad-after 30 --segment 4 --preset medium"
mkdir -p "$OUT"
date -u +"started_utc %Y-%m-%dT%H:%M:%SZ" > "$OUT/make_all.txt"
ffmpeg -hide_banner -version | head -1 >> "$OUT/make_all.txt"
run() {
  name=$1; shift
  echo "python3 -I scripts/make_ladder.py $COMMON --out $OUT/$name $*" >> "$OUT/make_all.txt"
  python3 -I scripts/make_ladder.py $COMMON --out "$OUT/$name" "$@" > "$OUT/$name.log" 2>&1
  echo "$name exit $?" | tee -a "$OUT/make_all.txt"
}
run none
run starved     --no-mezzanine --fault starved     --fault-rung v540 --fault-segment 50 --fault-qp 46
run adlow       --no-mezzanine --fault ad-low      --fault-rung v540 --fault-factor 0.1
run packetloss  --no-mezzanine --fault packet-loss --fault-rung v540 --fault-segment 60 --loss-packets 20 --loss-at 0.5
date -u +"finished_utc %Y-%m-%dT%H:%M:%SZ" >> "$OUT/make_all.txt"
