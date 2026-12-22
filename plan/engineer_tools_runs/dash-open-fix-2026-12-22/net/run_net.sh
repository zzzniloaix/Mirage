#!/bin/sh
# Runs the opt-in open test on each URL of the list, one after another.
R="$1"; BIN="$2"; i=0
while read -r u; do
  i=$((i+1))
  { echo "\$ MIRAGE_OPEN_URL=$u mirage_tests '[.net]'"; date -u '+started %Y-%m-%dT%H:%M:%SZ';
    MIRAGE_OPEN_URL="$u" "$BIN" '[.net]' 2>&1 | grep -E '^(url:|open:|progress at|rule before|OpenStall would|demuxer:|longest standstill|test cases|All tests|assertions)' ;
    echo "[exit status $?]"; } > "$R/net/open_$i.txt" 2>&1
done < "$R/net/urls.txt"
echo finished
