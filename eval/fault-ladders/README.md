# eval/fault-ladders/

HLS ladders encoded from openly licensed clips, each with one fault at a known place, scored against their top rung and against a lossless mezzanine: what the timeline's detection finds of the fault, and what the listing of events says about it (D-133 (b) and (c)). The scripts and their committed outputs; the media are not committed.

## The ladders

`make_ladder.py` encodes a ladder with an ad break from two clips and writes its ground truth, `layout.json`: every rung's segments with their frames on the program's frame axis, the fault and the frames it covers, the parameters and the programs' versions. Its header says how the ladder is made. `make_all.sh` runs it for the four ladders of `ladders-2026-12-07/` (`make_all.txt` has the commands):

- **The program**: the first 5 minutes of Big Buck Bunny, with 32 s of the Sintel trailer as an ad after the first 2 minutes (7968 frames at 24 fps, the ad at frames 2880 to 3647); `sources/sources.txt` says where the clips come from and gives their SHA-256.
- **The rungs**: 1920x1080 at 6000 kb/s, 1280x720 at 3000 kb/s, 960x540 at 2000 kb/s, 640x360 at 730 kb/s, 416x234 at 145 kb/s, libx264 at its preset `medium`, one closed GOP of 96 frames per 4 s MPEG-TS segment, video only, scaled with `lanczos`; `EXT-X-DISCONTINUITY` with `EXT-X-CUE-OUT` and `EXT-X-CUE-IN` at the two splices, and timestamps that go on through them.
- **The mezzanine**, made once, with `none`: the program at 1920x1080, lossless (x264 at QP 0).
- **The faults**, each on the 540p rung: `starved`, main segment 50 encoded at QP 46; `adlow`, the ad encoded at a tenth of the rung's bit rate; `packetloss`, 20 transport packets cut out of main segment 60 halfway into the file (the bytes cut are kept, `packetloss/v540/main_060.ts.cut`); and `none`, no fault, which also serves the scripted session below.

Per ladder the directory has `layout.json`, `cmd.txt` (every ffmpeg and ffprobe command with its exit status), `master.m3u8` and each rung's `out.m3u8`.

## The runs

`run_modes.sh` scores a ladder in both reference modes, builds each timeline with detection and asks for its drops (`run_modes.txt`: `mirage_vmaf` built from `3ef0a5d`, its SHA-256, every step's exit status). Each `run-top/` and `run-mezz/` has `report.json`, `timeline.json`, `drops.json` and `drops.txt`, compressed with xz, and the logs. To run a script of this directory on them again, decompress them first (`xz -dk`).

`check_faults.py` compares the drops of `drops.json` with the fault's frames (`check_faults.tsv`), at T 6, W 50, N 12. "Found" says that a drop has a frame of the fault and no more: the sweep below has the control, what the detector marks at the same frames without the fault:

| Ladder | Mode | Fault's frames | Found | The drop with the largest magnitude that meets it | Magnitude | Other drops, that curve / the others |
|---|---|---|---|---|---|---|
| `starved` | top | 5568 to 5663 | yes | 5577 to 5676 | 47.818 | 28 / 52 |
| `starved` | mezz | 5568 to 5663 | yes | 5577 to 5677 | 48.333 | 28 / 55 |
| `adlow` | top | 2880 to 3647 | yes | 3319 to 3410 | 89.727 | 25 / 54 |
| `adlow` | mezz | 2880 to 3647 | yes | 3319 to 3410 | 90.030 | 26 / 54 |
| `packetloss` | top | 6528 to 6623 | yes | 6577 to 6614 | 82.371 | 26 / 55 |
| `packetloss` | mezz | 6528 to 6623 | yes | 6577 to 6614 | 82.302 | 27 / 53 |

`sweep.py` asks each timeline again for the drops other thresholds find, without scoring anything again (`sweep/sweep.tsv`, `sweep/sweep.json`). `sweep.json` also lists the drops on the fault rung's curve themselves, frame by frame, for each ladder, mode and T. For `none`, the drops on every curve and the frames they cover; for a fault ladder, on the 540p rung's curve: whether a drop has a frame of the fault, how many of the fault's frames lie in such drops, how many of the same frames lie in drops on `none`, the ladder without a fault, in the same mode at the same T, as a control, and how many other drops that curve has:

| Ladder | Mode | T 6 | T 8 | T 10 | T 12 | T 15 | T 20 | T 25 | T 30 |
|---|---|---|---|---|---|---|---|---|---|
| `none`, drops on every curve | top | 75 | 67 | 46 | 39 | 26 | 21 | 17 | 10 |
| `none`, drops on every curve | mezz | 84 | 70 | 48 | 35 | 26 | 22 | 17 | 10 |
| `none`, frames in drops by rung, of 7968 | top | 720p 750, 540p 1256, 360p 6910, 234p 7874 | 720p 210, 540p 553, 360p 5103, 234p 7871 | 720p 23, 540p 255, 360p 4013, 234p 7868 | 540p 172, 360p 1476, 234p 7863 | 540p 19, 360p 544, 234p 7849 | 360p 210, 234p 6844 | 360p 75, 234p 6514 | 234p 759 |
| `none`, frames in drops by rung, of 7968 | mezz | 720p 759, 540p 1303, 360p 6843, 234p 7874 | 720p 372, 540p 564, 360p 5272, 234p 7871 | 720p 23, 540p 255, 360p 3482, 234p 7868 | 540p 153, 360p 1091, 234p 7864 | 540p 15, 360p 606, 234p 7837 | 360p 214, 234p 6800 | 360p 75, 234p 6482 | 234p 760 |
| `starved`, the fault rung | top | found, 87 of 96, 0 without the fault; 28 other | found, 83 of 96, 0 without the fault; 13 other | found, 80 of 96, 0 without the fault; 8 other | found, 77 of 96, 0 without the fault; 7 other | found, 63 of 96, 0 without the fault; 1 other | found, 63 of 96, 0 without the fault; 0 other | found, 62 of 96, 0 without the fault; 0 other | found, 57 of 96, 0 without the fault; 0 other |
| `starved`, the fault rung | mezz | found, 87 of 96, 0 without the fault; 28 other | found, 84 of 96, 0 without the fault; 15 other | found, 81 of 96, 0 without the fault; 8 other | found, 78 of 96, 0 without the fault; 5 other | found, 75 of 96, 0 without the fault; 1 other | found, 63 of 96, 0 without the fault; 0 other | found, 62 of 96, 0 without the fault; 0 other | missed, 0 of 96, 0 without the fault; 0 other |
| `adlow`, the fault rung | top | found, 710 of 768, 412 without the fault; 25 other | found, 706 of 768, 40 without the fault; 12 other | found, 701 of 768, 14 without the fault; 6 other | found, 696 of 768, 0 without the fault; 7 other | found, 682 of 768, 0 without the fault; 2 other | found, 616 of 768, 0 without the fault; 0 other | found, 575 of 768, 0 without the fault; 0 other | found, 336 of 768, 0 without the fault; 0 other |
| `adlow`, the fault rung | mezz | found, 710 of 768, 464 without the fault; 26 other | found, 706 of 768, 91 without the fault; 12 other | found, 702 of 768, 15 without the fault; 6 other | found, 699 of 768, 0 without the fault; 7 other | found, 683 of 768, 0 without the fault; 2 other | found, 617 of 768, 0 without the fault; 0 other | found, 581 of 768, 0 without the fault; 0 other | found, 338 of 768, 0 without the fault; 0 other |
| `packetloss`, the fault rung | top | found, 38 of 96, 38 without the fault; 26 other | found, 37 of 96, 35 without the fault; 12 other | found, 35 of 96, 0 without the fault; 7 other | found, 35 of 96, 0 without the fault; 7 other | found, 35 of 96, 0 without the fault; 1 other | found, 35 of 96, 0 without the fault; 0 other | found, 35 of 96, 0 without the fault; 0 other | found, 35 of 96, 0 without the fault; 0 other |
| `packetloss`, the fault rung | mezz | found, 38 of 96, 38 without the fault; 27 other | found, 37 of 96, 34 without the fault; 15 other | found, 35 of 96, 0 without the fault; 7 other | found, 35 of 96, 0 without the fault; 6 other | found, 35 of 96, 0 without the fault; 1 other | found, 35 of 96, 0 without the fault; 0 other | found, 35 of 96, 0 without the fault; 0 other | found, 35 of 96, 0 without the fault; 0 other |

At T 6 the control is clean for `starved` alone. Inside the ad, and at the frames that the cut packets damage, 6577 to 6611, the detector marks drops with no fault at all: `none` has 412 of the ad's 768 frames in drops (464 against the mezzanine) and a drop over the same frames 6577 to 6614 as the drop of `packetloss`. What the fault adds at T 6 is depth, the drops' `drop_magnitude` in VMAF points:

| Ladder | Mode | Deepest drop with a frame of the fault | The same on `none` |
|---|---|---|---|
| `starved` | top | 47.818 | no drop |
| `starved` | mezz | 48.333 | no drop |
| `adlow` | top | 89.727 | 16.816 |
| `adlow` | mezz | 90.030 | 20.241 |
| `packetloss` | top | 82.371 | 13.123 |
| `packetloss` | mezz | 82.302 | 13.677 |

From T 12 `none` has no drop at any fault's frames in either mode; at T 20 its 540p rung has no drop at all and each fault ladder's 540p rung has only the fault's. On the two lowest rungs of `none` the drops cover most of the program at T 6, 6910 and 7874 of 7968 frames against the top rung: the baseline is the median of the last W scores that were not low, so a rung that settles below the level of its first frames stays low.

`fault_events.py` counts the events the answers list for the drops that have a frame of the fault, without margins and with 0.5 s on either side (`fault-events/fault_events.tsv`):

| Ladder | Mode | Margin | Drops with a frame of the fault | Events listed, each once |
|---|---|---|---|---|
| `starved` | top | 0 s | 1 | decoder/keyframe 2, playlist/segment 4 |
| `starved` | top | 0.5 s | 1 | decoder/keyframe 4, playlist/segment 6 |
| `starved` | mezz | 0 s | 1 | decoder/keyframe 1, playlist/segment 2 |
| `starved` | mezz | 0.5 s | 1 | decoder/keyframe 2, playlist/segment 3 |
| `adlow` | top | 0 s | 7 | decoder/keyframe 16, playlist/discontinuity 4, playlist/segment 18, scte35/ad_break 2, scte35/cue_in 2, scte35/cue_out 2 |
| `adlow` | top | 0.5 s | 7 | decoder/keyframe 18, playlist/discontinuity 4, playlist/segment 20, scte35/ad_break 2, scte35/cue_in 2, scte35/cue_out 2 |
| `adlow` | mezz | 0 s | 7 | decoder/keyframe 11, playlist/discontinuity 2, playlist/segment 9, scte35/ad_break 1, scte35/cue_in 1, scte35/cue_out 1 |
| `adlow` | mezz | 0.5 s | 7 | decoder/keyframe 12, playlist/discontinuity 2, playlist/segment 10, scte35/ad_break 1, scte35/cue_in 1, scte35/cue_out 1 |
| `packetloss` | top | 0 s | 1 | playlist/segment 2 |
| `packetloss` | top | 0.5 s | 1 | decoder/corrupt_packet 1, decoder/keyframe 2, playlist/segment 4 |
| `packetloss` | mezz | 0 s | 1 | playlist/segment 1 |
| `packetloss` | mezz | 0.5 s | 1 | decoder/corrupt_packet 1, decoder/keyframe 1, playlist/segment 2 |

In top-rung mode an event of the playlists is listed for the reference's playlist and for the rung's, in mezzanine mode for the rung's alone: the mezzanine is one file.

## The edges of two faults: ladders-2026-12-07/edge-frames/

`edge_frames.py` lists the pictures of three segments of the 540p rung with ffprobe, each with its size and its place in the file (`edge-frames/frames.tsv`, `summary.txt`, the commands in `cmd.txt`), to say why two drops lie where they do. It reads the ladders' media, which are not committed.

- **The drop of `starved` begins 9 frames after the segment does and ends 13 frames after it.** The segment's frames were given a quantizer in the middle of an encode at a bit rate, and the encoder reaches that quantizer and leaves it over several pictures. The key frame that opens the segment has the size it has on `none` (114433 bytes against 114463), and the sixth picture is the first with less than half its size there. The key frame that opens the next segment has 8.1% of its size on `none` (10015 bytes against 123038), and the pictures after it take about a dozen frames to grow back. So the frames the layout gives the fault are those the quantizer was asked for, and the pictures it starved lie a few frames later.
- **The drop of `packetloss` and the drop of `none` over the same frames both begin at frame 6577.** The 20 packets were cut at the middle of the segment's file, and their first byte lies in the picture of frame 6577, the segment's largest picture that is not a key frame: 186669 bytes of the file's 1172368 (186916 on `none`). The rungs have key frames at segment starts alone (`scenecut=0`), and a picture of that size inside a segment is what a change of scene costs. On `none` the scores fall there by 13.1 points for 38 frames; on `packetloss` the pictures from there on are damaged.
- **The packet flagged as corrupt is the one stored before the damaged picture.** The timeline of `packetloss` has its `corrupt_packet` event at reference frame 6572 (`packetloss/run-top/timeline.json.xz`). The picture of frame 6572, 395 bytes, is stored in the file just before the picture of frame 6577 and loses no byte to the cut (`edge-frames/summary.txt`): the packet on which the reader gets the demultiplexer's flag is the one before the damaged picture, not the damaged one. So the event lies five frames before the first damaged picture, outside the drop, and is listed with it when the interval is widened by 0.5 s (`fault-events/`).

## Apple's tools on the same ladders: ladders-2026-12-07/validator/

`eval/public-survey/validator/msv.py` ran `mediastreamvalidator` and then `hlsreport` on the four ladders' master playlists, served from this machine (`validator/list.tsv`, `index.tsv`; `run.txt` has the tools' version, 1.24.5, and their SHA-256), and `msv_extract.py` wrote the tables of `validator/extract/`. The validator processed all 83 segments of every playlist of every ladder. `validator_diff.py` sets what the tools say about each fault ladder against what they say about `none` (`validator/diff.txt`, `diff.json`).

They say the same about all four: 6 messages of the validator, each that a playlist's MIME type, as this machine's server sent it, is not a legal one, and 15 issues of `hlsreport`, none of them about a segment's pictures. No fault adds, removes or changes a message or an issue. The rates the validator measured are in `diff.txt`: on `adlow` the 540p playlist's mean is 1810254 b/s where `none` has 1973306, and each ladder's measured peaks equal the `BANDWIDTH` its master playlist declares, which `make_ladder.py` computes from that ladder's own segments. The files the tools wrote are not committed (P-101).

### With the declared values of the ladder without a fault: ladders-2026-12-07/validator-declared/

Each ladder's master playlist declares the bit rates of that ladder's own segments, so in the run above no rule that sets a declared value against a measured one had anything to find. `validator-declared/` is the same run, on 2026-12-10, with one change: each fault ladder is given the master playlist of `none`, byte for byte, as `master_as_none.m3u8` beside its own (`list.tsv`), as a packager would have written it for the ladder as it was meant to be.

The tools say the same again: 6 messages and 15 issues on each ladder, and `extract/messages.tsv`, `issues.tsv`, `issue_details.tsv` and `summary.txt` are, byte for byte, those of `validator/extract/`. `extract/variants.tsv` has what is now declared and what the validator measured: on `adlow` the 540p playlist's mean is 8.3% below the declared `AVERAGE-BANDWIDTH` and its peak 1.5% above `BANDWIDTH`; the largest peak above its `BANDWIDTH` is 2.2%, on `packetloss`'s 1080p playlist, a rung without a fault, since each ladder was encoded apart. The validator again processed all 83 segments of every playlist.

### With release 2.0.284 of the tools: ladders-2026-12-07/validator-2.0.284/

The two runs above used release 1.24.5 of the tools. On 2026-12-10 both were made again with release 2.0.284 (`eval/public-survey/validator/release-2.0.284/tools.txt`), each twice, since the validator of that release writes a data file that `hlsreport` does not read unless it is told to write the earlier one. `own-compatible/` and `declared-compatible/` are the lists of `validator/` and `validator-declared/` run with `--compatible-output=full` and then `hlsreport`; `own-v3/` and `declared-v3/` are the same lists run with the validator alone and its own data format, which `eval/public-survey/validator/msv3_extract.py` reads. Each has `list.tsv`, `index.tsv`, `run.txt`, `extract/`, `diff.txt` and `diff.json`.

The answer is the same in all four: the tools say of each fault ladder what they say of `none`. That is 8 messages of the validator on each ladder in either format and 20 issues of `hlsreport`; no fault adds, removes or changes one, also with the master playlist of `none`. The validator again processed all 83 segments of every playlist, and it measured the peaks and means that release 1.24.5 measured. `versions.txt`, from `eval/public-survey/validator/versions_diff.py`, sets the two releases' pages on the four ladders side by side: 15 issues with 1.24.5, 20 with 2.0.284, 12 titles on both. Three of the 20 are about renditions, of which the master playlists declare none: in the compatible data file release 2.0.284 lists an audio and a closed-caption rendition of its own (the lines of `extract/variants.tsv` without a URL), and `hlsreport` checks them.

## The scripted session

`run_session.sh` serves `none` with `eval/timeline/slow_server.py`, which holds the head of one response, `v540/main_040.ts`, for 2.3 s, and has `mirage_vmaf timeline` play a plan over it and time each request (`none/session/`: `plan.json`, `timeline.json.xz`, `server.log`, `timeline.log`). The scores of a session do not depend on how long a request took, and no drop marks the held segment. `interval.txt` and `interval.json` are the answer of `mirage_vmaf attribute --frames` for the held segment's frames on the session's curve: it lists the request with its time from request to last byte.

## Running it again

From this directory, with ffmpeg and ffprobe on the PATH, the two clips in `src-bbb/` and `src/` (see `sources/sources.txt`), `mirage_vmaf` built (`docs/BUILD.md`):

```
sh make_all.sh <ladders dir>
for n in none starved adlow packetloss; do sh run_modes.sh <mirage_vmaf> <ladders dir>/$n 6 50 12; done
python3 -I check_faults.py <ladders dir>/starved <ladders dir>/adlow <ladders dir>/packetloss --tsv <file>
python3 -I sweep.py <mirage_vmaf> <ladders dir>/none <ladders dir>/starved <ladders dir>/adlow <ladders dir>/packetloss --out <dir>
python3 -I fault_events.py <mirage_vmaf> <ladders dir>/starved <ladders dir>/adlow <ladders dir>/packetloss --out <dir>
sh run_session.sh <mirage_vmaf> ../timeline/slow_server.py <ladders dir>/none v540/main_040.ts 2.3
```

The fault ladders take their mezzanine from `none` (a link `mezzanine.mkv` in each). An encode made again is not the same bytes: the rungs' measured `BANDWIDTH` differs between the four ladders of this record, which were encoded one after the other from the same clips with the same settings.
