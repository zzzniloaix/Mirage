#!/usr/bin/env python3
"""Compares the drops mirage_vmaf attribute found on a fault ladder with the ladder's ground truth.

usage: python3 -I check_faults.py <ladder dir> [<ladder dir> ...] [--tsv FILE] [--all]

A ladder directory is make_ladder.py's, with run-top/ and run-mezz/ beside its
layout.json, each holding drops.json, the answer of
mirage_vmaf attribute --auto --format json (run_modes.sh). For each run it
prints the fault and its frames on the program's frame axis, then every drop
on the fault rung's curve (with --all, on every curve): its frames, its
points, the baseline, the minimum, drop_magnitude and mean_drop as the answer
gives them, how many of its frames are the fault's, and the events the answer
lists for it, counted by source and type, with the segments' files. A ladder
without a fault lists every curve's drops.

The last lines sum up, per run: whether a drop on the fault rung's curve
meets the fault's frames, how far its first and last frames are from the
fault's, and the number of drops that meet no fault frame, on the fault
rung's curve and on the other curves.
"""
import collections, json, os, sys


def rung_of(url, layout):
    for g in layout["rungs"]:
        if url.replace("\\", "/").endswith(g["playlist"]):
            return g["name"]
    return None


def read_run(d, mode, layout):
    p = os.path.join(d, f"run-{mode}", "drops.json")
    if not os.path.exists(p):
        return None
    doc = json.load(open(p, encoding="utf-8"))
    events = {e["id"]: e for e in doc["timeline"]}
    curve_rung = {}
    for v in doc["variants"]:
        if v.get("pair") is not None:
            curve_rung[v["pair"]] = rung_of(v["url"], layout) or v["url"]
    drops = []
    for a in doc["attributions"]:
        if a["curve"]["kind"] != "pair":
            continue
        kinds = collections.Counter()
        files = []
        for group in a["overlapping_events"]:
            for item in group["events"]:
                e = events[item["event"]]
                kinds[f"{e['source']}/{e['type']}"] += 1
                if e["type"] == "segment":
                    files.append(e["payload"].get("uri"))
        iv = a["interval"]
        drops.append({"rung": curve_rung.get(a["curve"]["index"]), "first": iv["ref_index"],
                      "end": iv["ref_end"], "t": iv["t"], "t_end": iv["t_end"],
                      "points": iv["points"], "baseline": a["baseline"], "min": a["min"],
                      "magnitude": a["drop_magnitude"], "mean_drop": a["mean_drop"],
                      "kinds": kinds, "files": files})
    return {"drops": drops, "curves": sorted(set(curve_rung.values())),
            "detection": doc.get("detection")}


def main():
    args = [x for x in sys.argv[1:] if not x.startswith("--")]
    every = "--all" in sys.argv
    tsv = sys.argv[sys.argv.index("--tsv") + 1] if "--tsv" in sys.argv else None
    if tsv in args:
        args.remove(tsv)
    rows = []
    for d in args:
        layout = json.load(open(os.path.join(d, "layout.json"), encoding="utf-8"))
        fault = layout.get("fault")
        name = os.path.basename(os.path.normpath(d))
        for mode in ("top", "mezz"):
            run = read_run(d, mode, layout)
            if run is None:
                continue
            det = run["detection"] or {}
            print(f"\n== {name} / {mode}: curves {', '.join(run['curves'])}; "
                  f"T {det.get('threshold')}, W {det.get('window')}, N {det.get('min_points')}")
            if fault:
                fa, fb = fault["frames"]
                print(f"   fault {fault['kind']} on {fault['rung']}, frames {fa} to {fb - 1}")
            else:
                fa = fb = None
                print("   no fault")
            hit = None
            off_fault = off_other = 0
            for x in run["drops"]:
                on_rung = fault is not None and x["rung"] == fault["rung"]
                common = 0
                if on_rung:
                    common = max(0, min(x["end"], fb) - max(x["first"], fa))
                if on_rung and common:
                    if hit is None or x["magnitude"] > hit["magnitude"]:
                        hit = x
                elif on_rung:
                    off_fault += 1
                else:
                    off_other += 1
                if every or on_rung or fault is None:
                    kinds = ", ".join(f"{k} x{n}" for k, n in sorted(x["kinds"].items()))
                    print(f"   {x['rung']:6s} frames {x['first']:5d}-{x['end'] - 1:5d} "
                          f"({x['points']:4d} points) baseline {x['baseline']:6.2f} "
                          f"min {x['min']:6.2f} magnitude {x['magnitude']:6.2f} "
                          f"mean_drop {x['mean_drop']:6.2f}"
                          + (f" | {common} fault frames" if on_rung else "")
                          + f" | {kinds or 'no event'}"
                          + (f" | {' '.join(x['files'])}" if x["files"] else ""))
            if fault:
                if hit:
                    line = (f"   FOUND: frames {hit['first']}-{hit['end'] - 1}, "
                            f"{hit['first'] - fa:+d} / {hit['end'] - fb:+d} frames from the fault's "
                            f"start / end; magnitude {hit['magnitude']:.2f}")
                else:
                    line = "   MISSED: no drop on the fault rung's curve meets the fault's frames"
                print(line + f"; other drops: {off_fault} on that curve, {off_other} on the others")
            rows.append([name, mode, fault["kind"] if fault else "none",
                         fault["rung"] if fault else "", str(fa if fault else ""),
                         str(fb if fault else ""), "1" if hit else "0",
                         str(hit["first"]) if hit else "", str(hit["end"]) if hit else "",
                         f"{hit['magnitude']:.3f}" if hit else "", str(off_fault), str(off_other),
                         str(len(run["drops"]))])
    if tsv:
        with open(tsv, "w", encoding="utf-8") as f:
            f.write("\t".join(["ladder", "mode", "fault", "rung", "fault_first", "fault_end",
                               "found", "drop_first", "drop_end", "magnitude",
                               "other_drops_same_curve", "other_drops_other_curves",
                               "drops"]) + "\n")
            for r in rows:
                f.write("\t".join(r) + "\n")


if __name__ == "__main__":
    main()
