#!/bin/sh
# A scripted session over a fault-free ladder with one response held (D-133 (b)): the ladder's
# files are served by eval/timeline/slow_server.py, which holds the head of one segment's response,
# and mirage_vmaf timeline plays a plan over them and times each request.
# usage: sh run_session.sh <mirage_vmaf> <slow_server.py> <ladder dir> <held path> <seconds> [T [W [N]]]
#   <held path> is the segment's path from the ladder's directory, as "v540/main_040.ts".
# Writes <ladder dir>/session/: plan.json, timeline.json, server.log (one line per request, as the
# server saw it), interval.json and interval.txt (the events at the held segment's frames).
set -u
M=$1; SERVER=$2; D=$3; HELD=$4; SECONDS_HELD=$5; T=${6:-6}; WIN=${7:-50}; N=${8:-12}
S="$D/session"
mkdir -p "$S" || exit 2
# The 360p rung for five segments, the 540p rung through the ad and the held segment, then 720p.
cat > "$S/plan.json" <<'PLAN'
{"schema": "mirage-session-plan", "schema_version": 1, "name": "up twice, one response held",
 "spans": [{"entry": 3, "first_seq": 0, "last_seq": 4},
           {"entry": 2, "first_seq": 5, "last_seq": 59},
           {"entry": 1, "first_seq": 60, "last_seq": 82}]}
PLAN
rm -f "$S/port.txt" "$S/server.log"
python3 -I -B "$SERVER" "$D" "$S/port.txt" "$S/server.log" --delay "$HELD=$SECONDS_HELD" &
SERVER_PID=$!
i=0; while [ ! -s "$S/port.txt" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
PORT=$(cat "$S/port.txt")
( cd "$D/run-top" && "$M" timeline --report report.json --out ../session/timeline.json --session ../session/plan.json \
    --fetch on --fetch-base "http://127.0.0.1:$PORT/" --threshold "$T" --window "$WIN" --min-points "$N" \
    > ../session/timeline.log 2>&1 )
echo "session timeline exit $?"
kill -TERM $SERVER_PID 2>/dev/null; wait $SERVER_PID 2>/dev/null
rm -f "$S/port.txt"
# The events at the held segment's frames, on the session's curve: the frames are the request's.
FRAMES=$(python3 -I -c "
import json, sys
t = json.load(open(sys.argv[1], encoding='utf-8'))
e = next(e for e in t['timeline'] if e['source'] == 'network' and e['payload']['url'].endswith('/' + sys.argv[2]))
print(f\"{e['ref_index']}-{e['ref_end'] - 1}\")" "$S/timeline.json" "$HELD")
for fmt in json text; do
  ext=$([ $fmt = json ] && echo json || echo txt)
  ( cd "$S" && "$M" attribute --timeline timeline.json --report ../run-top/report.json --frames "$FRAMES" --curve session:0 \
      --format $fmt --out interval.$ext > attribute-$fmt.log 2>&1 )
  echo "session attribute ($fmt) exit $?, frames $FRAMES"
done
