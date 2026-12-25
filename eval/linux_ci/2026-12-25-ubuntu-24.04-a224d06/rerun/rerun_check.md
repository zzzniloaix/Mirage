# Rerun of the committed Phase 1 measurements, against the committed outputs

`eval/run_all.py`, 2026-12-25T12:15:17Z to 2026-12-25T12:16:47Z; repository at a224d06d67a1e61144524b50e9f5d7b60132ec7b, working tree clean at the start and end.

**NOT everything is as committed: see below.**

| step | ran | as committed | compared |
|---|---|---|---|
| defaults-300 | yes | NO | each run's verdict, and every pair's verdict and per-frame scores on both sides |
| ladder-300 | yes | NO | the check's verdict, the ladder report's master and plan, and every per-frame score of the ladder's pairs and of the pairs scored one by one |
| pooling-defaults-300 | yes | NO | every series and skipped entry of pooling.json |

- mirage_vmaf `head` (every run made after D-016 but format-cases-after and align-cases-before): given as build/linux-release/mirage_vmaf, sha256 `7dd5563846bf9c980c11418943e3d6ae75c40633a595335f50ba2e009745204a`.

## defaults-300

mirage_vmaf sha256 `7dd5563846bf9c980c11418943e3d6ae75c40633a595335f50ba2e009745204a`; the committed runs' (their build.txt): `85535c5c0ea56865816a71ea9aef837753e0a995d4892be51b863943f6854c5f`, a different build; the table shows whether it scores alike.

| run | pair | verdict, rerun / committed | Mirage frames, rerun / committed | Mirage scores the same | FFmpeg frames | FFmpeg metrics the same |
|---|---|---|---|---|---|---|
| plain | gear4_vs_gear5 | PASS / PASS | 300 / 300 | NO (300 differ, largest 0.094328) | 300 / 300 | NO (300 differ) |
| plain | gear3_vs_gear5 | PASS / PASS | 300 / 300 | NO (300 differ, largest 0.183767) | 300 / 300 | NO (300 differ) |
| plain | gear2_vs_gear5 | PASS / PASS | 300 / 300 | NO (300 differ, largest 0.208092) | 300 / 300 | NO (300 differ) |
| plain | gear1_vs_gear5 | PASS / PASS | 300 / 300 | NO (290 differ, largest 0.336439) | 300 / 300 | NO (300 differ) |

## ladder-300

mirage_vmaf sha256 `7dd5563846bf9c980c11418943e3d6ae75c40633a595335f50ba2e009745204a`; the committed runs' (their build.txt): `eab1651cc09237fce5451fd1de0c236c2d589b2d3b2d2848065b675e8e35a4c7`, a different build; the table shows whether it scores alike.

| run | pair | verdict, rerun / committed | Mirage frames, rerun / committed | Mirage scores the same | FFmpeg frames | FFmpeg metrics the same |
|---|---|---|---|---|---|---|
| top-rung | ladder pair 0 (entries 0) | scored / scored | 300 / 300 | NO (290 differ, largest 0.336439) | - | - |
| top-rung | ladder pair 1 (entries 1) | scored / scored | 300 / 300 | NO (300 differ, largest 0.208092) | - | - |
| top-rung | ladder pair 2 (entries 2) | scored / scored | 300 / 300 | NO (300 differ, largest 0.183767) | - | - |
| top-rung | ladder pair 3 (entries 3) | scored / scored | 300 / 300 | NO (300 differ, largest 0.094328) | - | - |
| top-rung | gear4_vs_gear5 | DIFFERS / SAME | 300 / 300 | NO (300 differ, largest 0.094328) | - | - |
| top-rung | gear3_vs_gear5 | DIFFERS / SAME | 300 / 300 | NO (300 differ, largest 0.183767) | - | - |
| top-rung | gear2_vs_gear5 | DIFFERS / SAME | 300 / 300 | NO (300 differ, largest 0.208092) | - | - |
| top-rung | gear1_vs_gear5 | DIFFERS / SAME | 300 / 300 | NO (290 differ, largest 0.336439) | - | - |

## Other differences

- pooling-defaults-300: {"what": "every series and skipped entry of pooling.json", "sources": {"rerun": 1, "committed": 1}, "differing_sources": [0], "identical": false}
