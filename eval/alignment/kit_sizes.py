#!/usr/bin/env python3
"""Segment sizes of one variant in the clear and in the encrypted signal of the same profile, as each
signal's HLS playlist (EXT-X-BYTERANGE) and each file's Segment Index (the MPD's @indexRange) give
them: what encryption added to every segment of the file, and what the encrypted playlist allows
for it. The last segment is left out: the playlists run it to the end of the file.
Needs neither tool of this repository.

Usage: kit_sizes.py <base URL> <profile>:<variant playlist> ...     (P10_1_25:video-av01-dav1-db1p-1.m3u8)
Prints per profile: segments compared; the differences seen, as sets, of clear playlist - clear index,
encrypted playlist - encrypted index, encrypted index - clear index, encrypted playlist - clear playlist."""
import re, struct, sys, urllib.request
base = sys.argv[1].rstrip("/") + "/"
def get(u, rng=None):
    r = urllib.request.Request(u, headers={"Range": "bytes=%d-%d" % rng} if rng else {})
    for attempt in range(3):
        try: return urllib.request.urlopen(r, timeout=60).read()
        except Exception as e: err = e
    raise err
def playlist(sig, pl):
    t = get(base + sig + "/" + pl).decode()
    return [int(n) for n, o in re.findall(r"#EXT-X-BYTERANGE:(\d+)@(\d+)", t)], re.search(r'MAP:URI="([^"]+)"', t).group(1)
def index(sig, name):
    mpd = get(base + sig + "/dash.mpd").decode()
    a, b = map(int, re.search(r"<BaseURL>%s</BaseURL>\s*<SegmentBase indexRange=\"(\d+)-(\d+)\"" % re.escape(name), mpd).groups())
    x = get(base + sig + "/" + name, (a, b)); assert x[4:8] == b"sidx"
    p = 28 if x[8] == 0 else 36
    n = struct.unpack(">H", x[p + 2:p + 4])[0]; p += 4
    return [struct.unpack(">I", x[p + 12 * i:p + 12 * i + 4])[0] & 0x7fffffff for i in range(n)]
print("profile\tvariant\tsegments\tclear_playlist_minus_index\tcbcs_playlist_minus_index\tcbcs_index_minus_clear_index\tcbcs_playlist_minus_clear_playlist")
for arg in sys.argv[2:]:
    prof, pl = arg.split(":")
    cp, cn = playlist("clear/" + prof, pl); ep, en = playlist("cbcs/" + prof, pl)
    ci, ei = index("clear/" + prof, cn), index("cbcs/" + prof, en)
    n = min(len(cp), len(ep), len(ci), len(ei)) - 1
    d = lambda a, b: ",".join(str(v) for v in sorted(set(x - y for x, y in zip(a[:n], b[:n]))))
    print("\t".join([prof, pl, str(n), d(cp, ci), d(ep, ei), d(ei, ci), d(ep, cp)]), flush=True)
