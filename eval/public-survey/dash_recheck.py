#!/usr/bin/env python3
"""Recomputes, from the segment lists in mirage_dashcheck's reports, the bit rate each Representation needs.

usage: python3 -I dash_recheck.py <scan dir> [<scan dir> ...] [--max-segments N] [--tsv FILE]
                                  [--json FILE]

A second implementation of the one rule, on the sizes and durations the
reports list, to check the checker's arithmetic; it does not measure the
segments again. For a Representation with segments (start s_k, duration d_k,
size b_k bytes) and the MPD's @minBufferTime M, delivered at a constant rate R
from the start of any segment i, playout begun M after the first bit, every
segment j >= i is in by the time it ends playing when

    8 * (b_i + ... + b_j) / R <= M + (s_j + d_j) - s_i ,

so the rate needed is the largest of 8 * (b_i + ... + b_j) / (M + s_j + d_j - s_i)
over i <= j. The script computes it for every Representation that has a
measured need_bps and no more than --max-segments segments (default 3000),
and prints how many agree with the report's need_bps within 0.1%, the largest
difference, and how many declare an @bandwidth below what it computed, by
more than 1% and at all.

A segment whose size the report does not have (it could not be sized) ends a
run: the rate is computed over each run of segments in a row that have sizes,
and the largest is taken. That is a lower bound of what the whole
Representation needs, since the rule holds for every i <= j and a run is some
of them. The count of Representations with such a segment is printed.
"""
import json, os, sys

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
sys.dont_write_bytecode = True
import reports  # noqa: E402


def need(segs, mbt):
    best = 0.0
    n = len(segs)
    for i in range(n):
        s_i = segs[i][0]
        bits = 0
        for j in range(i, n):
            bits += segs[j][2] * 8
            window = mbt + segs[j][0] + segs[j][1] - s_i
            if window > 0:
                r = bits / window
                if r > best:
                    best = r
    return best


def main():
    args = sys.argv[1:]
    cap = int(args[args.index("--max-segments") + 1]) if "--max-segments" in args else 3000
    tsv = args[args.index("--tsv") + 1] if "--tsv" in args else None
    js = args[args.index("--json") + 1] if "--json" in args else None
    dirs = [a for i, a in enumerate(args) if not a.startswith("--")
            and (i == 0 or args[i - 1] not in ("--max-segments", "--tsv", "--json"))]
    found = {}
    for d in dirs:
        for ident in reports.report_ids(d, "d"):
            found[ident] = reports.report_path(d, ident)
    rows = []
    skipped = 0
    with_gap = set()
    for ident, path in sorted(found.items()):
        doc = reports.load(path)
        mbt = (doc.get("mpd") or {}).get("min_buffer_time")
        if mbt is None:
            continue
        for r in doc.get("representations", []):
            me = r.get("measured") or {}
            segs = r.get("segment_list") or []
            if not me.get("need_bps") or not segs:
                continue
            if len(segs) > cap:
                skipped += 1
                continue
            runs, run = [], []
            for s in segs:
                if s[2] is None:
                    if run:
                        runs.append(run)
                    run = []
                else:
                    run.append(s)
            if run:
                runs.append(run)
            if not runs:
                continue
            if len(runs) > 1 or len(runs[0]) != len(segs):
                with_gap.add((ident, str(r.get("id"))))
            mine = max(need(run, mbt) for run in runs)
            rows.append((ident, str(r.get("id")), r.get("kind"), len(segs), mbt,
                         r["declared"].get("bandwidth"), me["need_bps"], mine))
    agree = sum(1 for r in rows if abs(r[7] - r[6]) <= 0.001 * r[6])
    worst = max((abs(r[7] - r[6]) / r[6] for r in rows), default=0.0)
    below1 = [r for r in rows if r[5] is not None and r[5] < r[7] * 0.99]
    below = [r for r in rows if r[5] is not None and r[5] < r[7]]
    print(f"reports: {len(found)}; Representations recomputed: {len(rows)} "
          f"(left out for more than {cap} segments: {skipped}); with a segment that has no size, "
          f"computed over the runs that have: {len(with_gap)} in {len({i for i, _ in with_gap})} manifests")
    print(f"agree with the report's need_bps within 0.1%: {agree} of {len(rows)}; "
          f"largest relative difference {worst:.6f}")
    print(f"@bandwidth below the recomputed need by more than 1%: {len(below1)} Representations "
          f"in {len({r[0] for r in below1})} manifests; below it at all: {len(below)} in "
          f"{len({r[0] for r in below})} manifests")
    if js:
        with open(js, "w", encoding="utf-8") as f:
            json.dump({
                "scans": [os.path.basename(os.path.normpath(d)) for d in dirs],
                "reports": len(found),
                "representations_recomputed": len(rows),
                "left_out_for_more_segments_than": {"limit": cap, "representations": skipped},
                "with_a_segment_without_size": {"representations": len(with_gap),
                                                "manifests": len({i for i, _ in with_gap})},
                "agree_within_0.1_percent": agree,
                "largest_relative_difference": worst,
                "bandwidth_below_recomputed_by_more_than_1_percent": {
                    "representations": len(below1), "manifests": len({r[0] for r in below1})},
                "bandwidth_below_recomputed": {
                    "representations": len(below), "manifests": len({r[0] for r in below})},
            }, f, indent=1, sort_keys=True)
            f.write("\n")
    if tsv:
        with open(tsv, "w", encoding="utf-8") as f:
            f.write("id\trepresentation\tkind\tsegments\tmin_buffer_time\tbandwidth\t"
                    "need_bps_report\tneed_bps_recomputed\n")
            for r in rows:
                f.write("\t".join(str(x) for x in r) + "\n")


if __name__ == "__main__":
    main()
