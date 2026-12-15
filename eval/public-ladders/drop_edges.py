#!/usr/bin/env python3
"""Over the ladder runs: how many of the drops a timeline document detected begin or end at a key frame of their rung.

usage: python3 -I drop_edges.py <run dir> --out <file.json> [--selection <selection.tsv>]

<run dir> has one directory per ladder with timeline.json and report.json, plain or compressed
with xz. Nothing is scored and nothing is detected here: the drops are the document's own
(attributions with "detected" true on a pair's curve, found with the parameters its "detection"
key records), the key frames are its decoder/keyframe events, and a curve's points are the frames
of that pair in the ladder report.

For every drop:

  ends at a key frame    the first point of the curve after the drop's last low point sits at a
                         reference frame where the timeline has a key frame of the scored rung:
                         the run of low scores stops where a key frame of that rung begins.
  begins at a key frame  the drop's first low point sits at such a frame.
  at random              the share of the curve's points that sit at a key frame of the rung: what
                         either count would be, per drop, if a drop's edge fell on any point alike.

A drop's interval is half-open, so the key frame it ends at is the frame after it and is not
among the events the document lists for the drop without a margin.

Prints a line per ladder and writes the same with the totals over the ladders that --selection
gives in_totals yes (all of them without it): the drops, those that end and those that begin at a
key frame, the sum of the shares, and per ladder the median distance between a rung's key frames.
This is a count of coincidences on one axis; it says nothing about why a score is low.
Python 3 standard library.
"""
import bisect, json, lzma, os, statistics, sys

sys.dont_write_bytecode = True


def load(d, name):
    for n in (name, name + ".xz"):
        p = os.path.join(d, n)
        if os.path.exists(p):
            with (lzma.open(p, "rt", encoding="utf-8") if n.endswith(".xz") else open(p, encoding="utf-8")) as f:
                return json.load(f)
    return None


def edges(doc, report):
    """Per pair of the document: its drops and how many begin or end at a key frame of its rung."""
    rung_of = {v["pair"]: v["id"] for v in doc["variants"] if v["pair"] is not None}
    keys = {}
    for e in doc["timeline"]:
        if e["source"] == "decoder" and e["type"] == "keyframe" and e["ref_index"] is not None:
            keys.setdefault(e["variant"], set()).add(e["ref_index"])
    rows = []
    for pair in sorted(rung_of):
        rung = rung_of[pair]
        points = sorted(f["ref_index"] for f in report["pairs"][pair]["frames"])
        at_key = keys.get(rung, set())
        share = sum(1 for p in points if p in at_key) / len(points) if points else 0.0
        drops = [a["interval"] for a in doc["attributions"]
                 if a["detected"] and a["curve"]["kind"] == "pair" and a["curve"]["index"] == pair]
        ends = begins = 0
        for iv in drops:
            j = bisect.bisect_left(points, iv["ref_end"])
            ends += j < len(points) and points[j] in at_key
            begins += iv["ref_index"] in at_key
        k = sorted(at_key)
        gaps = [b - a for a, b in zip(k, k[1:])]
        rows.append({"pair": pair, "variant": rung, "points": len(points), "key_frames": len(k),
                     "share_of_points_at_a_key_frame": share,
                     "median_key_frame_distance_in_reference_frames": statistics.median(gaps) if gaps else None,
                     "drops": len(drops), "end_at_a_key_frame": ends, "begin_at_a_key_frame": begins,
                     "at_random": share * len(drops)})
    return rows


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
        report = load(d, "report.json") if doc is not None else None
        if doc is None or report is None:
            continue
        counted = selection is None or selection.get(ident, {}).get("in_totals") == "yes"
        rows = edges(doc, report)
        tot = {k: sum(r[k] for r in rows) for k in ("drops", "end_at_a_key_frame", "begin_at_a_key_frame", "at_random")}
        dist = [r["median_key_frame_distance_in_reference_frames"] for r in rows
                if r["median_key_frame_distance_in_reference_frames"] is not None]
        det = doc["detection"]
        row = {"id": ident, "in_totals": counted, "frame_duration": doc["axis"]["frame_duration"],
               "detection": {k: det[k] for k in ("threshold", "window", "min_points")},
               "median_key_frame_distance_in_reference_frames": statistics.median(dist) if dist else None,
               **tot, "rungs": rows}
        ladders.append(row)
        print(("" if counted else "(not in the totals) ")
              + f"{ident}: {tot['drops']} drops; {tot['end_at_a_key_frame']} end at a key frame of their rung, "
                f"{tot['begin_at_a_key_frame']} begin at one; at random {tot['at_random']:.1f}; "
                f"a key frame every {row['median_key_frame_distance_in_reference_frames']} reference frames "
                f"of {doc['axis']['frame_duration']} s (median)")
    mine = [l for l in ladders if l["in_totals"]]
    detections = sorted({json.dumps(l["detection"], sort_keys=True) for l in mine})
    doc = {"ladders": len(mine), "not_in_totals": [l["id"] for l in ladders if not l["in_totals"]],
           "detection": [json.loads(x) for x in detections],
           "drops": sum(l["drops"] for l in mine),
           "end_at_a_key_frame": sum(l["end_at_a_key_frame"] for l in mine),
           "begin_at_a_key_frame": sum(l["begin_at_a_key_frame"] for l in mine),
           "at_random": sum(l["at_random"] for l in mine),
           "ladders_on_which_most_drops_end_at_a_key_frame":
               [{"id": l["id"], "drops": l["drops"], "end_at_a_key_frame": l["end_at_a_key_frame"]}
                for l in mine if l["drops"] and 2 * l["end_at_a_key_frame"] > l["drops"]],
           "per_ladder": ladders}
    with open(out, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1, sort_keys=True)
        f.write("\n")
    print(json.dumps({k: v for k, v in doc.items() if k != "per_ladder"}, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
