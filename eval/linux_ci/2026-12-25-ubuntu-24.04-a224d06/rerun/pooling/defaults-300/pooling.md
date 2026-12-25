# Pooling definitions on committed per-frame scores

Work order section 1.5; the owner's decision #6 (D-004, made by D-027). Made by `eval/pooling/pooling.py` at commit a224d06d67a1e61144524b50e9f5d7b60132ec7b, working tree clean at the start and end of the run.

Percentile definitions (n frames, scores sorted ascending):
- **today**: sorted[floor(n*p/100)], counting from 0: the rule of the analyzer's vmaf_p5 until D-027 (src/VMAFAnalyzer.cpp, sorted[n * 5 / 100]).
- **nearest-rank**: sorted[ceil(n*p/100) - 1], counting from 0: the nearest-rank method.
- **linear**: sorted[k] + (h - k) * (sorted[k + 1] - sorted[k]) with h = (n - 1) * p / 100 and k = floor(h), counting from 0: linear interpolation between the closest ranks (Hyndman and Fan's definition 7).

Harmonic mean, two forms:
- **shifted**: n / sum(1 / (x + 1)) - 1.
- **plain**: n / sum(1 / x), undefined when a frame scores 0.

The pooled values of D-027, as mirage_vmaf computes them:
- **mean**: sum / n, summed in frame order (libvmaf's VMAF_POOL_METHOD_MEAN).
- **harmonic_mean**: n / sum(1 / (x + 1)) - 1, summed in frame order (libvmaf's VMAF_POOL_METHOD_HARMONIC_MEAN).
- **min**: the smallest score (libvmaf's VMAF_POOL_METHOD_MIN).
- **min_without_first_frame**: the smallest score of frames 1 to n - 1; null for one frame.
- **p1**: the linear definition.
- **p5**: the linear definition.
- **p10**: the linear definition.
- **p25**: the linear definition.
- **p50**: the linear definition.

## The run_delta.sh run <outside the repository>/plain

- input: `<outside the repository>/delta.json` (sha256 e9f2501721480da25abf11bfca7112e1296378f85d1d063ef022c76edd332adf)
- input: `<outside the repository>/mirage.json` (sha256 df0b536a7a46a89f02dae9c0de59368cab07d9a25e46969e366fbabad5ae763c)
- input: `<outside the repository>/ffmpeg.json` (sha256 8fd1b6f4e0a3dc1e143a3a815d278558356c24dca48dedd5c0a9d00cd268f6d6)
- input: `<outside the repository>/mirage.json` (sha256 78fe942985cfcc0afbf4cfdaa6a1bcb6595b2d12fd9ef0cd035cb58d0d5a31a1)
- input: `<outside the repository>/ffmpeg.json` (sha256 a041c5361795a78cc8dabb3d5547ecf94f6b345b79756a4d6e780849eede1f9e)
- input: `<outside the repository>/mirage.json` (sha256 f2697d34a6120d1ae76f1849aedfeafdbfdb7179e7491b9f74655af02e4f80c2)
- input: `<outside the repository>/ffmpeg.json` (sha256 8c8a562c5dc2e91cc6dd8522dbf76bf1e4b8bab2cb4c9ccb6a22c1b12d637c35)
- input: `<outside the repository>/mirage.json` (sha256 db5f29ed61e4165be39c826318b0e68a268bb3add62960a76e05ba47ee2d5241)
- input: `<outside the repository>/ffmpeg.json` (sha256 13ebca7b0fcec13fcc2998ffe4e97625c00305747cddaf9b98607102bf81c5b8)

### Minimum and the first frame

| series | frames | mean | min | first index at the min | frames at the min | first frame's score | min without the first frame (index) |
|---|---|---|---|---|---|---|---|
| gear4_vs_gear5, Mirage | 300 | 84.214554 | 79.559502 | 0 | 1 | 79.559502 | 82.935152 (82) |
| gear4_vs_gear5, FFmpeg | 300 | 84.214554 | 79.559502 | 0 | 1 | 79.559502 | 82.935152 (82) |
| gear3_vs_gear5, Mirage | 300 | 64.831278 | 56.818718 | 0 | 1 | 56.818718 | 61.419057 (120) |
| gear3_vs_gear5, FFmpeg | 300 | 64.831278 | 56.818718 | 0 | 1 | 56.818718 | 61.419057 (120) |
| gear2_vs_gear5, Mirage | 300 | 36.753202 | 23.391817 | 0 | 1 | 23.391817 | 27.288252 (120) |
| gear2_vs_gear5, FFmpeg | 300 | 36.753202 | 23.391817 | 0 | 1 | 23.391817 | 27.288252 (120) |
| gear1_vs_gear5, Mirage | 300 | 6.816293 | 0.000000 | 0 | 10 | 0.000000 | 0.000000 (30) |
| gear1_vs_gear5, FFmpeg | 300 | 6.816293 | 0.000000 | 0 | 10 | 0.000000 | 0.000000 (30) |

### Percentiles

| series | percentile | today | nearest-rank | linear | largest difference |
|---|---|---|---|---|---|
| gear4_vs_gear5, Mirage | p1 | 83.021318 | 82.986094 | 83.020966 | 0.035224 |
| gear4_vs_gear5, Mirage | p5 | 83.386124 | 83.372551 | 83.385446 | 0.013574 |
| gear4_vs_gear5, Mirage | p10 | 83.592103 | 83.576524 | 83.590545 | 0.015579 |
| gear4_vs_gear5, Mirage | p25 | 83.937011 | 83.891053 | 83.925521 | 0.045958 |
| gear4_vs_gear5, Mirage | p50 | 84.301484 | 84.294133 | 84.297808 | 0.007352 |
| gear4_vs_gear5, FFmpeg | p1 | 83.021318 | 82.986094 | 83.020966 | 0.035224 |
| gear4_vs_gear5, FFmpeg | p5 | 83.386124 | 83.372551 | 83.385445 | 0.013573 |
| gear4_vs_gear5, FFmpeg | p10 | 83.592103 | 83.576524 | 83.590545 | 0.015579 |
| gear4_vs_gear5, FFmpeg | p25 | 83.937011 | 83.891053 | 83.925522 | 0.045958 |
| gear4_vs_gear5, FFmpeg | p50 | 84.301484 | 84.294133 | 84.297809 | 0.007351 |
| gear3_vs_gear5, Mirage | p1 | 61.556545 | 61.540843 | 61.556388 | 0.015702 |
| gear3_vs_gear5, Mirage | p5 | 63.865318 | 63.846259 | 63.864365 | 0.019059 |
| gear3_vs_gear5, Mirage | p10 | 64.060240 | 64.051274 | 64.059343 | 0.008966 |
| gear3_vs_gear5, Mirage | p25 | 64.420212 | 64.419987 | 64.420156 | 0.000225 |
| gear3_vs_gear5, Mirage | p50 | 64.887759 | 64.884165 | 64.885962 | 0.003594 |
| gear3_vs_gear5, FFmpeg | p1 | 61.556545 | 61.540843 | 61.556388 | 0.015702 |
| gear3_vs_gear5, FFmpeg | p5 | 63.865318 | 63.846259 | 63.864365 | 0.019059 |
| gear3_vs_gear5, FFmpeg | p10 | 64.060240 | 64.051274 | 64.059343 | 0.008966 |
| gear3_vs_gear5, FFmpeg | p25 | 64.420212 | 64.419987 | 64.420156 | 0.000225 |
| gear3_vs_gear5, FFmpeg | p50 | 64.887759 | 64.884165 | 64.885962 | 0.003594 |
| gear2_vs_gear5, Mirage | p1 | 27.540980 | 27.407704 | 27.539647 | 0.133276 |
| gear2_vs_gear5, Mirage | p5 | 35.335616 | 35.310297 | 35.334350 | 0.025319 |
| gear2_vs_gear5, Mirage | p10 | 35.766558 | 35.741589 | 35.764061 | 0.024969 |
| gear2_vs_gear5, Mirage | p25 | 36.316813 | 36.309719 | 36.315039 | 0.007093 |
| gear2_vs_gear5, Mirage | p50 | 36.971109 | 36.967356 | 36.969232 | 0.003753 |
| gear2_vs_gear5, FFmpeg | p1 | 27.540980 | 27.407704 | 27.539647 | 0.133276 |
| gear2_vs_gear5, FFmpeg | p5 | 35.335616 | 35.310297 | 35.334350 | 0.025319 |
| gear2_vs_gear5, FFmpeg | p10 | 35.766558 | 35.741589 | 35.764061 | 0.024969 |
| gear2_vs_gear5, FFmpeg | p25 | 36.316813 | 36.309719 | 36.315040 | 0.007094 |
| gear2_vs_gear5, FFmpeg | p50 | 36.971109 | 36.967356 | 36.969233 | 0.003753 |
| gear1_vs_gear5, Mirage | p1 | 0.000000 | 0.000000 | 0.000000 | 0.000000 |
| gear1_vs_gear5, Mirage | p5 | 5.518976 | 5.510483 | 5.518551 | 0.008493 |
| gear1_vs_gear5, Mirage | p10 | 5.830065 | 5.824126 | 5.829471 | 0.005939 |
| gear1_vs_gear5, Mirage | p25 | 6.284937 | 6.275180 | 6.282498 | 0.009757 |
| gear1_vs_gear5, Mirage | p50 | 7.066895 | 7.060863 | 7.063879 | 0.006032 |
| gear1_vs_gear5, FFmpeg | p1 | 0.000000 | 0.000000 | 0.000000 | 0.000000 |
| gear1_vs_gear5, FFmpeg | p5 | 5.518976 | 5.510483 | 5.518551 | 0.008493 |
| gear1_vs_gear5, FFmpeg | p10 | 5.830065 | 5.824126 | 5.829471 | 0.005939 |
| gear1_vs_gear5, FFmpeg | p25 | 6.284937 | 6.275180 | 6.282498 | 0.009757 |
| gear1_vs_gear5, FFmpeg | p50 | 7.066895 | 7.060863 | 7.063879 | 0.006032 |

### Means

| series | mean | libvmaf's pooled mean | harmonic, shifted | harmonic, plain | frames at or below 0 | libvmaf's harmonic mean |
|---|---|---|---|---|---|---|
| gear4_vs_gear5, Mirage | 84.214554 | 84.214554 | 84.211249 | 84.211209 | 0 | - |
| gear4_vs_gear5, FFmpeg | 84.214554 | 84.214554 | 84.211249 | 84.211209 | 0 | 84.211249 |
| gear3_vs_gear5, Mirage | 64.831278 | 64.831278 | 64.819364 | 64.819171 | 0 | - |
| gear3_vs_gear5, FFmpeg | 64.831278 | 64.831278 | 64.819364 | 64.819171 | 0 | 64.819364 |
| gear2_vs_gear5, Mirage | 36.753202 | 36.753202 | 36.649857 | 36.646229 | 0 | - |
| gear2_vs_gear5, FFmpeg | 36.753202 | 36.753202 | 36.649857 | 36.646229 | 0 | 36.649857 |
| gear1_vs_gear5, Mirage | 6.816293 | 6.816293 | 5.464179 | undefined | 10 | - |
| gear1_vs_gear5, FFmpeg | 6.816293 | 6.816293 | 5.464179 | undefined | 10 | 5.464179 |

### Motion of the first frame (FFmpeg's libvmaf log)

| series | integer_motion2, frame 0 | integer_motion, frame 0 | frames with integer_motion2 = 0 |
|---|---|---|---|
| gear4_vs_gear5, FFmpeg | 0.000000 | 0.000000 | 1 |
| gear3_vs_gear5, FFmpeg | 0.000000 | 0.000000 | 1 |
| gear2_vs_gear5, FFmpeg | 0.000000 | 0.000000 | 1 |
| gear1_vs_gear5, FFmpeg | 0.000000 | 0.000000 | 1 |

### The pooled values of D-027: mirage_vmaf's report against this script

Each value as mirage_vmaf computes it (src/VMAFPool.h), from the report's per-frame scores, against the report's own, both written in full (the shortest digits that read back as the same double).

| series | value | pooling.py | mirage_vmaf's report | equal |
|---|---|---|---|---|
| gear4_vs_gear5, Mirage | mean | 84.2145539389615 | 84.2145539389615 | yes |
| gear4_vs_gear5, Mirage | harmonic_mean | 84.21124856795703 | 84.21124856795703 | yes |
| gear4_vs_gear5, Mirage | min | 79.55950157457958 | 79.55950157457958 | yes |
| gear4_vs_gear5, Mirage | min_without_first_frame | 82.93515208568822 | 82.93515208568822 | yes |
| gear4_vs_gear5, Mirage | p1 | 83.0209658529154 | 83.0209658529154 | yes |
| gear4_vs_gear5, Mirage | p5 | 83.38544570307526 | 83.38544570307526 | yes |
| gear4_vs_gear5, Mirage | p10 | 83.59054504301001 | 83.59054504301001 | yes |
| gear4_vs_gear5, Mirage | p25 | 83.9255212331794 | 83.9255212331794 | yes |
| gear4_vs_gear5, Mirage | p50 | 84.29780842021916 | 84.29780842021916 | yes |
| gear3_vs_gear5, Mirage | mean | 64.83127821734607 | 64.83127821734607 | yes |
| gear3_vs_gear5, Mirage | harmonic_mean | 64.81936449852337 | 64.81936449852337 | yes |
| gear3_vs_gear5, Mirage | min | 56.81871847082484 | 56.81871847082484 | yes |
| gear3_vs_gear5, Mirage | min_without_first_frame | 61.41905728021741 | 61.41905728021741 | yes |
| gear3_vs_gear5, Mirage | p1 | 61.55638762557503 | 61.55638762557503 | yes |
| gear3_vs_gear5, Mirage | p5 | 63.8643646344582 | 63.8643646344582 | yes |
| gear3_vs_gear5, Mirage | p10 | 64.05934323540876 | 64.05934323540876 | yes |
| gear3_vs_gear5, Mirage | p25 | 64.42015593666936 | 64.42015593666936 | yes |
| gear3_vs_gear5, Mirage | p50 | 64.88596227855919 | 64.88596227855919 | yes |
| gear2_vs_gear5, Mirage | mean | 36.75320167890673 | 36.75320167890673 | yes |
| gear2_vs_gear5, Mirage | harmonic_mean | 36.64985684730681 | 36.64985684730681 | yes |
| gear2_vs_gear5, Mirage | min | 23.39181721225397 | 23.39181721225397 | yes |
| gear2_vs_gear5, Mirage | min_without_first_frame | 27.288251985808635 | 27.288251985808635 | yes |
| gear2_vs_gear5, Mirage | p1 | 27.53964729765966 | 27.53964729765966 | yes |
| gear2_vs_gear5, Mirage | p5 | 35.334349633969204 | 35.334349633969204 | yes |
| gear2_vs_gear5, Mirage | p10 | 35.76406137082553 | 35.76406137082553 | yes |
| gear2_vs_gear5, Mirage | p25 | 36.31503930995821 | 36.31503930995821 | yes |
| gear2_vs_gear5, Mirage | p50 | 36.969232490036134 | 36.969232490036134 | yes |
| gear1_vs_gear5, Mirage | mean | 6.816293409874848 | 6.816293409874848 | yes |
| gear1_vs_gear5, Mirage | harmonic_mean | 5.464178678390727 | 5.464178678390727 | yes |
| gear1_vs_gear5, Mirage | min | 0.0 | 0.0 | yes |
| gear1_vs_gear5, Mirage | min_without_first_frame | 0.0 | 0.0 | yes |
| gear1_vs_gear5, Mirage | p1 | 0.0 | 0.0 | yes |
| gear1_vs_gear5, Mirage | p5 | 5.518551371875142 | 5.518551371875142 | yes |
| gear1_vs_gear5, Mirage | p10 | 5.829470758610841 | 5.829470758610841 | yes |
| gear1_vs_gear5, Mirage | p25 | 6.282498012100911 | 6.282498012100911 | yes |
| gear1_vs_gear5, Mirage | p50 | 7.0638787848719105 | 7.0638787848719105 | yes |

### Checks

- gear4_vs_gear5, Mirage: recorded min equals min: yes
- gear4_vs_gear5, Mirage: mirage vmaf pooled values equal d027 at full precision: yes
- gear4_vs_gear5, FFmpeg: shifted harmonic mean equals libvmaf at 6 decimals: yes
- gear4_vs_gear5, FFmpeg: recorded min equals min: yes
- gear3_vs_gear5, Mirage: recorded min equals min: yes
- gear3_vs_gear5, Mirage: mirage vmaf pooled values equal d027 at full precision: yes
- gear3_vs_gear5, FFmpeg: shifted harmonic mean equals libvmaf at 6 decimals: yes
- gear3_vs_gear5, FFmpeg: recorded min equals min: yes
- gear2_vs_gear5, Mirage: recorded min equals min: yes
- gear2_vs_gear5, Mirage: mirage vmaf pooled values equal d027 at full precision: yes
- gear2_vs_gear5, FFmpeg: shifted harmonic mean equals libvmaf at 6 decimals: yes
- gear2_vs_gear5, FFmpeg: recorded min equals min: yes
- gear1_vs_gear5, Mirage: recorded min equals min: yes
- gear1_vs_gear5, Mirage: mirage vmaf pooled values equal d027 at full precision: yes
- gear1_vs_gear5, FFmpeg: shifted harmonic mean equals libvmaf at 6 decimals: yes
- gear1_vs_gear5, FFmpeg: recorded min equals min: yes
