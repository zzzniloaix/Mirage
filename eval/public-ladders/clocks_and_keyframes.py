#!/usr/bin/env python3
"""Over the ladder runs: where a playlist's clock leaves the frames, and where a rung's key frames leave the reference's.

usage: python3 -I clocks_and_keyframes.py <run dir> --out <file.json> [--selection <selection.tsv>]

<run dir> has one directory per ladder with timeline.json, plain or compressed with xz. Two things
are read from each timeline document and nothing is scored:

  clocks      the document's own check of its axis (axis.runs): each run of reference frames on
              which the seconds counted from the playlist's declared durations and the seconds
              counted in frames differ by more than half a frame, with the largest difference.
  key frames  keyframe_offsets.py's count for every rung: its key frames inside segments, which an
              encoder puts at scene cuts as a rule, and its key frames at segment starts, where
              the packager cut, each set against the reference's nearest key frame of the same
              kind, in reference frames.

A rung is called displaced when it has key frames inside segments within 3 frames of one of the
reference's, and more than half of them sit at another difference than the one most of its key
frames at segment starts have. A rung whose timestamps run a frame after the reference's has both
kinds of key frame a frame after, and is not displaced; a rung whose pictures run late against its
own timestamps has its scene cuts later than its segment starts put them.

Prints a line per ladder and writes the same with the totals: of the ladders that --selection gives
in_totals yes (all of them without it), how many have a run of the clocks and which; their rungs,
those with a key frame inside a segment near one of the reference's, and those displaced.
Python 3 standard library; keyframe_offsets.py beside it.
"""
import json, lzma, os, sys

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
sys.dont_write_bytecode = True
import keyframe_offsets  # noqa: E402


def load(d, name):
    for n in (name, name + ".xz"):
        p = os.path.join(d, n)
        if os.path.exists(p):
            with (lzma.open(p, "rt", encoding="utf-8") if n.endswith(".xz") else open(p, encoding="utf-8")) as f:
                return json.load(f)
    return None


def main():
    args = sys.argv[1:]
    if len(args) < 3 or "--help" in args:
        print(__doc__)
        return 2
    root, out = args[0], args[args.index("--out") + 1]
    selection = None
    if "--selection" in args:
        lines = open(args[args.index("--selection") + 1], encoding="utf-8").read().splitlines()
        head = lines[0].split("\t")
        selection = {r["id"]: r for r in (dict(zip(head, l.split("\t"))) for l in lines[1:])}
    ladders = []
    for ident in sorted(os.listdir(root)):
        d = os.path.join(root, ident)
        doc = load(d, "timeline.json") if os.path.isdir(d) else None
        if doc is None:
            continue
        counted = selection is None or selection.get(ident, {}).get("in_totals") == "yes"
        axis = doc["axis"]
        runs = [{k: r[k] for k in ("test", "first", "last", "frames", "largest", "largest_at")}
                for r in axis.get("runs") or []]
        result, _ = keyframe_offsets.offsets(doc)
        inside = {v["variant"]: v for v in result["variants"] if v["where"] == "inside segments"}
        starts = {v["variant"]: v for v in result["variants"] if v["where"] == "at segment starts"}
        rungs = []
        for variant in sorted(inside):
            a, b = inside[variant], starts[variant]
            di = {int(k): n for k, n in a["difference_in_reference_frames"].items()}
            ds = {int(k): n for k, n in b["difference_in_reference_frames"].items()}
            usual = max(sorted(ds), key=lambda k: ds[k]) if ds else None
            near = a["within_3_frames_of_a_reference_key_frame"]
            elsewhere = sum(n for k, n in di.items() if k != usual) if usual is not None else 0
            rungs.append({"variant": variant, "pair": a["pair"], "url": a["url"],
                          "inside_segments": {"key_frames": a["key_frames"], "near_a_reference_key_frame": near,
                                              "difference_in_reference_frames": a["difference_in_reference_frames"]},
                          "at_segment_starts": {"key_frames": b["key_frames"],
                                                "near_a_reference_key_frame": b["within_3_frames_of_a_reference_key_frame"],
                                                "difference_in_reference_frames": b["difference_in_reference_frames"],
                                                "most_frequent_difference": usual},
                          "inside_at_another_difference": elsewhere,
                          "displaced": bool(near) and usual is not None and 2 * elsewhere > near})
        row = {"id": ident, "in_totals": counted, "reference": result["reference"], "frames": axis["frames"],
               "frame_duration": axis["frame_duration"], "seconds": axis["seconds"], "clock_runs": runs, "rungs": rungs}
        ladders.append(row)
        print(("" if counted else "(not in the totals) ") + f"{ident}: {axis['frames']} frames of {axis['frame_duration']} s; "
              + ("clocks agree" if not runs else "; ".join(
                  f"clocks differ on frames {r['first']} to {r['last']}, by up to {r['largest']:.3f} s" for r in runs))
              + f"; {len(rungs)} rungs, {sum(1 for g in rungs if g['inside_segments']['near_a_reference_key_frame'])} with key frames "
              f"inside segments near the reference's, displaced: "
              + (", ".join(f"pair {g['pair']} ({g['inside_at_another_difference']} of "
                           f"{g['inside_segments']['near_a_reference_key_frame']})" for g in rungs if g["displaced"]) or "none"))
    mine = [l for l in ladders if l["in_totals"]]
    rungs = [g for l in mine for g in l["rungs"]]
    doc = {"ladders": len(mine), "not_in_totals": [l["id"] for l in ladders if not l["in_totals"]],
           "ladders_with_a_clock_run": [{"id": l["id"], "largest": max((r["largest"] for r in l["clock_runs"]), key=abs),
                                         "frames": sum(r["frames"] for r in l["clock_runs"]), "of": l["frames"],
                                         "frame_duration": l["frame_duration"]} for l in mine if l["clock_runs"]],
           "rungs": len(rungs),
           "rungs_with_key_frames_inside_segments": sum(1 for g in rungs if g["inside_segments"]["near_a_reference_key_frame"]),
           "rungs_displaced": sum(1 for g in rungs if g["displaced"]),
           "ladders_with_a_displaced_rung": [l["id"] for l in mine if any(g["displaced"] for g in l["rungs"])],
           "per_ladder": ladders}
    with open(out, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1, sort_keys=True)
        f.write("\n")
    print(json.dumps({k: v for k, v in doc.items() if k != "per_ladder"}, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
