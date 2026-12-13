#!/usr/bin/env python3
"""Candidate pairs of one presentation as HLS and as DASH among the survey's list: an HLS URL and a
DASH URL of the same host whose directories are equal, or equal once "hls"/"m3u8" and "dash"/"mpd"
are taken out. A candidate, not a claim that the two are one presentation. Writes pairs.tsv: id, hls, dash."""
import re, sys, collections
rows = [l.rstrip("\n").split("\t") for l in open(sys.argv[1])]
h = [r[0] for r in rows if r[1] == "hls"]; d = [r[0] for r in rows if r[1] == "dash"]
def key(u):
    u = re.sub(r"\?.*$", "", u)
    return u.split("/")[2], "/".join(u.split("/")[3:-1])
dk = collections.defaultdict(list)
for u in d: dk[key(u)].append(u)
out = []
for u in h:
    host, path = key(u)
    if (host, path) in dk:
        out.append((u, dk[(host, path)][0])); continue
    for (dh, dp), us in dk.items():
        if dh == host and path != dp and re.sub(r"hls|m3u8|HLS", "", path) == re.sub(r"dash|mpd|DASH", "", dp):
            out.append((u, us[0])); break
with open(sys.argv[2], "w") as f:
    f.write("id\thls\tdash\n")
    for i, (a, b) in enumerate(out, 1): f.write("x%03d\t%s\t%s\n" % (i, a, b))
print(len(out), "pairs")
