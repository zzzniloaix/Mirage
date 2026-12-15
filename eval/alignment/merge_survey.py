#!/usr/bin/env python3
"""Merge a survey run with the reruns of the ids that a fetch failed on.
Usage: merge_survey.py <out dir> <base run> <rerun>...   Per id the last attempt that read every playlist
is kept, else the last attempt; retries.txt lists what was run again and why."""
import csv, json, os, shutil, sys
out, base, reruns = sys.argv[1], sys.argv[2], sys.argv[3:]
def rows(d): return list(csv.DictReader(open(os.path.join(d, "index.tsv"), newline=""), delimiter="\t"))
def state(d, r):
    j = os.path.join(d, r["id"] + ".json")
    if r["exit"] not in ("0", "1") or not os.path.exists(j): return "no report (%s)" % r["exit"]
    a = json.load(open(j)).get("alignment")
    if a is None: return "no report (%s)" % r["exit"]
    return "a playlist not readable" if any("playlist not readable" in f["title"] for f in a["findings"]) else "complete"
os.makedirs(out, exist_ok=True)
keep = {r["id"]: (base, r) for r in rows(base)}
order = [r["id"] for r in rows(base)]
log = {}
for d in reruns:
    for r in rows(d):
        was = state(*keep[r["id"]]); now = state(d, r)
        log.setdefault(r["id"], [was]).append(now)
        if now == "complete" or was != "complete": keep[r["id"]] = (d, r)
fields = list(rows(base)[0].keys())
with open(os.path.join(out, "index.tsv"), "w", newline="") as f:
    w = csv.DictWriter(f, fields, delimiter="\t", lineterminator="\n"); w.writeheader()
    for i in order:
        d, r = keep[i]; w.writerow(r)
        for ext in (".json", ".txt"):
            p = os.path.join(d, i + ext)
            if os.path.exists(p): shutil.copyfile(p, os.path.join(out, i + ext))
with open(os.path.join(out, "retries.txt"), "w") as f:
    f.write("Ids run again because a playlist could not be fetched or the run timed out: the state of each attempt in order; the last complete one is kept, else the last.\n")
    for i in order:
        if i in log: f.write("%s\t%s\n" % (i, " -> ".join(log[i])))
print(open(os.path.join(out, "retries.txt")).read())
