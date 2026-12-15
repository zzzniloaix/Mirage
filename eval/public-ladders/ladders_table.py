#!/usr/bin/env python3
"""Prints ladder_totals.py's totals.json as the Markdown table of eval/public-ladders/README.md.

usage: python3 -I ladders_table.py <totals.json>
"""
import json, sys


def main():
    doc = json.load(open(sys.argv[1], encoding="utf-8"))
    print("| Ladder | Master playlist | Pairs | Frame pairs | Frames not paired | Drops | Reference frames in drops, of the curves' |")
    print("|---|---|---|---|---|---|---|")
    for r in doc["per_ladder"]:
        if not r["complete"]:
            print(f"| `{r['id']}` | not complete | | | | | |")
            continue
        mark = "" if r.get("in_totals", True) else " (not in the totals)"
        print(f"| `{r['id']}`{mark} | {r['master']} | {r['pairs']} | {r['frame_pairs']} | {r['frames_failed']} | {r['drops']} | "
              f"{r['drop_frames']} of {r['curve_frames']} |")
    t = doc["totals"]
    print(f"| {doc['ladders']} ladders | | {t['pairs']} | {t['frame_pairs']} | {t['frames_failed']} | {t['drops']} | "
          f"{t['drop_frames']} of {t['curve_frames']} |")
    return 0


if __name__ == "__main__":
    sys.exit(main())
