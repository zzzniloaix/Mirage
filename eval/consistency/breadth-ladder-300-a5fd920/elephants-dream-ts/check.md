# Ladder check: mirage_vmaf --ladder against the pairs scored one by one

**FAIL**: see the problems below.

- Ladder: https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/index.m3u8; reference mode top-rung.
- Pairs file: eval/consistency/pairs/elephants_dream_v4.txt (sha256 bfc4e4626e4a45daaacd90ff9603937e78780a1db94aa1d00954bf010386d958).
- Settings given to every run: --frames 300 --scaler bicubic --model vmaf_v0.6.1.
- Compared, value for value, for each pair: scored_as, dis_conversion, ref_conversion, warnings, frames_scored, pooled, alignment, ref, dis, frames; and of each run: tool, libvmaf_version, libvmaf_package_version, ffmpeg_libraries, config_file, model, model_source, model_sha256, scaler, n_threads, n_subsample, frame_limit.
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea.
- Code: commit a582b9a00ac564138d6c7c8b97cc4db15e70b672; the working tree was clean at the start of the run and clean at its end (environment.txt).
- Run: 2026-12-23T06:08:57Z to 2026-12-23T06:10:19Z (UTC).

## Problems

- b1427000_vs_b2962000: the ladder's pair differs in alignment
- b688000_vs_b2962000: the ladder's pair differs in alignment
- b331000_vs_b2962000: the ladder's pair differs in alignment

## The pairs

| pair | ladder pair | entries | frames, ladder / alone | the same | differing | frames that differ |
|---|---|---|---|---|---|---|
| b1427000_vs_b2962000 | 0 | 1 | 300 / 300 | DIFFERS | alignment | 0 |
| b688000_vs_b2962000 | 1 | 2 | 300 / 300 | DIFFERS | alignment | 0 |
| b331000_vs_b2962000 | 2 | 3 | 300 / 300 | DIFFERS | alignment | 0 |

## The ladder

Master playlist https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/index.m3u8, read from https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/index.m3u8, sha256 c4f38ad415a042a108bf0f269e91dc81f6f807b6f381ac2512f610a2c63fa39d. Reference (top-rung): https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b2962000-video.m3u8.

| entry | line | URI | BANDWIDTH | RESOLUTION | CODECS | video | role |
|---|---|---|---|---|---|---|---|
| 0 | 8 | media/b2962000-video.m3u8 | 2962000 | 1280x720 | avc1.66.30 | yes | reference |
| 1 | 10 | media/b1427000-video.m3u8 | 1427000 | 768x432 | avc1.66.30 | yes | pair 0 |
| 2 | 12 | media/b688000-video.m3u8 | 688000 | 448x252 | avc1.66.30 | yes | pair 1 |
| 3 | 14 | media/b331000-video.m3u8 | 331000 | 284x160 | avc1.66.30 | yes | pair 2 |

| ladder pair | entries | distorted | frames scored | pooled mean |
|---|---|---|---|---|
| 0 | 1 | https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b1427000-video.m3u8 | 300 | 89.816518 |
| 1 | 2 | https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b688000-video.m3u8 | 300 | 74.710433 |
| 2 | 3 | https://playertest.longtailvideo.com/adaptive/elephants_dream_v4/media/b331000-video.m3u8 | 300 | 49.834327 |

Warnings of the ladder report: none.

Each run's directory has its command (cmd.txt), mirage_vmaf's report (mirage.json) and its output; environment.txt records the machine, the program and the git state; SHA256SUMS covers every file.
