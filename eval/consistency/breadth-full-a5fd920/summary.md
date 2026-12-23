# breadth-full-a5fd920: every frame of one pair of Elephants Dream, with the mirage_vmaf of a5fd920

Made on 2026-12-23 from the files of the runs in this directory, by the commands of `checks.txt`, whose output has every number of the tables; `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", says what they show and what they do not. "Equal at FFmpeg's 6 decimals" counts, of the pairs both sides scored (the same reference and distorted frames by their positions in the inputs), those whose Mirage score, written with six decimals, is the score of FFmpeg's libvmaf log. The tool's reports carry wall times and the runs' start and end; the machine was not quiet, and none of them is a measurement. Of the three pairs that docs/DECISIONS.md P-108 fixed for a run over every frame, this is the one that was measured. The run on the two pairs of Apple's advanced example in fragmented MP4 was cut short by this machine's network and not made again: `apple-adv-fmp4-not-run.txt`. MEASUREMENT PENDING for those two pairs.

### `elephants-dream-ts/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --jobs 2 --pairs eval/consistency/pairs/elephants_dream_v4_full.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- Pairs file: `eval/consistency/pairs/elephants_dream_v4_full.txt` (sha256 18eb525c2d460c2c86ed8b68f4f9950433e5e9da49e4d6f771c3547602f14546).
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- The delta tool's verdict: **FAIL**, pairs: 1, failed: 1 (`b1427000_vs_b2962000`); frames: every frame; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 | distorted color matrix, Mirage; FFmpeg |
|---|---|---|---|---|---|---|---|---|---|---|
| `b1427000_vs_b2962000` | h264 768x432 yuv420p 24/1 | h264 1280x720 yuv420p 24/1 | FAIL | 15552 / 15552 | 14960 / 592 / 592 | 0 | 14503 of 14960 | 29.042203 | 456 | bt709 -> bt709; bt709 -> bt709 |

