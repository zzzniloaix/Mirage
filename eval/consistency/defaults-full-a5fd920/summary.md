# defaults-full-a5fd920: the four pairs of bipbop 16x9, every frame, with the mirage_vmaf of a5fd920

Made on 2026-12-23 from the files of the runs in this directory, by the commands of `checks.txt`, whose output has every number of the tables; `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", says what they show and what they do not. "Equal at FFmpeg's 6 decimals" counts, of the pairs both sides scored (the same reference and distorted frames by their positions in the inputs), those whose Mirage score, written with six decimals, is the score of FFmpeg's libvmaf log. The tool's reports carry wall times and the runs' start and end; the machine was not quiet, and none of them is a measurement. The table was made on the complete run, before FFmpeg's logs and mirage_vmaf's stderr logs were set aside (`checks.txt`).

### `plain/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --jobs 4 --pairs eval/consistency/pairs/bipbop16x9.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- Pairs file: `eval/consistency/pairs/bipbop16x9.txt` (sha256 7f772689e4e111d1c82d8dcc83aa2b5ac953a68a2d088c9a4a5ab3cf20f18b77).
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- The delta tool's verdict: **PASS**, pairs: 4, failed: 0; frames: every frame; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 | distorted color matrix, Mirage; FFmpeg |
|---|---|---|---|---|---|---|---|---|---|---|
| `gear4_vs_gear5` | h264 1280x720 yuv420p 30000/1001 | h264 1920x1080 yuv420p 30000/1001 | PASS | 53946 / 53946 | 53946 / 0 / 0 | 0 | 53946 of 53946 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |
| `gear3_vs_gear5` | h264 960x540 yuv420p 30000/1001 | h264 1920x1080 yuv420p 30000/1001 | PASS | 53946 / 53946 | 53946 / 0 / 0 | 0 | 53946 of 53946 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |
| `gear2_vs_gear5` | h264 640x360 yuv420p 30000/1001 | h264 1920x1080 yuv420p 30000/1001 | PASS | 53946 / 53946 | 53946 / 0 / 0 | 0 | 53946 of 53946 | 0.000000 | 0 | smpte170m -> bt709; smpte170m -> bt709 |
| `gear1_vs_gear5` | h264 416x234 yuv420p 30000/1001 | h264 1920x1080 yuv420p 30000/1001 | PASS | 53946 / 53946 | 53946 / 0 / 0 | 0 | 53946 of 53946 | 0.000000 | 0 | smpte170m -> bt709; smpte170m -> bt709 |

