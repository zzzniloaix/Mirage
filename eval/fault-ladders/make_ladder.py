#!/usr/bin/env python3
"""Encodes an HLS ladder with an ad break from two source clips, with one known fault or none.

usage: python3 -I make_ladder.py --main <video> --ad <video> --out <new dir>
           [--main-start S] [--main-seconds S] [--ad-start S] [--ad-seconds S]
           [--ad-after N] [--segment S] [--rungs NAME:WxH:KBPS,...] [--preset NAME]
           [--scaler NAME] [--fault none|starved|ad-low|packet-loss]
           [--fault-rung NAME] [--fault-segment N] [--fault-qp QP] [--fault-factor F]
           [--loss-packets N] [--loss-at FRACTION] [--no-mezzanine]

What it makes, under <out>:

  master.m3u8            the master playlist: BANDWIDTH and AVERAGE-BANDWIDTH measured
                         from the segments (RFC 8216 section 4.1), CODECS, RESOLUTION,
                         FRAME-RATE as ffprobe reads them from the first segment
  <rung>/out.m3u8        each rung's media playlist: the main content's first --ad-after
                         segments, EXT-X-DISCONTINUITY and EXT-X-CUE-OUT, the ad's
                         segments, EXT-X-DISCONTINUITY and EXT-X-CUE-IN, the rest of the
                         main content
  <rung>/main_NNN.ts, <rung>/ad_NNN.ts
                         MPEG-TS segments, one GOP each, video only
  mezzanine.mkv          the program, main content, ad, main content, from the sources at
                         the main source's size, lossless (x264 at QP 0), one file: the
                         reference for mirage_vmaf --mezzanine
  layout.json            the ground truth: every rung's segments with their frames on the
                         program's frame axis, the fault and the frames it covers, the
                         parameters, the programs' versions
  cmd.txt                every ffmpeg and ffprobe command, with its exit status

Each rung is three encoder runs, as an ad stitched into a stream is encoded
apart from it: the main content before the ad, the ad, the main content after
it. The ad comes after --ad-after whole segments of the main content, which
then goes on where it stopped. The timestamps go on through both splices (the
second and third runs are written with an output timestamp offset), so the
program has one timestamp sequence, in every rung and in the mezzanine, and
each PID's continuity counter is made to go on from one run to the next, as
one muxer would have written them. Every run is
libx264 with a closed GOP of one segment (keyint = min-keyint = the segment's
frames, no scene cuts), so every segment starts on an IDR picture and the
rungs' segments line up. The source is scaled with --scaler; its frames are
taken as BT.709, limited range, and tagged so in every output, the
mezzanine's included, since a YUV4MPEG2 source carries no tags.

Faults, on the rung --fault-rung:

  starved      main segment --fault-segment (counted in the main content, from 0)
               is encoded at the constant quantizer --fault-qp, through an x264
               zone over its frames, in the same encoder run as its neighbours
  ad-low       the whole ad is encoded at --fault-factor times the rung's bit rate
  packet-loss  --loss-packets consecutive MPEG-TS packets of the video PID are cut
               out of main segment --fault-segment, starting --loss-at of the way
               into the file; the bytes cut are kept beside it as <segment>.cut

The directory must not exist or must be empty. Needs ffmpeg and ffprobe on the
PATH, and python3's standard library.
"""
import argparse, json, os, re, shlex, shutil, subprocess, sys, time

TS = 188
BASE = 10.0   # seconds: the program's timestamps start here, plus the muxer's delay


def die(msg):
    sys.exit("make_ladder.py: " + msg)


class Runner:
    def __init__(self, out):
        self.out = out
        self.log = open(os.path.join(out, "cmd.txt"), "a", encoding="utf-8")

    def run(self, cmd, capture=False):
        shown = " ".join(shlex.quote(c) for c in cmd)
        p = subprocess.run(cmd, cwd=self.out, stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE if capture else subprocess.DEVNULL,
                           stderr=subprocess.PIPE, text=True)
        self.log.write(f"{shown}\n  exit {p.returncode}\n")
        self.log.flush()
        if p.returncode != 0:
            tail = "\n".join(p.stderr.strip().splitlines()[-12:])
            die(f"a command failed ({p.returncode}): {shown}\n{tail}")
        return p.stdout if capture else ""


def probe_source(r, path):
    out = r.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                 "stream=width,height,r_frame_rate,pix_fmt,nb_frames,duration", "-of", "json", path],
                capture=True)
    s = json.loads(out)["streams"][0]
    num, den = (int(x) for x in s["r_frame_rate"].split("/"))
    return {"width": s["width"], "height": s["height"], "fps_num": num, "fps_den": den,
            "pix_fmt": s.get("pix_fmt"), "nb_frames": s.get("nb_frames"),
            "duration": s.get("duration")}


def playlist_durations(path):
    """The EXTINF of each segment of a media playlist ffmpeg wrote, with its file name."""
    segs, dur = [], None
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            m = re.match(r"#EXTINF:([0-9.]+)", line)
            if m:
                dur = m.group(1)
            elif line and not line.startswith("#"):
                segs.append((line, dur))
                dur = None
    return segs


def first_line(text):
    """ffprobe prints a stream of an MPEG-TS file once per program section too: its first line."""
    lines = [l for l in text.splitlines() if l.strip()]
    if not lines:
        die("ffprobe printed nothing")
    return lines[0].strip()


def count_frames(r, path):
    out = r.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-count_packets",
                 "-show_entries", "stream=nb_read_packets", "-of", "csv=p=0", path], capture=True)
    return int(first_line(out).split(",")[0])


def first_pts(r, path):
    out = r.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                 "stream=start_time", "-of", "csv=p=0", path], capture=True)
    return float(first_line(out).split(",")[0])


def codec_string(r, path):
    out = r.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                 "stream=codec_name,profile,level,width,height,r_frame_rate", "-of", "json", path],
                capture=True)
    s = json.loads(out)["streams"][0]
    profiles = {"Constrained Baseline": (66, 0x40), "Baseline": (66, 0), "Main": (77, 0),
                "High": (100, 0), "High 10": (110, 0), "High 4:2:2": (122, 0),
                "High 4:4:4 Predictive": (244, 0)}
    if s["codec_name"] != "h264" or s.get("profile") not in profiles:
        die(f"{path}: not an H.264 stream of a profile this script names ({s})")
    idc, flags = profiles[s["profile"]]
    return f"avc1.{idc:02x}{flags:02x}{int(s['level']):02x}", s


def encode_piece(r, src, start, seconds, vf, x264, gop, seg_seconds, directory, stem,
                 fps, extra_params=None, ts_offset=0.0, start_number=0):
    """One ffmpeg run: a piece of a source into MPEG-TS segments of one closed GOP each.

    Every run is written with an output timestamp offset of at least BASE
    seconds: a run whose first DTS would be below zero, as a run without an
    offset has with B-frames, is shifted by the muxer, and the runs' timestamps
    would then not follow one another. With the offset every run's first PTS is
    its offset plus the muxer's own delay.
    """
    params = [f"keyint={gop}", f"min-keyint={gop}", "scenecut=0", "open-gop=0"]
    if extra_params:
        params += extra_params
    cmd = ["ffmpeg", "-hide_banner", "-nostdin", "-y", "-v", "error",
           "-ss", f"{start}", "-t", f"{seconds}", "-i", src,
           "-map", "0:v:0", "-an", "-sn", "-vf", vf, "-r", fps, "-fps_mode", "cfr",
           "-c:v", "libx264", *x264, "-x264-params", ":".join(params),
           "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709",
           "-color_trc", "bt709", "-color_range", "tv",
           "-output_ts_offset", f"{BASE + ts_offset}"]
    cmd += ["-f", "hls", "-hls_time", f"{seg_seconds}", "-hls_list_size", "0",
            "-hls_playlist_type", "vod", "-hls_segment_type", "mpegts",
            "-start_number", f"{start_number}",
            "-hls_segment_filename", os.path.join(directory, stem + "_%03d.ts"),
            os.path.join(directory, stem + ".m3u8")]
    r.run(cmd)
    return playlist_durations(os.path.join(r.out, directory, stem + ".m3u8"))


def encode_rung(r, a, g, rate, ad_rate, zone, gop, fps, vf, main_src, ad_src,
                main_seconds, ad_seconds):
    """A rung's three runs: the main content before the ad, the ad, the main content after it."""
    before = a.ad_after * a.segment
    zone_a = zone_c = None
    if zone:
        f0, f1, qp = zone
        if f1 <= a.ad_after * gop:
            zone_a = [f"zones={f0},{f1 - 1},q={qp}"]
        else:
            shift = a.ad_after * gop
            zone_c = [f"zones={f0 - shift},{f1 - 1 - shift},q={qp}"]
    m1 = encode_piece(r, main_src, a.main_start, before, vf, rate, gop, a.segment,
                      g, "main_a", fps, zone_a)
    d = encode_piece(r, ad_src, a.ad_start, ad_seconds, vf, ad_rate, gop, a.segment,
                     g, "ad", fps, None, ts_offset=before)
    m2 = encode_piece(r, main_src, a.main_start + before, main_seconds - before, vf, rate, gop,
                      a.segment, g, "main_b", fps, zone_c, ts_offset=before + ad_seconds,
                      start_number=a.ad_after)
    # one name for the main content's segments, numbered through the break
    out = []
    for stem, segs in (("main_a", m1), ("main_b", m2)):
        for name, dur in segs:
            new = name.replace(stem + "_", "main_")
            os.rename(os.path.join(r.out, g, name), os.path.join(r.out, g, new))
            out.append((new, dur))
    for stem in ("main_a", "main_b", "ad"):   # the runs' own playlists, of segments since renamed
        os.remove(os.path.join(r.out, g, stem + ".m3u8"))
    order = ([n for n, _ in out[:a.ad_after]], [n for n, _ in d], [n for n, _ in out[a.ad_after:]])
    continue_counters([[os.path.join(r.out, g, n) for n in run] for run in order])
    return out, d


def continue_counters(runs):
    """Makes each PID's continuity counter go on from one muxer run's files to the next's.

    Every run's counters start at 0. For each PID of a later run, every packet's
    counter is raised by the same amount, modulo 16, so that the run's first
    packet with a payload follows the last one of the run before it (a counter
    counts a PID's packets with a payload, ISO/IEC 13818-1 section 2.4.3.3).
    """
    last = {}   # pid -> the counter of its last packet with a payload so far
    for n, run in enumerate(runs):
        delta = {}
        for path in run:
            with open(path, "rb") as f:
                data = bytearray(f.read())
            for off in range(0, len(data) - TS + 1, TS):
                if data[off] != 0x47:
                    die("a segment isn't made of 188-byte MPEG-TS packets")
                pid = ((data[off + 1] & 0x1F) << 8) | data[off + 2]
                if pid == 0x1FFF:
                    continue
                payload = data[off + 3] & 0x10
                cc = data[off + 3] & 0x0F
                if n and pid not in delta:
                    if not payload:
                        continue   # its counter is the next payload packet's less one: set then
                    delta[pid] = ((last.get(pid, -1) + 1) - cc) % 16
                cc = (cc + delta.get(pid, 0)) % 16
                data[off + 3] = (data[off + 3] & 0xF0) | cc
                if payload:
                    last[pid] = cc
            if n:
                with open(path, "wb") as f:
                    f.write(data)


def video_pid_packets(data):
    """Offsets of the packets of the PID that carries the most packets but 0 and the PMT's."""
    counts = {}
    for off in range(0, len(data) - TS + 1, TS):
        if data[off] != 0x47:
            die("a segment isn't made of 188-byte MPEG-TS packets")
        pid = ((data[off + 1] & 0x1F) << 8) | data[off + 2]
        counts.setdefault(pid, []).append(off)
    pid = max((p for p in counts if p not in (0, 0x11, 0x1FFF)), key=lambda p: len(counts[p]))
    return pid, counts[pid]


def cut_packets(path, n, at):
    with open(path, "rb") as f:
        data = f.read()
    pid, offs = video_pid_packets(data)
    first = int(len(offs) * at)
    if first < 1 or first + n >= len(offs):
        die("the packets to cut don't fit inside the segment")
    chosen = offs[first:first + n]
    keep = bytearray()
    cut = bytearray()
    gone = set(chosen)
    for off in range(0, len(data) - TS + 1, TS):
        (cut if off in gone else keep).extend(data[off:off + TS])
    with open(path + ".cut", "wb") as f:
        f.write(cut)
    with open(path, "wb") as f:
        f.write(keep)
    return {"pid": pid, "first_packet_of_pid": first, "packets": n,
            "first_byte": chosen[0], "last_byte": chosen[-1] + TS - 1,
            "bytes_before": len(data), "bytes_after": len(keep)}


def main():
    ap = argparse.ArgumentParser(add_help=False)
    ap.add_argument("--main", required=True)
    ap.add_argument("--ad", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--main-start", type=float, default=0.0)
    ap.add_argument("--main-seconds", type=float, default=0.0)
    ap.add_argument("--ad-start", type=float, default=0.0)
    ap.add_argument("--ad-seconds", type=float, default=0.0)
    ap.add_argument("--ad-after", type=int, default=0)
    ap.add_argument("--segment", type=float, default=4.0)
    ap.add_argument("--rungs", default="v1080:1920x1080:6000,v720:1280x720:3000,"
                                       "v540:960x540:2000,v360:640x360:730,v234:416x234:145")
    ap.add_argument("--preset", default="medium")
    ap.add_argument("--scaler", default="lanczos")
    ap.add_argument("--fault", default="none", choices=["none", "starved", "ad-low", "packet-loss"])
    ap.add_argument("--fault-rung", default="")
    ap.add_argument("--fault-segment", type=int, default=-1)
    ap.add_argument("--fault-qp", type=int, default=46)
    ap.add_argument("--fault-factor", type=float, default=0.1)
    ap.add_argument("--loss-packets", type=int, default=20)
    ap.add_argument("--loss-at", type=float, default=0.5)
    ap.add_argument("--no-mezzanine", action="store_true")
    ap.add_argument("--help", action="store_true")
    a = ap.parse_args()
    if a.help:
        print(__doc__)
        return

    for tool in ("ffmpeg", "ffprobe"):
        if not shutil.which(tool):
            die(f"{tool} is not on the PATH")
    out = os.path.abspath(a.out)
    if os.path.exists(out) and os.listdir(out):
        die(f"{a.out} is not empty")
    os.makedirs(out, exist_ok=True)
    r = Runner(out)
    # Every command runs in the output directory: the sources are named from there, so that
    # cmd.txt holds no path of the machine it ran on.
    main_src, ad_src = (os.path.relpath(os.path.abspath(p), out) for p in (a.main, a.ad))

    rungs = []
    for item in a.rungs.split(","):
        name, size, kbps = item.split(":")
        w, h = (int(x) for x in size.split("x"))
        rungs.append({"name": name, "width": w, "height": h, "kbps": int(kbps)})
    names = [g["name"] for g in rungs]
    if a.fault != "none" and a.fault_rung not in names:
        die("--fault-rung must name a rung")

    ms, ads = probe_source(r, main_src), probe_source(r, ad_src)
    if (ms["fps_num"], ms["fps_den"]) != (ads["fps_num"], ads["fps_den"]):
        die("the main content and the ad have different frame rates")
    fps = f"{ms['fps_num']}/{ms['fps_den']}"
    gop_exact = a.segment * ms["fps_num"] / ms["fps_den"]
    gop = round(gop_exact)
    if abs(gop - gop_exact) > 1e-9:
        die("a segment isn't a whole number of frames at this frame rate")
    main_seconds = a.main_seconds or float(ms["duration"] or 0)
    ad_seconds = a.ad_seconds or float(ads["duration"] or 0)
    if main_seconds <= 0 or ad_seconds <= 0:
        die("give --main-seconds and --ad-seconds: a source's duration isn't known")
    main_segments = int(main_seconds // a.segment)
    ad_segments = int(ad_seconds // a.segment)
    main_seconds, ad_seconds = main_segments * a.segment, ad_segments * a.segment
    if not 0 < a.ad_after < main_segments or ad_segments < 1:
        die("--ad-after must leave main content on both sides of the ad")
    if a.fault in ("starved", "packet-loss") and not 0 <= a.fault_segment < main_segments:
        die("--fault-segment must be a segment of the main content")

    def vf(w, h):
        return f"scale={w}:{h}:flags={a.scaler},setsar=1"

    layout = {
        "schema": "mirage-fault-ladder", "schema_version": 1,
        "frame_rate": fps, "segment_seconds": a.segment, "segment_frames": gop,
        "main": {"start": a.main_start, "seconds": main_seconds, "segments": main_segments,
                 "source": os.path.basename(main_src), "probe": ms},
        "ad": {"start": a.ad_start, "seconds": ad_seconds, "segments": ad_segments,
               "after_main_segment": a.ad_after, "source": os.path.basename(ad_src), "probe": ads},
        "preset": a.preset, "scaler": a.scaler, "fault": None, "rungs": [],
    }
    # the program's frame axis: main [0, k), ad, main [k, n)
    ad_first = a.ad_after * gop
    ad_end = ad_first + ad_segments * gop
    layout["program_frames"] = (main_segments + ad_segments) * gop
    layout["ad_frames"] = [ad_first, ad_end]

    def program_frame_of_main_segment(s):
        return s * gop if s < a.ad_after else (s + ad_segments) * gop

    fault = None
    if a.fault == "starved":
        f0 = program_frame_of_main_segment(a.fault_segment)
        fault = {"kind": "starved", "rung": a.fault_rung, "main_segment": a.fault_segment,
                 "qp": a.fault_qp, "frames": [f0, f0 + gop]}
    elif a.fault == "ad-low":
        fault = {"kind": "ad-low", "rung": a.fault_rung, "factor": a.fault_factor,
                 "frames": [ad_first, ad_end]}
    elif a.fault == "packet-loss":
        f0 = program_frame_of_main_segment(a.fault_segment)
        fault = {"kind": "packet-loss", "rung": a.fault_rung, "main_segment": a.fault_segment,
                 "frames": [f0, f0 + gop]}

    def write_playlist(directory, main_list, ad_list):
        target = max(1, max(int(float(d) + 0.5) for _, d in main_list + ad_list))
        lines = ["#EXTM3U", "#EXT-X-VERSION:3", f"#EXT-X-TARGETDURATION:{target}",
                 "#EXT-X-MEDIA-SEQUENCE:0", "#EXT-X-PLAYLIST-TYPE:VOD"]
        segs = []
        for i, (name, dur) in enumerate(main_list[:a.ad_after]):
            lines += [f"#EXTINF:{dur},", name]
            segs.append({"file": name, "content": "main", "index": i, "extinf": float(dur)})
        lines += ["#EXT-X-DISCONTINUITY", f"#EXT-X-CUE-OUT:DURATION={ad_seconds:g}"]
        for i, (name, dur) in enumerate(ad_list):
            lines += [f"#EXTINF:{dur},", name]
            segs.append({"file": name, "content": "ad", "index": i, "extinf": float(dur)})
        lines += ["#EXT-X-DISCONTINUITY", "#EXT-X-CUE-IN"]
        for i, (name, dur) in enumerate(main_list[a.ad_after:], a.ad_after):
            lines += [f"#EXTINF:{dur},", name]
            segs.append({"file": name, "content": "main", "index": i, "extinf": float(dur)})
        lines.append("#EXT-X-ENDLIST")
        with open(os.path.join(out, directory, "out.m3u8"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
        frame = 0
        for s in segs:
            s["frames"] = [frame, frame + gop]
            s["bytes"] = os.path.getsize(os.path.join(out, directory, s["file"]))
            frame += gop
        return segs, target

    # the mezzanine: the program from the sources, lossless, one file
    if not a.no_mezzanine:
        before = a.ad_after * a.segment
        size = vf(ms["width"], ms["height"])
        graph = (f"[0:v]{size},fps={fps}[a];[1:v]{size},fps={fps}[b];[2:v]{size},fps={fps}[c];"
                 f"[a][b][c]concat=n=3:v=1:a=0[v]")
        r.run(["ffmpeg", "-hide_banner", "-nostdin", "-y", "-v", "error",
               "-ss", f"{a.main_start}", "-t", f"{before}", "-i", main_src,
               "-ss", f"{a.ad_start}", "-t", f"{ad_seconds}", "-i", ad_src,
               "-ss", f"{a.main_start + before}", "-t", f"{main_seconds - before}", "-i", main_src,
               "-filter_complex", graph, "-map", "[v]", "-an", "-sn",
               "-c:v", "libx264", "-preset", "ultrafast", "-qp", "0", "-pix_fmt", "yuv420p",
               "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
               "-color_range", "tv", "mezzanine.mkv"])
        layout["mezzanine"] = {"file": "mezzanine.mkv", "width": ms["width"],
                               "height": ms["height"],
                               "frames": count_frames(r, "mezzanine.mkv"),
                               "bytes": os.path.getsize(os.path.join(out, "mezzanine.mkv"))}

    master = ["#EXTM3U", "#EXT-X-VERSION:3", "#EXT-X-INDEPENDENT-SEGMENTS"]
    for g in rungs:
        os.makedirs(os.path.join(out, g["name"]))
        k = g["kbps"]
        rate = ["-preset", a.preset, "-profile:v", "high", "-b:v", f"{k}k",
                "-maxrate", f"{int(k * 1.1)}k", "-bufsize", f"{2 * k}k"]
        zone = None
        if fault and fault["kind"] == "starved" and fault["rung"] == g["name"]:
            f0 = fault["main_segment"] * gop
            zone = (f0, f0 + gop, fault["qp"])
        size = vf(g["width"], g["height"])
        ad_rate = rate
        if fault and fault["kind"] == "ad-low" and fault["rung"] == g["name"]:
            low = max(1, int(k * fault["factor"]))
            ad_rate = ["-preset", a.preset, "-profile:v", "high", "-b:v", f"{low}k",
                       "-maxrate", f"{max(1, int(low * 1.1))}k", "-bufsize", f"{2 * low}k"]
            fault["ad_kbps"] = low
        m, d = encode_rung(r, a, g["name"], rate, ad_rate, zone, gop, fps, size, main_src, ad_src,
                           main_seconds, ad_seconds)
        if len(m) != main_segments or len(d) != ad_segments:
            die(f"{g['name']} has {len(m)} + {len(d)} segments, not {main_segments} + {ad_segments}")
        if fault and fault["kind"] == "packet-loss" and fault["rung"] == g["name"]:
            victim = os.path.join(out, g["name"], m[fault["main_segment"]][0])
            fault["cut"] = cut_packets(victim, a.loss_packets, a.loss_at)
            fault["file"] = f"{g['name']}/{m[fault['main_segment']][0]}"
        segs, target = write_playlist(g["name"], m, d)
        for s in segs:
            n = count_frames(r, os.path.join(g["name"], s["file"]))
            s["frames_read"] = n
        rates = [s["bytes"] * 8 / s["extinf"] for s in segs]
        peak = max(rates)
        average = sum(s["bytes"] for s in segs) * 8 / sum(s["extinf"] for s in segs)
        codecs, info = codec_string(r, os.path.join(g["name"], segs[0]["file"]))
        num, den = (int(x) for x in info["r_frame_rate"].split("/"))
        master += [f"#EXT-X-STREAM-INF:BANDWIDTH={int(peak + 0.999)},"
                   f"AVERAGE-BANDWIDTH={int(average + 0.999)},CODECS=\"{codecs}\","
                   f"RESOLUTION={info['width']}x{info['height']},FRAME-RATE={num / den:.3f}",
                   f"{g['name']}/out.m3u8"]
        layout["rungs"].append({
            "name": g["name"], "playlist": f"{g['name']}/out.m3u8", "width": g["width"],
            "height": g["height"], "kbps": k, "target_duration": target,
            "bandwidth": int(peak + 0.999), "average_bandwidth": int(average + 0.999),
            "codecs": codecs, "main_first_pts": first_pts(r, os.path.join(g["name"], m[0][0])),
            "ad_first_pts": first_pts(r, os.path.join(g["name"], d[0][0])), "segments": segs})
    with open(os.path.join(out, "master.m3u8"), "w", encoding="utf-8") as f:
        f.write("\n".join(master) + "\n")

    layout["fault"] = fault
    ver = subprocess.run(["ffmpeg", "-version"], capture_output=True, text=True).stdout.splitlines()
    layout["ffmpeg"] = ver[0] if ver else None
    layout["made_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    with open(os.path.join(out, "layout.json"), "w", encoding="utf-8") as f:
        json.dump(layout, f, indent=1)
        f.write("\n")
    print(f"make_ladder.py: {len(rungs)} rungs, {main_segments} + {ad_segments} segments of "
          f"{gop} frames, fault {a.fault}, in {a.out}")


if __name__ == "__main__":
    main()
