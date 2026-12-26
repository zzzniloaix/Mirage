# Mirage

This is an illusion don't feed her...

A C++20 video player built for video engineers. Supports local files and adaptive streams (HLS; DASH is experimental, see "DASH: what plays and what does not") with a live debug HUD, scrub-bar thumbnail preview, VMAF analysis, and network request inspection.

**Stack:** FFmpeg 8 · OpenGL 4.1 · GLFW 3 · miniaudio · Dear ImGui · libvmaf 3 · macOS

---

## Building

See `docs/BUILD.md`: the Homebrew packages, the presets and their commands, the unit tests, the versions the evaluation was measured with, and the build checks that verify those steps (`eval/build_check/`). The commands below use the `macos-debug` preset's build directory, `build/macos-debug/`.

The player is built for macOS only (`docs/DECISIONS.md` D-031). `mirage_vmaf`, the VMAF analyzer without a window, `mirage_hlscheck` and `mirage_dashcheck`, the HLS and DASH conformance checks without one, and the unit tests also build without the player and its dependencies (the `macos-headless` and `linux-release` presets). `docs/BUILD.md` has Linux instructions and `docker/README.md` a Linux image for the evaluation. The image has been built on GitHub's hosted runners only (`eval/linux_ci/README.md`); the instructions outside the image have not been run.

---

## Running

```bash
# Local file
./build/macos-debug/mirage /path/to/video.mp4

# HLS stream
./build/macos-debug/mirage https://example.com/stream.m3u8

# DASH stream: experimental. Homebrew's ffmpeg-full has FFmpeg's DASH
# demuxer and some MPDs play: see "DASH: what plays and what does not"
# below. The N inspector's Conformance tab checks an MPD by URL without
# playing it
./build/macos-debug/mirage https://example.com/manifest.mpd
./build/macos-debug/mirage https://example.com/manifest.json   # a static JSON MPD (DASH-IF draft v0.9-cr): told by its content, converted to XML in memory (docs/JSON_MPD.md, "The player")

# VMAF analysis (auto-start, writes .vmaf.json on completion)
./build/macos-debug/mirage /path/to/distorted.mp4 --vmaf /path/to/reference.mp4

# VMAF scores without the player: a pair, or an HLS ladder
./build/macos-debug/mirage_vmaf --help

# Does an HLS multivariant playlist declare what its media holds? (BANDWIDTH,
# CODECS, RESOLUTION, FRAME-RATE, VIDEO-RANGE, segment starts; exit status 1 on
# errors)
./build/macos-debug/mirage_hlscheck --json report.json https://example.com/master.m3u8

# Do its renditions line up? --align adds the alignment check: every playlist's
# segment timeline, discontinuities and dates against the first video
# playlist's, and the start timestamps in the segments against where the
# playlists put them, with a search for the two segments a jump lies between.
# --align-only runs that check and the break markers alone: no segment is read
# in full. --marker-tag NAME also matches a packager's own tag as a break marker
./build/macos-debug/mirage_hlscheck --align-only --marker-tag EXT-X-CUE-OUT https://example.com/master.m3u8

# Do an HLS multivariant playlist and a DASH MPD of one presentation describe
# the same media? Pairs every rendition with a Representation and names the
# segments one manifest lists and the other lacks; manifests only, no media
# segment is requested (exit status 1 on errors, 2 when not compared)
./build/macos-debug/mirage_crosscheck --json report.json https://example.com/master.m3u8 https://example.com/manifest.mpd

# The same for an MPEG-DASH MPD (@bandwidth with @minBufferTime, @codecs,
# @width/@height, @frameRate, colour, audio, @startWithSAP, the timeline,
# @segmentAlignment; exit status 1 on errors). For @bandwidth it gives two
# rates: below "needs" playout runs dry, at "safe" or above it never does
./build/macos-debug/mirage_dashcheck --json report.json https://example.com/manifest.mpd

# A JSON MPD (the DASH-IF draft "JSON Representation of DASH MPD", v0.9-cr
# only; docs/JSON_MPD.md): to-json writes an XML MPD as a JSON MPD, to-xml a
# JSON MPD as an XML MPD in the MPD schema's order, check tells whether an XML
# MPD and a JSON MPD describe the same presentation (--compare structure: are
# the same document, element by element; exit status 1 on differences, 2 when
# not compared), patch applies a JSON MPD patch to a JSON MPD by the draft's
# MPD Patch profile and writes the patched JSON MPD (a patch outside the
# profile, or with an operation that does not apply, is refused whole with
# the operation, its selector and the reason: exit status 1, nothing
# written). mirage_dashcheck and mirage_crosscheck read a JSON MPD too,
# converting it in memory
./build/macos-debug/mirage_mpdjson to-json -o manifest.json manifest.mpd
./build/macos-debug/mirage_mpdjson to-xml -o manifest.mpd manifest.json
./build/macos-debug/mirage_mpdjson check https://example.com/manifest.mpd https://example.com/manifest.json
./build/macos-debug/mirage_mpdjson check --compare both manifest.mpd manifest.json
./build/macos-debug/mirage_mpdjson patch -o patched.json manifest.json patch.json
```

Or drag-and-drop a file onto the launch screen.

The launch screen opens the `N` inspector too: press `N`, or click "Check a stream without playing it". Its Conformance tab checks an HLS multivariant playlist or a DASH MPD by URL or path with nothing playing, a DRM stream included. When a playlist fails to open, the error offers "Check it", which checks that playlist there. In a scripted run, `--ui-net "…,hls=<master>"` with no media argument checks it from the launch screen, and `--ui-snapshot` captures it once the check is done.

---

## DASH: what plays and what does not

DASH playback is experimental. The documented build links Homebrew's `ffmpeg-full`, whose libavformat has FFmpeg's DASH demuxer, and the player opens an MPD through it like any other input. `tests/dash_gui.sh` plays a list of public streams in the player's window (`tests/dash_gui_streams.txt`) and compares what happens with what the list expects. What follows is its record of 2026-12-22, with the one row that the record of 2026-12-23 changed, `plan/engineer_tools_runs/dash-playback-2026-12-22/` ("the record"): two runs of the list and a third of one stream, on other people's servers and the network of one hour. The record's README has the figures and what the record does not show. "Not verified" below means that the record does not tell the player from FFmpeg's demuxer there.

| MPD | In the player's window | Where the limit lies |
|---|---|---|
| Static, SegmentTemplate with `@duration` (Envivio) | Plays. A seek to 60 s lands; a video switch resumes at the playhead. | |
| Static, SegmentTemplate with a SegmentTimeline (DASH-IF test case 1c) | Plays. After a seek to 60 s no frame is shown, for the 20 to 21 s each run went on. A video switch asked at PTS 15.042 took 8532 ms: the new Representation was read again from PTS 5.000. | Not verified. For the seek, an earlier reading of FFmpeg's source pointed at `dash_seek` and the timeline's `r="-1"`; it was not tested. |
| Static, SegmentBase, 4 Representations (DASH-IF test case 2a) | Plays. A video switch reads the new Representation from PTS 0.000. A seek to 60 s landed in one run and showed no frame in the other; a seek to 300 s showed no frame, for the 30 s each run went on. | Not verified. |
| Static, SegmentBase, 24 Representations (Shaka's angel-one) | Plays, once an open of 34 to 35 s has ended (record of 2026-12-23). In the record of 2026-12-22 it did not open: the player gave the open up after 21 s, with "No data from the server for 20 s". | The length of the open is FFmpeg's demuxer's: `ffprobe` of the same FFmpeg opens the MPD in 33 to 39 s. The open given up was the player's, and was changed (`docs/DECISIONS.md` D-142). |
| Static, two Periods (DASH-IF test case 5a) | The second Period plays and the first is never shown: the first frame's PTS is 250.083, the first Period being 250 s long. After a seek to 60 s no frame is shown, for the 13 s each run went on. | FFmpeg's demuxer for the Period: `ffprobe` lists the 4 streams of one Period, of 8 Representations in two. The seek: not verified. |
| Dynamic (DASH-IF livesim2) | Plays, with the date in seconds as its time; the "Buffering" indicator showed 8 and 7 times in 25 s. No thumbnail strip and no scrub preview: neither is opened for a live MPD (D-142). | Not verified. |
| Elephants Dream (Akamai's caption test) | Does not open; the launch screen says "Failed to open" and offers "Check it". | FFmpeg's demuxer: it asks for the video at a path under the text AdaptationSet's file and gets a 404, in `ffprobe` too. |
| BBC testcard | Opens, but only after 146 s, and then plays. In the two runs that stopped it at 150 s it was still opening. | FFmpeg's demuxer: the MPD's `$Number$` templates have no `@startNumber`, and for each of the 42 Representations FFmpeg first asks for a segment 0 that the server does not have; `ffprobe` needs 145 s too. |

- **Sessions can differ.** In the first run of the list a slow connection kept one stream from getting far enough for its switch to be tested, and the SegmentBase seek to 60 s showed no frame; in the second, straight after, every stream behaved as listed.
- **A crash at the start of a DASH session** was met on 2026-12-21, in a look at these streams that is not committed: the player ended by SIGABRT in libxml2's cleanup, which FFmpeg's DASH demuxer runs after parsing an MPD, on the thumbnail thread, while the scrub thread was opening the same MPD. None of the record's 23 DASH sessions that reached a first frame crashed. In each of the 22 of the first two runs, the thumbnail and the scrub open of the MPD start at the same tenth of a millisecond. That these opens at the same moment are the cause is not verified. `tests/dash_gui.sh` tells this crash by its stack and runs the stream again.
- **Since 2026-12-22** (`docs/DECISIONS.md` D-142): the crash's cause was found in its reports, FFmpeg's DASH demuxer freeing libxml2's process-wide state after each parse of an MPD while another thread parses one, and every call that can parse an MPD now waits its turn (`src/DashGate.h`); the open watchdog now takes an answer from a URL of the demuxer's own requests as movement (`src/OpenStall.h`); and for a live MPD neither the thumbnail strip nor the scrub decoder is opened. The window check was run twice on 2026-12-23 (`plan/engineer_tools_runs/dash-open-window-2026-12-23/`): the stream of 24 Representations opened and played, none of the 34 player processes crashed, and every other row of the table was as before. A unit test that opens one MPD from eight threads ends the process by a signal in five runs of five when the lock is left out, and in none of five with it.
- **The inspector.** The network report lists a DASH session's segment requests under no initiator ("other"); only the four fetches of the MPD have one. The inspector's other tabs, thumbnails and the scrub preview, subtitles, and `mirage_vmaf` were not tried on an MPD. `mirage_dashcheck` and the Conformance tab's DASH MPD mode read the MPD and its segments themselves and do not depend on playback.

---

## Tests

`docs/BUILD.md`, step 4, runs the unit tests (`mirage_tests`, Catch2); `eval/README.md` has the evaluation scripts' tests and `eval/run_all.sh`, which reruns every committed measurement.

---

## Controls

### Playback

| Key / Action | Effect |
|---|---|
| `Space` | Play / Pause |
| `→` / `←` | Seek +10 s / −10 s |
| `↑` / `↓` | Seek +60 s / −60 s |
| `[` / `]` | Speed presets (0.25× → 4.0×) |
| `.` | Step forward to next keyframe (auto-pauses) |
| `,` | Step backward to previous keyframe (auto-pauses) |
| `Q` / `Esc` | Quit |

### Scrub bar

Drag the seek bar at the bottom of the window. A thumbnail strip appears showing keyframes. The highlighted thumbnail tracks the frame actually decoded at the current position. Audio is muted during drag and resumes 300 ms after release.

The time next to the bar counts from the video's first frame on every input, MPEG-TS and HLS included: the first frame reads 00:00.000 and is frame 0. The duration after it, like the bar, runs from there to the media's end, so it can be a little shorter than ffprobe's when the audio starts first. Click it to cycle through time / frames / remaining / PTS; PTS is the frame's absolute PTS in seconds, as ffprobe and the logs give it. The HUD, the frame inspector's PTS row, `B` and the Alignment tab show absolute PTS.

### Debug overlays

| Key | Panel |
|---|---|
| `D` | Debug HUD — PTS, frame count, A/V diff (ms), decode time |
| `I` | Stream inspector — codec, resolution, fps, pixel format, color space as the stream declares it at open, audio format, the video decoder and its decode errors |
| `G` | A/V drift graph — 10-second rolling history, ±100 ms range |
| `T` | Track switcher — click to change audio or video track |
| `W` | Waveform strip — full-width peak display of both channels, the last second of output |
| `N` | Network log + manifest tag inspector + timeline tick strip; Alignment (renditions line up) and Conformance (each EXT-X-STREAM-INF against its media, and the break markers of every rendition; in its DASH MPD mode, each Representation of an MPD given by URL) tabs. On the launch screen too, with nothing playing |
| `V` | VMAF panel — per-variant scores + per-frame graph |
| `P` | Frame inspector — the frame on screen: type, timestamps, colour tags and the interpretation the renderer follows, HDR10 / HDR10+ / Dolby Vision metadata, side data, encoder settings |
| `S` / `⇧S` | Scopes — luma waveform, R′G′B′ parade, vectorscope, histogram from the frame's code values; `⇧S` picks the next |
| `X` | Pixel probe — Y′CbCr codes, R′G′B′ and PQ/HLG nits under the mouse |
| `B` | Frame sizes / GOP — a bar per frame coloured I/P/B, keyframes, rolling bitrate, whole-stream overview; click to seek |
| `L` | Loudness — EBU R128 momentary / short-term / integrated, LRA, true peak against a delivery target; per-channel meters |
| `H` | Key bindings help overlay |

The `P`, `S`, `X`, `B` and `L` panels, the `N` inspector's Conformance tab and `mirage_dashcheck` are proofs of concept: `plan/engineer_tools_status.md` says what each checks and what is left.

### VMAF analysis (Analyze menu)

- **Single file** — pick a reference file via the file picker; the currently open file is the distorted source.
- **Manifest variants** — compares all HLS variants against the highest-bandwidth one as reference.
- Results appear in the VMAF ImGui window (V key). Export to JSON via the button or `--vmaf` CLI flag.

---

## Event timeline

`mirage_vmaf timeline` builds the event timeline of a ladder report that `mirage_vmaf --ladder` wrote and writes it as a timeline document: a JSON file of its own beside the report, which it names by two hashes and whose scores it doesn't copy. It reads each scored media playlist again, and each scored input once more without decoding, and places every event at a reference frame, under one of six sources: `vmaf`, `network`, `playlist`, `scte35`, `player`, `decoder`. With `--window` and `--min-points`, which have no default, it detects the drops of each pair's curve and writes, for each drop, an attribution: the events that meet its frames. `docs/TIMELINE_FORMAT.md` gives the document's layout key by key and its event vocabulary, `docs/schema/mirage-timeline-1.schema.json` is its JSON Schema, and `mirage_vmaf timeline --help` lists every option. `mirage_vmaf attribute` answers which events of a document meet an interval or a drop, without reading media.

```bash
# A ladder report, then its timeline document with drop detection, at the
# values eval/timeline/run_all.sh pins for the tests' ladders (--threshold's
# default is 6; W and N count points of a curve)
./build/macos-debug/mirage_vmaf --ladder https://example.com/master.m3u8 --out ladder.json
./build/macos-debug/mirage_vmaf timeline --report ladder.json --out timeline.json --threshold 6 --window 50 --min-points 12

# With a scripted session: plan.json lists its spans in play order, each a
# multivariant playlist entry with the first and last segment it plays; the
# session's files are then fetched one at a time and each request is timed
# (--fetch on, the default with --session)
./build/macos-debug/mirage_vmaf timeline --report ladder.json --out timeline.json --session plan.json --window 50 --min-points 12
```

In the player, `--timeline <timeline.json>` loads a document and opens the timeline panel, and `E` hides and shows it. The panel is docked above the seek bar and the controls. It draws one VMAF curve per scored variant and one for a session, the document's detected drops shaded, one lane of events per source, and a playhead at the frame on screen; opened inside an ad that repeats the main content's timestamps, it draws no playhead, and a line says why. A pick on a curve shows a card: the attribution of the drop the picked frame lies in, or else the events that meet its segment, in the lines `mirage_vmaf attribute` prints for the same query. The player then seeks to the picked frame where a seek shows it; where none does, as inside an ad whose timestamps restart, the card says that the frame isn't reachable by a seek and offers the start of a segment instead. (`eval/timeline/ui-qa-2026-11-16/` and `eval/timeline/ui-qa-2026-11-23/`: scripted runs of the panel on the tests' synthetic ladders, with the runs' panel reports and snapshots, [this one](eval/timeline/ui-qa-2026-11-16/snapshots/session-run1.png) among them. Every panel report of a run made from a multivariant playlist gives the document as matched to it by its SHA-256. The runs script their picks with `--ui-timeline` and inject no mouse input over the panel: the first record's "Not checked here" lists what is left to a person.)

The timeline is made offline, not recorded from a playing session. Its scores are the ladder report's, each variant scored once over its full length, and Mirage has no ABR: a session is a scripted plan of segment ranges, whose spans and switches are planned, not observed, and its requests are those of a fetch that `mirage_vmaf timeline` makes after scoring, the only events with a wall clock. The player's own session log is not part of it (`docs/PHASE3_STATUS.md`: not in Phase 3), and the panel fetches nothing: it reads a timeline document and the ladder report it names (`docs/DECISIONS.md` D-068, D-073, D-104, D-105, D-114; `docs/plans/timeline-ui.md`).

---

## Project structure

```
Mirage/
├── src/                   — the player and its VMAF analyzer; among the files:
│   ├── main.cpp           — render loop, A/V sync, scrub state machine
│   ├── Demuxer.cpp/h      — avformat: open, seek, track switching
│   ├── Decoder.cpp/h      — avcodec video decode loop
│   ├── AudioDecoder.cpp/h — audio decode + SwrContext + atempo filter
│   ├── AudioPlayer.cpp/h  — miniaudio ring buffer, audio clock, volume/mute
│   ├── VideoRenderer.cpp/h— YUV→RGB24 via sws + OpenGL 4.1 texture
│   ├── ScrubBar.cpp/h     — OpenGL scrub bar overlay
│   ├── ThumbnailStrip.cpp/h — async keyframe thumbnail decoder + GL strip
│   ├── ScrubDecoder.cpp/h — dedicated single-frame decoder for scrub preview
│   ├── PlayerUI.cpp/h     — Dear ImGui menu bar + auto-hiding control bar
│   ├── DebugHUD.cpp/h     — all debug overlay panels
│   ├── Clock.h            — MasterClock, wall-time extrapolation
│   ├── Sync.cpp/h         — FFplay-style A/V sync compute
│   ├── NetworkLogger.cpp/h— av_log hook, HTTP request classification
│   ├── ManifestParser.cpp/h — HLS/DASH manifest text parsing
│   ├── VMAFAnalyzer.cpp/h — background VMAF analysis via libvmaf 3 C API
│   ├── VMAF*.cpp/h        — the analyzer's frame pairing, color conversion, pooling,
│   │                        ladder scoring, and mirage_vmaf's command line and report
│   ├── Timeline*.cpp/h    — the event timeline: its model, its build from a ladder report, the
│   │                        timeline document, mirage_vmaf's timeline and attribute
│   │                        subcommands, and the player's timeline panel (E)
│   ├── Queue.h            — thread-safe bounded queue (C++20)
│   └── Logger.h           — std::format logger
├── tools/mirage_vmaf.cpp  — mirage_vmaf, the VMAF analyzer without a window
├── tools/mirage_hlscheck.cpp — mirage_hlscheck, the HLS conformance check without a window
├── tools/mirage_dashcheck.cpp — mirage_dashcheck, the DASH conformance check (src/Dash*)
├── tools/mirage_crosscheck.cpp — mirage_crosscheck, an HLS multivariant playlist against a DASH MPD (src/CrossManifest.*)
├── tools/mirage_mpdjson.cpp — mirage_mpdjson, a JSON MPD to XML, an XML MPD to JSON, one against the other, and a JSON MPD patch applied (src/DashJson*, src/DashXml*, src/JsonDoc.*, src/MpdJsonCli.*)
├── tools/gen_dash_json_table.py — makes src/DashJsonModelTable.inc from the MPD XSD of the draft's tag (docs/JSON_MPD.md)
├── tests/                 — mirage_tests (Catch2), the HW-vs-SW snapshot check, and
│                            mpd_parse_bench, the harness of eval/json-mpd/run_parse.py
├── third_party/glad/      — the OpenGL 4.1 core loader glad generated
├── docs/                  — the build, the decision log, the Phase 1 status; the timeline
│                            document's layout (TIMELINE_FORMAT.md) and JSON Schema (schema/)
├── eval/                  — the evaluation's scripts and committed measurements
├── docker/                — a Linux image for eval/run_all.sh (built on GitHub's runners only)
├── plan/                  — original implementation plan (reference only)
├── CMakeLists.txt
├── CMakePresets.json      — macos-debug / macos-release / macos-headless / linux-release
└── CLAUDE.md              — AI assistant instructions
```

---

## Thread model

```
main thread       — GLFW events, render loop, frame upload, all seek/scrub logic
demux jthread     — av_read_frame → videoq / audioq
video jthread     — videoq → Decoder → frameq
audio jthread     — audioq → AudioDecoder → AudioPlayer ring buffer
miniaudio thread  — AudioPlayer::fill_buffer() callback (CoreAudio)
ThumbnailStrip    — own jthread + own AVFormatContext (keyframe decode)
ScrubDecoder      — own jthread + own AVFormatContext (scrub preview decode)
```

All threads shut down via `std::stop_token`. Queues unblock `pop()` on `shutdown()`.

---

## Common issues

**`pkg-config` can't find FFmpeg**

The build uses Homebrew's `ffmpeg-full`, which Homebrew doesn't link into its prefix: the presets put its pkg-config directory, `/opt/homebrew/opt/ffmpeg-full/lib/pkgconfig`, first on `PKG_CONFIG_PATH`. Configure with a preset, or put that directory on `PKG_CONFIG_PATH` yourself (`docs/BUILD.md`, step 1).

**`vmaf_model_load failed`**

The analyzer loads libvmaf's built-in models by their version, `vmaf_v0.6.1` by default, and fails when the linked libvmaf has no such built-in model. `mirage_vmaf --model-file <model.json>` loads a model file instead; Homebrew's libvmaf keeps its model files in `/opt/homebrew/opt/libvmaf/share/libvmaf/model`.

**clangd shows "file not found" for FFmpeg / miniaudio headers**

This is a compile_commands.json / pkg-config path issue in the IDE — the build itself works correctly. Safe to ignore. The project compiles cleanly with `cmake --build`.

**Window appears but video is black / no audio**

Check that FFmpeg was built with the correct codec support:
```bash
ffprobe /path/to/video.mp4   # should show stream info without errors
```

---

## Development workflow

```bash
# Edit source files, then:
cmake --build --preset macos-debug

# Run with a test file:
./build/macos-debug/mirage ~/Movies/test.mp4

# Run the unit tests (docs/BUILD.md, step 4):
perl -e 'alarm 900; exec @ARGV' build/macos-debug/mirage_tests '~[audio]'
```

CLion: open the folder, select the `macos-debug` CMake preset, build target `mirage`.

---

## License

Mirage is licensed under the GNU General Public License, version 3 or (at your option) any later version: `GPL-3.0-or-later` (`docs/DECISIONS.md` D-008). The license text is in [`LICENSE`](LICENSE). The libraries Mirage uses keep their own licenses; item 9 of `docs/VMAF_GAP_REPORT.md` lists them.
