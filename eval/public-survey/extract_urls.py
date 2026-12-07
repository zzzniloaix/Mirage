#!/usr/bin/env python3
"""Extracts the HLS and DASH manifest URLs that the players' test lists name.

usage: python3 -I extract_urls.py <dir with the downloaded lists> <out.tsv>

The lists are data: they are read as text and matched with a regular
expression, never executed or imported. Output: url <TAB> kind <TAB> sources.
"""
import re, sys, os, collections

src_dir, out = sys.argv[1], sys.argv[2]
names = {
    "hlsjs_test-streams.js": "hls.js",
    "shaka_assets.js": "shaka",
    "dashjs_sources.json": "dash.js",
    "media3_exolist.json": "media3",
    "vhs_sources.json": "vhs",
}
pat = re.compile(r"""https?://[^\s'"`<>\\)]+?\.(?:m3u8|mpd)(?:\?[^\s'"`<>\\)]*)?""", re.I)
found = collections.OrderedDict()
for fn, label in names.items():
    p = os.path.join(src_dir, fn)
    if not os.path.exists(p):
        print("missing", fn, file=sys.stderr); continue
    text = open(p, encoding="utf-8", errors="replace").read()
    # sources.json of some lists escape slashes
    text = text.replace("\\/", "/")
    for m in pat.finditer(text):
        u = m.group(0).rstrip(",;")
        found.setdefault(u, [])
        if label not in found[u]:
            found[u].append(label)
with open(out, "w", encoding="utf-8") as f:
    for u, labels in found.items():
        kind = "hls" if ".m3u8" in u.lower() else "dash"
        f.write(f"{u}\t{kind}\t{','.join(labels)}\n")
kinds = collections.Counter("hls" if ".m3u8" in u.lower() else "dash" for u in found)
by = collections.Counter(l for ls in found.values() for l in ls)
print("urls:", len(found), dict(kinds), dict(by))
