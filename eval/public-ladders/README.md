# eval/public-ladders/

Public HLS ladders scored against their top rung with `mirage_vmaf --ladder`, their timelines and the drops detection finds on them; and the measurements behind the scorer's time origin (D-133 (a)). The scripts and their committed outputs.

## The runs

`ladders.py` scores a ladder of `eval/public-survey/lists/candidates.tsv`, by its id there, builds its timeline with detection (T 6, W 50, N 12) and asks for its drops; `pick_ladders.py` lists the manifests of a scan that the scorer and the timeline can take (MPEG-TS segments, not encrypted, more than one video size). Each `run-2026-12-07/<id>/` has `steps.tsv` (each step's command, exit status and seconds), the logs, and `report.json`, `timeline.json`, `drops.json` and `drops.txt`, compressed with xz. `run-2026-12-07/build.txt` names the program: `mirage_vmaf` built from `3ef0a5d`.

So far: `h016`, mux's `pts_shift`, and `h001`, mux's `x36xhzz`, the two ladders of the measurements below. The other ladders of the lists follow.

## The time origin: time-origin-2026-12-07/

`origin_evidence.py` makes four measurements with FFmpeg's libvmaf filter, in the command of `eval/consistency/vmafdelta.py`, and with `mirage_vmaf` before the change (built from `main` at `51967b4`) and after it (`3ef0a5d`); its header says how. Each case's directory has every command with its exit status (`cmd.txt`), the logs, and the outputs compressed with xz; `summary.txt` and `summary.json` have the figures.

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

On this ladder equal timestamps score above the other two origins, and one reference frame earlier scores higher still, at both frame rates: the rungs show their pictures a frame late against their timestamps. `mirage_vmaf --ladder` pairs equal timestamps (D-133 (a)); it does not look for the offset at which the pictures match best.

## Key frames against the reference's: run-2026-12-07/h001/keyframe_offsets.txt

`keyframe_offsets.py` reads a timeline document and sets each rung's key frames against the reference's, apart for those at segment starts and those inside segments, which an encoder puts at scene cuts as a rule. On `x36xhzz` the same lateness shows without scoring anything at other offsets: of the 108 key frames inside segments of the 720p rung, 104 sit exactly one reference frame after one of the reference's and 3 at the same frame; of the 848x480 rung's 108, 102 sit two frames after. At segment starts, 61 of the 720p rung's 64 key frames are at the reference's frame.
