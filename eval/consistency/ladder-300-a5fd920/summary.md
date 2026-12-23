# ladder-300-a5fd920: the ladder check on bipbop 16x9, first 300 frames, with the mirage_vmaf of a5fd920

Made on 2026-12-23 from the files of the runs in this directory, by the commands of `checks.txt`, whose output has every number of the tables; `eval/consistency/README.md`, "The check at `a5fd920` and on other inputs", says what they show and what they do not. "Equal at FFmpeg's 6 decimals" counts, of the pairs both sides scored (the same reference and distorted frames by their positions in the inputs), those whose Mirage score, written with six decimals, is the score of FFmpeg's libvmaf log. The tool's reports carry wall times and the runs' start and end; the machine was not quiet, and none of them is a measurement.

### `top-rung/`

- Command: `python3 -I -B eval/consistency/ladder_check.py <mirage_vmaf> <out_dir> --ladder https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/bipbop_16x9_variant.m3u8 --pairs eval/consistency/pairs/bipbop16x9.txt --frames 300 --scaler bicubic --model vmaf_v0.6.1 --jobs 1 --timeout 21600`
- Multivariant playlist: https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/bipbop_16x9_variant.m3u8 (sha256 abccb34314f7228107ed03077c5150424a3aecff0275767a6b7f64c0fd99ff36), 6 entries; reference (top-rung): https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/gear5/prog_index.m3u8; 4 pairs, entries skipped: 1; warnings of the ladder report: none.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea.
- Code: commit a5fd92079ce24d879656d8a3cf041ce53a33a48c at the start, a5fd92079ce24d879656d8a3cf041ce53a33a48c at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- `ladder_check.py`'s verdict: **FAIL**; problems: gear4_vs_gear5: the ladder's pair differs in alignment; gear3_vs_gear5: the ladder's pair differs in alignment; gear2_vs_gear5: the ladder's pair differs in alignment; gear1_vs_gear5: the ladder's pair differs in alignment.
- FFmpeg's side is that of the delta run `eval/consistency/defaults-300-a5fd920/plain`.

| pair | `ladder_check.py`: the ladder's pair against the pair scored on its own | keys that differ | frames, ladder / alone | frames the same, value for value | time origin, ladder / alone | first PTS, reference / distorted | first pair of the ladder: reference with distorted | frames failed to pair, ladder / alone | by the distorted frame, ladder's score higher / lower / the same as alone | largest difference | pooled mean, ladder / alone | ladder against FFmpeg: pairs, ladder / FFmpeg / both | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `gear4_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 84.258060 / 84.258060 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `gear3_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 64.843002 / 64.843002 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `gear2_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 36.817663 / 36.817663 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `gear1_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 6.781918 / 6.781918 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |

### `top-rung-after-p108/`

- Command: `python3 -I -B eval/consistency/ladder_check.py <mirage_vmaf> <out_dir> --ladder https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/bipbop_16x9_variant.m3u8 --pairs eval/consistency/pairs/bipbop16x9.txt --frames 300 --scaler bicubic --model vmaf_v0.6.1 --jobs 1 --timeout 21600`
- Multivariant playlist: https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/bipbop_16x9_variant.m3u8 (sha256 abccb34314f7228107ed03077c5150424a3aecff0275767a6b7f64c0fd99ff36), 6 entries; reference (top-rung): https://devstreaming-cdn.apple.com/videos/streaming/examples/bipbop_16x9/gear5/prog_index.m3u8; 4 pairs, entries skipped: 1; warnings of the ladder report: none.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the start, a582b9a00ac564138d6c7c8b97cc4db15e70b672 at the end; the working tree was clean at the start and clean at the end. Run on 2026-12-23 (UTC).
- `ladder_check.py`'s verdict: **FAIL**; problems: gear4_vs_gear5: the ladder's pair differs in alignment; gear3_vs_gear5: the ladder's pair differs in alignment; gear2_vs_gear5: the ladder's pair differs in alignment; gear1_vs_gear5: the ladder's pair differs in alignment.
- FFmpeg's side is that of the delta run `eval/consistency/defaults-300-a5fd920/plain`.

| pair | `ladder_check.py`: the ladder's pair against the pair scored on its own | keys that differ | frames, ladder / alone | frames the same, value for value | time origin, ladder / alone | first PTS, reference / distorted | first pair of the ladder: reference with distorted | frames failed to pair, ladder / alone | by the distorted frame, ladder's score higher / lower / the same as alone | largest difference | pooled mean, ladder / alone | ladder against FFmpeg: pairs, ladder / FFmpeg / both | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `gear4_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 84.258060 / 84.258060 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `gear3_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 64.843002 / 64.843002 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `gear2_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 36.817663 / 36.817663 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |
| `gear1_vs_gear5` | DIFFERS | alignment | 300 / 300 | 300 | common / input-start | 10.000000 / 10.000000 | 0 with 0 | 0 / 0 | 0 / 0 / 300 | 0.000000 | 6.781918 / 6.781918 | 300 / 300 / 300 | 300 of 300 | 0.000000 | 0 |

