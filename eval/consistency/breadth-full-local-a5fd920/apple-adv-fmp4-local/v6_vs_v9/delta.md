# v6_vs_v9: Mirage vs FFmpeg's libvmaf filter

**PASS**

- Variant: plain FFmpeg: the section 5 comparison.
- Reference: http://127.0.0.1:8717/v9/prog_index.m3u8
- Distorted: http://127.0.0.1:8717/v6/prog_index.m3u8
- Frames: every frame pair.
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019).

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) | Mirage - FFmpeg |
|---|---|---|---|
| frame pairs scored | 36000 | 36000 |  |
| pooled mean (libvmaf) | 92.670188 | 92.670188 | 0.000000 |
| pooled min (libvmaf) | 86.413874 | 86.413874 | 0.000000 |
| pooled harmonic mean (libvmaf) | 92.616844 | 92.616844 | 0.000000 |
| mean of the compared frames | 92.670188 | 92.670188 | 0.000000 |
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
| wall time, s | 472.6 | 470.6 | |

Pairing by timestamp (docs/DECISIONS.md D-028; eval/consistency/README.md): a pair of one side is a pair of the other when it has the same reference and distorted frames, by their positions in the inputs, and the same timestamps; the tolerance comes from the reference's frame rate in mirage_vmaf's alignment.

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) |
|---|---|---|
| rule | reference-timeline, grid: reference | framesync: each distorted frame with the reference frame at or before its time; the last frame of an input that has ended repeated |
| times from each input's start (s) | reference 10.016667, distorted 10.016667; the report's alignment, start_from container | reference 10.016667, distorted 10.016667; its log's input starts |
| scored pairs | 36000 | 36000 |
| pairs both scored | 36000 | 36000 |
| pairs only this side scored | 0 | 0 |
| pairs both scored at other timestamps | 0 | 0 |
| reference frames in no pair | 0 | 0 |
| reference frames in more than one pair | 0 | 0 |
| distorted frames in no pair | 0 | 0 |
| distorted frames in more than one pair | 0 | 0 |
| pairs whose frames are more than the tolerance, 0.008333 s, apart | 0 | 0 |
| frames off the coarser grid (reference / distorted) | 0 / 0 | - |
| distorted frames passed on unscored (no reference frame yet) | - | 0 |
| pairs a reference frame made after the distorted input ended | - | 0 |
| timestamp discontinuities | 0 found, none corrected | 0 corrected (its log) |
| libvmaf contexts | 1 | 1 |
| frames counted as failed | 0; failure rate 0, not above the threshold 0.01 | none: FFmpeg counts no failures |

Per frame, over the 36000 frame pairs both sides scored (by Mirage's pair index):
- max \|delta\|: 0.000000 (index 4731)
- mean \|delta\|: 0.000000
- mean delta: 0.000000
- frames with \|delta\| > 0.01: 0

Largest \|delta\|:

| index | FFmpeg's frame | Mirage | FFmpeg | delta |
|---|---|---|---|---|
| 4731 | 4731 | 91.120782 | 91.120782 | 0.000000 |
| 25958 | 25958 | 94.538856 | 94.538856 | 0.000000 |
| 30511 | 30511 | 94.906964 | 94.906964 | 0.000000 |
| 19050 | 19050 | 95.167420 | 95.167420 | 0.000000 |
| 24460 | 24460 | 92.103906 | 92.103906 | 0.000000 |

FFmpeg's color handling (its verbose log; the lines are in ffmpeg_colorspace_lines.txt):
- filter graph input 0 (distorted): csp:unknown range:unknown
- filter graph input 1 (reference): csp:unknown range:unknown
- Parsed_scale_0: 1280x720 yuv420p csp:unknown range:unknown -> 1920x1080 yuv420p csp:unknown range:unknown flags:0x00000004
- Converts: nothing besides the size

Mirage's color handling of the distorted frames (mirage_vmaf's report, dis_conversion; DECISIONS.md D-016):
- unknown/unknown -> unknown/unknown: matrix and range unchanged; 36000 pairs from index 0

Mirage's color handling of the reference frames (mirage_vmaf's report, ref_conversion; DECISIONS.md D-022):
- none: the reference's frames are used as they are

Inputs (ffprobe / mirage_vmaf's decoder):

| | reference | distorted |
|---|---|---|
| width | 1920 | 1280 |
| height | 1080 | 720 |
| pix_fmt | yuv420p | yuv420p |
| color_space | None | None |
| color_range | None | None |
| color_primaries | None | None |
| color_trc | None | None |
| time_base | 1/60000 | 1/60000 |

mirage_vmaf: model vmaf_v0.6.1 (built-in), scaler bicubic, n_threads 4, n_subsample 1, libvmaf package 3.1.0, reference mode explicit-pair; reference PTS 10.016667 to 610.000000 s; pairs with different PTS: 0.

The commands are in cmd.txt, the raw outputs next to this file (eval/consistency/README.md lists them).
