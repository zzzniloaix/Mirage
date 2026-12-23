# b1427000_vs_b2962000: Mirage vs FFmpeg's libvmaf filter

**FAIL**:
- PAIRING MISMATCH: 592 of Mirage's 15552 pairs are not among FFmpeg's, and 592 of FFmpeg's 15552 not among Mirage's (the same pair: the same reference and distorted frames); only the pairs both scored are compared
- 456 of 14960 frames have \|delta\| > 0.01

- Variant: plain FFmpeg: the section 5 comparison.
- Reference: https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b2962000-video.m3u8
- Distorted: https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b1427000-video.m3u8
- Frames: every frame pair.
- A frame fails if \|delta\| > 0.01, with delta = Mirage - FFmpeg (docs/DECISIONS.md D-019).

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) | Mirage - FFmpeg |
|---|---|---|---|
| frame pairs scored | 15552 | 15552 |  |
| pooled mean (libvmaf) | 87.091129 | 84.349783 | 2.741346 |
| pooled min (libvmaf) | 32.079727 | 0.000000 | 32.079727 |
| pooled harmonic mean (libvmaf) | 86.354378 | 49.041723 | 37.312655 |
| mean of the compared frames | 87.141901 | 86.925890 | 0.216011 |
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
| wall time, s | 821.1 | 1472.2 | |

Pairing by timestamp (docs/DECISIONS.md D-028; eval/consistency/README.md): a pair of one side is a pair of the other when it has the same reference and distorted frames, by their positions in the inputs, and the same timestamps; the tolerance comes from the reference's frame rate in mirage_vmaf's alignment.

| | Mirage (mirage_vmaf) | FFmpeg (libvmaf filter) |
|---|---|---|
| rule | reference-timeline, grid: reference | framesync: each distorted frame with the reference frame at or before its time; the last frame of an input that has ended repeated |
| times from each input's start (s) | reference 0.042000, distorted 0.042000; the report's alignment, start_from container | reference 0.042000, distorted 0.042000; its log's input starts |
| scored pairs | 15552 | 15552 |
| pairs both scored | 14960 | 14960 |
| pairs only this side scored | 592 | 592 |
| pairs both scored at other timestamps | 0 | 0 |
| reference frames in no pair | 0 | 326 |
| reference frames in more than one pair | 0 | 326 |
| distorted frames in no pair | 0 | 0 |
| distorted frames in more than one pair | 0 | 0 |
| pairs whose frames are more than the tolerance, 0.020833 s, apart | 0 | 592 |
| frames off the coarser grid (reference / distorted) | 0 / 0 | - |
| distorted frames passed on unscored (no reference frame yet) | - | 0 |
| pairs a reference frame made after the distorted input ended | - | 0 |
| timestamp discontinuities | 0 found, none corrected | 0 corrected (its log) |
| libvmaf contexts | 1 | 1 |
| frames counted as failed | 0; failure rate 0, not above the threshold 0.01 | none: FFmpeg counts no failures |

Pairs only Mirage scored (its pair index):
- 596: reference 596 (24.833000 s) with distorted 596 (24.832667 s)
- 597: reference 597 (24.875333 s) with distorted 597 (24.874667 s)
- 598: reference 598 (24.916333 s) with distorted 598 (24.916000 s)
- 602: reference 602 (25.083000 s) with distorted 602 (25.082667 s)
- 603: reference 603 (25.125333 s) with distorted 603 (25.124667 s)
- 604: reference 604 (25.166333 s) with distorted 604 (25.166000 s)
- 608: reference 608 (25.333000 s) with distorted 608 (25.332667 s)
- 609: reference 609 (25.375333 s) with distorted 609 (25.374667 s)
- 610: reference 610 (25.416333 s) with distorted 610 (25.416000 s)
- 614: reference 614 (25.583000 s) with distorted 614 (25.582667 s)
- 615: reference 615 (25.625333 s) with distorted 615 (25.624667 s)
- 616: reference 616 (25.666333 s) with distorted 616 (25.666000 s)
- 620: reference 620 (25.833000 s) with distorted 620 (25.832667 s)
- 621: reference 621 (25.875333 s) with distorted 621 (25.874667 s)
- 626: reference 626 (26.083000 s) with distorted 626 (26.082667 s)
- 627: reference 627 (26.125333 s) with distorted 627 (26.124667 s)
- 628: reference 628 (26.166333 s) with distorted 628 (26.166000 s)
- 632: reference 632 (26.333000 s) with distorted 632 (26.332667 s)
- 633: reference 633 (26.375333 s) with distorted 633 (26.374667 s)
- 634: reference 634 (26.416333 s) with distorted 634 (26.416000 s)
- ... (572 more; all of them in delta.json)

Pairs only FFmpeg scored (its frame):
- 596: reference 595 (24.790667 s) with distorted 596 (24.832667 s)
- 597: reference 596 (24.833000 s) with distorted 597 (24.874667 s)
- 598: reference 597 (24.875333 s) with distorted 598 (24.916000 s)
- 602: reference 601 (25.041000 s) with distorted 602 (25.082667 s)
- 603: reference 602 (25.083000 s) with distorted 603 (25.124667 s)
- 604: reference 603 (25.125333 s) with distorted 604 (25.166000 s)
- 608: reference 607 (25.291000 s) with distorted 608 (25.332667 s)
- 609: reference 608 (25.333000 s) with distorted 609 (25.374667 s)
- 610: reference 609 (25.375333 s) with distorted 610 (25.416000 s)
- 614: reference 613 (25.541000 s) with distorted 614 (25.582667 s)
- 615: reference 614 (25.583000 s) with distorted 615 (25.624667 s)
- 616: reference 615 (25.625333 s) with distorted 616 (25.666000 s)
- 620: reference 619 (25.791000 s) with distorted 620 (25.832667 s)
- 621: reference 620 (25.833000 s) with distorted 621 (25.874667 s)
- 626: reference 625 (26.040667 s) with distorted 626 (26.082667 s)
- 627: reference 626 (26.083000 s) with distorted 627 (26.124667 s)
- 628: reference 627 (26.125333 s) with distorted 628 (26.166000 s)
- 632: reference 631 (26.291000 s) with distorted 632 (26.332667 s)
- 633: reference 632 (26.333000 s) with distorted 633 (26.374667 s)
- 634: reference 633 (26.375333 s) with distorted 634 (26.416000 s)
- ... (572 more; all of them in delta.json)

Frames the two sides treat differently, Mirage's failures included (times from each input's start):

| input | frame | time (s) | Mirage | FFmpeg |
|---|---|---|---|---|
| reference | 595 | 24.790667 | paired with distorted 595 | paired with distorted 595, 596 (in 2 pairs) |
| reference | 596 | 24.833000 | paired with distorted 596 | paired with distorted 597 |
| reference | 597 | 24.875333 | paired with distorted 597 | paired with distorted 598 |
| reference | 598 | 24.916333 | paired with distorted 598 | in no pair |
| reference | 601 | 25.041000 | paired with distorted 601 | paired with distorted 601, 602 (in 2 pairs) |
| reference | 602 | 25.083000 | paired with distorted 602 | paired with distorted 603 |
| reference | 603 | 25.125333 | paired with distorted 603 | paired with distorted 604 |
| reference | 604 | 25.166333 | paired with distorted 604 | in no pair |
| reference | 607 | 25.291000 | paired with distorted 607 | paired with distorted 607, 608 (in 2 pairs) |
| reference | 608 | 25.333000 | paired with distorted 608 | paired with distorted 609 |
| reference | 609 | 25.375333 | paired with distorted 609 | paired with distorted 610 |
| reference | 610 | 25.416333 | paired with distorted 610 | in no pair |
| reference | 613 | 25.541000 | paired with distorted 613 | paired with distorted 613, 614 (in 2 pairs) |
| reference | 614 | 25.583000 | paired with distorted 614 | paired with distorted 615 |
| reference | 615 | 25.625333 | paired with distorted 615 | paired with distorted 616 |
| reference | 616 | 25.666333 | paired with distorted 616 | in no pair |
| reference | 619 | 25.791000 | paired with distorted 619 | paired with distorted 619, 620 (in 2 pairs) |
| reference | 620 | 25.833000 | paired with distorted 620 | paired with distorted 621 |
| reference | 621 | 25.875333 | paired with distorted 621 | in no pair |
| reference | 625 | 26.040667 | paired with distorted 625 | paired with distorted 625, 626 (in 2 pairs) |
- ... (1490 more; the first 1000 in delta.json)

Per frame, over the 14960 frame pairs both sides scored (by Mirage's pair index):
- max \|delta\|: 29.042203 (index 730)
- mean \|delta\|: 0.232893
- mean delta: 0.216011
- frames with \|delta\| > 0.01: 456 (index 595, 601, 607, 613, 619, 625, 631, 635, 637, 641, 643, 649, 653, 655, 672, 685, 687, 701, 715, 722, ... (410 more runs; all of them in delta.json))

Largest \|delta\|:

| index | FFmpeg's frame | Mirage | FFmpeg | delta |
|---|---|---|---|---|
| 730 | 730 | 100.000000 | 70.957797 | 29.042203 |
| 726 | 726 | 100.000000 | 71.664418 | 28.335582 |
| 722 | 722 | 100.000000 | 72.718729 | 27.281271 |
| 7627 | 7627 | 93.719717 | 67.160438 | 26.559279 |
| 7596 | 7596 | 88.708264 | 62.415278 | 26.292986 |

FFmpeg's color handling (its verbose log; the lines are in ffmpeg_colorspace_lines.txt):
- filter graph input 0 (distorted): csp:bt709 range:tv
- filter graph input 1 (reference): csp:bt709 range:tv
- Parsed_scale_0: 768x432 yuv420p csp:bt709 range:tv -> 1280x720 yuv420p csp:bt709 range:tv flags:0x00000004
- Converts: nothing besides the size

Mirage's color handling of the distorted frames (mirage_vmaf's report, dis_conversion; DECISIONS.md D-016):
- bt709/tv -> bt709/tv: matrix and range unchanged; 15552 pairs from index 0

Mirage's color handling of the reference frames (mirage_vmaf's report, ref_conversion; DECISIONS.md D-022):
- none: the reference's frames are used as they are

Inputs (ffprobe / mirage_vmaf's decoder):

| | reference | distorted |
|---|---|---|
| width | 1280 | 768 |
| height | 720 | 432 |
| pix_fmt | yuv420p | yuv420p |
| color_space | bt709 | bt709 |
| color_range | tv | tv |
| color_primaries | bt709 | bt709 |
| color_trc | bt709 | bt709 |
| time_base | 1/90000 | 1/90000 |

mirage_vmaf: model vmaf_v0.6.1 (built-in), scaler bicubic, n_threads 4, n_subsample 1, libvmaf package 3.1.0, reference mode explicit-pair; reference PTS 0.042000 to 648.000333 s; pairs with different PTS: 1155.

Warnings:
- the two sides' pairing treats 1510 frames differently, Mirage's failures included (the pair's delta.md, "Pairing by timestamp")

The commands are in cmd.txt, the raw outputs next to this file (eval/consistency/README.md lists them).
