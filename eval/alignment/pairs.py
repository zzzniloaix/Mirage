#!/usr/bin/env python3
"""Candidate pairs of one presentation as HLS and as DASH among the survey's list: an HLS URL and a
DASH URL of one host whose directories are equal once the formats' names are taken out of them
("hls", "m3u8", "dash", "mpd", with a separator beside them), and, where a directory has several of
either, whose file names are equal once the usual words are taken out ("master", "manifest", "dash",
"playlist", "index", "stream", "hls"): master_ec3.m3u8 goes with dash_ec3.mpd. A candidate is not a
claim that the two are one presentation. Writes pairs.tsv: id, hls, dash, how.
Usage: pairs.py <candidates.tsv> <pairs.tsv>"""
import re, sys, collections
rows = [l.rstrip("\n").split("\t") for l in open(sys.argv[1])]
h = [r[0] for r in rows if r[1] == "hls"]; d = [r[0] for r in rows if r[1] == "dash"]
def parts(u):
    u = re.sub(r"[?#].*$", "", u); p = u.split("/")
    return p[2], "/".join(p[3:-1]), p[-1]
def ndir(path):
    return re.sub(r"[-_.]?(hls|m3u8|dash|mpd)[-_.]?", "", path, flags=re.I).strip("/")
def nfile(name):
    name = re.sub(r"\.(m3u8|mpd)$", "", name, flags=re.I)
    name = re.sub(r"(master|manifest|playlist|dash|index|stream|hls|\(format=[^)]*\))", "", name, flags=re.I)
    return re.sub(r"^[-_.]+|[-_.]+$", "", name).lower()
dk = collections.defaultdict(list)
for u in d:
    host, path, name = parts(u); dk[(host, ndir(path))].append((path, name, u))
out = []
for u in h:
    host, path, name = parts(u)
    cands = dk.get((host, ndir(path)), [])
    if not cands: continue
    same = [c for c in cands if nfile(c[1]) == nfile(name)]
    pick = (same or cands)[0]
    how = ("the same directory" if pick[0] == path else "directories that differ by the format's name") + \
          (", the same file name" if same else ", another file name")
    out.append((u, pick[2], how))
with open(sys.argv[2], "w") as f:
    f.write("id\thls\tdash\thow\n")
    for i, (a, b, how) in enumerate(out, 1): f.write("x%03d\t%s\t%s\t%s\n" % (i, a, b, how))
print(len(out), "pairs;", sum(1 for o in out if "another file name" in o[2]), "of them by another file name")
