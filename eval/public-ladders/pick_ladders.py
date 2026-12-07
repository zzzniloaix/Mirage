#!/usr/bin/env python3
"""Lists the HLS manifests of the scans that the ladder scorer and the timeline can take.

usage: python3 -I pick_ladders.py <scan dir> [<scan dir> ...] [--fetch] [--tsv <file>]

The scans are scan.py's, in their order: a manifest's line in a later scan
replaces its line in an earlier one. From each report of mirage_hlscheck
(<id>.json, or <id>.json.xz): the video variants (those whose first read has a
video stream), their sizes, the playlists' durations, the keys the report has
and whether it says a playlist or a segment read is encrypted, and whether the
segments read are MPEG-TS (no sample entry) or fragmented MP4.
With --fetch the first video playlist is read again and its EXT-X-ENDLIST,
EXT-X-MAP, EXT-X-DISCONTINUITY, EXT-X-BYTERANGE, EXT-X-PROGRAM-DATE-TIME,
EXT-X-KEY and marker tags are counted; when its address of the scan's day
answers with an HTTP error, the master is read again for the first entry with
a RESOLUTION, and the table says so.

Prints one line per manifest with at least two video sizes; --tsv writes the
same as a table, with a last column `takes`: `yes` for a manifest in MPEG-TS
alone that the report has no key for and does not call encrypted and, when
the playlist was fetched, with EXT-X-ENDLIST and without EXT-X-KEY; otherwise
what keeps it out. Python 3 standard library.
"""
import json, lzma, os, sys, urllib.error, urllib.parse, urllib.request

TAGS = ("EXT-X-ENDLIST", "EXT-X-MAP", "EXT-X-DISCONTINUITY\n", "EXT-X-DATERANGE", "EXT-X-CUE",
        "EXT-OATCLS-SCTE35", "EXT-X-SCTE35", "EXT-X-BYTERANGE", "EXT-X-PROGRAM-DATE-TIME", "EXT-X-KEY")


def load(d, ident):
    for name, op in ((ident + ".json", open), (ident + ".json.xz", lzma.open)):
        p = os.path.join(d, name)
        if os.path.exists(p):
            try:
                with op(p, "rt", encoding="utf-8") as f:
                    return json.load(f)
            except (OSError, ValueError, lzma.LZMAError):
                return None
    return None


def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": "curl/8"})
    return urllib.request.urlopen(req, timeout=20).read(4 << 20).decode("utf-8", "replace")


def first_video_playlist(master):
    """The address of the first EXT-X-STREAM-INF entry with a RESOLUTION, in the master as it is now."""
    lines = get(master).splitlines()
    for i, line in enumerate(lines):
        if line.startswith("#EXT-X-STREAM-INF") and "RESOLUTION=" in line:
            for nxt in lines[i + 1:]:
                if nxt.strip() and not nxt.startswith("#"):
                    return urllib.parse.urljoin(master, nxt.strip())
    return None


def main():
    args = sys.argv[1:]
    if not args or "--help" in args:
        print(__doc__)
        return 2
    fetch = "--fetch" in args
    tsv = args[args.index("--tsv") + 1] if "--tsv" in args else None
    dirs, skip = [], False
    for x in args:
        if skip:
            skip = False
        elif x == "--tsv":
            skip = True
        elif not x.startswith("--"):
            dirs.append(x)
    rows = {}
    for d in dirs:
        with open(os.path.join(d, "index.tsv"), encoding="utf-8") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 9 and p[1] == "hls":
                    if p[5] == "1":
                        rows[p[0]] = (d, p[2], p[7], p[8])
                    else:
                        rows.pop(p[0], None)
    out = []
    for ident, (d, status, sources, url) in sorted(rows.items()):
        doc = load(d, ident)
        if doc is None:
            continue
        pls = {p["uri"]: p for p in doc.get("playlists", [])}
        sizes, durs, keys, kinds, fps = [], [], set(), set(), set()
        first_uri, encrypted = None, False
        for v in doc.get("variants", []):
            p = pls.get(v.get("uri"))
            if not p or not p.get("reads"):
                continue
            r = p["reads"][0]
            vid = r.get("video")
            if not vid:
                continue
            first_uri = first_uri or v["uri"]
            sizes.append((vid.get("width"), vid.get("height")))
            durs.append(p.get("duration") or 0)
            keys.add(str(p.get("key")))
            if p.get("encrypted") or any(x.get("encrypted") for x in p["reads"]):
                encrypted = True
            kinds.add("fmp4" if vid.get("sample_entry") else "ts")
            if r.get("frame_rate"):
                fps.add(round(r["frame_rate"], 2))
        if len(set(sizes)) < 2:
            continue
        counts, failed, via = {}, "", ""
        if fetch and first_uri:
            try:
                try:
                    body = get(first_uri)
                except urllib.error.HTTPError as e:
                    # A master whose playlists' addresses expire: read it again for today's.
                    again = first_video_playlist(url)
                    if not again:
                        raise
                    via = f"master read again after HTTP {e.code}; "
                    body = get(again)
                for t in TAGS:
                    n = body.count("#" + t)
                    if n:
                        counts[t.strip()] = n
            except Exception as e:  # a listing: say what failed and go on
                failed = f"fetch failed: {type(e).__name__}" + (f" {e.code}" if hasattr(e, "code") else "")
        why = []
        if kinds != {"ts"}:
            why.append("not MPEG-TS alone")
        if keys != {"None"}:
            why.append("a key in the report")
        if encrypted:
            why.append("encrypted in the report")
        if fetch and not failed:
            if "EXT-X-KEY" in counts:
                why.append("EXT-X-KEY")
            if "EXT-X-ENDLIST" not in counts:
                why.append("no EXT-X-ENDLIST")
        if failed:
            why.append(failed)
        out.append({"id": ident, "scan": os.path.basename(os.path.normpath(d)), "exit": status, "video_variants": len(sizes),
                    "sizes": " ".join(f"{w}x{h}" for w, h in sorted(set(sizes), key=lambda s: -(s[1] or 0))),
                    "duration": f"{max(durs) if durs else 0:.0f}", "segments": ",".join(sorted(kinds)),
                    "key": ",".join(sorted(keys)), "frame_rates": " ".join(str(x) for x in sorted(fps)),
                    "tags": failed or via + " ".join(f"{k}x{n}" for k, n in counts.items()), "lists": sources, "url": url,
                    "takes": "yes" if not why else "; ".join(why)})
    for o in out:
        print(f"{o['id']} exit {o['exit']} v={o['video_variants']} dur={o['duration']}s {o['segments']} key={o['key']} "
              f"fps=[{o['frame_rates']}] [{o['sizes']}] {{{o['tags']}}} {o['lists']} {o['url']} -> {o['takes']}")
    print(len(out), "manifests with at least two video sizes;", sum(1 for o in out if o["takes"] == "yes"), "the scorer takes")
    if tsv:
        cols = ["id", "scan", "exit", "video_variants", "sizes", "duration", "segments", "key", "frame_rates", "tags",
                "lists", "url", "takes"]
        with open(tsv, "w", encoding="utf-8") as f:
            f.write("\t".join(cols) + "\n")
            for o in out:
                f.write("\t".join(str(o[c]) for c in cols) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
