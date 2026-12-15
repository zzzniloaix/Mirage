#!/usr/bin/env python3
"""Three HLS packages from the fault ladders' `none` ladder, with one audio rendition added
(a synthetic tone, AAC in MPEG-TS), to see what tools say of renditions that do not line up.

  control       audio marks the ad break where the video does
  marker-early  the audio playlist marks the break one segment early (discontinuity, cue, marker tag)
  marker-only   the audio playlist has the marker tag alone one segment early; its discontinuity
                and cue are where the video's are
  audio-short   three consecutive audio segments (12 s) of the main content after the ad are
                missing from the audio playlist, with no tag in their place

Usage: make_align.py <none ladder dir> <web root>
Video segments are not copied: <web root>/media is a symlink to the ladder.
EXT-X-CUE-MARKER stands for any packager's own cue tag; every date and ID is made up.
"""
import os, re, subprocess, sys, json

ladder, root = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
RUNGS = ["v1080", "v720", "v540", "v360", "v234"]
SEG, MAIN1, AD, MAIN2 = 4.0, 30, 8, 45          # segments: 120 s, 32 s, 180 s
PDT0 = "2024-03-01T12:00:00.000Z"
BREAK = "2024-03-01T12:02:00.000Z"               # 120 s in
cmds = []

def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    cmds.append({"cmd": cmd, "exit": r.returncode})
    if r.returncode != 0:
        sys.exit("failed: %s\n%s" % (" ".join(cmd), r.stderr[-2000:]))
    return r.stdout

os.makedirs(root, exist_ok=True)
media = os.path.join(root, "media")
if not os.path.islink(media):
    os.symlink(ladder, media)
adir = os.path.join(root, "media-audio")
os.makedirs(adir, exist_ok=True)

# The audio: 440 Hz over the main content, 880 Hz over the ad, timestamps from the video's first one.
start = float(run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                   "stream=start_time", "-of", "csv=p=0", os.path.join(ladder, "v540", "main_000.ts")]).split()[0])
if not os.path.exists(os.path.join(adir, "out.m3u8")):
    fc = ("sine=frequency=440:sample_rate=48000:duration=%d[a0];sine=frequency=880:sample_rate=48000:duration=%d[a1];"
          "sine=frequency=440:sample_rate=48000:duration=%d[a2];[a0][a1][a2]concat=n=3:v=0:a=1[a]"
          % (MAIN1 * SEG, AD * SEG, MAIN2 * SEG))
    run(["ffmpeg", "-v", "error", "-y", "-filter_complex", fc, "-map", "[a]", "-ac", "2", "-c:a", "aac",
         "-b:a", "128k", "-muxdelay", "0", "-output_ts_offset", "%.6f" % start, "-f", "hls", "-hls_time", "4",
         "-hls_playlist_type", "vod", "-hls_segment_filename", os.path.join(adir, "a_%03d.ts"),
         os.path.join(adir, "out.m3u8")])

def entries(text):
    """[(extinf line, uri)] of a media playlist, and its target duration."""
    out, inf = [], None
    for line in text.splitlines():
        if line.startswith("#EXTINF"):
            inf = line
        elif line and not line.startswith("#"):
            out.append((inf, line))
    return out, re.search(r"#EXT-X-TARGETDURATION:(\d+)", text).group(1)

audio, atarget = entries(open(os.path.join(adir, "out.m3u8")).read())
if len(audio) == MAIN1 + AD + MAIN2 + 1 and float(audio[-1][0].split(":")[1].rstrip(",")) < 0.1:
    audio = audio[:-1]                           # the encoder's last frames, 21 ms: left out of the playlists
assert len(audio) == MAIN1 + AD + MAIN2, len(audio)

def audio_playlist(cue_out_before, drop=(), marker_before=None):
    if marker_before is None: marker_before = cue_out_before
    L = ["#EXTM3U", "#EXT-X-VERSION:3", "#EXT-X-TARGETDURATION:" + atarget, "#EXT-X-MEDIA-SEQUENCE:0",
         "#EXT-X-PLAYLIST-TYPE:VOD", "#EXT-X-PROGRAM-DATE-TIME:" + PDT0]
    for i, (inf, uri) in enumerate(audio):
        if i in drop:
            continue
        if i == marker_before and marker_before != cue_out_before:
            L += ['#EXT-X-CUE-MARKER:ID="ad-1"']
        if i == cue_out_before:
            L += ["#EXT-X-DISCONTINUITY", "#EXT-X-CUE-OUT:DURATION=32"]
            if marker_before == cue_out_before: L += ['#EXT-X-CUE-MARKER:ID="ad-1"']
        if i == MAIN1 + AD:
            L += ["#EXT-X-DISCONTINUITY", "#EXT-X-CUE-IN"]
        L += [inf, "../media-audio/" + uri]
    return "\n".join(L + ["#EXT-X-ENDLIST", ""])

def video_playlist(rung):
    text = open(os.path.join(ladder, rung, "out.m3u8")).read()
    out = []
    for line in text.splitlines():
        if line.startswith("#EXT-X-PLAYLIST-TYPE"):
            out += [line, "#EXT-X-PROGRAM-DATE-TIME:" + PDT0]
        elif line.startswith("#EXT-X-CUE-OUT"):
            out += [line, '#EXT-X-DATERANGE:ID="ad-1",CLASS="com.apple.hls.interstitial",START-DATE="%s",DURATION=32.0' % BREAK]
        elif line and not line.startswith("#"):
            out.append("../media/%s/%s" % (rung, line))
        else:
            out.append(line)
    return "\n".join(out) + "\n"

def master():
    out = []
    for line in open(os.path.join(ladder, "master.m3u8")).read().splitlines():
        if line.startswith("#EXT-X-INDEPENDENT-SEGMENTS"):
            out += [line, '#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID="aud",NAME="Tone",LANGUAGE="en",DEFAULT=YES,AUTOSELECT=YES,URI="audio.m3u8"']
        elif line.startswith("#EXT-X-STREAM-INF"):
            bw = int(re.search(r"[:,]BANDWIDTH=(\d+)", line).group(1)) + 190000
            av = int(re.search(r"AVERAGE-BANDWIDTH=(\d+)", line).group(1)) + 181000
            line = re.sub(r"([:,])BANDWIDTH=\d+", r"\g<1>BANDWIDTH=%d" % bw, line, count=1)
            line = re.sub(r"AVERAGE-BANDWIDTH=\d+", "AVERAGE-BANDWIDTH=%d" % av, line, count=1)
            line = re.sub(r'CODECS="([^"]+)"', r'CODECS="\1,mp4a.40.2"', line) + ',AUDIO="aud"'
            out.append(line)
        elif line.endswith("/out.m3u8"):
            out.append(line.split("/")[0] + ".m3u8")
        else:
            out.append(line)
    return "\n".join(out) + "\n"

PKG = {"control": dict(cue_out_before=MAIN1),
       "marker-early": dict(cue_out_before=MAIN1 - 1),
       "marker-only": dict(cue_out_before=MAIN1, marker_before=MAIN1 - 1),
       "audio-short": dict(cue_out_before=MAIN1, drop=(MAIN1 + AD + 2, MAIN1 + AD + 3, MAIN1 + AD + 4))}
for name, kw in PKG.items():
    d = os.path.join(root, name)
    os.makedirs(d, exist_ok=True)
    open(os.path.join(d, "master.m3u8"), "w").write(master())
    open(os.path.join(d, "audio.m3u8"), "w").write(audio_playlist(**kw))
    for r in RUNGS:
        open(os.path.join(d, r + ".m3u8"), "w").write(video_playlist(r))
json.dump({"ladder": ladder, "video_start": start, "audio_segments": len(audio), "packages": {k: {a: list(b) if isinstance(b, tuple) else b for a, b in v.items()} for k, v in PKG.items()},
           "commands": cmds}, open(os.path.join(root, "make_align.json"), "w"), indent=1)
print("made", ", ".join(PKG), "in", root)
