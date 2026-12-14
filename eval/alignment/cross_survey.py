#!/usr/bin/env python3
"""mirage_crosscheck over the pairs of a pairs.tsv (id, hls, dash, ...), three at a time, 180 s each.
Usage: cross_survey.py <mirage_crosscheck> <pairs.tsv> <out dir>
Per id: <id>.json, <id>.txt; index.tsv: id, exit (0 no error, 1 errors, 2 not compared, "timeout"), seconds."""
import csv, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
tool, pairs, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
rows = list(csv.DictReader(open(pairs, newline=""), delimiter="\t"))
def one(r):
    t0 = time.monotonic()
    try:
        p = subprocess.run([tool, "--json", os.path.join(out, r["id"] + ".json"), r["hls"], r["dash"]], capture_output=True, text=True, timeout=180)
        status, text = str(p.returncode), p.stdout + p.stderr
    except subprocess.TimeoutExpired:
        status, text = "timeout", ""
    open(os.path.join(out, r["id"] + ".txt"), "w").write(text)
    return r["id"], status, "%.1f" % (time.monotonic() - t0)
with ThreadPoolExecutor(3) as ex, open(os.path.join(out, "index.tsv"), "w") as f:
    f.write("id\texit\tseconds\n")
    for x in ex.map(one, rows): f.write("\t".join(x) + "\n"); f.flush()
print("done", len(rows))
