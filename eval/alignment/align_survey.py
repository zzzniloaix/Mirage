#!/usr/bin/env python3
"""mirage_hlscheck --align-only over the HLS URLs of a validator extract's files.tsv (id, ..., url).

Usage: align_survey.py <mirage_hlscheck> <files.tsv> <out dir> [--jobs 3] [--timeout 240] [--ids a,b]
Per id: <id>.json (the report), <id>.txt (what the tool printed); index.tsv: id, exit, seconds, url.
Exit status of the tool: 0 no error, 1 errors found, 2 not checked; "timeout" when it was stopped.
"""
import csv, os, subprocess, sys, time, argparse
from concurrent.futures import ThreadPoolExecutor
ap = argparse.ArgumentParser()
ap.add_argument("tool"); ap.add_argument("files"); ap.add_argument("out")
ap.add_argument("--jobs", type=int, default=3); ap.add_argument("--timeout", type=int, default=240); ap.add_argument("--ids", default="")
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)
rows = [(r["id"], r["url"]) for r in csv.DictReader(open(a.files, newline=""), delimiter="\t")]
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
with ThreadPoolExecutor(a.jobs) as ex, open(os.path.join(a.out, "index.tsv"), "w") as idx:
    idx.write("id\texit\tseconds\turl\n")
    for r in ex.map(one, rows):
        idx.write("\t".join(r) + "\n"); idx.flush()
        print(*r[:3], flush=True)
print("done", len(rows))
