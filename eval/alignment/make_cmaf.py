#!/usr/bin/env python3
"""Two packages of one set of CMAF segments listed by an HLS playlist set and by a DASH MPD, from the
fault ladders' `none` ladder and the audio make_align.py made: FFmpeg's dash muxer, streams copied.

  cmaf-control      as the muxer writes them
  cmaf-audio-short  the HLS audio playlist without segments 41 to 43 (12 s); the MPD as it was

Usage: make_cmaf.py <none ladder dir> <web root>     (after make_align.py <none ladder dir> <web root>)
"""
import os, re, subprocess, sys
ladder, root = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
src, dst = os.path.join(root, "cmaf-control"), os.path.join(root, "cmaf-audio-short")
os.makedirs(src, exist_ok=True); os.makedirs(dst, exist_ok=True)
if not os.path.exists(os.path.join(src, "manifest.mpd")):
    cmd = ["ffmpeg", "-v", "error", "-y"]
    for r in ("v1080", "v720", "v540", "v360", "v234"): cmd += ["-i", os.path.join(ladder, r, "out.m3u8")]
    cmd += ["-i", os.path.join(root, "media-audio", "out.m3u8")]
    for i in range(5): cmd += ["-map", "%d:v" % i]
    cmd += ["-map", "5:a", "-c", "copy", "-tag:v", "avc1", "-tag:a", "mp4a", "-f", "dash", "-seg_duration", "4",
            "-use_template", "1", "-use_timeline", "1", "-hls_playlist", "1", "-adaptation_sets", "id=0,streams=v id=1,streams=a",
            "-init_seg_name", "init_$RepresentationID$.m4s", "-media_seg_name", "seg_$RepresentationID$_$Number%05d$.m4s", "manifest.mpd"]
    subprocess.run(cmd, cwd=src, check=True, env=dict(os.environ, TZ="UTC"))   # the muxer dates the playlists by this machine's clock
drop = {"seg_5_00041.m4s", "seg_5_00042.m4s", "seg_5_00043.m4s"}
for name in sorted(os.listdir(src)):
    if name.endswith(".m3u8"):
        lines, out, i = open(os.path.join(src, name)).read().split("\n"), [], 0
        while i < len(lines):
            line = lines[i]
            if line.startswith("#EXTINF"):
                j = i + 1
                while lines[j].startswith("#"): j += 1     # tags between the EXTINF and its URI
                if not (name == "media_5.m3u8" and lines[j] in drop):
                    out += lines[i:j] + ["../cmaf-control/" + lines[j]]
                i = j + 1
                continue
            if line.startswith("#EXT-X-MAP:"): line = line.replace('URI="', 'URI="../cmaf-control/')
            out.append(line); i += 1
        open(os.path.join(dst, name), "w").write("\n".join(out))
    elif name.endswith(".mpd"):
        t = open(os.path.join(src, name)).read()
        open(os.path.join(dst, name), "w").write(re.sub(r"(<Period [^>]*>)", r"\1\n\t\t<BaseURL>../cmaf-control/</BaseURL>", t, count=1))
print("made cmaf-control, cmaf-audio-short in", root)
