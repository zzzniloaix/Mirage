# VMAF consistency check: Mirage vs FFmpeg's libvmaf filter

**Overall: FAIL**: 3 of 7 pairs fail.

- Variant: plain FFmpeg: the section 5 comparison.
- Frames: the first 300 frame pairs of each pair (--frames 300).
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019). A pair passes only if both sides ran to the end, used the same settings, scored the same frame pairs at the same timestamps (D-028) and no frame fails.
- Settings given to FFmpeg: model vmaf_v0.6.1, scaler bicubic, n_threads 4.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0.
- FFmpeg libraries at run time: mirage_vmaf libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libswscale 9.5.101, libavfilter 11.14.101; FFmpeg libavutil 60.26.101, libavcodec 62.28.101, libavformat 62.12.101, libavdevice 62.3.101, libavfilter 11.14.101, libswscale 9.5.101, libswresample 6.3.101.
- FFmpeg: ffmpeg version 8.1.1 Copyright (c) 2000-2026 the FFmpeg developers; libvmaf 3.0.0 at run time (its libvmaf logs), package 3.1.0.
- Machine: macOS 26.6.2 (25G83), Apple M3 Pro.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672; the working tree was clean at the start of the run and clean at its end (environment.txt).
- Run: 2026-12-23T05:12:16Z to 2026-12-23T05:17:19Z (UTC).

| pair | status | frame pairs (Mirage / FFmpeg) | pairs both scored / only Mirage / only FFmpeg | Mirage's alignment failures (rate) | max \|delta\| | mean \|delta\| | frames over | pooled mean Mirage | pooled mean FFmpeg | difference | FFmpeg's scale: distorted csp | Mirage: distorted csp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| v8_vs_v9 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 99.512447 | 99.512447 | 0.000000 | unknown -> unknown | unknown -> unknown |
| v7_vs_v9 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 99.313868 | 99.313868 | 0.000000 | unknown -> unknown | unknown -> unknown |
| v6_vs_v9 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 92.707335 | 92.707335 | 0.000000 | unknown -> unknown | unknown -> unknown |
| v5_vs_v9 | PASS | 300 / 300 | 300 / 0 / 0 | 0 (0) | 0.000000 | 0.000000 | 0 | 85.685155 | 85.685155 | 0.000000 | unknown -> unknown | unknown -> unknown |
| v4_vs_v9 | FAIL | 300 / 300 | 150 / 150 / 150 | 0 (0) | 1.234456 | 0.008230 | 1 | 83.067515 | 49.190166 | 33.877349 | unknown -> unknown | unknown -> unknown |
| v3_vs_v9 | FAIL | 300 / 300 | 150 / 150 / 150 | 0 (0) | 1.215205 | 0.008102 | 1 | 75.321956 | 44.404932 | 30.917024 | unknown -> unknown | unknown -> unknown |
| v2_vs_v9 | FAIL | 300 / 300 | 150 / 150 / 150 | 0 (0) | 1.166403 | 0.007776 | 1 | 56.627027 | 32.967123 | 23.659904 | unknown -> unknown | unknown -> unknown |

Why pairs fail:
- v4_vs_v9: PAIRING MISMATCH: 150 of Mirage's 300 pairs are not among FFmpeg's, and 150 of FFmpeg's 300 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- v4_vs_v9: 1 of 150 frames have \|delta\| > 0.01
- v3_vs_v9: PAIRING MISMATCH: 150 of Mirage's 300 pairs are not among FFmpeg's, and 150 of FFmpeg's 300 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- v3_vs_v9: 1 of 150 frames have \|delta\| > 0.01
- v2_vs_v9: PAIRING MISMATCH: 150 of Mirage's 300 pairs are not among FFmpeg's, and 150 of FFmpeg's 300 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- v2_vs_v9: 1 of 150 frames have \|delta\| > 0.01

Warnings:
- v4_vs_v9: the two sides' pairing treats 301 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")
- v3_vs_v9: the two sides' pairing treats 301 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")
- v2_vs_v9: the two sides' pairing treats 301 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")

Each pair's directory has its delta report (delta.md, delta.json), the commands (cmd.txt) and both sides' raw outputs. environment.txt records the machine, the programs and the git state; SHA256SUMS covers every file.
