#!/bin/sh
# Runs scan.py for manifests one at a time, each only once its host answers 200 to a request for
# the manifest, with a pause between manifests: for a host that limits the rate of requests.
# usage: sh retry_when_open.sh <list> <bin dir> <out dir> <timeout s> <pause s> <id> [<id> ...]
LIST=$1; BIN=$2; OUT=$3; TMO=$4; PAUSE=$5; shift 5
for id in "$@"; do
  n=$(echo "$id" | sed 's/^[hd]0*//')
  url=$(sed -n "${n}p" "$LIST" | cut -f1)
  tries=0
  while [ $tries -lt 36 ]; do
    code=$(curl -sS -m 20 -A "curl" -o /dev/null -w "%{http_code}" "$url" 2>/dev/null)
    [ "$code" = "200" ] && break
    tries=$((tries + 1))
    sleep 300
  done
  echo "$(date -u +%Y-%m-%dT%H:%M:%SZ) $id probe $code after $tries waits of 300 s"
  [ "$code" = "200" ] || continue
  python3 -I scripts/scan.py --list "$LIST" --bin "$BIN" --out "$OUT" --ids "$id" --timeout "$TMO" --jobs 1 | tail -2
  sleep "$PAUSE"
done
