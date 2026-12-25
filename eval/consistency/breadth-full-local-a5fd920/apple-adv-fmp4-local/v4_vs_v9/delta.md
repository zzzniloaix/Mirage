# v4_vs_v9: Mirage vs FFmpeg's libvmaf filter

**FAIL**:
- FRAME COUNT MISMATCH: Mirage scored 18000 frame pairs, FFmpeg 18001; only the 18000 pairs both scored are compared
- PAIRING MISMATCH: 0 of Mirage's 18000 pairs are not among FFmpeg's, and 1 of FFmpeg's 18001 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- 1 of 18000 frames have \|delta\| > 0.01

- Variant: plain FFmpeg: the section 5 comparison.
- Reference: http://127.0.0.1:8717/v9/prog_index.m3u8
- Distorted: http://127.0.0.1:8717/v4/prog_index.m3u8
- Frames: every frame pair.
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019).

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) | Mirage - FFmpeg |
|---|---|---|---|
| frame pairs scored | 18000 | 18001 | **MISMATCH** |
| pooled mean (libvmaf) | 83.070011 | 83.068846 | 0.001165 |
| pooled min (libvmaf) | 73.822986 | 67.858552 | 5.964434 |
| pooled harmonic mean (libvmaf) | 82.921265 | 82.919864 | 0.001401 |
| mean of the compared frames | 83.070011 | 83.069691 | 0.000319 |
| libvmaf version (run time) | 3.0.0 | 3.0.0 | |
| libvmaf package version | 3.1.0 | 3.1.0 | |
| libavutil version (run time) | 60.26.101 | 60.26.101 | |
| libavcodec version (run time) | 62.28.101 | 62.28.101 | |
| libavformat version (run time) | 62.12.101 | 62.12.101 | |
| libswscale version (run time) | 9.5.101 | 9.5.101 | |
| libavfilter version (run time) | 11.14.101 | 11.14.101 | |
| libavdevice version (run time) | - | 62.3.101 | |
| libswresample version (run time) | - | 6.3.101 | |
| exit status | 0 | 0 | |
| wall time, s | 232.8 | 231.2 | |

Pairing by timestamp (docs/DECISIONS.md D-028; eval/consistency/README.md): a pair of one side is a pair of the other when it has the same reference and distorted frames, by their positions in the inputs, and the same timestamps; the tolerance comes from the reference's frame rate in mirage_vmaf's alignment.

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) |
|---|---|---|
| rule | reference-timeline, grid: distorted | framesync: each distorted frame with the reference frame at or before its time; the last frame of an input that has ended repeated |
| times from each input's start (s) | reference 10.016667, distorted 10.033333; the report's alignment, start_from container | reference 10.016667, distorted 10.033333; its log's input starts |
| scored pairs | 18000 | 18001 |
| pairs both scored | 18000 | 18000 |
| pairs only this side scored | 0 | 1 |
| pairs both scored at other timestamps | 0 | 0 |
| reference frames in no pair | 18000 | 17999 |
| reference frames in more than one pair | 0 | 0 |
| distorted frames in no pair | 0 | 0 |
| distorted frames in more than one pair | 0 | 1 |
| pairs whose frames are more than the tolerance, 0.008333 s, apart | 0 | 1 |
| frames off the coarser grid (reference / distorted) | 18000 / 0 | - |
| distorted frames passed on unscored (no reference frame yet) | - | 0 |
| pairs a reference frame made after the distorted input ended | - | 1 |
| timestamp discontinuities | 0 found, none corrected | 0 corrected (its log) |
| libvmaf contexts | 1 | 1 |
| frames counted as failed | 0; failure rate 0, not above the threshold 0.01 | none: FFmpeg counts no failures |

Pairs only FFmpeg scored (its frame):
- 18000: reference 35999 (599.983333 s) with distorted 17999 (599.966667 s), made by the reference frame after the distorted input ended

Frames the two sides treat differently, Mirage's failures included (times from each input's start):

| input | frame | time (s) | Mirage | FFmpeg |
|---|---|---|---|---|
| reference | 35999 | 599.983333 | in no pair, not a failure | paired with distorted 17999 |
| distorted | 17999 | 599.966667 | paired with reference 35998 | paired with reference 35998, 35999 (in 2 pairs) |

Per frame, over the 18000 frame pairs both sides scored (by Mirage's pair index):
- max \|delta\|: 5.750931 (index 17999)
- mean \|delta\|: 0.000320
- mean delta: 0.000319
- frames with \|delta\| > 0.01: 1 (index 17999)

Largest \|delta\|:

| index | FFmpeg's frame | Mirage | FFmpeg | delta |
|---|---|---|---|---|
| 17999 | 17999 | 78.735483 | 72.984552 | 5.750931 |
| 3480 | 3480 | 75.279732 | 75.279732 | 0.000000 |
| 7916 | 7916 | 79.210744 | 79.210744 | 0.000000 |
| 7763 | 7763 | 83.074199 | 83.074199 | 0.000000 |
| 13282 | 13282 | 87.239519 | 87.239519 | 0.000000 |

FFmpeg's color handling (its verbose log; the lines are in ffmpeg_colorspace_lines.txt):
- filter graph input 0 (distorted): csp:unknown range:unknown
- filter graph input 1 (reference): csp:unknown range:unknown
- Parsed_scale_0: 768x432 yuv420p csp:unknown range:unknown -> 1920x1080 yuv420p csp:unknown range:unknown flags:0x00000004
- Converts: nothing besides the size

Mirage's color handling of the distorted frames (mirage_vmaf's report, dis_conversion; DECISIONS.md D-016):
- unknown/unknown -> unknown/unknown: matrix and range unchanged; 18000 pairs from index 0

Mirage's color handling of the reference frames (mirage_vmaf's report, ref_conversion; DECISIONS.md D-022):
- none: the reference's frames are used as they are

Inputs (ffprobe / mirage_vmaf's decoder):

| | reference | distorted |
|---|---|---|
| width | 1920 | 768 |
| height | 1080 | 432 |
| pix_fmt | yuv420p | yuv420p |
| color_space | None | None |
| color_range | None | None |
| color_primaries | None | None |
| color_trc | None | None |
| time_base | 1/60000 | 1/30000 |

mirage_vmaf: model vmaf_v0.6.1 (built-in), scaler bicubic, n_threads 4, n_subsample 1, libvmaf package 3.1.0, reference mode explicit-pair; reference PTS 10.016667 to 609.983333 s; pairs with different PTS: 18000.

Warnings:
- the two sides' pairing treats 2 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")

The commands are in cmd.txt, the raw outputs next to this file (eval/consistency/README.md lists them).
