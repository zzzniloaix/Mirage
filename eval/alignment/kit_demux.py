#!/usr/bin/env python3
"""What a demuxer makes of one variant addressed as its HLS playlist addresses it, and as the file's
Segment Index does. Two local playlists are written for the same file, without the playlist's
EXT-X-KEY (the samples stay encrypted: nothing is decoded, packets are counted): one with the byte
ranges as published, one with the Segment Index's. FFmpeg's ffprobe then reads each from the start to
the end, and again starting at each of the given seconds for 4 s.

Usage: kit_demux.py <signal URL, ending in /> <variant playlist name> <out dir> [seconds ...]
Writes as-published.m3u8, from-index.m3u8 and demux.tsv: playlist, start (start or the second),
video packets read ("none" when ffprobe reports no count), lines ffprobe wrote to its error output."""
import os, re, struct, subprocess, sys, urllib.request
base, name, out = sys.argv[1], sys.argv[2], sys.argv[3]
seeks = [int(x) for x in sys.argv[4:]] or [10, 20, 30]
os.makedirs(out, exist_ok=True)
def get(u, rng=None):
    r = urllib.request.Request(u, headers={"Range": "bytes=%d-%d" % rng} if rng else {})
    return urllib.request.urlopen(r, timeout=60).read()
pl = get(base + name).decode()
media = re.search(r'#EXT-X-MAP:URI="([^"]+)"', pl).group(1)
mpd = get(base + "dash.mpd").decode()
a, b = map(int, re.search(r"<BaseURL>%s</BaseURL>\s*<SegmentBase indexRange=\"(\d+)-(\d+)\"" % re.escape(media), mpd).groups())
x = get(base + media, (a, b)); size = struct.unpack(">I", x[:4])[0]; assert x[4:8] == b"sidx"
p = 20
if x[8] == 0: first = struct.unpack(">I", x[p + 4:p + 8])[0]; p += 8
else: first = struct.unpack(">Q", x[p + 8:p + 16])[0]; p += 16
n = struct.unpack(">H", x[p + 2:p + 4])[0]; p += 4
off, ix = a + size + first, []
for i in range(n):
    sz = struct.unpack(">I", x[p:p + 4])[0] & 0x7fffffff; p += 12; ix.append((off, sz)); off += sz
def variant(fix):
    lines, k = [], 0
    for line in pl.split("\n"):
        if line.startswith("#EXT-X-KEY"): continue
        if line.startswith("#EXT-X-MAP"): line = line.replace(media, base + media)
        elif line.startswith("#EXT-X-BYTERANGE") and fix: line = "#EXT-X-BYTERANGE:%d@%d" % ix[k][::-1]; k += 1
        elif line and not line.startswith("#"): line = base + line
        lines.append(line)
    return "\n".join(lines)
rows = []
for label, fix in (("from-index", True), ("as-published", False)):
    path = os.path.join(out, label + ".m3u8")
    open(path, "w").write(variant(fix))
    for start in ["start"] + seeks:
        cmd = ["ffprobe", "-v", "error", "-protocol_whitelist", "file,https,tcp,tls,crypto"]
        if start != "start": cmd += ["-read_intervals", "%d%%+4" % start]
        cmd += ["-count_packets", "-select_streams", "v:0", "-show_entries", "stream=nb_read_packets", "-of", "default=nw=1:nk=1", path]
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
        got = (r.stdout.strip().split("\n") or [""])[0]
        rows.append((label, str(start), got if got.isdigit() else "none", str(len([l for l in r.stderr.split("\n") if l.strip()]))))
        print(*rows[-1], flush=True)
with open(os.path.join(out, "demux.tsv"), "w") as f:
    f.write("playlist\tstart\tvideo_packets\terror_lines\n")
    for r in rows: f.write("\t".join(r) + "\n")
ver = subprocess.run(["ffprobe", "-version"], capture_output=True, text=True).stdout.split("\n")[0]
open(os.path.join(out, "demux.txt"), "w").write("%s%s\n%d segments in the Segment Index\n%s\n" % (base, name, n, ver))
