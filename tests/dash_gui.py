#!/usr/bin/env python3
"""The runs of tests/dash_gui.sh, which starts this with python3 -I -B.

usage: dash_gui.py --build <dir> --out <dir> --list <file> --ffprobe <path>
                   --ffmpeg <path> [--only id,id,...]

For every section of the list (tests/dash_gui_streams.txt), in its order and
one at a time, it starts the player on the section's URL, stops it at the
section's time limit if it is still running, reads what the player wrote and
checks each word of the section's "expect". A run that ends by a signal the
script did not send is a crash: the system's crash report for that process
is looked for, its stacks are written to crash.txt, and the run is made
again, up to three attempts in all. The crash is the known one when the
thread that crashed is in xmlCleanupParser, called from libavformat.

In <out>/runs/<id>/ a run leaves:
  command.txt   the command, its environment and its time limit
  player.log    the player's output, every line with the seconds since the
                process started
  av.json       the player's --av-report: frames, rates, A/V difference
  net.json      the player's --net-report: its requests
  snap*.png     the player's own captures of its window (--ui-snapshot), at
                three eighths of their size and in 256 colours; the captures
                as the player wrote them go to <out>.full/<id>/
  manifest.txt  what the manifest holds, from a copy fetched before the run
  ffprobe.txt   ffprobe's output on the URL, where the list asks for it
  outcome.txt   the exit status, how the run ended, and each check
  crash.txt, crashed-attempt-<n>/   after a crash
and <out>/table.txt has a line per run, <out>/result.txt the overall result.

The player's standard output is a pseudo-terminal, so that its log is
written line by line and survives a kill. HOME is <out>.home for the player
only. Every path the player is given is relative to the run's directory;
the directories of the run are replaced by <out>, <build> and <home> in what
is written all the same, and an e-mail address, should FFmpeg log one, by
<an e-mail address>. Standard library only.
"""
import argparse
import configparser
import glob
import json
import os
import pty
import re
import shlex
import shutil
import signal
import subprocess
import sys
import threading
import time
import xml.etree.ElementTree as ET

MAX_ATTEMPTS = 3
COMMON = ["--qa-no-focus", "--window", "1280x720", "--ui-overlays", "D", "--ui-snapshot", "snap.png", "30"]
# A capture is kept at three eighths of its width and height and in 256 colours.
SNAP_FILTER = ("scale=iw*3/8:ih*3/8:flags=lanczos,split[a][b];[a]palettegen=max_colors=256[p];"
               "[b][p]paletteuse=dither=none")
ANSI = re.compile(rb"\x1b\[[0-9;]*[A-Za-z]")
MAIL = re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.[A-Za-z]{2,}")
DASH = "—"   # the dash of the player's log lines


def osa(expr):
    return subprocess.run(["osascript", "-e", expr], capture_output=True, text=True).stdout.strip()


class Paths:
    def __init__(self, out, build):
        self.out, self.build = out, build
        self.home = os.path.expanduser("~")
        # Longest first, so that <out> wins where it lies under the home directory.
        self.subs = sorted([(out, "<out>"), (build, "<build>"), (self.home, "<home>")],
                           key=lambda p: -len(p[0]))

    def shown(self, text):
        for path, name in self.subs:
            text = text.replace(path, name)
        return MAIL.sub("<an e-mail address>", text)


def run_process(argv, cwd, env, limit, log_path, paths):
    """Runs argv with its output on a pseudo-terminal, written to log_path with a time on every
    line. Stops it by its own process id at the limit. Returns (pid, status, how, wall seconds)."""
    master, slave = pty.openpty()
    t0 = time.monotonic()
    proc = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=slave, stderr=slave, env=env, cwd=cwd)
    os.close(slave)

    def pump():
        buf = b""
        with open(log_path, "wb") as log:
            def put(line):
                line = ANSI.sub(b"", line.rstrip(b"\r"))
                line = paths.shown(line.decode("utf-8", "replace")).encode("utf-8")
                log.write(b"[+%8.3fs] " % (time.monotonic() - t0) + line + b"\n")
                log.flush()
            while True:
                try:
                    data = os.read(master, 65536)
                except OSError:
                    data = b""
                if not data:
                    break
                buf += data
                *lines, buf = buf.split(b"\n")
                for line in lines:
                    put(line)
            if buf:
                put(buf)

    reader = threading.Thread(target=pump, daemon=True)
    reader.start()
    how = "exited by itself"
    while proc.poll() is None:
        if time.monotonic() - t0 >= limit:
            how = "stopped at the time limit: SIGTERM to its process id"
            proc.send_signal(signal.SIGTERM)
            try:
                proc.wait(3)
            except subprocess.TimeoutExpired:
                how += ", then SIGKILL"
                proc.kill()
            break
        time.sleep(0.1)
    status = proc.wait()
    wall = time.monotonic() - t0
    reader.join(5)
    os.close(master)
    return proc.pid, status, how, wall


def gone(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return True
    except PermissionError:
        return False
    return False


# ── the system's crash report ────────────────────────────────────────────────

def read_ips(path):
    with open(path, errors="replace") as f:
        text = f.read()
    _, _, body = text.partition("\n")
    return json.loads(body)


def find_crash_report(pid, since, wait_s=45.0):
    """The .ips file macOS wrote for this process id, or None. The report appears some seconds
    after the process has gone."""
    folder = os.path.join(os.path.expanduser("~"), "Library", "Logs", "DiagnosticReports")
    deadline = time.monotonic() + wait_s
    while True:
        for path in sorted(glob.glob(os.path.join(folder, "mirage-*.ips"))):
            try:
                if os.path.getmtime(path) < since - 5:
                    continue
                if read_ips(path).get("pid") == pid:
                    return path
            except (OSError, ValueError):
                continue
        if time.monotonic() >= deadline:
            return None
        time.sleep(1.0)


def crash_stacks(report):
    """(text, known): the crashed thread's frames and those of the other threads that are inside
    libavformat or libxml2, by image name and symbol; known says whether the crashed thread is in
    xmlCleanupParser called from libavformat."""
    images = [im.get("name", "?") for im in report.get("usedImages", [])]

    def frames(thread):
        out = []
        for fr in thread.get("frames", []):
            idx = fr.get("imageIndex", -1)
            image = images[idx] if 0 <= idx < len(images) else "?"
            out.append((image, fr.get("symbol", "?")))
        return out

    threads = report.get("threads", [])
    crashed = report.get("faultingThread", -1)
    exc = report.get("exception", {})
    lines = [f"exception: {exc.get('type', '?')} {exc.get('signal', '?')}",
             f"termination: {report.get('termination', {}).get('indicator', '?')}"]
    for image, notes in (report.get("asi") or {}).items():
        lines.append(f"{image}: {'; '.join(notes)}")
    known = False
    if 0 <= crashed < len(threads):
        fr = frames(threads[crashed])
        lines.append(f"crashed thread ({crashed}):")
        lines += [f"  {image}  {symbol}" for image, symbol in fr]
        at = [i for i, (image, symbol) in enumerate(fr)
              if image.startswith("libxml2") and symbol == "xmlCleanupParser"]
        known = (exc.get("signal") == "SIGABRT" and bool(at)
                 and any(image.startswith("libavformat") for image, _ in fr[at[0] + 1:]))
    lines.append("other threads inside libavformat or libxml2:")
    for i, thread in enumerate(threads):
        fr = frames(thread)
        if i == crashed or not any(im.startswith(("libavformat", "libxml2")) for im, _ in fr):
            continue
        lines.append(f"thread {i}:")
        lines += [f"  {image}  {symbol}" for image, symbol in fr[:16]]
    return "\n".join(lines) + "\n", known


# ── the manifest, for manifest.txt ───────────────────────────────────────────

def local(tag):
    return tag.rsplit("}", 1)[-1]


def manifest_summary(url, scratch):
    """What the manifest holds: for an MPD its type, Periods, AdaptationSets, Representations and
    how the segments are addressed; for an HLS playlist its variants and renditions. The copy is
    fetched with curl, at most 4 MB, and not kept."""
    copy = os.path.join(scratch, "manifest.fetched")
    r = subprocess.run(["curl", "-sS", "-L", "--max-time", "30", "--max-filesize", "4000000", "-o", copy, url],
                       capture_output=True, text=True)
    lines = [f"$ curl -sS -L --max-time 30 --max-filesize 4000000 -o <scratch copy> {url}",
             f"[exit status {r.returncode}] {r.stderr.strip()}".rstrip()]
    if r.returncode != 0 or not os.path.exists(copy):
        return "\n".join(lines) + "\n"
    with open(copy, "rb") as f:
        data = f.read()
    os.remove(copy)
    lines.append(f"{len(data)} bytes")
    text = data.decode("utf-8", "replace")
    if text.lstrip().startswith("#EXTM3U"):
        lines.append(f"HLS playlist: {text.count('#EXT-X-STREAM-INF')} EXT-X-STREAM-INF, "
                     f"{text.count('#EXT-X-I-FRAME-STREAM-INF')} EXT-X-I-FRAME-STREAM-INF, "
                     f"{text.count('#EXT-X-MEDIA:')} EXT-X-MEDIA")
        return "\n".join(lines) + "\n"
    try:
        mpd = ET.fromstring(data)
    except ET.ParseError as e:
        lines.append(f"not XML: {e}")
        return "\n".join(lines) + "\n"
    attrs = " ".join(f'{k}="{mpd.get(k)}"' for k in
                     ("type", "mediaPresentationDuration", "minimumUpdatePeriod", "availabilityStartTime")
                     if mpd.get(k) is not None)
    periods = [p for p in mpd if local(p.tag) == "Period"]
    lines.append(f"MPD {attrs}: {len(periods)} Period(s), "
                 f"{sum(1 for e in mpd.iter() if local(e.tag) == 'Representation')} Representation(s) in all")
    for n, period in enumerate(periods, 1):
        pa = " ".join(f'{k}="{period.get(k)}"' for k in ("id", "start", "duration") if period.get(k) is not None)
        lines.append(f"Period {n} {pa}".rstrip() + f": BaseURL here: {sum(1 for e in period if local(e.tag) == 'BaseURL')}")
        for aset in (a for a in period if local(a.tag) == "AdaptationSet"):
            reps = [r for r in aset if local(r.tag) == "Representation"]
            kind = aset.get("contentType") or aset.get("mimeType") or (reps[0].get("mimeType") if reps else None) or "?"
            below = list(aset.iter())
            how = []
            for name in ("SegmentTemplate", "SegmentBase", "SegmentList"):
                found = [e for e in below if local(e.tag) == name]
                if not found:
                    continue
                word = name
                if name == "SegmentTemplate":
                    t = found[0]
                    if any(local(e.tag) == "SegmentTimeline" for e in t.iter()):
                        s = [e for e in t.iter() if local(e.tag) == "S"]
                        word += f" with a SegmentTimeline ({len(s)} S"
                        word += ', one of them r="-1")' if any(e.get("r") == "-1" for e in s) else ")"
                    elif t.get("duration") is not None:
                        word += f' with @duration="{t.get("duration")}" @timescale="{t.get("timescale", "1")}"'
                    media = t.get("media") or ""
                    word += "".join(f", {v}" for v in ("$Number", "$Time") if v in media)
                    if "$Number" in media:
                        start = t.get("startNumber")
                        word += f', @startNumber="{start}"' if start is not None else ", no @startNumber"
                how.append(word)
            base = sum(1 for e in below if local(e.tag) == "BaseURL")
            lines.append(f"  AdaptationSet {kind}: {len(reps)} Representation(s); {', '.join(how) or 'no segment element'}; "
                         f"BaseURL elements: {base}")
    return "\n".join(lines) + "\n"


# ── what a run's files say ───────────────────────────────────────────────────

def log_lines(path):
    """(seconds since the start, text) of each line of a player log."""
    out = []
    if not os.path.exists(path):
        return out
    with open(path, errors="replace") as f:
        for line in f:
            m = re.match(r"\[\+\s*([\d.]+)s\] (.*)", line.rstrip("\n"))
            if m:
                out.append((float(m.group(1)), m.group(2)))
    return out


def observe(run_dir):
    """The facts of a run that the checks and the table use, from player.log, av.json and net.json."""
    o = {"open_ms": None, "first_at": None, "first_pts": None, "snaps": [], "launcher_snap": None,
         "seeks": [], "switches": [], "buffering": 0, "http_404": 0, "stalled": None, "open_failed": None,
         "av": None, "net": None}
    seek = switch = None
    for t, line in log_lines(os.path.join(run_dir, "player.log")):
        m = re.search(r"Demuxer: avformat_open_input (\d+) ms", line)
        if m and o["open_ms"] is None:
            o["open_ms"] = int(m.group(1))
        m = re.search(r"first-frame: pts=([\d.]+) (\d+x\d+)", line)
        if m and o["first_pts"] is None:
            o["first_at"], o["first_pts"] = t, float(m.group(1))
        m = re.search(r"ui-snapshot: wrote (\S+) \(.*?\) " + DASH + r" (?:scrub preview )?pts=([\d.]+)", line)
        if m:
            o["snaps"].append((os.path.basename(m.group(1)), float(m.group(2))))
        m = re.search(r"ui-snapshot: wrote (\S+) \((launcher[^)]*|loading card)\)", line)
        if m:
            o["launcher_snap"] = m.group(2)
        m = re.search(r"--speed-seq: seek to position ([\d.]+) \(pts ([\d.]+)\)", line)
        if m:
            seek = {"at": t, "position": float(m.group(1)), "pts": float(m.group(2)), "landed": None, "ms": None}
            o["seeks"].append(seek)
        m = re.search(r"switch-trace: first frame after seek pts=([\d.]+) " + DASH + r" took (\d+) ms", line)
        if m and seek is not None and seek["landed"] is None:
            seek["landed"], seek["ms"] = float(m.group(1)), int(m.group(2))
        m = re.search(r"switch-trace: request video -> stream (\d+) at pts ([\d.]+)", line)
        if m:
            switch = {"at": t, "stream": int(m.group(1)), "request_pts": float(m.group(2)),
                      "first_packet": None, "presented": None, "ms": None}
            o["switches"].append(switch)
        m = re.search(r"switch-trace: first video packet pts=([\d.]+)", line)
        if m and switch is not None and switch["first_packet"] is None:
            switch["first_packet"] = float(m.group(1))
        m = re.search(r"switch-trace: first new frame presented pts=([\d.]+) \S+ " + DASH + r" video switch took (\d+) ms", line)
        if m and switch is not None and switch["ms"] is None:
            switch["presented"], switch["ms"] = float(m.group(1)), int(m.group(2))
        if 'loading-indicator: "Buffering"' in line:
            o["buffering"] += 1
        if "HTTP error 404" in line:
            o["http_404"] += 1
        if "Open stalled: No data from the server" in line and o["stalled"] is None:
            o["stalled"] = t
        m = re.search(r"avformat_open_input failed: (.*)", line)
        if m and o["open_failed"] is None:
            o["open_failed"] = (t, m.group(1))
    for name in ("av", "net"):
        path = os.path.join(run_dir, name + ".json")
        if os.path.exists(path):
            try:
                with open(path) as f:
                    o[name] = json.load(f)
            except ValueError:
                o[name] = None
    return o


def check_word(word, o, status, how, ffprobe):
    """(as expected?, what was seen) for one word of a section's "expect"."""
    name, _, arg = word.partition(":")
    limit_end = how.startswith("stopped at the time limit")
    if name == "opens":
        if o["first_pts"] is None:
            return False, "no first frame"
        return status == 0, f"first frame at {o['first_at']:.1f} s, PTS {o['first_pts']:.3f}; exit status {status}"
    if name == "advances":
        if len(o["snaps"]) < 2:
            return False, f"{len(o['snaps'])} snapshot(s) of a frame"
        a, b = o["snaps"][0][1], o["snaps"][-1][1]
        return b - a >= 1.0, f"snapshots at PTS {a:.3f} and {b:.3f}"
    if name == "audio":
        av = o["av"]
        if not av:
            return False, "no report"
        moved = av["overall"]["audio_media_s"]
        return bool(av["has_audio"]) and moved > 0, f"has_audio {av['has_audio']}, audio clock moved {moved} s"
    if name in ("seek-lands", "seek-freezes"):
        if not o["seeks"]:
            return False, "no seek was made"
        s = o["seeks"][-1]
        if s["landed"] is None:
            after = [p for n, p in o["snaps"] if p == s["pts"]]
            return name == "seek-freezes", (f"seek to {s['position']:g} s (PTS {s['pts']:.3f}): no frame after it; "
                                            f"{len(after)} snapshot(s) at the seek's PTS")
        return name == "seek-lands", f"seek to {s['position']:g} s: first frame PTS {s['landed']:.3f} after {s['ms']} ms"
    if name in ("switch-near", "switch-rereads"):
        if not o["switches"]:
            return False, "no switch was made"
        s = o["switches"][-1]
        if s["ms"] is None or s["first_packet"] is None:
            return False, (f"switch asked at PTS {s['request_pts']:.3f}: not ended "
                           f"(first packet {s['first_packet']}, no new frame presented)")
        seen = (f"switch asked at PTS {s['request_pts']:.3f}: first packet PTS {s['first_packet']:.3f}, "
                f"new frame PTS {s['presented']:.3f} after {s['ms']} ms")
        if name == "switch-near":
            return s["first_packet"] >= s["request_pts"] - float(arg), seen
        return abs(s["first_packet"] - float(arg)) <= 0.5 and s["request_pts"] > float(arg) + 2.0, seen
    if name == "starts-at":
        if o["first_pts"] is None:
            return False, "no first frame"
        return o["first_pts"] >= float(arg), f"first frame PTS {o['first_pts']:.3f}"
    if name == "epoch-time":
        if o["first_pts"] is None:
            return False, "no first frame"
        return o["first_pts"] > 1e9, f"first frame PTS {o['first_pts']:.3f}"
    if name == "open-stalled":
        if o["first_pts"] is not None or o["stalled"] is None:
            return False, "first frame shown" if o["first_pts"] is not None else "no stalled-open message"
        return True, f"open given up at {o['stalled']:.1f} s; snapshot: {o['launcher_snap']}; exit status {status}"
    if name == "open-fails":
        if o["first_pts"] is not None or o["open_failed"] is None or o["stalled"] is not None:
            return False, ("first frame shown" if o["first_pts"] is not None else
                           "stalled-open message" if o["stalled"] is not None else "no failed open")
        return True, (f"avformat_open_input failed at {o['open_failed'][0]:.1f} s ({o['open_failed'][1]}); "
                      f"snapshot: {o['launcher_snap']}; exit status {status}")
    if name == "still-opening":
        ok = o["first_pts"] is None and o["open_failed"] is None and o["stalled"] is None and limit_end
        return ok, ("no first frame, no failed open, no stalled-open message; " if ok else "") + how
    if name == "http-404":
        return o["http_404"] >= 1, f"{o['http_404']} HTTP 404 line(s)"
    if name in ("ffprobe-opens", "ffprobe-fails"):
        if ffprobe is None:
            return False, "ffprobe was not run"
        opened = ffprobe[0] == 0
        return opened == (name == "ffprobe-opens"), f"ffprobe: exit status {ffprobe[0]}, {ffprobe[1]}"
    return False, "unknown word"


def table_cells(o, status, how):
    av = o["av"]
    frames = rates = avd = under = "-"
    if av:
        ov = av["overall"]
        frames = f"{ov['frames_presented']}/{av['wall_s']:.0f}"
        epoch = ov["audio_rate"] > 100
        rates = f"{ov['video_rate']:.3f} " + ("(audio clock is a date)" if epoch else f"{ov['audio_rate']:.3f}")
        w = ov["av_diff_wall_ms"]
        if epoch or not w.get("n"):
            avd = "(audio clock is a date)" if epoch else "-"
        else:
            avd = f"{w['mean']:.1f}/{w['p95_abs']:.1f}"
        under = str(av["audio_underruns"])
    net = "-"
    if o["net"]:
        tot = o["net"]["total"]
        net = f"{tot['requests']} req, {tot['failed']} failed, {tot['bytes']} B"
    snaps = ",".join(f"{p:.3f}" for _, p in o["snaps"]) or (o["launcher_snap"] or "-")
    seek = "-"
    if o["seeks"]:
        s = o["seeks"][-1]
        seek = f"to {s['position']:g}: " + ("no frame" if s["landed"] is None else f"{s['landed']:.3f} in {s['ms']} ms")
    switch = "-"
    if o["switches"]:
        s = o["switches"][-1]
        fp = "-" if s["first_packet"] is None else f"{s['first_packet']:.3f}"
        switch = f"at {s['request_pts']:.3f}: first packet {fp}, " + ("not ended" if s["ms"] is None else f"{s['ms']} ms")
    return [
        "-" if o["open_ms"] is None else str(o["open_ms"]),
        "-" if o["first_at"] is None else f"{o['first_at']:.1f}",
        "-" if o["first_pts"] is None else f"{o['first_pts']:.3f}",
        frames, rates, avd, under, str(o["buffering"]), str(o["http_404"]), net, snaps, seek, switch,
        f"{status}" + (" (time limit)" if how.startswith("stopped at the time limit") else ""),
    ]


HEADER = ["run", "attempts (crashes)", "avformat_open_input ms", "first frame at s", "first PTS",
          "frames presented/seconds measured",
          "video rate, audio rate", "A/V ms mean/p95", "audio underruns", "Buffering indicators", "HTTP 404 lines",
          "network report", "snapshots (PTS)", "seek", "switch", "exit status", "expected", "result"]


def main():
    ap = argparse.ArgumentParser()
    for name in ("build", "out", "list", "ffprobe", "ffmpeg"):
        ap.add_argument("--" + name, required=True)
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    out, build = os.path.realpath(a.out), os.path.realpath(a.build)
    paths = Paths(out, build)
    home, full = out + ".home", out + ".full"
    player = os.path.join(build, "mirage")
    cp = configparser.ConfigParser(interpolation=None, delimiters=("=",), comment_prefixes=("#",))
    cp.optionxform = str
    with open(a.list) as f:
        cp.read_file(f)
    only = [s for s in a.only.split(",") if s]
    unknown = [s for s in only if s not in cp.sections()]
    if unknown:
        print(f"dash_gui.py: not in the list: {', '.join(unknown)}", file=sys.stderr)
        return 2
    ids = [s for s in cp.sections() if not only or s in only]

    rows, summaries = [], {}
    n_runs = n_crashes = n_known = n_dash_pictures = 0
    all_ok = True
    for rid in ids:
        sec = cp[rid]
        url, limit = sec["url"], float(sec["limit"])
        net_s = sec.get("net", "600")
        run_dir = os.path.join(out, "runs", rid)
        os.makedirs(run_dir, exist_ok=True)
        os.makedirs(os.path.join(full, rid), exist_ok=True)
        print(f"-- {rid}: {sec['stream']} ({sec['kind']})", flush=True)

        if url not in summaries:
            summaries[url] = manifest_summary(url, full)
        with open(os.path.join(run_dir, "manifest.txt"), "w") as f:
            f.write(summaries[url])

        argv = [player] + COMMON + ["--net-report", "net.json", net_s] + shlex.split(sec.get("args", "")) + [url]
        shown_cmd = "HOME=<out>.home <build>/mirage " + " ".join(shlex.quote(w) for w in argv[1:])
        crashes = []
        attempt = 0
        while True:
            attempt += 1
            volume, muted = osa("output volume of (get volume settings)"), osa("output muted of (get volume settings)")
            if volume != "0" or muted != "true":
                print(f"dash_gui.py: the output volume is {volume}, muted {muted}: not 0 and muted; no run made",
                      file=sys.stderr)
                return 2
            with open(os.path.join(run_dir, "command.txt"), "w") as f:
                f.write(f"date: {time.strftime('%Y-%m-%d %H:%M:%S %z')}\n"
                        f"attempt: {attempt}\n"
                        f"directory: <out>/runs/{rid}\n"
                        f"system output volume at the start: {volume}, muted: {muted}\n"
                        f"time limit: {limit:g} s (SIGTERM to the process id, SIGKILL 3 s later)\n"
                        f"$ {shown_cmd}\n")
            started = time.time()
            env = dict(os.environ, HOME=home)
            pid, status, how, wall = run_process(argv, run_dir, env, limit, os.path.join(run_dir, "player.log"), paths)
            n_runs += 1
            crashed = status < 0 and how == "exited by itself"
            crash_note = ""
            if crashed:
                n_crashes += 1
                report = find_crash_report(pid, started)
                known = False
                if report is None:
                    text = "no crash report of the system's was found for the process\n"
                else:
                    try:
                        text, known = crash_stacks(read_ips(report))
                    except (OSError, ValueError, KeyError, TypeError, AttributeError) as e:
                        text = f"the system's crash report could not be read: {e}\n"
                    text = ("from the system's crash report for the process "
                            f"(<home>/Library/Logs/DiagnosticReports/{os.path.basename(report)}, left where it is)\n") + text
                n_known += known
                crashes.append(known)
                crash_note = ("the known crash at open (the crashed thread is in xmlCleanupParser, called from libavformat)"
                              if known else "a crash whose stack is not the known one")
                with open(os.path.join(run_dir, "crash.txt"), "w") as f:
                    f.write(f"exit by signal {-status} ({signal.Signals(-status).name}) after {wall:.1f} s: {crash_note}\n" + text)
            o = observe(run_dir)
            if o["first_pts"] is not None and url.split("?")[0].endswith(".mpd"):
                n_dash_pictures += 1
            # The full-size captures leave the record; a downsized copy takes each one's place.
            for snap in sorted(glob.glob(os.path.join(run_dir, "snap*.png"))):
                kept = os.path.join(full, rid, (f"attempt{attempt}-" if crashed else "") + os.path.basename(snap))
                shutil.move(snap, kept)
                subprocess.run([a.ffmpeg, "-v", "error", "-y", "-i", kept, "-vf", SNAP_FILTER, snap], check=False)
            with open(os.path.join(run_dir, "outcome.txt"), "w") as f:
                f.write(f"exit status: {status}\nhow it ended: {how}\nwall: {wall:.1f} s\n"
                        f"process gone after the wait: {'yes' if gone(pid) else 'NO'}\n")
                if crashed:
                    f.write(f"crash: {crash_note} (crash.txt)\n")
            print(f"   attempt {attempt}: exit status {status}, {how}, {wall:.1f} s" + (f"; {crash_note}" if crashed else ""),
                  flush=True)
            if not crashed or attempt >= MAX_ATTEMPTS:
                break
            # The crashed attempt's files move aside; the next attempt writes the run's own.
            aside = os.path.join(run_dir, f"crashed-attempt-{attempt}")
            os.makedirs(aside)
            for name in os.listdir(run_dir):
                if name not in ("manifest.txt",) and not name.startswith("crashed-attempt-"):
                    shutil.move(os.path.join(run_dir, name), os.path.join(aside, name))

        ffprobe = None
        if sec.get("ffprobe"):
            fl = float(sec["ffprobe"])
            fargv = [a.ffprobe, "-hide_banner", "-loglevel", "verbose", url]
            t0 = time.monotonic()
            try:
                r = subprocess.run(fargv, stdin=subprocess.DEVNULL, capture_output=True, timeout=fl)
                fstatus, fhow, fout = r.returncode, "exited by itself", r.stdout + r.stderr
            except subprocess.TimeoutExpired as e:
                fstatus, fhow, fout = -signal.SIGKILL, f"stopped at its time limit of {fl:g} s", (e.stdout or b"") + (e.stderr or b"")
            fwall = time.monotonic() - t0
            ffprobe = (fstatus, f"{fhow} after {fwall:.1f} s")
            with open(os.path.join(run_dir, "ffprobe.txt"), "w") as f:
                f.write(f"$ <ffmpeg>/bin/ffprobe -hide_banner -loglevel verbose {url}   (time limit {fl:g} s)\n")
                f.write(paths.shown(ANSI.sub(b"", fout).decode("utf-8", "replace")))
                f.write(f"\n[exit status {fstatus}; {ffprobe[1]}]\n")
            print(f"   ffprobe: exit status {fstatus}, {ffprobe[1]}", flush=True)

        checks = [(w,) + check_word(w, o, status, how, ffprobe) for w in sec["expect"].split()]
        unknown_crash = any(not k for k in crashes)
        ok = all(c[1] for c in checks) and not unknown_crash and not (crashes and crashed)
        all_ok = all_ok and ok
        result = "as expected" if ok else "differs"
        with open(os.path.join(run_dir, "outcome.txt"), "a") as f:
            f.write(f"attempts: {attempt}; crashes: {len(crashes)}, of them the known crash at open: {sum(crashes)}\n")
            f.write(f"expected: {sec['says']}" + (f" [{sec['limit-name']}]" if sec.get("limit-name") else "") + "\n")
            for word, good, seen in checks:
                f.write(f"  {word}: {'as expected' if good else 'DIFFERS'}: {seen}\n")
            if unknown_crash:
                f.write("  DIFFERS: a crash whose stack is not the known one\n")
            if crashes and crashed:
                f.write(f"  DIFFERS: every one of the {attempt} attempts crashed\n")
            f.write(f"result: {result}\n")
        for word, good, seen in checks:
            print(f"   {word}: {'as expected' if good else 'DIFFERS'}: {seen}", flush=True)
        print(f"   {rid}: {result}", flush=True)
        expected = sec["says"] + (f" [{sec['limit-name']}]" if sec.get("limit-name") else "")
        rows.append([rid, f"{attempt} ({len(crashes)})"] + table_cells(o, status, how) + [expected, result])

    with open(os.path.join(out, "table.txt"), "w") as f:
        f.write(" | ".join(HEADER) + "\n")
        for row in rows:
            f.write(" | ".join(row) + "\n")
    differing = [r[0] for r in rows if r[-1] != "as expected"]
    verdict = ("PASS: every run behaved as listed" if all_ok else f"FAIL: differs: {', '.join(differing)}")
    with open(os.path.join(out, "result.txt"), "w") as f:
        f.write(f"{verdict}\n"
                f"runs in the list: {len(rows)}; as expected: {len(rows) - len(differing)}; differs: {len(differing)}\n"
                f"player processes started: {n_runs}; of them on an MPD that reached a first frame: {n_dash_pictures}\n"
                f"crashes (exit by a signal the script did not send): {n_crashes}; of them the known crash at open: {n_known}\n")
    print(open(os.path.join(out, "result.txt")).read(), end="")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
