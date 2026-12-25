# VMAF consistency check: Mirage vs FFmpeg's libvmaf filter

**Overall: FAIL**: 1 of 2 pairs fail.

- Variant: plain FFmpeg: the section 5 comparison.
- Frames: every frame pair.
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019). A pair passes only if both sides ran to the end, used the same settings, scored the same frame pairs at the same timestamps (D-028) and no frame fails.
- Settings given to FFmpeg: model vmaf_v0.6.1, scaler bicubic, n_threads 4.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0.
- FFmpeg libraries at run time: mirage_vmaf libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libswscale 9.5.101, libavfilter 11.14.101; FFmpeg libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libavdevice 62.3.101, libavfilter 11.14.101, libswscale 9.5.101, libswresample 6.3.101.
- FFmpeg: ffmpeg version 8.1.1 Copyright (c) 2000-2026 the FFmpeg developers; libvmaf 3.0.0 at run time (its libvmaf logs), package 3.1.0.
- Machine: macOS 26.6.2 (25G83), Apple M3 Pro.
- Code: commit fb36cea0624baea447b1998cb3f66cf594a61c41; the working tree was clean at the start of the run and clean at its end (environment.txt).
- Run: 2026-12-25T17:24:24Z to 2026-12-25T17:36:22Z (UTC).

| pair | status | frame pairs (Mirage / FFmpeg) | pairs both scored / only Mirage / only FFmpeg | Mirage's alignment failures (rate) | max \|delta\| | mean \|delta\| | frames over | pooled mean Mirage | pooled mean FFmpeg | difference | FFmpeg's scale: distorted csp | Mirage: distorted csp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| v6_vs_v9 | PASS | 36000 / 36000 | 36000 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 92.670188 | 92.670188 | 0.000000 | unknown -> unknown | unknown -> unknown |
| v4_vs_v9 | FAIL | 18000 / 18001 **MISMATCH** | 18000 / 0 / 1 | 0 (0) | 5.750931 | 0.000320 | 1 | 83.070011 | 83.068846 | 0.001165 | unknown -> unknown | unknown -> unknown |

Why pairs fail:
- v4_vs_v9: FRAME COUNT MISMATCH: Mirage scored 18000 frame pairs, FFmpeg 18001; only the 18000 pairs both scored are compared
- v4_vs_v9: PAIRING MISMATCH: 0 of Mirage's 18000 pairs are not among FFmpeg's, and 1 of FFmpeg's 18001 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- v4_vs_v9: 1 of 18000 frames have \|delta\| > 0.01

Warnings:
- v4_vs_v9: the two sides' pairing treats 2 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")

Each pair's directory has its delta report (delta.md, delta.json), the commands (cmd.txt) and both sides' raw outputs. environment.txt records the machine, the programs and the git state; SHA256SUMS covers every file.
