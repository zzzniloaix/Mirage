#!/usr/bin/env python3
"""Totals over the ladder runs of ladders.py: ladders, pairs, frame pairs, drops, and what the drops are listed with.

usage: python3 -I ladder_totals.py <run dir> --out <file.json> [--selection <selection.tsv>]

<run dir> has one directory per ladder with report.json, timeline.json and drops.json, plain or
compressed with xz, and steps.tsv. A ladder counts when its four steps ended with status 0. Per
ladder and in all: the pairs of its report, the frame pairs scored and the frames that failed to
pair, the pairs that carry a warning, the drops of drops.json on the pairs' curves, and the events
those drops are listed with, by source and type, each event counted once per drop that lists it;
how many drops are listed with an event that is neither a segment nor a key frame; and how much of
the curves the drops cover: per pair the reference frames in its drops (drop_frames) out of the
reference frames from its first scored frame to its last (curve_frames), which is the axis a
drop's interval is on. In all it also gives how many ladders have a drop, and which have more
than half of their curves' reference frames in drops.

With --selection, a table with the columns id, scored and in_totals: the totals are those of the
ladders it gives in_totals yes; a ladder with a run and in_totals no has its row, marked, and is
not added up; a ladder it gives scored yes that has no complete run is named in not_complete.
"""
import collections, json, lzma, os, sys


def load(d, name):
    for n in (name, name + ".xz"):
        p = os.path.join(d, n)
        if os.path.exists(p):
            with (lzma.open(p, "rt", encoding="utf-8") if n.endswith(".xz") else open(p, encoding="utf-8")) as f:
                return json.load(f)
    return None


def main():
    root, out = sys.argv[1], sys.argv[sys.argv.index("--out") + 1]
    selection = None
    if "--selection" in sys.argv:
        lines = open(sys.argv[sys.argv.index("--selection") + 1], encoding="utf-8").read().splitlines()
        head = lines[0].split("\t")
        selection = {r["id"]: r for r in (dict(zip(head, l.split("\t"))) for l in lines[1:])}
    ladders, total = [], collections.Counter()
    listed = collections.Counter()
    for ident in sorted(os.listdir(root)):
        d = os.path.join(root, ident)
        steps = os.path.join(d, "steps.tsv")
        if not os.path.isdir(d) or not os.path.exists(steps):
            continue
        counted = selection is None or selection.get(ident, {}).get("in_totals") == "yes"
        ok = [l.split("\t")[1] for l in open(steps, encoding="utf-8").read().splitlines()[1:]]
        if len(ok) != 4 or any(x != "0" for x in ok):
            ladders.append({"id": ident, "complete": False, "in_totals": counted})
            continue
        rep, tl, dr = load(d, "report.json"), load(d, "timeline.json"), load(d, "drops.json")
        events = {e["id"]: e for e in dr["timeline"]}
        pairs = rep["pairs"]
        row = {"id": ident, "complete": True, "in_totals": counted, "master": rep["ladder"]["url"],
               "reference_mode": rep["reference_mode"],
               "pairs": len(pairs), "frame_pairs": sum(p["alignment"]["paired"] for p in pairs),
               "frames_failed": sum(p["alignment"]["failed"] for p in pairs),
               "pairs_with_a_warning": sum(1 for p in pairs if p.get("warnings")),
               "timeline_warnings": len(tl.get("warnings") or []), "drops": 0, "drops_with_another_event": 0,
               "drop_frames": 0, "curve_frames": 0}
        span = {}
        for p in pairs:
            idx = [f["ref_index"] for f in p["frames"]]
            if idx:
                span[p["index"]] = (min(idx), max(idx) + 1)
                row["curve_frames"] += max(idx) + 1 - min(idx)
        covered = collections.defaultdict(set)
        mine = collections.Counter()
        for a in dr["attributions"]:
            if a["curve"]["kind"] != "pair":
                continue
            row["drops"] += 1
            lo, hi = span.get(a["curve"]["index"], (0, 0))
            covered[a["curve"]["index"]].update(range(max(a["interval"]["ref_index"], lo), min(a["interval"]["ref_end"], hi)))
            kinds = {f"{events[x['event']]['source']}/{events[x['event']]['type']}"
                     for g in a["overlapping_events"] for x in g["events"]}
            mine.update(kinds)
            if kinds - {"playlist/segment", "decoder/keyframe"}:
                row["drops_with_another_event"] += 1
        row["drop_frames"] = sum(len(v) for v in covered.values())
        row["drops_listed_with"] = dict(sorted(mine.items()))
        ladders.append(row)
        if counted:
            listed.update(mine)
            for k in ("pairs", "frame_pairs", "frames_failed", "pairs_with_a_warning", "drops", "drops_with_another_event",
                      "drop_frames", "curve_frames"):
                total[k] += row[k]
        print(("" if counted else "(not in the totals) ") + f"{ident}: {row['pairs']} pairs, {row['frame_pairs']} frame pairs, {row['frames_failed']} failed, "
              f"{row['drops']} drops ({row['drops_with_another_event']} with another event) over {row['drop_frames']} of "
              f"{row['curve_frames']} reference frames {row['drops_listed_with']}")
    missing = [r["id"] for r in ladders if not r["complete"] and r["in_totals"]]
    if selection is not None:
        have = {r["id"] for r in ladders}
        missing += sorted(i for i, r in selection.items() if r.get("in_totals") == "yes" and i not in have)
    counted_rows = [r for r in ladders if r["complete"] and r["in_totals"]]
    doc = {"ladders": len(counted_rows), "not_complete": missing,
           "not_in_totals": [r["id"] for r in ladders if not r["in_totals"]],
           "ladders_with_a_drop": sum(1 for r in counted_rows if r["drops"]),
           "ladders_with_more_than_half_of_the_curves_in_drops":
               sorted(r["id"] for r in counted_rows if 2 * r["drop_frames"] > r["curve_frames"]),
           "totals": dict(total), "drops_listed_with": dict(sorted(listed.items())), "per_ladder": ladders}
    with open(out, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1, sort_keys=True)
        f.write("\n")
    print(json.dumps({k: doc[k] for k in ("ladders", "not_complete", "not_in_totals", "ladders_with_a_drop",
                                          "ladders_with_more_than_half_of_the_curves_in_drops", "totals",
                                          "drops_listed_with")}, sort_keys=True))


if __name__ == "__main__":
    main()
