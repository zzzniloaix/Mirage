# VMAF consistency check: Mirage vs FFmpeg's libvmaf filter

**Overall: PASS**: all 4 pairs pass.

- Variant: plain FFmpeg: the section 5 comparison.
- Frames: the first 300 frame pairs of each pair (--frames 300).
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019). A pair passes only if both sides ran to the end, used the same settings, scored the same frame pairs at the same timestamps (D-028) and no frame fails.
- Settings given to FFmpeg: model vmaf_v0.6.1, scaler bicubic, n_threads 4.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0.
- FFmpeg libraries at run time: mirage_vmaf libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libswscale 9.5.101, libavfilter 11.14.101; FFmpeg libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libavdevice 62.3.101, libavfilter 11.14.101, libswscale 9.5.101, libswresample 6.3.101.
- FFmpeg: ffmpeg version 8.1.1 Copyright (c) 2000-2026 the FFmpeg developers; libvmaf 3.0.0 at run time (its libvmaf logs), package 3.1.0.
- Machine: macOS 26.6.2 (25G83), Apple M3 Pro.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672; the working tree was clean at the start of the run and clean at its end (environment.txt).
- Run: 2026-12-23T05:21:49Z to 2026-12-23T05:25:47Z (UTC).

| pair | status | frame pairs (Mirage / FFmpeg) | pairs both scored / only Mirage / only FFmpeg | Mirage's alignment failures (rate) | max \|delta\| | mean \|delta\| | frames over | pooled mean Mirage | pooled mean FFmpeg | difference | FFmpeg's scale: distorted csp | Mirage: distorted csp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| v17_vs_v18 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 99.627664 | 99.627664 | 0.000000 | bt709 -> bt709 | bt709 -> bt709 |
| v16_vs_v18 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 99.511738 | 99.511738 | 0.000000 | bt709 -> bt709 | bt709 -> bt709 |
| v15_vs_v18 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 89.607920 | 89.607920 | 0.000000 | bt709 -> bt709 | bt709 -> bt709 |
| v14_vs_v18 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 76.813789 | 76.813789 | 0.000000 | bt709 -> bt709 | bt709 -> bt709 |

Each pair's directory has its delta report (delta.md, delta.json), the commands (cmd.txt) and both sides' raw outputs. environment.txt records the machine, the programs and the git state; SHA256SUMS covers every file.
