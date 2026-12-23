# The DASH window check after D-142 (2026-12-23)

Two runs of `tests/dash_gui.sh build/macos-release <out>` in the player's
window, each from a clean working tree, and one run of `race.sh`. They are
the window's answer to `docs/DECISIONS.md` D-142, whose own record
(`../dash-open-fix-2026-12-22/`) was made without the window.

**Like the record of 2026-12-22, this one depends on other people's servers
and on the network of one hour of one day**, and here on a machine that was
not idle: the load averages at the ends of the runs were between 5.5 and 6.6
(`run*/environment.txt`), and another program of the owner's was running. No
time in it is a measurement of the player's speed.

| Files | What |
|---|---|
| `run1/` | the whole list at `a3ab9df`, the list as it was before D-142: 17 runs, 16 as expected, 1 differs |
| `run2/` | the whole list at `96419c0`, after one more change to the player (`acf3091`) and with one entry's expectation changed: 17 of 17 as expected |
| `race.sh`, `race.txt` | the unit test that opens one MPD from eight threads, five runs without the lock and five with it, at `ee1d859`: the exit status of each |

The layout of `run*/` is that of `../dash-playback-2026-12-22/README.md`.

## What the window showed

- **The stream of 24 Representations (`segbase-many`) opens and plays.** In
  the record of 2026-12-22 the player gave its open up after 21 s. Here
  `avformat_open_input` took 34.9 s and 34.4 s, the first frame came 118 ms
  and 111 ms after the open, and the stream then played at its own rate
  (`run*/table.txt`). `ffprobe` of the same FFmpeg opened the MPD in 35.8 s
  and 32.9 s: the length of the open is the demuxer's. In `run1` this is the
  entry that differs, because the list still expected a failed open.
- **No crash.** None of the 34 player processes of the two runs ended by a
  signal. This says little by itself: none of the 33 of the record of
  2026-12-22 crashed either, before the lock. What shows the lock is
  `race.txt`: without it, the process ended by a signal in five runs of five
  (137, 134, 134, 134, 134: SIGKILL once, SIGABRT four times); with it, in
  none of five.
- **A cost of D-142 on a live MPD, found in `run1` and removed before
  `run2`.** In `run1` the live stream's first frame came 19.7 s after the
  open (`run1/runs/live-play/player.log`: "19716 ms after open"), where the
  record of 2026-12-22 has it within a second: playback's first read waited
  for its turn behind the thumbnail strip's open and probe and the scrub
  decoder's. Neither helper can show anything for a live MPD (the demuxer
  cannot seek one; the strip logs "no keyframe index for stream 0 and
  unknown duration"), so since `acf3091` neither is opened for one. In
  `run2` the first frame came 112 ms after the open.
- **Every other entry behaved as the list of 2026-12-22 expects**, in both
  runs: the seeks that show no frame, the switch that reads from the start,
  the second Period alone, Elephants Dream not opening, the BBC stream
  opening only after its 404s.

## What this record does not show

- A static DASH session with the thumbnail strip and the scrub preview in
  use: the runs drive the player by its command line, and nobody dragged the
  scrub bar. That the two helpers' opens now follow one another on an MPD
  is in the logs (`ThumbnailStrip: open`, `ScrubDecoder: ready`); what a
  user sees of it was not looked at.
- A server that stalls during an open: the watchdog's rule is covered by
  unit tests (`tests/test_open_stall.cpp`), not by a stream.
- A live MPD for longer than a run's 25 s.
