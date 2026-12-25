# Pooling definitions on committed per-frame scores

Work order section 1.5; the owner's decision #6 (D-004, made by D-027). Made by `eval/pooling/pooling.py` at commit fe0f9b83173291b069cbc737336dada3fe7ceacd, working tree clean at the start and end of the run.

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

- input: `<outside the repository>/delta.json` (sha256 0f8bdabe6e464d53495dff8ae6376e66a75442ccca5d8f378f9589943f57dfbb)
- input: `<outside the repository>/mirage.json` (sha256 92c8880d69ea2e75ce38998a29c258c7c71c902e225990b2f2fc01f02fda0fc8)
- input: `<outside the repository>/ffmpeg.json` (sha256 d5fc05ccff7e294647c3934db269c27e276dbe4838de8f4fb5479c5e625c5382)
- input: `<outside the repository>/mirage.json` (sha256 90db20b0ab7624734f348090a320d9328bda3e4db38395eef945e6f483a33b5c)
- input: `<outside the repository>/ffmpeg.json` (sha256 a09824cf187a877c02ac44835863bf1f68ab943663ead23b3d52da169dd018e1)
- input: `<outside the repository>/mirage.json` (sha256 627c4effa8062d3ddfb4674ac6181b191e12f5593c6e6c1566843ff4ffc0cb86)
- input: `<outside the repository>/ffmpeg.json` (sha256 a80d3d586fa272175084471fb73957b011ab52bfd17f36a5c8b8b01375b47ab5)
- input: `<outside the repository>/mirage.json` (sha256 1ce08ff75c6d6274f9fe89a18dccfae789232d5651a1de8e52397a20256eaeed)
- input: `<outside the repository>/ffmpeg.json` (sha256 5d0b86a955de32c1a698efe3e10347037d88239a72b98d31509a8cd9aa479444)

### Minimum and the first frame

| series | frames | mean | min | first index at the min | frames at the min | first frame's score | min without the first frame (index) |
|---|---|---|---|---|---|---|---|
| gear4_vs_gear5, Mirage | 300 | 84.258060 | 79.613832 | 0 | 1 | 79.613832 | 82.969001 (82) |
| gear4_vs_gear5, FFmpeg | 300 | 84.258060 | 79.613832 | 0 | 1 | 79.613832 | 82.969001 (82) |
| gear3_vs_gear5, Mirage | 300 | 64.843002 | 56.844529 | 0 | 1 | 56.844529 | 61.370429 (120) |
| gear3_vs_gear5, FFmpeg | 300 | 64.843002 | 56.844529 | 0 | 1 | 56.844529 | 61.370429 (120) |
| gear2_vs_gear5, Mirage | 300 | 36.817663 | 23.488689 | 0 | 1 | 23.488689 | 27.360344 (120) |
| gear2_vs_gear5, FFmpeg | 300 | 36.817663 | 23.488689 | 0 | 1 | 23.488689 | 27.360344 (120) |
| gear1_vs_gear5, Mirage | 300 | 6.781918 | 0.000000 | 0 | 10 | 0.000000 | 0.000000 (30) |
| gear1_vs_gear5, FFmpeg | 300 | 6.781918 | 0.000000 | 0 | 10 | 0.000000 | 0.000000 (30) |

### Percentiles

| series | percentile | today | nearest-rank | linear | largest difference |
|---|---|---|---|---|---|
| gear4_vs_gear5, Mirage | p1 | 83.063809 | 83.015146 | 83.063322 | 0.048663 |
| gear4_vs_gear5, Mirage | p5 | 83.434353 | 83.421597 | 83.433715 | 0.012756 |
| gear4_vs_gear5, Mirage | p10 | 83.639752 | 83.631022 | 83.638879 | 0.008729 |
| gear4_vs_gear5, Mirage | p25 | 83.959014 | 83.912095 | 83.947284 | 0.046919 |
| gear4_vs_gear5, Mirage | p50 | 84.341770 | 84.324656 | 84.333213 | 0.017114 |
| gear4_vs_gear5, FFmpeg | p1 | 83.063809 | 83.015146 | 83.063322 | 0.048663 |
| gear4_vs_gear5, FFmpeg | p5 | 83.434353 | 83.421597 | 83.433715 | 0.012756 |
| gear4_vs_gear5, FFmpeg | p10 | 83.639752 | 83.631022 | 83.638879 | 0.008730 |
| gear4_vs_gear5, FFmpeg | p25 | 83.959014 | 83.912095 | 83.947284 | 0.046919 |
| gear4_vs_gear5, FFmpeg | p50 | 84.341770 | 84.324656 | 84.333213 | 0.017114 |
| gear3_vs_gear5, Mirage | p1 | 61.563144 | 61.545450 | 61.562967 | 0.017694 |
| gear3_vs_gear5, Mirage | p5 | 63.882209 | 63.859727 | 63.881085 | 0.022481 |
| gear3_vs_gear5, Mirage | p10 | 64.067368 | 64.044346 | 64.065066 | 0.023021 |
| gear3_vs_gear5, Mirage | p25 | 64.434036 | 64.433156 | 64.433816 | 0.000881 |
| gear3_vs_gear5, Mirage | p50 | 64.901025 | 64.898474 | 64.899749 | 0.002551 |
| gear3_vs_gear5, FFmpeg | p1 | 61.563144 | 61.545450 | 61.562967 | 0.017694 |
| gear3_vs_gear5, FFmpeg | p5 | 63.882209 | 63.859727 | 63.881085 | 0.022482 |
| gear3_vs_gear5, FFmpeg | p10 | 64.067368 | 64.044346 | 64.065066 | 0.023022 |
| gear3_vs_gear5, FFmpeg | p25 | 64.434036 | 64.433156 | 64.433816 | 0.000880 |
| gear3_vs_gear5, FFmpeg | p50 | 64.901025 | 64.898474 | 64.899749 | 0.002551 |
| gear2_vs_gear5, Mirage | p1 | 27.562687 | 27.479643 | 27.561856 | 0.083044 |
| gear2_vs_gear5, Mirage | p5 | 35.381663 | 35.356847 | 35.380422 | 0.024815 |
| gear2_vs_gear5, Mirage | p10 | 35.856534 | 35.815672 | 35.852448 | 0.040862 |
| gear2_vs_gear5, Mirage | p25 | 36.433393 | 36.396685 | 36.424216 | 0.036708 |
| gear2_vs_gear5, Mirage | p50 | 37.072260 | 37.059194 | 37.065727 | 0.013067 |
| gear2_vs_gear5, FFmpeg | p1 | 27.562687 | 27.479643 | 27.561857 | 0.083044 |
| gear2_vs_gear5, FFmpeg | p5 | 35.381663 | 35.356847 | 35.380422 | 0.024816 |
| gear2_vs_gear5, FFmpeg | p10 | 35.856534 | 35.815672 | 35.852448 | 0.040862 |
| gear2_vs_gear5, FFmpeg | p25 | 36.433393 | 36.396685 | 36.424216 | 0.036708 |
| gear2_vs_gear5, FFmpeg | p50 | 37.072260 | 37.059194 | 37.065727 | 0.013066 |
| gear1_vs_gear5, Mirage | p1 | 0.000000 | 0.000000 | 0.000000 | 0.000000 |
| gear1_vs_gear5, Mirage | p5 | 5.409786 | 5.393481 | 5.408971 | 0.016306 |
| gear1_vs_gear5, Mirage | p10 | 5.739043 | 5.707371 | 5.735876 | 0.031672 |
| gear1_vs_gear5, Mirage | p25 | 6.253595 | 6.249531 | 6.252579 | 0.004065 |
| gear1_vs_gear5, Mirage | p50 | 7.063352 | 7.060765 | 7.062059 | 0.002588 |
| gear1_vs_gear5, FFmpeg | p1 | 0.000000 | 0.000000 | 0.000000 | 0.000000 |
| gear1_vs_gear5, FFmpeg | p5 | 5.409786 | 5.393481 | 5.408971 | 0.016305 |
| gear1_vs_gear5, FFmpeg | p10 | 5.739043 | 5.707371 | 5.735876 | 0.031672 |
| gear1_vs_gear5, FFmpeg | p25 | 6.253595 | 6.249531 | 6.252579 | 0.004064 |
| gear1_vs_gear5, FFmpeg | p50 | 7.063352 | 7.060765 | 7.062059 | 0.002587 |

### Means

| series | mean | libvmaf's pooled mean | harmonic, shifted | harmonic, plain | frames at or below 0 | libvmaf's harmonic mean |
|---|---|---|---|---|---|---|
| gear4_vs_gear5, Mirage | 84.258060 | 84.258060 | 84.254740 | 84.254700 | 0 | - |
| gear4_vs_gear5, FFmpeg | 84.258060 | 84.258060 | 84.254740 | 84.254700 | 0 | 84.254740 |
| gear3_vs_gear5, Mirage | 64.843002 | 64.843002 | 64.830991 | 64.830796 | 0 | - |
| gear3_vs_gear5, FFmpeg | 64.843002 | 64.843002 | 64.830991 | 64.830796 | 0 | 64.830991 |
| gear2_vs_gear5, Mirage | 36.817663 | 36.817663 | 36.714504 | 36.710893 | 0 | - |
| gear2_vs_gear5, FFmpeg | 36.817663 | 36.817663 | 36.714504 | 36.710893 | 0 | 36.714504 |
| gear1_vs_gear5, Mirage | 6.781918 | 6.781918 | 5.439755 | undefined | 10 | - |
| gear1_vs_gear5, FFmpeg | 6.781918 | 6.781918 | 5.439755 | undefined | 10 | 5.439755 |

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
| gear4_vs_gear5, Mirage | mean | 84.25806028438433 | 84.25806028438433 | yes |
| gear4_vs_gear5, Mirage | harmonic_mean | 84.25474038010363 | 84.25474038010363 | yes |
| gear4_vs_gear5, Mirage | min | 79.6138323368845 | 79.6138323368845 | yes |
| gear4_vs_gear5, Mirage | min_without_first_frame | 82.96900123118027 | 82.96900123118027 | yes |
| gear4_vs_gear5, Mirage | p1 | 83.06332214560709 | 83.06332214560709 | yes |
| gear4_vs_gear5, Mirage | p5 | 83.43371510695304 | 83.43371510695304 | yes |
| gear4_vs_gear5, Mirage | p10 | 83.63887864587936 | 83.63887864587936 | yes |
| gear4_vs_gear5, Mirage | p25 | 83.94728432428214 | 83.94728432428214 | yes |
| gear4_vs_gear5, Mirage | p50 | 84.33321313174153 | 84.33321313174153 | yes |
| gear3_vs_gear5, Mirage | mean | 64.84300239221105 | 64.84300239221105 | yes |
| gear3_vs_gear5, Mirage | harmonic_mean | 64.83099102679758 | 64.83099102679758 | yes |
| gear3_vs_gear5, Mirage | min | 56.84452929878109 | 56.84452929878109 | yes |
| gear3_vs_gear5, Mirage | min_without_first_frame | 61.370428813368356 | 61.370428813368356 | yes |
| gear3_vs_gear5, Mirage | p1 | 61.562967176307566 | 61.562967176307566 | yes |
| gear3_vs_gear5, Mirage | p5 | 63.88108462155041 | 63.88108462155041 | yes |
| gear3_vs_gear5, Mirage | p10 | 64.06506553364387 | 64.06506553364387 | yes |
| gear3_vs_gear5, Mirage | p25 | 64.43381624055775 | 64.43381624055775 | yes |
| gear3_vs_gear5, Mirage | p50 | 64.89974942984824 | 64.89974942984824 | yes |
| gear2_vs_gear5, Mirage | mean | 36.81766318567117 | 36.81766318567117 | yes |
| gear2_vs_gear5, Mirage | harmonic_mean | 36.71450401292199 | 36.71450401292199 | yes |
| gear2_vs_gear5, Mirage | min | 23.488688685078102 | 23.488688685078102 | yes |
| gear2_vs_gear5, Mirage | min_without_first_frame | 27.36034402228314 | 27.36034402228314 | yes |
| gear2_vs_gear5, Mirage | p1 | 27.56185606129306 | 27.56185606129306 | yes |
| gear2_vs_gear5, Mirage | p5 | 35.380421992925115 | 35.380421992925115 | yes |
| gear2_vs_gear5, Mirage | p10 | 35.8524477460999 | 35.8524477460999 | yes |
| gear2_vs_gear5, Mirage | p25 | 36.424216030028 | 36.424216030028 | yes |
| gear2_vs_gear5, Mirage | p50 | 37.06572722621462 | 37.06572722621462 | yes |
| gear1_vs_gear5, Mirage | mean | 6.781917864454104 | 6.781917864454104 | yes |
| gear1_vs_gear5, Mirage | harmonic_mean | 5.439755283717558 | 5.439755283717558 | yes |
| gear1_vs_gear5, Mirage | min | 0.0 | 0.0 | yes |
| gear1_vs_gear5, Mirage | min_without_first_frame | 0.0 | 0.0 | yes |
| gear1_vs_gear5, Mirage | p1 | 0.0 | 0.0 | yes |
| gear1_vs_gear5, Mirage | p5 | 5.4089712005989465 | 5.4089712005989465 | yes |
| gear1_vs_gear5, Mirage | p10 | 5.735875609447621 | 5.735875609447621 | yes |
| gear1_vs_gear5, Mirage | p25 | 6.25257925520248 | 6.25257925520248 | yes |
| gear1_vs_gear5, Mirage | p50 | 7.062058614957513 | 7.062058614957513 | yes |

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
