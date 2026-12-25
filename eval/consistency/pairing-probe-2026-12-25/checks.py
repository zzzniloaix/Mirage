#!/usr/bin/env python3
"""The numbers of eval/consistency/pairing-probe-2026-12-25/ (docs/DECISIONS.md P-109).

usage, from the repository's root:
  python3 -I -B eval/consistency/pairing-probe-2026-12-25/checks.py > eval/consistency/pairing-probe-2026-12-25/checks.txt

Reads this record's files and the two reports of the pair committed in
eval/consistency/breadth-full-a5fd920/. Prints each check with what it
compared. Runs no program and reads no stream.
"""

import json
import lzma
import os
import re
import statistics

HERE = os.path.dirname(os.path.abspath(__file__))
FULL = os.path.join(HERE, "..", "breadth-full-a5fd920", "elephants-dream-ts",
                    "b1427000_vs_b2962000")


def load(path):
    opener = lzma.open if path.endswith(".xz") else open
    with opener(path, "rt", encoding="utf-8") as f:
        return json.load(f)


def six(x):
    return f"{x:.6f}"


mirage = load(os.path.join(FULL, "mirage.json.xz"))["frames"]
ff_full = load(os.path.join(FULL, "ffmpeg.json.xz"))["frames"]
later = [x["index"] for x in mirage if x["ref_pts"] > x["dis_pts"] + 1e-9]
later_set = set(later)

print("# eval/consistency/pairing-probe-2026-12-25/checks.py: its output.")
print()
print("## 1. The committed full-length reports (breadth-full-a5fd920/)")
print(f"Mirage's report: {len(mirage)} frame pairs, every one with ref_index == dis_index: "
      f"{all(x['ref_index'] == x['dis_index'] == x['index'] for x in mirage)}")
print(f"FFmpeg's log: {len(ff_full)} frames")
print(f"positions whose reference PTS is later than the distorted PTS: {len(later)}, "
      f"from {later[0]} to {later[-1]}")
for n in (1000, 5391):
    print(f"  of them below position {n}: {sum(1 for i in later if i < n)}")


def against_mirage(name, frames, last_is_cut):
    n = len(frames)
    upto = n - 1 if last_is_cut else n
    equal = [i for i in range(upto) if six(mirage[i]["vmaf"]) == six(frames[i]["metrics"]["vmaf"])]
    eq = set(equal)
    unequal = [i for i in range(upto) if i not in eq]
    over = [i for i in unequal if abs(mirage[i]["vmaf"] - frames[i]["metrics"]["vmaf"]) > 0.01]
    lat = [i for i in range(upto) if i in later_set]
    largest = max(abs(mirage[i]["vmaf"] - frames[i]["metrics"]["vmaf"]) for i in range(upto))
    print(f"{name}: {n} frames in FFmpeg's log; compared with Mirage's report by position: "
          f"positions 0 to {upto - 1}")
    print(f"  scores equal at FFmpeg's six decimals: {len(equal)} of {upto}; not equal: "
          f"{len(unequal)}, of them over 0.01: {len(over)}")
    print(f"  largest |Mirage - FFmpeg|: {largest:.6f}")
    print(f"  of the {len(lat)} positions whose reference PTS is later: equal {sum(1 for i in lat if i in eq)}")
    print(f"  mean over the {upto} positions compared: Mirage {sum(mirage[i]['vmaf'] for i in range(upto)) / upto:.6f}, "
          f"FFmpeg {sum(frames[i]['metrics']['vmaf'] for i in range(upto)) / upto:.6f}")
    if last_is_cut:
        i = n - 1
        print(f"  position {i}, the last frame before the cut, left out above: Mirage "
              f"{six(mirage[i]['vmaf'])} (its report is of the whole stream), FFmpeg "
              f"{six(frames[i]['metrics']['vmaf'])}")
    return unequal


print()
print("## 2. FFmpeg, the first 1000 frames, with the record's graph (ed_first1000_default/)")
d = load(os.path.join(HERE, "ed_first1000_default", "ffmpeg.json"))["frames"]
same = sum(1 for i in range(len(d) - 1) if d[i]["metrics"] == ff_full[i]["metrics"])
print(f"every metric of a frame equal to the committed full-length log's, positions 0 to "
      f"{len(d) - 2}: {same} of {len(d) - 1}")
u = against_mirage("default sync", d, True)
print(f"  the positions not equal: {u[0]} to {u[-1]}")

print()
print("## 3. FFmpeg, the first 1000 frames, the same graph with ts_sync_mode=nearest "
      "(ed_first1000_nearest/)")
against_mirage("nearest sync", load(os.path.join(HERE, "ed_first1000_nearest", "ffmpeg.json"))["frames"],
               True)

print()
print("## 4. FFmpeg, every frame, the same graph with ts_sync_mode=nearest (ed_full_nearest/)")
full_nearest = os.path.join(HERE, "ed_full_nearest", "ffmpeg.json.xz")
if os.path.exists(full_nearest):
    fn = load(full_nearest)
    against_mirage("nearest sync, every frame", fn["frames"], False)
    pm = fn.get("pooled_metrics", {}).get("vmaf", {})
    print(f"  FFmpeg's pooled vmaf: mean {pm.get('mean')}, min {pm.get('min')}")
else:
    print("not in this record: the run was not completed (MEASUREMENT PENDING)")

print()
print("## 5. The pictures: luma MSE of each distorted frame against three reference frames (ed_psnr/)")


def mse(name):
    with lzma.open(os.path.join(HERE, "ed_psnr", name + ".txt.xz"), "rt") as f:
        return [float(re.search(r"mse_y:(\S+)", line).group(1)) for line in f]


s, p, nx = mse("same"), mse("refprev"), mse("refnext")
top = min(len(s), len(nx)) - 1
rows = [(k, s[k], p[k - 1], nx[k]) for k in range(1, top)]
print(f"stats lines: same {len(s)}, refprev {len(p)}, refnext {len(nx)}; positions compared: "
      f"1 to {top - 1}")


def tally(name, rs):
    a = sum(1 for k, x, y, z in rs if x < y and x < z)
    b = sum(1 for k, x, y, z in rs if y < x and y <= z)
    c = sum(1 for k, x, y, z in rs if z < x and z < y)
    print(f"{name}: {len(rs)} positions; lowest MSE with the reference frame of the same "
          f"position: {a}; of the one before: {b}; of the one after: {c}; "
          f"ties, the same position's MSE equal to a neighbour's and none lower: {len(rs) - a - b - c}")


tally("all positions", rows)
lat = [r for r in rows if r[0] in later_set]
tally("the positions FFmpeg's default pairs with the frame before", lat)
print(f"  on those, median luma MSE against the same position: "
      f"{statistics.median(r[1] for r in lat):.2f}; against the one before: "
      f"{statistics.median(r[2] for r in lat):.2f}")
print(f"  on those, the smallest ratio of the MSE against the frame before to the MSE against "
      f"the same position: {min(r[2] / r[1] for r in lat if r[1] > 0):.2f}")
others = [r for r in rows if min(r[2], r[3]) < r[1]]
print(f"positions where a neighbour's MSE is lower than the same position's: {len(others)}; "
      f"the largest such gain, MSE same minus MSE neighbour: "
      f"{max(r[1] - min(r[2], r[3]) for r in others):.2f}")
print("  " + ", ".join(f"{k}: {x:.2f} / {y:.2f} / {z:.2f}" for k, x, y, z in others))
k = 730
print(f"position {k} (same / before / after): {s[k]:.2f} / {p[k - 1]:.2f} / {nx[k]:.2f}")
