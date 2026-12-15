#!/usr/bin/env python3
"""mirage_hlscheck --align-only over the HLS URLs of a validator extract's files.tsv (id, ..., url).

Usage: align_survey.py <mirage_hlscheck> <files.tsv> <out dir> [--jobs 3] [--timeout 240] [--ids a,b]
Per id: <id>.json (the report), <id>.txt (what the tool printed); index.tsv: id, exit, seconds, url.
Exit status of the tool: 0 no error, 1 errors found, 2 not checked; "timeout" when it was stopped.
Rows of the extract without a URL are left out. A URL not checked for a reason of the connection is
run once more at the end, alone (retried.txt).
"""
import csv, os, subprocess, sys, time, argparse
from concurrent.futures import ThreadPoolExecutor
ap = argparse.ArgumentParser()
ap.add_argument("tool"); ap.add_argument("files"); ap.add_argument("out")
ap.add_argument("--jobs", type=int, default=3); ap.add_argument("--timeout", type=int, default=240); ap.add_argument("--ids", default="")
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)
rows = [(r["id"], r["url"]) for r in csv.DictReader(open(a.files, newline=""), delimiter="\t") if r["url"]]   # two rows of the extract have none
if a.ids:
    want = set(a.ids.split(","))
    rows = [r for r in rows if r[0] in want]
def one(row):
    ident, url = row
    t0 = time.monotonic()
    try:
        p = subprocess.run([a.tool, "--align-only", "--quiet", "--json", os.path.join(a.out, ident + ".json"), url],
                           capture_output=True, text=True, timeout=a.timeout)
        status, text = str(p.returncode), p.stdout + p.stderr
    except subprocess.TimeoutExpired as e:
        status, text = "timeout", (e.stdout or b"").decode("utf-8", "replace") if isinstance(e.stdout, bytes) else (e.stdout or "")
    open(os.path.join(a.out, ident + ".txt"), "w").write(text)
    return ident, status, "%.1f" % (time.monotonic() - t0), url
with ThreadPoolExecutor(a.jobs) as ex:
    results = list(ex.map(one, rows))
# A URL that was not checked for a reason of the connection (not: a media playlist) is run once more, alone.
again = []
for i, r in enumerate(results):
    text = open(os.path.join(a.out, r[0] + ".txt")).read()
    if r[1] in ("0", "1") or "a media playlist, not a master playlist" in text or "a media playlist, not a multivariant playlist" in text: continue
    results[i] = one((r[0], r[3])); again.append(r[0])
with open(os.path.join(a.out, "index.tsv"), "w") as idx:
    idx.write("id\texit\tseconds\turl\n")
    for r in results: idx.write("\t".join(r) + "\n")
open(os.path.join(a.out, "retried.txt"), "w").write("Run a second time, alone, after not being checked in the run: " + (" ".join(again) or "none") + "\n")
print("done", len(rows), "retried", len(again))
