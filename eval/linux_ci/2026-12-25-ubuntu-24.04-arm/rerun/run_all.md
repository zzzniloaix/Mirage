# eval/run_all.py run

From 2026-12-25T06:56:26Z to 2026-12-25T06:58:23Z, 117.0 s of wall time in all; repository at ac7876fae6166a160cfe8a0b3898fb0c62f9832c. Command:

    eval/run_all.sh <out_dir> build/linux-release/mirage_vmaf --ffmpeg /usr/local/bin/ffmpeg --model-dir /usr/local/share/libvmaf/model --ffmpeg-libvmaf-package 3.1.0 <out_dir> --only defaults-300,pooling-defaults-300,ladder-300 --jobs 4

| step | command | exit status | wall time (s) |
|---|---|---|---|
| defaults-300 | `eval/consistency/run_delta.sh <repo>/build/linux-release/mirage_vmaf <out_dir>/consistency/defaults-300/plain --frames 300 --pairs eval/consistency/pairs/bipbop16x9.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --jobs 4 --ffmpeg /usr/local/bin/ffmpeg --ffprobe /usr/local/bin/ffprobe --ffmpeg-libvmaf-package 3.1.0` | 0 | 59.5 |
| ladder-300 | `/usr/bin/python3 -I -B eval/consistency/ladder_check.py <repo>/build/linux-release/mirage_vmaf <out_dir>/consistency/ladder-300/top-rung --ladder https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/bipbop_16x9_variant.m3u8 --pairs eval/consistency/pairs/bipbop16x9.txt --frames 300 --scaler bicubic --model vmaf_v0.6.1 --jobs 4` | 1 | 56.8 |
| pooling-defaults-300 | `/usr/bin/python3 -I -B eval/pooling/pooling.py --delta-run <out_dir>/consistency/defaults-300/plain --check-pooled --out <out_dir>/pooling/defaults-300/pooling` | 0 | 0.1 |

Wall time per step (s): defaults-300 59.5, ladder-300 56.8, pooling-defaults-300 0.1
