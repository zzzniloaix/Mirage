# breadth-300-a5fd920: the first 300 frames of 20 pairs of four ladders, with the mirage_vmaf of a5fd920

Made on 2026-12-23 from the files of the runs in this directory, by the commands of `checks.txt`, whose output has every number of the tables; `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", says what they show and what they do not. "Equal at FFmpeg's 6 decimals" counts, of the pairs both sides scored (the same reference and distorted frames by their positions in the inputs), those whose Mirage score, written with six decimals, is the score of FFmpeg's libvmaf log. The tool's reports carry wall times and the runs' start and end; the machine was not quiet, and none of them is a measurement.

### `apple-adv-fmp4/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --frames 300 --jobs 2 --pairs eval/consistency/pairs/apple_adv_fmp4.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- Pairs file: `eval/consistency/pairs/apple_adv_fmp4.txt` (sha256 c3dd0711d104aef5f77fecd87282b8d492a7368fecc7f255323fcd522cacbebc).
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- The delta tool's verdict: **FAIL**, pairs: 7, failed: 3 (`v4_vs_v9`, `v3_vs_v9`, `v2_vs_v9`); frames: the first 300 frame pairs; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 | distorted color matrix, Mirage; FFmpeg |
|---|---|---|---|---|---|---|---|---|---|---|
| `v8_vs_v9` | h264 1920x1080 yuv420p 60/1 | h264 1920x1080 yuv420p 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `v7_vs_v9` | h264 1920x1080 yuv420p 60/1 | h264 1920x1080 yuv420p 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `v6_vs_v9` | h264 1280x720 yuv420p 60/1 | h264 1920x1080 yuv420p 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `v5_vs_v9` | h264 960x540 yuv420p 60/1 | h264 1920x1080 yuv420p 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `v4_vs_v9` | h264 768x432 yuv420p 30/1 | h264 1920x1080 yuv420p 60/1 | FAIL | 300 / 300 | 150 / 150 / 150 | 0 | 149 of 150 | 1.234456 | 1 | unknown -> unknown; unknown -> unknown |
| `v3_vs_v9` | h264 640x360 yuv420p 30/1 | h264 1920x1080 yuv420p 60/1 | FAIL | 300 / 300 | 150 / 150 / 150 | 0 | 149 of 150 | 1.215205 | 1 | unknown -> unknown; unknown -> unknown |
| `v2_vs_v9` | h264 480x270 yuv420p 30/1 | h264 1920x1080 yuv420p 60/1 | FAIL | 300 / 300 | 150 / 150 / 150 | 0 | 149 of 150 | 1.166403 | 1 | unknown -> unknown; unknown -> unknown |

### `apple-adv-hevc/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --frames 300 --jobs 2 --pairs eval/consistency/pairs/apple_adv_hevc.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- Pairs file: `eval/consistency/pairs/apple_adv_hevc.txt` (sha256 d2fe639279c98d51c6a8fb9eae45396e3129bec12258ec00d2c50bf50db7f2f4).
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- The delta tool's verdict: **PASS**, pairs: 4, failed: 0; frames: the first 300 frame pairs; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 | distorted color matrix, Mirage; FFmpeg |
|---|---|---|---|---|---|---|---|---|---|---|
| `v17_vs_v18` | hevc 1920x1080 yuv420p10le 60/1 | hevc 1920x1080 yuv420p10le 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |
| `v16_vs_v18` | hevc 1920x1080 yuv420p10le 60/1 | hevc 1920x1080 yuv420p10le 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |
| `v15_vs_v18` | hevc 1280x720 yuv420p10le 60/1 | hevc 1920x1080 yuv420p10le 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |
| `v14_vs_v18` | hevc 960x540 yuv420p10le 60/1 | hevc 1920x1080 yuv420p10le 60/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |

### `elephants-dream-ts/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --frames 300 --jobs 2 --pairs eval/consistency/pairs/elephants_dream_v4.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- Pairs file: `eval/consistency/pairs/elephants_dream_v4.txt` (sha256 bfc4e4626e4a45daaacd90ff9603937e78780a1db94aa1d00954bf010386d958).
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- The delta tool's verdict: **PASS**, pairs: 3, failed: 0; frames: the first 300 frame pairs; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 | distorted color matrix, Mirage; FFmpeg |
|---|---|---|---|---|---|---|---|---|---|---|
| `b1427000_vs_b2962000` | h264 768x432 yuv420p 24/1 | h264 1280x720 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | bt709 -> bt709; bt709 -> bt709 |
| `b688000_vs_b2962000` | h264 448x252 yuv420p 24/1 | h264 1280x720 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | smpte170m -> bt709; smpte170m -> bt709 |
| `b331000_vs_b2962000` | h264 284x160 yuv420p 24/1 | h264 1280x720 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | smpte170m -> bt709; smpte170m -> bt709 |

### `tears-of-steel-fmp4/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --frames 300 --jobs 2 --pairs eval/consistency/pairs/tears_of_steel_fmp4.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- Pairs file: `eval/consistency/pairs/tears_of_steel_fmp4.txt` (sha256 afbd7356912119ebff8b7f363bba9e5036d6231fc92da460efe8821c17406597).
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- The delta tool's verdict: **PASS**, pairs: 6, failed: 0; frames: the first 300 frame pairs; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 | distorted color matrix, Mirage; FFmpeg |
|---|---|---|---|---|---|---|---|---|---|---|
| `stream_2_vs_stream_6` | h264 1728x720 yuv420p 24/1 | h264 2592x1080 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `stream_4_vs_stream_6` | h264 1382x576 yuv420p 24/1 | h264 2592x1080 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `stream_5_vs_stream_6` | h264 1152x480 yuv420p 24/1 | h264 2592x1080 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `stream_1_vs_stream_6` | h264 864x360 yuv420p 24/1 | h264 2592x1080 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `stream_8_vs_stream_6` | h264 576x240 yuv420p 24/1 | h264 2592x1080 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |
| `stream_3_vs_stream_6` | h264 346x144 yuv420p 24/1 | h264 2592x1080 yuv420p 24/1 | PASS | 300 / 300 | 300 / 0 / 0 | 0 | 300 of 300 | 0.000000 | 0 | unknown -> unknown; unknown -> unknown |

