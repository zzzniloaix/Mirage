# breadth-ladder-300-a5fd920: ladder mode on two ladders, first 300 frames, with the mirage_vmaf of a5fd920

Made on 2026-12-23 from the files of the runs in this directory, by the commands of `checks.txt`, whose output has every number of the tables; `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", says what they show and what they do not. "Equal at FFmpeg's 6 decimals" counts, of the pairs both sides scored (the same reference and distorted frames by their positions in the inputs), those whose Mirage score, written with six decimals, is the score of FFmpeg's libvmaf log. The tool's reports carry wall times and the runs' start and end; the machine was not quiet, and none of them is a measurement.

### `apple-adv-fmp4/`

- Command: `python3 -I -B eval/consistency/ladder_check.py <mirage_vmaf> <out_dir> --ladder https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/master.m3u8 --pairs eval/consistency/pairs/apple_adv_fmp4.txt --frames 300 --scaler bicubic --model vmaf_v0.6.1 --jobs 1 --ladder-jobs 2 --timeout 21600`
- Multivariant playlist: https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/master.m3u8 (sha256 0bea46a8a069e3b9de0e34a58b027e3432d58eacc6cd9619a68c17563372b8f9), 24 entries; reference (top-rung): https://devstreaming-cdn.apple.com/videos/streaming/examples/img_bipbop_adv_example_fmp4/v9/prog_index.m3u8; 7 pairs, entries skipped: 0; warnings of the ladder report: none.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- `ladder_check.py`'s verdict: **FAIL**; problems: v8_vs_v9: the ladder's pair differs in alignment; v7_vs_v9: the ladder's pair differs in alignment; v6_vs_v9: the ladder's pair differs in alignment; v5_vs_v9: the ladder's pair differs in alignment; v4_vs_v9: the ladder's pair differs in warnings, pooled, alignment, frames; v3_vs_v9: the ladder's pair differs in warnings, pooled, alignment, frames; v2_vs_v9: the ladder's pair differs in warnings, pooled, alignment, frames.
- FFmpeg's side is that of the delta run `eval/consistency/breadth-300-a5fd920/apple-adv-fmp4`.

| pair | `ladder_check.py`: the ladder's pair against the pair scored on its own | keys that differ | frames, ladder / alone | frames the same, value for value | time origin, ladder / alone | first PTS, reference / distorted | first pair of the ladder: reference with distorted | frames failed to pair, ladder / alone | by the distorted frame, ladder's score higher / lower / the same as alone | largest difference | pooled mean, ladder / alone | ladder against FFmpeg: pairs, ladder / FFmpeg / both | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `v8_vs_v9` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.016667 / 10.016667 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 99.512447 / 99.512447 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `v7_vs_v9` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.016667 / 10.016667 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 99.313868 / 99.313868 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `v6_vs_v9` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.016667 / 10.016667 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 92.707335 / 92.707335 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `v5_vs_v9` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.016667 / 10.016667 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 85.685155 / 85.685155 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `v4_vs_v9` | DIFFERS | warnings, pooled, alignment, frames | 300 / 300 | 0 | common / input-start | 10.016667 / 10.033333 | 1 with 0 | 0 / 0 | 0 / 300 / 0 | 27.031088 | 72.727043 / 83.067515 | 300 / 300 / 0 | 0 of 0 | - | 0 |
| `v3_vs_v9` | DIFFERS | warnings, pooled, alignment, frames | 300 / 300 | 0 | common / input-start | 10.016667 / 10.033333 | 1 with 0 | 0 / 0 | 0 / 300 / 0 | 24.367793 | 65.971674 / 75.321956 | 300 / 300 / 0 | 0 of 0 | - | 0 |
| `v2_vs_v9` | DIFFERS | warnings, pooled, alignment, frames | 300 / 300 | 0 | common / input-start | 10.016667 / 10.033333 | 1 with 0 | 0 / 0 | 0 / 300 / 0 | 18.857146 | 49.101687 / 56.627027 | 300 / 300 / 0 | 0 of 0 | - | 0 |

### `elephants-dream-ts/`

- Command: `python3 -I -B eval/consistency/ladder_check.py <mirage_vmaf> <out_dir> --ladder https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/index.m3u8 --pairs eval/consistency/pairs/elephants_dream_v4.txt --frames 300 --scaler bicubic --model vmaf_v0.6.1 --jobs 1 --ladder-jobs 2 --timeout 21600`
- Multivariant playlist: https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/index.m3u8 (sha256 c4f38ad415a042a108bf0f269e91dc81f6f807b6f381ac2512f610a2c63fa39d), 4 entries; reference (top-rung): https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b2962000-video.m3u8; 3 pairs, entries skipped: 0; warnings of the ladder report: none.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- `ladder_check.py`'s verdict: **FAIL**; problems: b1427000_vs_b2962000: the ladder's pair differs in alignment; b688000_vs_b2962000: the ladder's pair differs in alignment; b331000_vs_b2962000: the ladder's pair differs in alignment.
- FFmpeg's side is that of the delta run `eval/consistency/breadth-300-a5fd920/elephants-dream-ts`.

| pair | `ladder_check.py`: the ladder's pair against the pair scored on its own | keys that differ | frames, ladder / alone | frames the same, value for value | time origin, ladder / alone | first PTS, reference / distorted | first pair of the ladder: reference with distorted | frames failed to pair, ladder / alone | by the distorted frame, ladder's score higher / lower / the same as alone | largest difference | pooled mean, ladder / alone | ladder against FFmpeg: pairs, ladder / FFmpeg / both | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `b1427000_vs_b2962000` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 0.042000 / 0.042000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 89.816518 / 89.816518 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `b688000_vs_b2962000` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 0.042000 / 0.042000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 74.710433 / 74.710433 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `b331000_vs_b2962000` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 0.042000 / 0.042000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 49.834327 / 49.834327 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |

