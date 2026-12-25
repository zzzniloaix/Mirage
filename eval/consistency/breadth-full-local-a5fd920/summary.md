# breadth-full-local-a5fd920: every frame of two pairs of Apple's advanced example, read from copies on this machine, with the mirage_vmaf of a5fd920

Made on 2026-12-25 (UTC) from the files of the run in this directory, by the commands of `checks.txt`, whose output has every number below; `docs/DECISIONS.md` P-110 fixed the run before it was made, and `eval/consistency/README.md`, "The pairing probe and the two full-length pairs of Apple's advanced example", says what it shows and what it does not. "Equal at FFmpeg's 6 decimals" counts, of the pairs both sides scored (the same reference and distorted frames by their positions in the inputs), those whose Mirage score, written with six decimals, is the score of FFmpeg's libvmaf log.

The inputs are copies of the stream's playlists and media files, served on 127.0.0.1 by `eval/consistency/range_server.py`; `copies.txt` shows that the media files have the host's sizes and ETags and the playlists the host's bytes. The run is the fourth start of this comparison and the first that both programs read to the end: `network-attempts.txt` has the two attempts of 2026-12-25 against the host, and `../breadth-full-a5fd920/apple-adv-fmp4-not-run.txt` the one of 2026-12-23. None of the three is a measurement.

### `apple-adv-fmp4-local/`

- Command: `eval/consistency/run_delta.sh <mirage_vmaf> <out_dir> --jobs 2 --pairs eval/consistency/pairs/apple_adv_fmp4_full_local.txt --scaler bicubic --model vmaf_v0.6.1 --threads 4 --threshold 0.01 --ffmpeg <ffmpeg> --ffprobe <ffprobe> --timeout 21600`
- mirage_vmaf: sha256 09193513648ce791cfe4d4d748f05e3c746c19f2ca3174d979c40cce75dd01ea; libvmaf 3.0.0 at run time, package 3.1.0. FFmpeg: ffmpeg version 8.1.1; libvmaf 3.0.0 at run time, package 3.1.0.
- Code: commit fb36cea0624baea447b1998cb3f66cf594a61c41 at the start and at the end; the working tree was clean at the start and clean at the end.
- Reads: no line of a failed or retried read in any of the four stderr logs; FFmpeg decoded 36000 frames of `v9` and of `v6` and 18000 of `v4`, with 0 decode errors; `mirage_vmaf` wrote nothing to stderr (check 7).
- The delta tool's verdict: **FAIL**, pairs: 2, failed: 1 (`v4_vs_v9`); frames: every frame; run warnings: none.

| pair | distorted (ffprobe) | reference (ffprobe) | verdict | frame pairs, Mirage / FFmpeg | pairs both scored / only Mirage / only FFmpeg | frames Mirage failed to pair | scores equal at FFmpeg's 6 decimals | max \|delta\| | pairs over 0.01 |
|---|---|---|---|---|---|---|---|---|---|
| `v6_vs_v9` | h264 1280x720 yuv420p 60/1 | h264 1920x1080 yuv420p 60/1 | PASS | 36000 / 36000 | 36000 / 0 / 0 | 0 | 36000 of 36000 | 0.000000 | 0 |
| `v4_vs_v9` | h264 768x432 yuv420p 30/1 | h264 1920x1080 yuv420p 60/1 | FAIL | 18000 / 18001 | 18000 / 0 / 1 | 0 | 17999 of 18000 | 5.750931 | 1 |

### Where `v4_vs_v9` fails (checks 5 and 5b)

- Both sides pair every frame k of the 30 fps rung with the reference's frame 2k: 18000 of Mirage's 18000 pairs, and 18000 of FFmpeg's 18001.
- FFmpeg's log has one frame more, the last: the reference's last frame, 35999, which comes after the rung has ended, with the rung's last frame, 17999, a second time. Mirage has no such pair; the reference's frame 35999 is in none of its pairs.
- On the first 17999 pairs every score is equal at 6 decimals, with a largest |delta| of 0.000000.
- On the last pair both scored, 17999, Mirage has 78.735483 and FFmpeg 72.984552, a delta of 5.750931. FFmpeg's log gives that frame an `integer_motion2` of 0.14775 where its `integer_motion` is 4.910427: motion2 of a frame is the lower of its own motion and the next frame's, and in FFmpeg's log a frame follows it, the repeated one, whose motion is 0.14775. In Mirage's run nothing follows it.
- Pooled: mean 83.070011 (Mirage) and 83.068846 (FFmpeg), minimum 73.822986 and 67.858552. FFmpeg's minimum is the score of its added frame.

### Against the 300-frame runs read from the host (check 6)

Over frames 0 to 298, every frame of `mirage_vmaf`'s reports here is the frame of `breadth-300-a5fd920/apple-adv-fmp4`'s, read from the stream's host: the same positions, PTS and score at full precision, in both pairs. FFmpeg's log has every metric the same on those 299 frames of `v6_vs_v9`, and on frames 0 to 148 of `v4_vs_v9`, after which the 300-frame run's reference had been cut (P-108).
