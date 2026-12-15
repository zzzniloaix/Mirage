#!/usr/bin/env python3
"""For every video variant of signals that have a master.m3u8 and a dash.mpd over single files: the byte
ranges of the HLS playlist (EXT-X-BYTERANGE) against those of the file's Segment Index (the MPD's
@indexRange), and the box type the file has at every offset where the two differ. Needs neither tool of
this repository. Usage: check_kit.py <base URL> <signal> [<signal> ...]   (a signal: cbcs/P10_25)
Prints one line per variant: signal, playlist, segments, with the same range, the first that differs
(from 1), the differences playlist offset - index offset seen after it, index offsets with a moof box /
checked, playlist offsets with a moof box / checked."""
import re, struct, sys, urllib.request, urllib.parse
from concurrent.futures import ThreadPoolExecutor
def get(url, rng=None):
    req = urllib.request.Request(url, headers={"Range": "bytes=%d-%d" % rng} if rng else {})
    for attempt in range(3):
        try: return urllib.request.urlopen(req, timeout=60).read()
        except Exception as e: err = e
    raise err
def sidx(url, rng):
    b = get(url, rng)
    size, typ = struct.unpack(">I4s", b[:8]); assert typ == b"sidx", typ
    ver, p = b[8], 12
    p += 8
    if ver == 0: _, first = struct.unpack(">II", b[p:p + 8]); p += 8
    else: _, first = struct.unpack(">QQ", b[p:p + 16]); p += 16
    n = struct.unpack(">H", b[p + 2:p + 4])[0]; p += 4
    off, out = rng[0] + size + first, []
    for i in range(n):
        a = struct.unpack(">I", b[p:p + 4])[0] & 0x7fffffff; p += 12
        out.append((off, a)); off += a
    return out
def box(url, o):
    x = get(url, (o, o + 7))[4:8]
    return x.decode("latin-1") if x.isalpha() else x.hex()
base = sys.argv[1].rstrip("/")
print("signal\tplaylist\tsegments\tsame_range\tfirst_different\tshifts\tindex_moof\tplaylist_moof")
for sig in sys.argv[2:]:
    d = "%s/%s/" % (base, sig)
    master = get(d + "master.m3u8").decode(); mpd = get(d + "dash.mpd").decode()
    lists = [l.strip() for l in master.split("\n") if l.strip() and not l.startswith("#")]
    for pl in lists:
        text = get(urllib.parse.urljoin(d, pl)).decode()
        m = re.search(r'#EXT-X-MAP:URI="([^"]+)"', text)
        if not m: continue
        name = m.group(1)
        r = re.search(r"<BaseURL>%s</BaseURL>\s*<SegmentBase indexRange=\"(\d+)-(\d+)\"" % re.escape(name), mpd)
        if not r: print("%s\t%s\tno SegmentBase for %s" % (sig, pl, name)); continue
        media = urllib.parse.urljoin(d, name)
        ix = sidx(media, (int(r.group(1)), int(r.group(2))))
        hl = [(int(o), int(n)) for n, o in re.findall(r"#EXT-X-BYTERANGE:(\d+)@(\d+)", text)]
        same = sum(1 for a, b in zip(ix, hl) if a == b)
        diff = [i for i, (a, b) in enumerate(zip(ix, hl)) if a != b]
        offd = [i for i in diff if ix[i][0] != hl[i][0]]
        shifts = sorted({hl[i][0] - ix[i][0] for i in offd})
        with ThreadPoolExecutor(6) as ex:
            ib = list(ex.map(lambda i: box(media, ix[i][0]), offd)); hb = list(ex.map(lambda i: box(media, hl[i][0]), offd))
        print("%s\t%s\t%d\t%d\t%s\t%s\t%d/%d\t%d/%d" % (sig, pl, len(ix), same, diff[0] + 1 if diff else "-", ",".join(map(str, shifts)) or "-",
                                                      sum(b == "moof" for b in ib), len(ib), sum(b == "moof" for b in hb), len(hb)), flush=True)
