#!/usr/bin/env python3
"""Lists the HLS manifests of a scan that the ladder scorer and the timeline can take.

usage: python3 -I pick_ladders.py <scan dir> [--fetch]

From each <id>.json report of mirage_hlscheck: the video variants (those whose
first read has a video stream), their sizes, the playlists' durations, whether
any playlist is encrypted, and whether the segments read are MPEG-TS (no sample
entry) or fragmented MP4. With --fetch the first video playlist is read again
for EXT-X-ENDLIST, EXT-X-MAP, EXT-X-DISCONTINUITY and the marker tags.
Prints one line per manifest with at least two video sizes.
"""
import json, os, re, sys, urllib.request


def main():
    d = sys.argv[1]
    fetch = "--fetch" in sys.argv
    rows = {}
    with open(os.path.join(d, "index.tsv"), encoding="utf-8") as f:
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) >= 9 and p[1] == "hls" and p[5] == "1":
                rows[p[0]] = (p[2], p[7], p[8])
    out = []
    for ident, (status, sources, url) in sorted(rows.items()):
        try:
            doc = json.load(open(os.path.join(d, ident + ".json"), encoding="utf-8"))
        except (OSError, ValueError):
            continue
        pls = {p["uri"]: p for p in doc.get("playlists", [])}
        sizes, durs, keys, kinds, fps = [], [], set(), set(), set()
        first_uri = None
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
            kinds.add("fmp4" if vid.get("sample_entry") else "ts")
            if r.get("frame_rate"):
                fps.add(round(r["frame_rate"], 2))
        if len(set(sizes)) < 2:
            continue
        extra = ""
        if fetch and first_uri:
            try:
                req = urllib.request.Request(first_uri, headers={"User-Agent": "curl/8"})
                body = urllib.request.urlopen(req, timeout=20).read(4 << 20).decode("utf-8", "replace")
                tags = []
                for t in ("EXT-X-ENDLIST", "EXT-X-MAP", "EXT-X-DISCONTINUITY\n", "EXT-X-DATERANGE",
                          "EXT-X-CUE", "EXT-OATCLS-SCTE35", "EXT-X-SCTE35", "EXT-X-BYTERANGE",
                          "EXT-X-PROGRAM-DATE-TIME", "EXT-X-KEY"):
                    n = body.count("#" + t)
                    if n:
                        tags.append(f"{t.strip()}x{n}")
                extra = " ".join(tags)
            except Exception as e:  # a listing: say what failed and go on
                extra = f"fetch failed: {type(e).__name__}"
        out.append((ident, status, len(sizes), sorted(set(sizes), key=lambda s: -(s[1] or 0)),
                    max(durs) if durs else 0, ",".join(sorted(kinds)), ",".join(sorted(keys)),
                    sorted(fps), extra, sources, url))
    for o in out:
        ident, status, n, sizes, dur, kinds, keys, fps, extra, sources, url = o
        sz = " ".join(f"{w}x{h}" for w, h in sizes)
        print(f"{ident} exit {status} v={n} dur={dur:.0f}s {kinds} key={keys} fps={fps} [{sz}] "
              f"{{{extra}}} {sources} {url}")
    print(len(out), "manifests with at least two video sizes")


if __name__ == "__main__":
    main()
