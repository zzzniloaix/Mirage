#!/usr/bin/env python3
"""Detection on the fault ladders as a function of the threshold T.

usage: python3 -I sweep.py <mirage_vmaf> <ladder dir> [<ladder dir> ...] --out <new dir>
           [--thresholds 6,8,10,12,15,20,25,30] [--window 50] [--min-points 12]

A ladder directory is make_ladder.py's, with run-top/ and run-mezz/ as
run_modes.sh leaves them (report.json, timeline.json). For each ladder, each
mode and each T it asks the timeline for the drops that T, W and N find:

  mirage_vmaf attribute --timeline timeline.json --auto --threshold T --window W
                        --min-points N --format json --out <out>/<ladder>/<mode>/T<T>.json

which reads the document and the report and scores nothing again. From each
answer and the ladder's layout.json it counts, in <out>/sweep.tsv and
<out>/sweep.json:

  drops                    on every curve
  drops_on_fault_rung      on the curve of the rung that carries the fault
  fault_found              1 when a drop on that curve has a frame of the fault
  start_offset, end_offset that drop's first and last frame less the fault's, in
                           frames (of the first such drop when several meet it)
  fault_frames_covered     how many of the fault's frames lie in such drops
  other_drops_on_fault_rung, drops_on_other_rungs
                           drops with no frame of the fault

A ladder without a fault has the counts of drops alone. The frames are those
of the program, which both reference modes share. Python 3 standard library.
"""
import json, os, subprocess, sys


def rung_of(url, layout):
    for g in layout["rungs"]:
        if url.replace("\\", "/").endswith(g["playlist"]):
            return g["name"]
    return None


def main():
    args = sys.argv[1:]
    if len(args) < 3 or "--help" in args:
        print(__doc__)
        return 2
    opt = lambda k, d: args[args.index(k) + 1] if k in args else d
    out = os.path.abspath(opt("--out", ""))
    ts = [float(x) if "." in x else int(x) for x in opt("--thresholds", "6,8,10,12,15,20,25,30").split(",")]
    window, min_points = opt("--window", "50"), opt("--min-points", "12")
    positional, skip = [], False
    for i, x in enumerate(args):
        if skip:
            skip = False
        elif x.startswith("--"):
            skip = True
        else:
            positional.append(x)
    binary, ladders = os.path.abspath(positional[0]), positional[1:]
    if os.path.exists(out) and os.listdir(out):
        sys.exit(f"sweep.py: {out} is not empty")
    os.makedirs(out, exist_ok=True)
    rows = []
    for d in ladders:
        name = os.path.basename(os.path.normpath(d))
        layout = json.load(open(os.path.join(d, "layout.json"), encoding="utf-8"))
        fault = layout.get("fault")
        f0, f1 = (fault["frames"] if fault else (None, None))
        for mode in ("top", "mezz"):
            run = os.path.join(d, f"run-{mode}")
            if not os.path.exists(os.path.join(run, "timeline.json")):
                continue
            os.makedirs(os.path.join(out, name, mode), exist_ok=True)
            for t in ts:
                answer = os.path.join(out, name, mode, f"T{t}.json")
                p = subprocess.run([binary, "attribute", "--timeline", "timeline.json", "--auto", "--threshold", str(t),
                                    "--window", window, "--min-points", min_points, "--format", "json",
                                    "--out", answer], cwd=run, stdin=subprocess.DEVNULL,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                if p.returncode != 0 or not os.path.exists(answer):
                    rows.append({"ladder": name, "mode": mode, "T": t, "exit": p.returncode})
                    continue
                doc = json.load(open(answer, encoding="utf-8"))
                curve_rung = {v["pair"]: rung_of(v["url"], layout) or v["url"]
                              for v in doc["variants"] if v.get("pair") is not None}
                drops = [(curve_rung.get(a["curve"]["index"]), a["interval"]["ref_index"], a["interval"]["ref_end"])
                         for a in doc["attributions"] if a["curve"]["kind"] == "pair"]
                row = {"ladder": name, "mode": mode, "T": t, "exit": 0, "drops": len(drops)}
                if fault:
                    on = [x for x in drops if x[0] == fault["rung"]]
                    hits = [x for x in on if x[1] < f1 and x[2] > f0]
                    covered = sum(min(x[2], f1) - max(x[1], f0) for x in hits)
                    row.update({"fault": fault["kind"], "fault_rung": fault["rung"], "fault_frames": f1 - f0,
                                "drops_on_fault_rung": len(on), "fault_found": 1 if hits else 0,
                                "start_offset": hits[0][1] - f0 if hits else None,
                                "end_offset": (hits[0][2] - 1) - (f1 - 1) if hits else None,
                                "fault_frames_covered": covered,
                                "other_drops_on_fault_rung": len(on) - len(hits),
                                "drops_on_other_rungs": len(drops) - len(on)})
                else:
                    by = {}
                    for x in drops:
                        by[x[0]] = by.get(x[0], 0) + 1
                    row["drops_by_rung"] = by
                rows.append(row)
    cols = ["ladder", "mode", "T", "exit", "drops", "fault", "fault_rung", "fault_frames", "drops_on_fault_rung",
            "fault_found", "start_offset", "end_offset", "fault_frames_covered", "other_drops_on_fault_rung",
            "drops_on_other_rungs", "drops_by_rung"]
    with open(os.path.join(out, "sweep.tsv"), "w", encoding="utf-8") as f:
        f.write("\t".join(cols) + "\n")
        for r in rows:
            f.write("\t".join("" if r.get(c) is None else
                              (json.dumps(r[c], sort_keys=True) if isinstance(r[c], dict) else str(r[c]))
                              for c in cols) + "\n")
    with open(os.path.join(out, "sweep.json"), "w", encoding="utf-8") as f:
        json.dump({"window": int(window), "min_points": int(min_points), "thresholds": ts, "rows": rows}, f,
                  indent=1, sort_keys=True)
        f.write("\n")
    print(open(os.path.join(out, "sweep.tsv"), encoding="utf-8").read())
    return 0


if __name__ == "__main__":
    sys.exit(main())
