#!/usr/bin/env python3
"""The byte ranges an HLS media playlist (EXT-X-BYTERANGE) and a DASH Segment Index (sidx) give for
one file, side by side, and the box type found at each of the two offsets: which of the two points at
the start of a segment. Needs neither tool of this repository.

Usage: check_ranges.py <media playlist URL> <file URL> <first>-<last of the sidx, the MPD's @indexRange>
"""
import re, struct, sys, urllib.request
def get(url, rng=None):
    req = urllib.request.Request(url, headers={"Range": "bytes=%d-%d" % rng} if rng else {})
    return urllib.request.urlopen(req, timeout=60).read()
playlist, media, index = sys.argv[1], sys.argv[2], tuple(int(x) for x in sys.argv[3].split("-"))
b = get(media, index)
size, typ = struct.unpack(">I4s", b[:8]); assert typ == b"sidx", typ
ver, p = b[8], 12
_, ts = struct.unpack(">II", b[p:p + 8]); p += 8
if ver == 0: _, first = struct.unpack(">II", b[p:p + 8]); p += 8
else: _, first = struct.unpack(">QQ", b[p:p + 16]); p += 16
n = struct.unpack(">H", b[p + 2:p + 4])[0]; p += 4
off, dash = index[0] + size + first, []
for i in range(n):
    a, dur, _ = struct.unpack(">III", b[p:p + 12]); p += 12
    dash.append((off, a & 0x7fffffff)); off += a & 0x7fffffff
hls = [(int(m.group(2)), int(m.group(1))) for m in re.finditer(r"#EXT-X-BYTERANGE:(\d+)@(\d+)", get(playlist).decode())
       if "EXT-X-MAP" not in m.group(0)]
def box(o):
    x = get(media, (o, o + 7))
    return x[4:8].decode("latin-1") if x[4:8].isalpha() else x[4:8].hex()
print("segment\tsidx_offset\tsidx_size\tbox_there\tplaylist_offset\tplaylist_size\tbox_there\tsame")
same = 0
for i in range(max(len(dash), len(hls))):
    d = dash[i] if i < len(dash) else (None, None); h = hls[i] if i < len(hls) else (None, None)
    same += d == h
    print("%d\t%s\t%s\t%s\t%s\t%s\t%s\t%s" % (i, d[0], d[1], box(d[0]) if d[0] is not None else "", h[0], h[1],
                                             box(h[0]) if h[0] is not None else "", "yes" if d == h else "no"))
print("# %d segments in the index, %d in the playlist, %d with the same range in both" % (len(dash), len(hls), same))
