# eval/consistency/pairing-probe-2026-12-25/: which pairing shows the same pictures (P-109)

`breadth-full-a5fd920/` left one question open, and `breadth-ladder-300-a5fd920/` a second of the same kind (`../README.md`, "The check at `a5fd920` and on other inputs"):

1. On one pair of Elephants Dream, FFmpeg's libvmaf filter and `mirage_vmaf` pair 592 of 15552 distorted frames with different reference frames. Which of the two pairs each distorted frame with the reference frame of the same picture was not known: no frame had been looked at.
2. On the three 30 fps rungs of Apple's advanced example, ladder mode pairs a rung's frame with the reference frame of its timestamp, and a pair scored alone, like FFmpeg, with the one a reference frame earlier. Which is the same picture was inferred from scores only.

This record answers both from the pictures, and adds what FFmpeg scores when it is told to pair by the nearest timestamp. In short:

- **Elephants Dream: Mirage's pairing is the one of the same pictures.** On every one of the 240 frames in question that the probe could compare, the distorted picture is closest to the reference frame of its own position, the one Mirage pairs it with, and not to the frame before, the one FFmpeg's default pairs it with. One of them was looked at.
- **The difference is FFmpeg's default sync mode and nothing else.** With one option added to the record's graph, `ts_sync_mode=nearest`, FFmpeg's scores are Mirage's on every frame compared.
- **Apple's advanced example: the pair scored alone, and FFmpeg, pair the same pictures; ladder mode pairs each 30 fps frame with the next reference picture.** The frame counter burnt into the pictures says so.

Nothing of `mirage_vmaf` or of the scripts is changed by this record, and no verdict of an earlier record is changed.

| Path | What it is |
|---|---|
| `ed_first1000_default/` | FFmpeg, the first 1000 frames of the pair, with the graph of `run_delta.sh` as `breadth-300-a5fd920/` ran it (`trim=end_frame=1000`): `cmd.txt`, `ffmpeg.json`, `ffmpeg.stderr.log.xz`, the start, the end and the exit status |
| `ed_first1000_nearest/` | the same command with `:ts_sync_mode=nearest` added to the libvmaf filter's options |
| `ed_full_nearest/` | every frame, the command of `breadth-full-a5fd920/` with the same option added |
| `ed_psnr/` | the luma MSE of each distorted frame against the reference frame of the same position, the one before and the one after, from FFmpeg's `psnr` filter: `cmd.txt` and the three stats files |
| `apple_adv_counter/readings.txt` | the frame counter and the timecode in the first pictures of the reference and of one 30 fps rung of Apple's advanced example, with the commands |
| `checks.py`, `checks.txt` | every number below, computed from these files and from the two reports committed in `breadth-full-a5fd920/`, and the output |

The programs are FFmpeg 8.1.1 and its `ffprobe` from Homebrew's ffmpeg-full, `<ffmpeg>` and `<ffprobe>` in the command files, the ones `breadth-full-a5fd920/`'s `environment.txt` names. `mirage_vmaf` was not run: its scores here are those of its committed report of the whole pair, `breadth-full-a5fd920/elephants-dream-ts/b1427000_vs_b2962000/mirage.json.xz`, made on 2026-12-23 by the program of `a5fd920`.

## Elephants Dream, `b1427000_vs_b2962000`

### The pictures (`ed_psnr/`; `checks.txt`, check 5)

Both playlists' video was copied without re-encoding into two local files (`-map 0:v:0 -c copy`), and the copying was stopped when the host served it too slowly: the files hold the first 5393 frames of the reference and the first 9691 of the distorted input. They are not kept. Three runs of FFmpeg's `psnr` filter over them give each frame a timestamp from its position alone (`setpts=N/24/TB`), scale the distorted frame as the scoring graph does, and compare it with the reference frame of the same position, with the one before (the distorted input starts one frame later) and with the one after (the reference starts one frame later). Lower MSE is the closer picture. Positions 1 to 5390 have all three.

| | positions | closest: the same position | closest: the frame before | closest: the frame after | ties |
|---|---|---|---|---|---|
| All positions | 5390 | 5297 | 17 | 1 | 75 |
| The positions FFmpeg's default pairs with the frame before | 240 | 240 | 0 | 0 | 0 |

- **All 240 are closest to the reference frame of their own position.** On them the median luma MSE is 18.13 against that frame and 493.80 against the frame before; the smallest ratio of the two is 1.56. They are the 240 of the 592 positions that lie in the copied part.
- **Over all positions the same holds wherever the picture moves.** The 75 ties are positions whose MSE against a neighbour equals that against their own frame, pictures that do not change. At 18 positions a neighbour's MSE is lower, by at most 0.79 (`checks.txt` lists them). At 17 of them it is the frame before, in two passages whose three values lie within 5% of each other (positions 2105 to 2122 and 4670 to 4678). At the other, position 747, it is the frame after, lower by 0.07, while the frame before is far off (10.17 / 9212.80 / 10.10). None of the 18 is among the 240.
- **One of the 240 was looked at**: position 730, the pair with the largest |delta| among those both tools scored. The distorted frame and the reference's frame 730 show the same picture, a figure lying on his back with a raised arm against a pale sky, under cables that cross the top of the picture; in the reference's frame 729 the camera is elsewhere in its move, and the same figure sits visibly lower in the picture, with the cables at another height. The MSE says the same: 6.30 against frame 730, 3802.67 against 729. The three pictures were written as PNG files and are not kept.

So what `breadth-full-a5fd920/` inferred from timestamps, positions and scores is what the pictures show: on these frames Mirage scores each distorted frame against its own picture, and FFmpeg's default scores it against the picture before.

### FFmpeg with `ts_sync_mode=nearest` (`checks.txt`, checks 2 to 4)

FFmpeg's framesync, which the libvmaf filter uses, has a second mode: `default` takes the reference frame with the nearest lower or equal timestamp, `nearest` the one with the absolute nearest (`ffmpeg -h filter=libvmaf`). The first 1000 frames were scored twice in one go, once with each, and the rest of the graph as `run_delta.sh` writes it.

| Run | Frames compared with Mirage's report | scores equal at FFmpeg's six decimals | largest \|Mirage - FFmpeg\| | of the positions whose reference PTS is later, equal | mean, Mirage / FFmpeg |
|---|---|---|---|---|---|
| `ed_first1000_default/` | 999 | 899 | 100.000000 | 0 of 62 | 89.149492 / 85.207731 |
| `ed_first1000_nearest/` | 999 | 999 | 0.000000 | 62 of 62 | 89.149492 / 89.149492 |
| `ed_full_nearest/` | 15552 | 15552 | 0.000000 | 592 of 592 | 87.091129 / 87.091129 |

- **The default run is the committed one again**: every metric of its frames 0 to 998 is that of the full-length log of 2026-12-23.
- **With `nearest`, every score is Mirage's**, the 62 frames FFmpeg's default pairs with the frame before among them, and the 100 that differ in the default run.
- Position 999 is left out of both rows: it is the last frame before the cut, and libvmaf's motion2 for a frame also uses the next one, which the cut run does not have and Mirage's report of the whole stream does (78.670732 against 78.860606 in both runs).
- **Over every frame it is the same.** The run of the whole pair with `nearest` read all 15552 frames of both inputs, and every one of its 15552 scores is Mirage's at six decimals, the 592 among them; FFmpeg's pooled mean is 87.091129 and its minimum 32.079727, the values of Mirage's report, where FFmpeg's default has 84.349783 and 0 (`breadth-full-a5fd920/`). Its last frame is the stream's last on both sides, so none is left out.

No log of the three runs has a failed or repeated read. Each 1000-frame run decoded 1004 and 1002 frames of the two inputs before the trim ended them; the full-length run decoded 15552 of each.

### The timestamps

From the committed report: both inputs' PTS are multiples of 30 ticks of 1/90000 s, a third of a millisecond, and a third of the frames sits on each of the three residues of a whole millisecond. The two inputs differ by 30 or 60 ticks on 1155 positions, the reference later on 592 and earlier on 563. Why the two rungs were given different timestamps for the same pictures is still not known; nothing here says how the stream was packaged.

## Apple's advanced example in fragmented MP4: the 30 fps rungs (`apple_adv_counter/readings.txt`)

The pictures of this stream carry a frame counter and a timecode. The first eight frames of the reference, `v9` at 60 fps, show the counters 000000 to 000007; the first four of `v4`, at 30 fps, show 000000, 000002, 000004 and 000006. The rung's frame k is the picture of the reference's frame 2k.

- **A pair scored alone, and FFmpeg's command, pair those**: each measures an input from its own start, so the rung's frame k meets the reference's frame 2k (`breadth-300-a5fd920/`).
- **Ladder mode pairs the rung's frame k with the reference's frame 2k + 1**, the frame of the same timestamp, since the rung starts at 10.033333 s and the reference at 10.016667 s (D-133 (a)). That frame shows the counter 2k + 1: the next picture, a sixtieth of a second later.

So on this stream the lower scores of ladder mode on the three 30 fps rungs (`breadth-ladder-300-a5fd920/`) are those of each frame against the picture after its own, which is what D-134 decided to keep where a stream's timestamps and pictures part, and what the ladder report warns of in each such pair. Only `v4` was looked at, and only its first four frames; `v3` and `v2` start at the same timestamp.

## What is still not known

- The 352 of the 592 positions beyond the copied part were not compared by their pictures. Their scores under `nearest` are Mirage's, which says that the two programs pair them alike there, not which picture is which.
- Why the two Elephants Dream rungs' timestamps differ.
- Whether the other two pairs of Elephants Dream, or pairs of other ladders, have such frames beyond their first 300.
- What `run_delta.sh` would report with the option: the delta tool was not changed, and the comparison above is by position and score, not the tool's replay of the pairing (P-047).

## What it means for the record's statement

On this pair FFmpeg's default and Mirage do not score the same pairs, and the pictures say that Mirage's are the matching ones. The statement that Mirage's scores are FFmpeg's holds on every frame of this pair, all 15552, when FFmpeg pairs by the nearest timestamp as Mirage does. Whether `run_delta.sh` gets that option, and how the paper words the claim, are the owner's decisions; the verdict of `breadth-full-a5fd920/` stays FAIL, since its command is the one the record defines.

Limits: one pair of one stream, and the first frames of one rung of another; each run made once, on 2026-12-25, with the streams as their hosts served them; the picture comparison is of local copies of part of the stream, by luma MSE after the scoring graph's scaling, and one frame was looked at by the agent, not by the owner.
