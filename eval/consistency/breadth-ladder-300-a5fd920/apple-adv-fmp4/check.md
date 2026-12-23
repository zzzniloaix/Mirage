# Ladder check: mirage_vmaf --ladder against the pairs scored one by one

**FAIL**: see the problems below.

- Ladder: https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/master.m3u8; reference mode top-rung.
- Pairs file: eval/consistency/pairs/apple_adv_fmp4.txt (sha256 c3dd0711d104aef5f77fecd87282b8d492a7368fecc7f255323fcd522cacbebc).
- Settings given to every run: --frames 300 --scaler bicubic --model vmaf_v0.6.1.
- Compared, value for value, for each pair: scored_as, dis_conversion, ref_conversion, warnings, frames_scored, pooled, alignment, ref, dis, frames; and of each run: tool, libvmaf_version, libvmaf_package_version, ffmpeg_libraries, config_file, model, model_source, model_sha256, scaler, n_threads, n_subsample, frame_limit.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672; the working tree was clean at the start of the run and clean at its end (environment.txt).
- Run: 2026-12-23T06:10:19Z to 2026-12-23T06:13:01Z (UTC).

## Problems

- v8_vs_v9: the ladder's pair differs in alignment
- v7_vs_v9: the ladder's pair differs in alignment
- v6_vs_v9: the ladder's pair differs in alignment
- v5_vs_v9: the ladder's pair differs in alignment
- v4_vs_v9: the ladder's pair differs in warnings, pooled, alignment, frames
- v3_vs_v9: the ladder's pair differs in warnings, pooled, alignment, frames
- v2_vs_v9: the ladder's pair differs in warnings, pooled, alignment, frames

## The pairs

| pair | ladder pair | entries | frames, ladder / alone | the same | differing | frames that differ |
|---|---|---|---|---|---|---|
| v8_vs_v9 | 1 | 2, 10, 18 | 300 / 300 | DIFFERS | alignment | 0 |
| v7_vs_v9 | 2 | 3, 11, 19 | 300 / 300 | DIFFERS | alignment | 0 |
| v6_vs_v9 | 3 | 4, 12, 20 | 300 / 300 | DIFFERS | alignment | 0 |
| v5_vs_v9 | 0 | 0, 8, 16 | 300 / 300 | DIFFERS | alignment | 0 |
| v4_vs_v9 | 4 | 5, 13, 21 | 300 / 300 | DIFFERS | warnings, pooled, alignment, frames | 300 |
| v3_vs_v9 | 5 | 6, 14, 22 | 300 / 300 | DIFFERS | warnings, pooled, alignment, frames | 300 |
| v2_vs_v9 | 6 | 7, 15, 23 | 300 / 300 | DIFFERS | warnings, pooled, alignment, frames | 300 |

## The ladder

Master playlist https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/master.m3u8, read from https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/master.m3u8, sha256 0bea46a8a069e3b9de0e34a58b027e3432d58eacc6cd9619a68c17563372b8f9. Reference (top-rung): https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v9/prog_index.m3u8.

| entry | line | URI | BANDWIDTH | RESOLUTION | CODECS | video | role |
|---|---|---|---|---|---|---|---|
| 0 | 6 | v5/prog_index.m3u8 | 2177116 | 960x540 | avc1.640020,mp4a.40.2 | yes | pair 0 |
| 1 | 8 | v9/prog_index.m3u8 | 8001098 | 1920x1080 | avc1.64002a,mp4a.40.2 | yes | reference |
| 2 | 10 | v8/prog_index.m3u8 | 6312875 | 1920x1080 | avc1.64002a,mp4a.40.2 | yes | pair 1 |
| 3 | 12 | v7/prog_index.m3u8 | 4943747 | 1920x1080 | avc1.64002a,mp4a.40.2 | yes | pair 2 |
| 4 | 14 | v6/prog_index.m3u8 | 3216424 | 1280x720 | avc1.640020,mp4a.40.2 | yes | pair 3 |
| 5 | 16 | v4/prog_index.m3u8 | 1268994 | 768x432 | avc1.64001e,mp4a.40.2 | yes | pair 4 |
| 6 | 18 | v3/prog_index.m3u8 | 902298 | 640x360 | avc1.64001e,mp4a.40.2 | yes | pair 5 |
| 7 | 20 | v2/prog_index.m3u8 | 541052 | 480x270 | avc1.640015,mp4a.40.2 | yes | pair 6 |
| 8 | 24 | v5/prog_index.m3u8 | 2399619 | 960x540 | avc1.640020,ac-3 | yes | pair 0 |
| 9 | 26 | v9/prog_index.m3u8 | 8223601 | 1920x1080 | avc1.64002a,ac-3 | yes | reference |
| 10 | 28 | v8/prog_index.m3u8 | 6535378 | 1920x1080 | avc1.64002a,ac-3 | yes | pair 1 |
| 11 | 30 | v7/prog_index.m3u8 | 5166250 | 1920x1080 | avc1.64002a,ac-3 | yes | pair 2 |
| 12 | 32 | v6/prog_index.m3u8 | 3438927 | 1280x720 | avc1.640020,ac-3 | yes | pair 3 |
| 13 | 34 | v4/prog_index.m3u8 | 1491497 | 768x432 | avc1.64001e,ac-3 | yes | pair 4 |
| 14 | 36 | v3/prog_index.m3u8 | 1124801 | 640x360 | avc1.64001e,ac-3 | yes | pair 5 |
| 15 | 38 | v2/prog_index.m3u8 | 763555 | 480x270 | avc1.640015,ac-3 | yes | pair 6 |
| 16 | 42 | v5/prog_index.m3u8 | 2207619 | 960x540 | avc1.640020,ec-3 | yes | pair 0 |
| 17 | 44 | v9/prog_index.m3u8 | 8031601 | 1920x1080 | avc1.64002a,ec-3 | yes | reference |
| 18 | 46 | v8/prog_index.m3u8 | 6343378 | 1920x1080 | avc1.64002a,ec-3 | yes | pair 1 |
| 19 | 48 | v7/prog_index.m3u8 | 4974250 | 1920x1080 | avc1.64002a,ec-3 | yes | pair 2 |
| 20 | 50 | v6/prog_index.m3u8 | 3246927 | 1280x720 | avc1.640020,ec-3 | yes | pair 3 |
| 21 | 52 | v4/prog_index.m3u8 | 1299497 | 768x432 | avc1.64001e,ec-3 | yes | pair 4 |
| 22 | 54 | v3/prog_index.m3u8 | 932801 | 640x360 | avc1.64001e,ec-3 | yes | pair 5 |
| 23 | 56 | v2/prog_index.m3u8 | 571555 | 480x270 | avc1.640015,ec-3 | yes | pair 6 |

| ladder pair | entries | distorted | frames scored | pooled mean |
|---|---|---|---|---|
| 0 | 0, 8, 16 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v5/prog_index.m3u8 | 300 | 85.685155 |
| 1 | 2, 10, 18 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v8/prog_index.m3u8 | 300 | 99.512447 |
| 2 | 3, 11, 19 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v7/prog_index.m3u8 | 300 | 99.313868 |
| 3 | 4, 12, 20 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v6/prog_index.m3u8 | 300 | 92.707335 |
| 4 | 5, 13, 21 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v4/prog_index.m3u8 | 300 | 72.727043 |
| 5 | 6, 14, 22 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v3/prog_index.m3u8 | 300 | 65.971674 |
| 6 | 7, 15, 23 | https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v2/prog_index.m3u8 | 300 | 49.101687 |

Warnings of the ladder report: none.

Each run's directory has its command (cmd.txt), mirage_vmaf's report (mirage.json) and its output; environment.txt records the machine, the program and the git state; SHA256SUMS covers every file.
