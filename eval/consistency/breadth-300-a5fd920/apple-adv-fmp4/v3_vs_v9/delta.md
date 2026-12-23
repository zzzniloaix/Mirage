# v3_vs_v9: Mirage vs FFmpeg's libvmaf filter

**FAIL**:
- PAIRING MISMATCH: 150 of Mirage's 300 pairs are not among FFmpeg's, and 150 of FFmpeg's 300 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- 1 of 150 frames have \|delta\| > 0.01

- Variant: plain FFmpeg: the section 5 comparison.
- Reference: https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v9/prog_index.m3u8
- Distorted: https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v3/prog_index.m3u8
- Frames: the first 300 frame pairs.
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019).

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) | Mirage - FFmpeg |
|---|---|---|---|
| frame pairs scored | 300 | 300 |  |
| pooled mean (libvmaf) | 75.321956 | 44.404932 | 30.917024 |
| pooled min (libvmaf) | 64.677825 | 0.000000 | 64.677825 |
| pooled harmonic mean (libvmaf) | 75.117544 | 2.153867 | 72.963677 |
| mean of the compared frames | 75.210797 | 75.202696 | 0.008101 |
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
| wall time, s | 49.0 | 35.3 | |

Pairing by timestamp (docs/DECISIONS.md D-028; eval/consistency/README.md): a pair of one side is a pair of the other when it has the same reference and distorted frames, by their positions in the inputs, and the same timestamps; the tolerance comes from the reference's frame rate in mirage_vmaf's alignment.

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) |
|---|---|---|
| rule | reference-timeline, grid: distorted | framesync: each distorted frame with the reference frame at or before its time; the last frame of an input that has ended repeated |
| times from each input's start (s) | reference 10.016667, distorted 10.033333; the report's alignment, start_from container | reference 10.016667, distorted 10.033333; its log's input starts |
| scored pairs | 300 | 300 |
| pairs both scored | 150 | 150 |
| pairs only this side scored | 150 | 150 |
| pairs both scored at other timestamps | 0 | 0 |
| reference frames in no pair | 299 | 149 |
| reference frames in more than one pair | 0 | 1 |
| distorted frames in no pair | 0 | 0 |
| distorted frames in more than one pair | 0 | 0 |
| pairs whose frames are more than the tolerance, 0.008333 s, apart | 0 | 150 |
| frames off the coarser grid (reference / distorted) | 299 / 0 | - |
| distorted frames passed on unscored (no reference frame yet) | - | 0 |
| pairs a reference frame made after the distorted input ended | - | 0 |
| timestamp discontinuities | 0 found, none corrected | 0 corrected (its log) |
| libvmaf contexts | 1 | 1 |
| frames counted as failed | 0; failure rate 0, not above the threshold 0.01 | none: FFmpeg counts no failures |

Pairs only Mirage scored (its pair index):
- 150: reference 300 (5.000000 s) with distorted 150 (5.000000 s)
- 151: reference 302 (5.033333 s) with distorted 151 (5.033333 s)
- 152: reference 304 (5.066667 s) with distorted 152 (5.066667 s)
- 153: reference 306 (5.100000 s) with distorted 153 (5.100000 s)
- 154: reference 308 (5.133333 s) with distorted 154 (5.133333 s)
- 155: reference 310 (5.166667 s) with distorted 155 (5.166667 s)
- 156: reference 312 (5.200000 s) with distorted 156 (5.200000 s)
- 157: reference 314 (5.233333 s) with distorted 157 (5.233333 s)
- 158: reference 316 (5.266667 s) with distorted 158 (5.266667 s)
- 159: reference 318 (5.300000 s) with distorted 159 (5.300000 s)
- 160: reference 320 (5.333333 s) with distorted 160 (5.333333 s)
- 161: reference 322 (5.366667 s) with distorted 161 (5.366667 s)
- 162: reference 324 (5.400000 s) with distorted 162 (5.400000 s)
- 163: reference 326 (5.433333 s) with distorted 163 (5.433333 s)
- 164: reference 328 (5.466667 s) with distorted 164 (5.466667 s)
- 165: reference 330 (5.500000 s) with distorted 165 (5.500000 s)
- 166: reference 332 (5.533333 s) with distorted 166 (5.533333 s)
- 167: reference 334 (5.566667 s) with distorted 167 (5.566667 s)
- 168: reference 336 (5.600000 s) with distorted 168 (5.600000 s)
- 169: reference 338 (5.633333 s) with distorted 169 (5.633333 s)
- ... (130 more; all of them in delta.json)

Pairs only FFmpeg scored (its frame):
- 150: reference 299 (4.983333 s) with distorted 150 (5.000000 s)
- 151: reference 299 (4.983333 s) with distorted 151 (5.033333 s)
- 152: reference 299 (4.983333 s) with distorted 152 (5.066667 s)
- 153: reference 299 (4.983333 s) with distorted 153 (5.100000 s)
- 154: reference 299 (4.983333 s) with distorted 154 (5.133333 s)
- 155: reference 299 (4.983333 s) with distorted 155 (5.166667 s)
- 156: reference 299 (4.983333 s) with distorted 156 (5.200000 s)
- 157: reference 299 (4.983333 s) with distorted 157 (5.233333 s)
- 158: reference 299 (4.983333 s) with distorted 158 (5.266667 s)
- 159: reference 299 (4.983333 s) with distorted 159 (5.300000 s)
- 160: reference 299 (4.983333 s) with distorted 160 (5.333333 s)
- 161: reference 299 (4.983333 s) with distorted 161 (5.366667 s)
- 162: reference 299 (4.983333 s) with distorted 162 (5.400000 s)
- 163: reference 299 (4.983333 s) with distorted 163 (5.433333 s)
- 164: reference 299 (4.983333 s) with distorted 164 (5.466667 s)
- 165: reference 299 (4.983333 s) with distorted 165 (5.500000 s)
- 166: reference 299 (4.983333 s) with distorted 166 (5.533333 s)
- 167: reference 299 (4.983333 s) with distorted 167 (5.566667 s)
- 168: reference 299 (4.983333 s) with distorted 168 (5.600000 s)
- 169: reference 299 (4.983333 s) with distorted 169 (5.633333 s)
- ... (130 more; all of them in delta.json)

Frames the two sides treat differently, Mirage's failures included (times from each input's start):

| input | frame | time (s) | Mirage | FFmpeg |
|---|---|---|---|---|
| reference | 299 | 4.983333 | in no pair, not a failure | paired with distorted 150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271, 272, 273, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299 (in 150 pairs) |
| reference | 300 | - | paired with distorted 150 | not among its frames |
| reference | 302 | - | paired with distorted 151 | not among its frames |
| reference | 304 | - | paired with distorted 152 | not among its frames |
| reference | 306 | - | paired with distorted 153 | not among its frames |
| reference | 308 | - | paired with distorted 154 | not among its frames |
| reference | 310 | - | paired with distorted 155 | not among its frames |
| reference | 312 | - | paired with distorted 156 | not among its frames |
| reference | 314 | - | paired with distorted 157 | not among its frames |
| reference | 316 | - | paired with distorted 158 | not among its frames |
| reference | 318 | - | paired with distorted 159 | not among its frames |
| reference | 320 | - | paired with distorted 160 | not among its frames |
| reference | 322 | - | paired with distorted 161 | not among its frames |
| reference | 324 | - | paired with distorted 162 | not among its frames |
| reference | 326 | - | paired with distorted 163 | not among its frames |
| reference | 328 | - | paired with distorted 164 | not among its frames |
| reference | 330 | - | paired with distorted 165 | not among its frames |
| reference | 332 | - | paired with distorted 166 | not among its frames |
| reference | 334 | - | paired with distorted 167 | not among its frames |
| reference | 336 | - | paired with distorted 168 | not among its frames |
- ... (281 more; all of them in delta.json)

Per frame, over the 150 frame pairs both sides scored (by Mirage's pair index):
- max \|delta\|: 1.215205 (index 149)
- mean \|delta\|: 0.008102
- mean delta: 0.008101
- frames with \|delta\| > 0.01: 1 (index 149)

Largest \|delta\|:

| index | FFmpeg's frame | Mirage | FFmpeg | delta |
|---|---|---|---|---|
| 149 | 149 | 73.478584 | 72.263379 | 1.215205 |
| 144 | 144 | 78.455460 | 78.455460 | 0.000000 |
| 59 | 59 | 66.878551 | 66.878551 | 0.000000 |
| 57 | 57 | 70.538361 | 70.538361 | 0.000000 |
| 51 | 51 | 74.152869 | 74.152869 | 0.000000 |

FFmpeg's color handling (its verbose log; the lines are in ffmpeg_colorspace_lines.txt):
- filter graph input 0 (distorted): csp:unknown range:unknown
- filter graph input 1 (reference): csp:unknown range:unknown
- Parsed_scale_1: 640x360 yuv420p csp:unknown range:unknown -> 1920x1080 yuv420p csp:unknown range:unknown flags:0x00000004
- Converts: nothing besides the size

Mirage's color handling of the distorted frames (mirage_vmaf's report, dis_conversion; DECISIONS.md D-016):
- unknown/unknown -> unknown/unknown: matrix and range unchanged; 300 pairs from index 0

Mirage's color handling of the reference frames (mirage_vmaf's report, ref_conversion; DECISIONS.md D-022):
- none: the reference's frames are used as they are

Inputs (ffprobe / mirage_vmaf's decoder):

| | reference | distorted |
|---|---|---|
| width | 1920 | 640 |
| height | 1080 | 360 |
| pix_fmt | yuv420p | yuv420p |
| color_space | None | None |
| color_range | None | None |
| color_primaries | None | None |
| color_trc | None | None |
| time_base | 1/60000 | 1/30000 |

mirage_vmaf: model vmaf_v0.6.1 (built-in), scaler bicubic, n_threads 4, n_subsample 1, libvmaf package 3.1.0, reference mode explicit-pair; reference PTS 10.016667 to 19.983333 s; pairs with different PTS: 300.

Warnings:
- the two sides' pairing treats 301 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")

The commands are in cmd.txt, the raw outputs next to this file (eval/consistency/README.md lists them).
