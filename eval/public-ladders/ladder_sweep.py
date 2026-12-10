#!/usr/bin/env python3
"""The drops of the ladder runs as a function of the threshold T.

usage: python3 -I ladder_sweep.py <mirage_vmaf> <run dir> --out <new dir> [--selection <selection.tsv>]
           [--thresholds 6,8,10,12,15,20,25,30] [--window 50] [--min-points 12]

<run dir> is ladders.py's or its committed copy: one directory per ladder with report.json and
timeline.json, plain or compressed with xz, and steps.tsv. For each ladder whose four steps ended
with status 0, and each T, it asks the timeline for the drops that T, W and N find:

  mirage_vmaf attribute --timeline timeline.json --auto --threshold T --window W --min-points N
                        --format json --out <out>/answers/<ladder>/T<T>.json

which reads the document and the report and scores nothing again (the two files are copied, or
decompressed, into <out>/work/<ladder>/ first). From each answer it counts as ladder_totals.py
does: the drops on the pairs' curves, the reference frames they cover (drop_frames) out of the
curves' (curve_frames), and the drops listed with an event that is neither a segment nor a key
frame. <out>/sweep.tsv has a line per ladder and T; <out>/sweep.json has them and, per T, the sums
over the ladders that --selection gives in_totals yes (all of them without it), how many of those
ladders have a drop, and which have more than half of their curves' reference frames in drops.
The answers and the work directory are large and are not meant to be kept. Python 3 standard library.
"""
import collections, json, lzma, os, shutil, subprocess, sys


def place(src_dir, name, dst_dir):
    plain, packed = os.path.join(src_dir, name), os.path.join(src_dir, name + ".xz")
    dst = os.path.join(dst_dir, name)
    if os.path.exists(plain):
        shutil.copyfile(plain, dst)
    elif os.path.exists(packed):
        with lzma.open(packed, "rb") as f, open(dst, "wb") as g:
            shutil.copyfileobj(f, g)
    else:
        sys.exit(f"ladder_sweep.py: {src_dir} has no {name}")
    return dst


def main():
    args = sys.argv[1:]
    if len(args) < 4 or "--help" in args:
        print(__doc__)
        return 2
    opt = lambda k, d: args[args.index(k) + 1] if k in args else d
    binary, root, out = os.path.abspath(args[0]), args[1], os.path.abspath(opt("--out", ""))
    ts = [float(x) if "." in x else int(x) for x in opt("--thresholds", "6,8,10,12,15,20,25,30").split(",")]
    window, min_points = opt("--window", "50"), opt("--min-points", "12")
    selection = None
    if "--selection" in args:
        lines = open(opt("--selection", ""), encoding="utf-8").read().splitlines()
        head = lines[0].split("\t")
        selection = {r["id"]: r for r in (dict(zip(head, l.split("\t"))) for l in lines[1:])}
    if os.path.exists(out) and os.listdir(out):
        sys.exit(f"ladder_sweep.py: {out} is not empty")
    rows = []
    for ident in sorted(os.listdir(root)):
        d = os.path.join(root, ident)
        steps = os.path.join(d, "steps.tsv")
        if not os.path.isdir(d) or not os.path.exists(steps):
            continue
        ok = [l.split("\t")[1] for l in open(steps, encoding="utf-8").read().splitlines()[1:]]
        if len(ok) != 4 or any(x != "0" for x in ok):
            continue
        counted = selection is None or selection.get(ident, {}).get("in_totals") == "yes"
        work = os.path.join(out, "work", ident)
        os.makedirs(work)
        os.makedirs(os.path.join(out, "answers", ident))
        rep = json.load(open(place(d, "report.json", work), encoding="utf-8"))
        place(d, "timeline.json", work)
        span, curve_frames = {}, 0
        for p in rep["pairs"]:
            idx = [f["ref_index"] for f in p["frames"]]
            if idx:
                span[p["index"]] = (min(idx), max(idx) + 1)
                curve_frames += max(idx) + 1 - min(idx)
        del rep
        for t in ts:
            answer = os.path.join(out, "answers", ident, f"T{t}.json")
            p = subprocess.run([binary, "attribute", "--timeline", "timeline.json", "--auto", "--threshold", str(t),
                                "--window", window, "--min-points", min_points, "--format", "json", "--out", answer],
                               cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if p.returncode != 0 or not os.path.exists(answer):
                rows.append({"ladder": ident, "in_totals": counted, "T": t, "exit": p.returncode})
                continue
            doc = json.load(open(answer, encoding="utf-8"))
            events = {e["id"]: e for e in doc["timeline"]}
            covered = collections.defaultdict(set)
            drops = other = 0
            for a in doc["attributions"]:
                if a["curve"]["kind"] != "pair":
                    continue
                drops += 1
                lo, hi = span.get(a["curve"]["index"], (0, 0))
                covered[a["curve"]["index"]].update(range(max(a["interval"]["ref_index"], lo),
                                                          min(a["interval"]["ref_end"], hi)))
                kinds = {f"{events[x['event']]['source']}/{events[x['event']]['type']}"
                         for g in a["overlapping_events"] for x in g["events"]}
                if kinds - {"playlist/segment", "decoder/keyframe"}:
                    other += 1
            rows.append({"ladder": ident, "in_totals": counted, "T": t, "exit": 0, "drops": drops,
                         "drops_with_another_event": other, "drop_frames": sum(len(v) for v in covered.values()),
                         "curve_frames": curve_frames, "curves_with_a_drop": len(covered), "curves": len(span)})
    cols = ["ladder", "in_totals", "T", "exit", "drops", "drops_with_another_event", "drop_frames", "curve_frames",
            "curves_with_a_drop", "curves"]
    with open(os.path.join(out, "sweep.tsv"), "w", encoding="utf-8") as f:
        f.write("\t".join(cols) + "\n")
        for r in rows:
            f.write("\t".join("" if r.get(c) is None else ("yes" if r[c] is True else "no" if r[c] is False else str(r[c]))
                              for c in cols) + "\n")
    by_t = []
    for t in ts:
        mine = [r for r in rows if r["T"] == t and r["in_totals"] and r["exit"] == 0]
        by_t.append({"T": t, "ladders": len(mine),
                     "failed": [r["ladder"] for r in rows if r["T"] == t and r["in_totals"] and r["exit"] != 0],
                     "drops": sum(r["drops"] for r in mine),
                     "drops_with_another_event": sum(r["drops_with_another_event"] for r in mine),
                     "drop_frames": sum(r["drop_frames"] for r in mine),
                     "curve_frames": sum(r["curve_frames"] for r in mine),
                     "curves_with_a_drop": sum(r["curves_with_a_drop"] for r in mine),
                     "curves": sum(r["curves"] for r in mine),
                     "ladders_with_a_drop": sorted(r["ladder"] for r in mine if r["drops"]),
                     "ladders_with_more_than_half_of_the_curves_in_drops":
                         sorted(r["ladder"] for r in mine if 2 * r["drop_frames"] > r["curve_frames"])})
    with open(os.path.join(out, "sweep.json"), "w", encoding="utf-8") as f:
        json.dump({"window": int(window), "min_points": int(min_points), "thresholds": ts, "by_threshold": by_t,
                   "rows": rows}, f, indent=1, sort_keys=True)
        f.write("\n")
    for b in by_t:
        print(f"T {b['T']}: {b['drops']} drops on {len(b['ladders_with_a_drop'])} of {b['ladders']} ladders, "
              f"{b['curves_with_a_drop']} of {b['curves']} curves, {b['drop_frames']} of {b['curve_frames']} reference "
              f"frames; more than half on {b['ladders_with_more_than_half_of_the_curves_in_drops']}; "
              f"{b['drops_with_another_event']} with another event; failed {b['failed']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
