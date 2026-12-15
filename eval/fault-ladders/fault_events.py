#!/usr/bin/env python3
"""The events a fault's drops are listed with, without margins and with them.

usage: python3 -I fault_events.py <mirage_vmaf> <ladder dir> [<ladder dir> ...] --out <new dir>
           [--threshold 6] [--window 50] [--min-points 12] [--margins 0,0.5]

For each ladder with a fault (make_ladder.py's layout.json), each reference
mode (run-top, run-mezz of run_modes.sh) and each margin M in seconds it asks

  mirage_vmaf attribute --timeline timeline.json --auto --threshold T --window W
        --min-points N --margin-before M --margin-after M --format json

and, for the drops on the fault rung's curve that have a frame of the fault,
counts the events the answers list, by source and type, each event once
however many of those drops list it. Segments are named by their files.
Writes <out>/fault_events.tsv and <out>/fault_events.json, and the answers.
"""
import collections, json, os, subprocess, sys


def rung_of(url, layout):
    for g in layout["rungs"]:
        if url.replace("\\", "/").endswith(g["playlist"]):
            return g["name"]
    return None


def main():
    args = sys.argv[1:]
    opt = lambda k, d: args[args.index(k) + 1] if k in args else d
    out = os.path.abspath(opt("--out", ""))
    t, w, n = opt("--threshold", "6"), opt("--window", "50"), opt("--min-points", "12")
    margins = opt("--margins", "0,0.5").split(",")
    positional, skip = [], False
    for x in args:
        if skip:
            skip = False
        elif x.startswith("--"):
            skip = True
        else:
            positional.append(x)
    binary, ladders = os.path.abspath(positional[0]), positional[1:]
    if os.path.exists(out) and os.listdir(out):
        sys.exit(f"fault_events.py: {out} is not empty")
    os.makedirs(out, exist_ok=True)
    rows = []
    for d in ladders:
        name = os.path.basename(os.path.normpath(d))
        layout = json.load(open(os.path.join(d, "layout.json"), encoding="utf-8"))
        fault = layout.get("fault")
        if not fault:
            continue
        f0, f1 = fault["frames"]
        for mode in ("top", "mezz"):
            run = os.path.join(d, f"run-{mode}")
            if not os.path.exists(os.path.join(run, "timeline.json")):
                continue
            for m in margins:
                answer = os.path.join(out, f"{name}-{mode}-margin{m}.json")
                p = subprocess.run([binary, "attribute", "--timeline", "timeline.json", "--auto", "--threshold", t,
                                    "--window", w, "--min-points", n, "--margin-before", m, "--margin-after", m,
                                    "--format", "json", "--out", answer], cwd=run, stdin=subprocess.DEVNULL,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                if p.returncode != 0:
                    rows.append({"ladder": name, "mode": mode, "margin_s": float(m), "exit": p.returncode})
                    continue
                doc = json.load(open(answer, encoding="utf-8"))
                events = {e["id"]: e for e in doc["timeline"]}
                curve_rung = {v["pair"]: rung_of(v["url"], layout) for v in doc["variants"] if v.get("pair") is not None}
                seen, drops = set(), 0
                for a in doc["attributions"]:
                    if a["curve"]["kind"] != "pair" or curve_rung.get(a["curve"]["index"]) != fault["rung"]:
                        continue
                    if not (a["interval"]["ref_index"] < f1 and a["interval"]["ref_end"] > f0):
                        continue
                    drops += 1
                    for group in a["overlapping_events"]:
                        for x in group["events"]:
                            seen.add(x["event"])
                counts = collections.Counter(f"{events[i]['source']}/{events[i]['type']}" for i in seen)
                rows.append({"ladder": name, "mode": mode, "fault": fault["kind"], "margin_s": float(m), "exit": 0,
                             "drops_with_a_fault_frame": drops, "events": dict(sorted(counts.items()))})
    with open(os.path.join(out, "fault_events.tsv"), "w", encoding="utf-8") as f:
        f.write("ladder\tmode\tfault\tmargin_s\tdrops_with_a_fault_frame\tevents\n")
        for r in rows:
            f.write("\t".join([r["ladder"], r["mode"], r.get("fault", ""), str(r["margin_s"]),
                               str(r.get("drops_with_a_fault_frame", "")),
                               ", ".join(f"{k} {v}" for k, v in r.get("events", {}).items())]) + "\n")
    with open(os.path.join(out, "fault_events.json"), "w", encoding="utf-8") as f:
        json.dump({"threshold": float(t), "window": int(w), "min_points": int(n), "rows": rows}, f, indent=1,
                  sort_keys=True)
        f.write("\n")
    print(open(os.path.join(out, "fault_events.tsv"), encoding="utf-8").read())


if __name__ == "__main__":
    main()
