#!/usr/bin/env python3
"""Where a rung's key frames sit against the reference's, from a timeline document.

usage: python3 -I keyframe_offsets.py <timeline.json> [--json FILE]

Every key frame is an event at a reference frame (mirage_vmaf timeline). A key
frame at the start of a segment is where the packager cut; a key frame inside a
segment is one the encoder chose, at a scene cut as a rule. For each distorted
variant, each of its key frames inside a segment is set against the reference's
nearest key frame inside a segment, and the differences are counted, in
reference frames: 0 when both encoders put the key frame at the same frame.
The same count is made for the key frames at segment starts.

Prints, per variant: its key frames inside segments, how many have a reference
key frame within 3 frames, and the count at each difference.
"""
import bisect, collections, json, sys


def offsets(doc):
    """The result for a timeline document, and the lines main() prints."""
    lines = []
    seg_start = collections.defaultdict(set)     # variant -> reference frames where its segments start
    keys = collections.defaultdict(list)         # variant -> reference frames of its key frames
    for e in doc["timeline"]:
        if e["type"] == "segment" and e["source"] == "playlist":
            seg_start[e["variant"]].add(e["ref_index"])
        elif e["type"] == "keyframe":
            keys[e["variant"]].append(e["ref_index"])
    ref = next(i for i, v in enumerate(doc["variants"]) if v["role"] == "reference")
    result = {"reference": doc["variants"][ref]["url"], "variants": []}
    for inside in (True, False):
        ref_keys = sorted(k for k in keys[ref] if (k not in seg_start[ref]) == inside)
        for i, v in enumerate(doc["variants"]):
            if i == ref:
                continue
            mine = sorted(k for k in keys[i] if (k not in seg_start[i]) == inside)
            diffs = collections.Counter()
            near = 0
            for k in mine:
                j = bisect.bisect_left(ref_keys, k)
                cand = [ref_keys[x] for x in (j - 1, j) if 0 <= x < len(ref_keys)]
                if not cand:
                    continue
                d = min((k - c for c in cand), key=abs)
                if abs(d) <= 3:
                    near += 1
                    diffs[d] += 1
            row = {"variant": i, "pair": v.get("pair"), "url": v["url"],
                   "where": "inside segments" if inside else "at segment starts",
                   "key_frames": len(mine), "reference_key_frames": len(ref_keys),
                   "within_3_frames_of_a_reference_key_frame": near,
                   "difference_in_reference_frames": {str(d): n for d, n in sorted(diffs.items())}}
            result["variants"].append(row)
            lines.append(f"{row['where']:17s} variant {i} (pair {v.get('pair')}) {v['url'][-34:]}: {len(mine)} key frames, "
                         f"reference {len(ref_keys)}; within 3 frames {near}; differences {dict(sorted(diffs.items()))}")
    return result, lines


def main():
    doc = json.load(open(sys.argv[1], encoding="utf-8"))
    out = sys.argv[sys.argv.index("--json") + 1] if "--json" in sys.argv else None
    result, lines = offsets(doc)
    print("\n".join(lines))
    if out:
        with open(out, "w", encoding="utf-8") as f:
            json.dump(result, f, indent=1, sort_keys=True)
            f.write("\n")


if __name__ == "__main__":
    main()
