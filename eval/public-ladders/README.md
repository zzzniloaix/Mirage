# eval/public-ladders/

Public HLS ladders scored against their top rung with `mirage_vmaf --ladder`, their timelines and the drops detection finds on them; and the measurements behind the scorer's time origin (D-133 (a)). The scripts and their committed outputs.

## Which ladders

`pick_ladders.py` lists the HLS manifests of the survey's scans (`eval/public-survey/`) that have more than one video size, and says which of them the scorer and the timeline take: MPEG-TS segments alone, no key and no encryption in the checker's report and, with `--fetch`, a first video playlist that has `EXT-X-ENDLIST` and no `EXT-X-KEY`. `candidates-2026-12-07.tsv` is its table over the six scans, with the playlists fetched on 2026-12-07: 58 manifests, of which the scorer takes 19.

`selection.tsv` says which of the 19 are scored and counted, 13, and why the other 6 are not:

- **Three are copies of another ladder.** `h034` names the four video playlists of `h024` and a copy of each. `h133` and `h344` have the variants of `h136` and of `h131` on another host, attribute for attribute, and the frames looked at are the same bytes.
- **In three, each rung shows its own name**, so that a score between two rungs measures the label. `h131` and `h338` are Apple's Bip Bop test pattern in its 16x9 and 4x3 forms, whose title line names the rung (GEAR 5 on the top rung of `h131`, GEAR 1 on its bottom one). `h033` is a black card with the rung's name, 540p, 720p or 1080p, and nothing else.

`h131`, `h338` and the three copies were never scored. `h033` was, on 2026-12-04 and again on 2026-12-07, before its pictures were looked at: its two pairs' means are 0.98 and 1.13. Its run is kept in `run-2026-12-07/h033/` and is not in the totals. One frame of the top and of the bottom rung of every ladder scored was looked at on 2026-12-07; `h028` (a time code on black), `h037` and `h136` (the Bip Bop pattern in forms whose rungs show the same picture) are synthetic and are counted.

**Two of the 13 are LCEVC streams**: `h152` and `h153`, "Tears of Steel LCEVC H264" and "eSports LCEVC H264" in Shaka Player's list. Their playlists declare the size of the enhanced picture, 1920x800 and 1920x1080 on the top rung, and the reports of these runs give the decoded size as 960x400 and 960x540 (`ref` and `dis` of each pair): FFmpeg, as these programs link it, decodes the H.264 base layer and not the enhancement. Their scores set a rung's base layer against the top rung's, which is what a player without the enhancement shows, and say nothing about the enhanced picture. This was noticed on 2026-12-10, from the reports, after the runs had been counted; the survey's reports of the two had it as a warning that `RESOLUTION` is not the video's. The two are in the totals, and whether they stay there is asked of the owner (P-104).

## The runs

`ladders.py` scores a ladder of `eval/public-survey/lists/candidates.tsv`, by its id there, builds its timeline with detection (T 6, W 50, N 12) and asks for its drops. With `--attempts` it runs a ladder again when a step fails, as a read from the network can. `h136` is its second attempt: the first stopped after 706 s on a read that timed out. Every other ladder ran at its first. A failed attempt's files are not in the record (P-103). Each `run-2026-12-07/<id>/` has `steps.tsv` (when the ladder started, then each step's exit status, seconds and command), the logs, and `report.json`, `timeline.json`, `drops.json` and `drops.txt`, compressed with xz. `run-2026-12-07/build.txt` names the program: `mirage_vmaf` built from `3ef0a5d`.

`ladder_totals.py` adds the runs up, with `selection.tsv` saying which count (`run-2026-12-07/totals.json`); `ladders_table.py` prints it as the table below. A drop's interval is in reference frames, so the last column sets the reference frames that a ladder's drops cover against the reference frames its curves span.

| Ladder | Master playlist | Pairs | Frame pairs | Frames not paired | Drops | Reference frames in drops, of the curves' |
|---|---|---|---|---|---|---|
| `h001` | https://test-streams.mux.dev/x36xhzz/x36xhzz.m3u8 | 4 | 114222 | 7 | 288 | 127025 of 152294 |
| `h002` | https://cdn.jwplayer.com/manifests/pZxWPRg4.m3u8 | 5 | 10625 | 0 | 5 | 138 of 10625 |
| `h004` | https://test-streams.mux.dev/test_001/stream.m3u8 | 5 | 58650 | 0 | 154 | 25078 of 63749 |
| `h016` | https://test-streams.mux.dev/pts_shift/master.m3u8 | 7 | 28560 | 0 | 2 | 48 of 28560 |
| `h024` | https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/index.m3u8 | 3 | 46656 | 0 | 115 | 35468 of 46656 |
| `h028` | https://playertest.longtailvideo.com/adaptive/hls-test-streams/test-audio-pdt/playlist.m3u8 | 3 | 5250 | 0 | 0 | 0 of 5250 |
| `h033` (not in the totals) | https://mtoczko.github.io/hls-test-streams/test-group/playlist.m3u8 | 2 | 2880 | 0 | 2 | 2774 of 2880 |
| `h037` | https://devoldemar.github.io/streams/hls/bipbop/hevc.m3u8 | 1 | 449 | 2 | 0 | 0 of 897 |
| `h136` | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_ts/master.m3u8 | 7 | 198000 | 0 | 0 | 0 of 251997 |
| `h152` | https://d3mfda3gpj3dw1.cloudfront.net/vn2LvEps745ShGtQ/master.m3u8 | 3 | 52860 | 0 | 126 | 9977 of 52860 |
| `h153` | https://d3mfda3gpj3dw1.cloudfront.net/vnmITf0oAwlErGf9/master.m3u8 | 3 | 14409 | 0 | 50 | 2975 of 14409 |
| `h167` | https://demo.theoplayer.com/hubfs/videos/natgeo/playlist.m3u8 | 3 | 12075 | 0 | 10 | 11241 of 12075 |
| `h346` | https://d2zihajmogu5jn.cloudfront.net/CoitTower/master_ts_segtimes.m3u8 | 3 | 12879 | 0 | 29 | 1146 of 12879 |
| `h352` | https://d2zihajmogu5jn.cloudfront.net/misaligned-playlists/master.m3u8 | 2 | 7930 | 0 | 0 | 0 of 7930 |
| 13 ladders | | 49 | 562565 | 9 | 779 | 213096 of 660181 |

No drop of these ladders is listed with an event other than the segments it lies in and their key frames (779 drops, 779 listed with a segment, 316 with a key frame): the first video playlist of none of them has a marker of an ad break or a discontinuity (`candidates-2026-12-07.tsv`), and no drop meets a corrupt packet.

At T 6, 9 of the 13 ladders have a drop, and on 3 of them, `h001`, `h024` and `h167`, the drops cover more than half of the reference frames of the curves. A rung that settles below the level of its first frames stays low against a baseline taken from scores that were not low; `eval/fault-ladders/README.md` has the same on a ladder made for the purpose, with a control. The share over all ladders, 213096 of 660181, depends on which ladders are counted: `h136` alone adds 251997 reference frames without a drop.

## The drops by threshold: run-2026-12-07/sweep/

`ladder_sweep.py` asks each run's timeline again for its drops at other thresholds, with W 50 and N 12 as before, and scores nothing (`mirage_vmaf attribute --auto`, the program of `build.txt`). `sweep.tsv` has a line per ladder and T, `sweep.json` the sums over the 13 ladders counted, `sweep.txt` what the script printed. At T 6 it gives the drops and the frames of `totals.json`.

| T | Drops | Ladders with a drop | Curves with a drop, of 49 | Reference frames in drops, of 660181 | Ladders with more than half of their curves' frames in drops |
|---|---|---|---|---|---|
| 6 | 779 | 9 | 28 | 213096 | `h001`, `h024`, `h167` |
| 8 | 694 | 8 | 25 | 193121 | `h001`, `h024`, `h167` |
| 10 | 561 | 7 | 22 | 174449 | `h001`, `h024`, `h167` |
| 12 | 608 | 7 | 21 | 149208 | `h001`, `h167` |
| 15 | 513 | 6 | 20 | 121780 | `h001` |
| 20 | 322 | 5 | 15 | 97297 | none |
| 25 | 257 | 4 | 12 | 72605 | none |
| 30 | 182 | 4 | 11 | 60334 | none |

At no threshold is a drop listed with an event other than a segment or a key frame. The count of drops does not fall steadily with T: a long drop at a low threshold is several shorter ones at a higher one. At T 20, where the 540p rung of the fault ladders' ladder without a fault has no drop (`eval/fault-ladders/README.md`), 5 of these ladders still have drops, on 15 of the 49 curves and over 97297 of the 660181 reference frames.

## Clocks and key frames over every ladder: run-2026-12-07/clocks_and_keyframes.txt

`clocks_and_keyframes.py` reads two things from each run's timeline document and scores nothing; `clocks_and_keyframes.json` has every count.

- **Where the playlist's clock leaves the frames.** A timeline's axis counts seconds twice, from the declared durations of the reference playlist's segments and in frames, and the document lists each run of frames on which the two differ by more than half a frame. 2 of the 13 ladders have such a run: `h016` (`pts_shift`), by up to 2.336 s over 4020 of its 4080 frames, from its second segment on; and `h167`, by up to 0.023 s, less than one of its frames of 1001/30000 s, over 3876 of its 4025.
- **Where a rung's key frames leave the reference's.** For every rung, `keyframe_offsets.py`'s count of its key frames inside segments and of those at segment starts, each against the reference's. A rung is called displaced when more than half of its key frames inside segments sit at another difference from the reference's than most of its key frames at segment starts do. Of the 49 rungs, 38 have key frames inside segments within 3 frames of one of the reference's, and 4 are displaced: the four of `h001` (`x36xhzz`), which the last section of this file describes. The three 30 fps rungs of `h136` have every key frame one reference frame after the reference's, inside segments and at segment starts alike: their timestamps start one reference frame after the reference's (`first_pts` in the report), and their key frames go with their timestamps.

## Where the drops end: run-2026-12-07/drop_edges.txt

`drop_edges.py` reads each run's timeline document and ladder report and detects nothing: for every drop of the document, whether its first low point, and the first point of the curve after its last low point, sit at a key frame of the rung the drop is on (`drop_edges.json` has the counts per rung).

Of the 779 drops of the 13 ladders, 231 end at a key frame of their rung, and 22 begin at one. The share of a curve's points that sit at a key frame of its rung, summed over the drops, is 9.7: what either count would be if a drop's edge fell on any point alike. On three ladders most drops end at a key frame: `h152` (74 of 126) and `h153` (33 of 50), with a key frame every 2 s, and `h346` (26 of 29), with one every 48 frames of 1001/30000 s. A drop's interval is half-open, so the key frame it ends at is the frame after it, and the document lists it with the drop only when the interval is widened. The count is of coincidences on one axis: that a run of low scores stops where the rung's next key frame begins. It does not say why the scores before it are low.

## The time origin: time-origin-2026-12-07/

`origin_evidence.py` makes five measurements with FFmpeg's libvmaf filter, four in `time-origin-2026-12-07/` and one in `time-origin-2026-12-07-hq/`, in the command of `eval/consistency/vmafdelta.py`, and with `mirage_vmaf` before the change (built from `main` at `51967b4`) and after it (`3ef0a5d`); its header says how. Each case's directory has every command with its exit status (`cmd.txt`), the logs, and the outputs compressed with xz; `summary.txt` and `summary.json` have the figures.

**`synthetic`**: two MPEG-TS clips made by the script, a reference with video alone and the same pictures at a higher quantizer in a file whose audio starts 0.48 s before its video, as an explicit pair. FFmpeg: 100 frames, mean 95.9989. Before: 87 pairs and 26 frames failed, the first pair reference frame 13 with distorted frame 0, mean 12.2998. After: 100 pairs, none failed, the distorted input measured from its `video-stream`, mean 95.9989, and no frame's score further than 5.0e-07 from FFmpeg's.

**`pts_shift`**: the pair of the two rungs at the highest BANDWIDTH of mux's `pts_shift`, whose video starts at the same timestamp in every rung and whose audio does not. FFmpeg: 4080 frames, mean 97.7128, minimum 97.4278. Before, as an explicit pair: 4069 pairs and 22 frames failed, the first pair reference frame 0 with distorted frame 11, mean 79.0605, minimum 0.0000. After, as an explicit pair: 4080 pairs, none failed, both inputs measured from their `video-stream`, mean 97.7128. The same pair in the ladder report of `run-2026-12-07/h016/`, on a common origin: 4080 pairs, mean 97.7128. Either way no frame's score is further than 5.0e-07 from FFmpeg's.

**`x36_low`**: the 512x288 rung of mux's `x36xhzz`, at 30 fps, against its 1080p rung at 60 fps, whose video starts 33.3 ms later. FFmpeg's libvmaf over the first 45 s with the rung's frame j set against the reference's frame 2 j + o. Each input from its own start, the `ffmpeg` program's rule, is o = 0; the container's start, the scorer's origin before the change, was o = -1; equal timestamps are o = -2:

| o | pairs | mean | minimum | scores below 5 |
|---|---|---|---|---|
| -4 | 1350 | 36.141 | 5.056 | 0 |
| -3 | 1350 | 41.474 | 21.713 | 0 |
| -2 (equal timestamps) | 1350 | 35.400 | 0.000 | 6 |
| -1 | 1350 | 31.261 | 0.000 | 154 |
| +0 | 1350 | 28.599 | 0.000 | 203 |
| +1 | 1350 | 26.566 | 0.000 | 233 |

**`x36_hd`**: the 720p rung of the same ladder against the 1080p rung, both at 60 fps and with the same timestamps frame for frame: the rung's frame k against the reference's frame k + o:

| o | pairs | mean | minimum | scores below 5 |
|---|---|---|---|---|
| -2 | 2700 | 70.087 | 0.000 | 4 |
| -1 | 2700 | 85.102 | 74.522 | 0 |
| +0 (equal timestamps) | 2700 | 70.131 | 0.000 | 4 |
| +1 | 2700 | 60.503 | 0.000 | 280 |
| +2 | 2700 | 54.081 | 0.000 | 386 |

**`x36_hq`**, in `time-origin-2026-12-07-hq/`: the 848x480 rung of the same ladder against the 1080p rung, both at 60 fps and with the same timestamps frame for frame, measured the same way later that day. A first run of this case had lost a segment to a network drop at one offset; `origin_evidence.py` now runs a command again when FFmpeg's log is not empty, and this is the run made after that, with every log empty:

| o | pairs | mean | minimum | scores below 5 |
|---|---|---|---|---|
| -3 | 2700 | 53.792 | 0.000 | 4 |
| -2 | 2700 | 63.398 | 43.016 | 0 |
| -1 | 2700 | 53.449 | 0.000 | 4 |
| +0 (equal timestamps) | 2700 | 46.682 | 0.000 | 290 |
| +1 | 2700 | 42.300 | 0.000 | 394 |

On the 512x288 rung, whose start differs from the reference's, equal timestamps score above the other two origins. On every rung measured an earlier reference frame scores higher still: one frame earlier on the 512x288 and 1280x720 rungs, two on the 848x480 rung. The rungs show their pictures late against their timestamps. `mirage_vmaf --ladder` pairs equal timestamps (D-133 (a)); it does not look for the offset at which the pictures match best.

## Key frames against the reference's: run-2026-12-07/h001/keyframe_offsets.txt

`keyframe_offsets.py` reads a timeline document and sets each rung's key frames against the reference's, apart for those at segment starts and those inside segments, which an encoder puts at scene cuts as a rule. On `x36xhzz` the same lateness shows without scoring anything at other offsets: of the 108 key frames inside segments of the 720p rung, 104 sit exactly one reference frame after one of the reference's and 3 at the same frame; of the 848x480 rung's 108, 102 sit two frames after. At segment starts, 61 of the 720p rung's 64 key frames are at the reference's frame.

Apple's `hlsreport` names the same displacement where it reaches a segment start. Its issue "All video variants and renditions MUST have segment boundaries at the same points in time" lists for this ladder a mismatch at segment 8, an offset of 89.983 instead of 89.967 for its variant 1 and of 90.0 for its variant 4, which are one and two frames of 1/60 s, and a start time of 10.0 where it expects 10.033 for its variants 2 and 3 (`eval/public-survey/validator/extract-2026-12-04/issue_details.tsv`, `h001`). Variant 1 is the 720p rung and variant 4 the 848x480 rung, by the master playlist's order and by the order of the validator's data file alike (`variants.tsv`), and variants 2 and 3 are the two 30 fps rungs. The report says no more than that: which of the two moved, the cut or the pictures, is what the key frames above say. Release 2.0.284 of the tools, run on 2026-12-10, raises the same issue with the same values, its page numbering the two rungs 4 and 3 (`eval/public-survey/validator/release-2.0.284/`); the extract above is that of release 1.24.5.

## Three ladders that the count does not flag: key-frame-controls-2026-12-10/

`origin_evidence.py`'s case `offsets` measures any pair of a ladder report as `x36_hd` was measured: FFmpeg's libvmaf over the first 45 s, with the rung's frame k against the reference's frame k + o. On 2026-12-10 it was run, for o from -2 to 2, on one rung of each of three ladders on which `clocks_and_keyframes.py` finds no displaced rung, the pair with the highest mean of each run in `run-2026-12-07/`: `h024` (pair 0, 768x432 against 1280x720 at 24 fps), `h346` (pair 2, 1280x720 against 1920x1080) and `h167` (pair 2, 2026x1080 against 3840x2048). Each ladder's directory has `summary.txt`, `summary.json` and the case's commands, probes and libvmaf logs. The mean VMAF at each offset:

| Ladder | o -2 | o -1 | o 0 | o +1 | o +2 |
|---|---|---|---|---|---|
| `h024` | 28.7 | 44.4 | 88.4 | 43.8 | 27.8 |
| `h346` | 20.5 | 39.5 | 80.8 | 39.1 | 20.3 |
| `h167` | 33.0 | 46.7 | 81.2 | 45.3 | 31.8 |

In all three the two inputs' videos start at the same timestamp, so equal timestamps are o 0, and o 0 has the highest mean, by 34.6 points or more over either neighbour. On the 720p rung of `h001` (`x36xhzz`), which the count flags, the highest mean is at o -1 (85.1, against 70.1 at o 0; `time-origin-2026-12-07/summary.txt`). Of the three rungs' key frames inside segments near one of the reference's, 216 of 216, 54 of 54 and 7 of 11 sit on it (`run-2026-12-07/clocks_and_keyframes.json`). Limits: one rung of each ladder and its first 45 s, each run made once; no log of a run has a line.
