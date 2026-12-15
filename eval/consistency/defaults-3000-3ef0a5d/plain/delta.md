# VMAF consistency check: Mirage vs FFmpeg's libvmaf filter

**Overall: PASS**: all 4 pairs pass.

- Variant: plain FFmpeg: the section 5 comparison.
- Frames: the first 3000 frame pairs of each pair (--frames 3000).
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019). A pair passes only if both sides ran to the end, used the same settings, scored the same frame pairs at the same timestamps (D-028) and no frame fails.
- Settings given to FFmpeg: model vmaf_v0.6.1, scaler bicubic, n_threads 4.
- mirage_vmaf: sha256 003325737c6449723bc6a7d86181b2492c5b11fd67a3b2ffa93c0393363c199c; libvmaf 3.0.0 at run time, package 3.1.0.
- FFmpeg libraries at run time: mirage_vmaf libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libswscale 9.5.101, libavfilter 11.14.101; FFmpeg libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libavdevice 62.3.101, libavfilter 11.14.101, libswscale 9.5.101, libswresample 6.3.101.
- FFmpeg: ffmpeg version 8.1.1 Copyright (c) 2000-2026 the FFmpeg developers; libvmaf 3.0.0 at run time (its libvmaf logs), package 3.1.0.
- Machine: macOS 26.6.2 (25G83), Apple M3 Pro.
- Code: commit b7bb3a7c420830af93e03a9c009eb34e4a14bda8; the working tree was clean at the start of the run and clean at its end (environment.txt).
- Run: 2026-12-10T12:15:40Z to 2026-12-10T12:22:12Z (UTC).

| pair | status | frame pairs (Mirage / FFmpeg) | pairs both scored / only Mirage / only FFmpeg | Mirage's alignment failures (rate) | max \|delta\| | mean \|delta\| | frames over | pooled mean Mirage | pooled mean FFmpeg | difference | FFmpeg's scale: distorted csp | Mirage: distorted csp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| gear4_vs_gear5 | PASS | 3000 / 3000 | 3000 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 84.222960 | 84.222960 | 0.000000 | bt709 -> bt709 | bt709 -> bt709 |
| gear3_vs_gear5 | PASS | 3000 / 3000 | 3000 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 64.347982 | 64.347982 | 0.000000 | bt709 -> bt709 | bt709 -> bt709 |
| gear2_vs_gear5 | PASS | 3000 / 3000 | 3000 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 35.890461 | 35.890461 | 0.000000 | smpte170m -> bt709 | smpte170m -> bt709 |
| gear1_vs_gear5 | PASS | 3000 / 3000 | 3000 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 6.037409 | 6.037409 | 0.000000 | smpte170m -> bt709 | smpte170m -> bt709 |

Each pair's directory has its delta report (delta.md, delta.json), the commands (cmd.txt) and both sides' raw outputs. environment.txt records the machine, the programs and the git state; SHA256SUMS covers every file.
