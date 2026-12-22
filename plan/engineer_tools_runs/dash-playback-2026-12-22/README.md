# What the player does with MPEG-DASH in its window (2026-12-22)

Two runs of `tests/dash_gui.sh build/macos-release <out>` at commit
`33a66dc`, whose code is `a5fd920`'s (the commit adds the script, its helper
`tests/dash_gui.py` and its list `tests/dash_gui_streams.txt`, nothing
else), from a clean working tree, on macOS 26.6.2, one straight after the
other. The script plays 16 runs in the player's window, one at a time: one
HLS stream as the control and eight public MPDs, each with the
outcome the list expects of it. A known limit of DASH playback is an
expected outcome in the list, so "as expected" does not mean "plays".
A third run, at `88331e8`, is of one run that commit added to the list for
what the first two left open: the BBC stream with a longer time limit.

**This record depends on other people's servers and on the network of one
hour of one day.** Every stream is public and none is ours; each run of the
list was made twice, 14 minutes apart, and the added one once; nothing here
says how a stream behaves on another day, and the first two runs already
disagree in two places.

| Files | What |
|---|---|
| `run1/`, `run2/` | the two runs of the whole list, each as the script wrote it |
| `run3/` | the run of `listed-bbc-long` alone, at `88331e8`, the same build (`run3/environment.txt`: the same SHA-256 of the player) |
| `run*/result.txt`, `run*/table.txt` | the overall result, and a line per run of the list |
| `run*/environment.txt` | the commit and the tree's state at the start and at the end, the machine, macOS, `otool -L` and the SHA-256 of the player, the version and configuration line of the FFmpeg it links, that FFmpeg's DASH demuxer, the screen's lock state, the dates |
| `run*/streams.txt` | the list as it was run: every stream with its expected outcome |
| `run*/volume.txt` | the output volume before, during and after |
| `run*/run.txt` | the script's own output |
| `run*/search.txt` | the search of the output for this machine's paths and names |
| `run*/runs/<id>/` | one run of the list: `command.txt`, `player.log` (every line with the seconds since the process started), the player's reports `av.json` (frames, rates, A/V difference) and `net.json` (its requests), `snap*.png` (the player's own captures of its window, at three eighths of their size and in 256 colours; the full-size ones are not committed), `manifest.txt` (what the manifest held, fetched before the run; the manifest itself is not kept), `ffprobe.txt` where the list asks for it, and `outcome.txt` (the exit status and each check) |
| `build.txt` | how the build was configured, and that it was current at `33a66dc` |
| `ffprobe-bbc-300s.txt` | one more `ffprobe` on the BBC MPD, by hand, with a longer limit (below) |

Local paths appear as `<out>`, `<build>`, `<repo>`, `<ffmpeg>`, `<home>`,
`<deps>` and `<main tree>`.

## How the runs were made

- **The build** is the documented one: preset `macos-release`, Homebrew's
  `ffmpeg-full` 8.1.1 unchanged (`run*/environment.txt`: the player links
  `/opt/homebrew/opt/ffmpeg-full/lib/libavformat.62.dylib`, and that FFmpeg
  lists `D dash`). The first configure was stopped after 240 s in a clone of
  a dependency; the build is from a second configure that was given copies
  of the six fetched dependencies, each identical to the main working
  tree's checkout at the pinned commit (`build.txt`).
- **Driving**: the player's command-line options only. Every run gets
  `--qa-no-focus --window 1280x720 --ui-overlays D --ui-snapshot snap.png 30
  --net-report net.json <seconds>`; a run that plays adds `--speed-seq` with
  `snap@<t>` and, where the list has one, `seek:<s>@<t>`, `--qa-switch` for
  a video switch, and `--av-report av.json <seconds>`, after which the
  player quits. No key or mouse event was sent.
- **Time limits**: each run has one (`command.txt`), at which the script
  stops the player by its process id. Only `listed-bbc` reached its limit,
  in run 1 and in run 2, as the list expects.
- **Sound**: the output volume was 69 and not muted before each run of the
  script, 0 and muted during it, and 69 and not muted after it
  (`run*/volume.txt`).
- **The screen was locked** during all three (`run*/environment.txt`).
- **The user's files**: the player's `HOME` was a directory of the run's
  own, outside the repository and not committed.
- **Crashes**: a player that ends by a signal is looked up in the system's
  crash reports and the run made again, at most three attempts. No run of
  the record ended by a signal: 33 player processes, 23 of them on an MPD
  that reached a first frame, no crash (`run*/result.txt`).
- **`ffprobe` as the control**: for the three streams the player does not
  open and for the MPD with two Periods, the script runs the `ffprobe` of
  the same FFmpeg on the URL, to tell the player from FFmpeg's demuxer.

## Results

`run1/result.txt`: `FAIL: differs: segtimeline-switch, segbase-few-switch-seek`
(14 of 16 as expected). `run2/result.txt`: `PASS: every run behaved as
listed` (16 of 16). From `run*/table.txt` and `run*/runs/<id>/outcome.txt`:

| Run of the list | Expected | Run 1 | Run 2 |
|---|---|---|---|
| `hls-play` (HLS control) | plays | as expected: first frame at 35.1 s, 1296 frames in 25 s | as expected: 35.5 s, 1287 frames |
| `hls-seek-switch` | the seek to 60 s lands; the switch resumes at the playhead | as expected: seek 8042 ms, switch 8796 ms | as expected: 7926 ms, 8692 ms |
| `segtemplate-play` (SegmentTemplate with `@duration`) | plays | as expected: first frame at 20.2 s, 467 frames in 25 s, 8 "Buffering" indicators | as expected: 20.0 s, 454 frames, 9 |
| `segtemplate-seek-switch` | the seek lands; the switch resumes at the playhead | as expected: seek lands on PTS 60.080 after 2165 ms; switch 3740 ms | as expected: 2523 ms; 4271 ms |
| `segtimeline-play` (SegmentTimeline) | plays | as expected: first frame at 8.9 s, 499 frames, 2 "Buffering" | as expected: 8.9 s, 595 frames, 0 |
| `segtimeline-seek` | no frame after the seek to 60 s | as expected: none in the 20 s until the run ended | as expected: none in the 21 s |
| `segtimeline-switch` | a switch at 15 s ends after the new Representation is read again from PTS 5 s | **differs**: the open took 20235 ms and playback stalled (9 "Buffering"), so the switch was asked at PTS 1.958; first packet PTS 0.000, 11693 ms. The listed case, a switch asked after PTS 7, was not reached | as expected: asked at PTS 15.042, first packet PTS 5.000, 8532 ms |
| `segbase-few-play` (SegmentBase, 4 Representations) | plays | as expected: first frame at 13.1 s, 211 frames in 25 s, 12 "Buffering" | as expected: 5.2 s, 594 frames, 0 |
| `segbase-few-switch-seek` | a switch at 5 s reads the new Representation again from its start; the seek to 60 s lands | **differs**: the switch as expected (asked at PTS 4.542, first packet PTS 0.000, 4770 ms); the seek to 60 s showed no frame in the 11 s until the run ended, and the log has `seek to 60.000 failed: Operation not permitted` at the quit | as expected: first packet PTS 0.000, 2994 ms; the seek landed after 25 ms |
| `segbase-few-seek-far` | no frame after the seek to 300 s | as expected: none in the 30 s until the run ended | as expected: none in the 30 s |
| `segbase-many` (SegmentBase, 24 Representations) | does not open: the player gives up; `ffprobe` opens it | as expected: given up at 21.4 s; `ffprobe` exits 0 after 38.9 s with 24 streams | as expected: 21.3 s; 34.4 s |
| `multiperiod-play` (two Periods, 250 s and 344 s) | the second Period only | as expected: first frame PTS 250.083; `ffprobe` lists 4 streams, start 249.258667 | as expected: the same |
| `multiperiod-seek` | no frame after the seek to 60 s | as expected: none in the 13 s until the run ended | as expected: none in the 13 s |
| `live-play` (dynamic) | plays, with the date in seconds as its time | as expected: first frame PTS 1797914238.000, 555 frames in 25 s, 8 "Buffering" | as expected: PTS 1797915068.000, 535 frames, 7 |
| `listed-elephants` | the open fails with a 404, in `ffprobe` too | as expected: failed at 3.3 s; `ffprobe` exits 1 | as expected: 3.2 s |
| `listed-bbc` | still opening when the run is stopped; 404s, in `ffprobe` too | as expected: stopped at 150 s; 41 HTTP 404 lines | as expected: 38 lines |

`run3/result.txt`: `PASS` for its one run, `listed-bbc-long`: the BBC MPD
opened in the player, with the first frame 146.2 s after the start, and
played (767 frames in 25 s of a 50 fps stream, 6 "Buffering" indicators).

What the two differences of run 1 are:

- **`segtimeline-switch`, run 1.** The network was slow for that run: the
  open took 20235 ms where the other two opens of that MPD in run 1 took
  8456 and 12479 ms and those of run 2 between 8363 and 8502 ms, and the
  player showed its "Buffering" indicator 9 times. Fifteen seconds after the
  first frame the playhead was at PTS 1.958, so the run did not test what
  the list means. It says nothing for or against the expectation.
- **`segbase-few-switch-seek`, run 1.** The seek to 60 s landed after 25 ms
  in run 2 and showed no frame in run 1. So a seek to 60 s in that
  SegmentBase MPD does not always land; the list, written from one earlier
  look, expects that it does. The cause was not examined.

## What the runs show about each limit

- **A seek that shows no frame.** SegmentTimeline (to 60 s), two Periods
  (to 60 s) and SegmentBase (to 300 s; to 60 s in one run of two): the last
  frame stays, the bar jumps to the target and the player shows "Buffering"
  (`run2/runs/segtimeline-seek/snap_3.png`). With two Periods the player
  logs `no keyframe at or before 310.083` five times, reading from further
  back each time. Whether such a seek recovers after the 13 to 30 s each
  run went on is not shown.
- **A switch that reads the new Representation from the start.** With
  SegmentBase the new Representation's first packet has PTS 0.000 for a
  switch asked at PTS 5.042 or 4.542; with the SegmentTimeline MPD it has
  PTS 5.000 for a switch asked at PTS 15.042, and that switch took 8532 ms.
  With SegmentTemplate and `@duration` the first packet is PTS 66.080 for a
  switch asked at PTS 64.520 or 64.880.
- **The open that is given up.** With angel-one the player logs `Open
  stalled: No data from the server for 20 s` at 21.4 and 21.3 s. Its network
  report of the first 19 s has 10 and 13 media requests, each with status
  206, 0 bytes and no end (`run*/runs/segbase-many/net.json`), and
  `ffprobe` opens the same MPD in 38.9 and 34.4 s. So FFmpeg's open was
  going on when the player ended it.
- **One Period.** `ffprobe` lists the 4 streams of one Period with a start
  of 249.258667 s, for an MPD of 8 Representations in two Periods
  (`run*/runs/multiperiod-play/ffprobe.txt`, `manifest.txt`). In the player
  the first frame has PTS 250.083; the bar reads 00:07.875 of 09:53.175
  while the overlay's PTS is 00:04:17.958
  (`run2/runs/multiperiod-play/snap_2.png`); FFmpeg logs 4 HTTP 404 in the
  25 s.
- **Elephants Dream.** FFmpeg asks for the video at
  `…/ElephantsDream_en.vtt/ED_SD_480p_…_seg.mp4`, a path under the text
  AdaptationSet's file, and gets a 404
  (`run*/runs/listed-elephants/ffprobe.txt`); the open fails in the player
  the same way, and its launch screen says "Failed to open" with a "Check
  it" button (`snap.png`).
- **BBC testcard.** The MPD's SegmentTemplates have `$Number$` and no
  `@startNumber` (`manifest.txt`). For each Representation FFmpeg asks for
  segment `000000.m4s`, gets a 404, and goes on to `000001.m4s`
  (`ffprobe.txt`). In 60 s `ffprobe` got its 404 for 18 and 17 of the 42
  Representations; the player was still opening at 150 s, with 41 and 38
  HTTP 404 lines, no first frame, no failed open and no message in its log
  (the record has no picture of the window then).
  `ffprobe-bbc-300s.txt` is one more `ffprobe`, started by hand after the
  two runs with a limit of 300 s: it exits with status 0 after 145 s
  (12:56:48 to 12:59:13), with 42 HTTP 404 lines and 42 streams listed. So
  FFmpeg's open of this MPD does end, after one 404 for each
  Representation. Run 3 then gave the player 420 s: `avformat_open_input`
  took 141801 ms, the first frame came at 146.2 s, and the stream played.
  So the player does open this MPD; in runs 1 and 2 its 150 s were a few
  seconds short.
- **Live.** The first frame's PTS is the date in seconds (the MPD's
  `availabilityStartTime` is 1970-01-01), so the report's audio figures,
  which mix that clock with the video's, are unusable (`av.json`); the
  player showed "Buffering" 8 and 7 times in 25 s.
- **The requests.** In every DASH session that played, the network report
  has the MPD fetched four times, as `manifest`, `playback`, `thumbnails`
  and `scrub`, the last two starting at the same tenth of a millisecond, and
  every segment request under `other` (`net.json`, `by_initiator`).

## What this record does not show

- **That sound comes out.** The output was silenced and the screen locked.
  The logs show the audio device opened and the report an audio clock that
  moved, with the underruns counted.
- **Keys and the mouse.** The seek is `--speed-seq`'s and the switch
  `--qa-switch`'s; the seek bar, the menus and the keys were not used.
- **The crash at the start of a DASH session** that the look of 2026-12-21
  met. It did not happen in these runs, so the script's crash handling did
  not run here either.
- **Causes.** The record tells the player from FFmpeg's demuxer only where
  `ffprobe` was run: the three streams that do not open and the two
  Periods. Why a seek shows no frame, why a switch reads from the start,
  and why "Buffering" shows so often on some streams were not examined; the
  network was not measured apart from the player.
- **Repeatability** beyond two runs in one hour, and one for the BBC
  stream's long open.
- **The other views**: the inspector's tabs other than what `net.json`
  reports, thumbnails and the scrub preview, subtitles, the DASH
  conformance check, `mirage_vmaf` on an MPD.
- **The pictures in full**: the captures are reduced, and only a few were
  looked at; the checks rest on the logs and the reports.
- The script was tried on the same streams before it was committed; nothing
  of those runs is here.
