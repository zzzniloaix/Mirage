#!/usr/bin/python3
"""The record of tests/jsonmpd_gui.sh: reads <out>/runs/*/ and writes <out>/record.txt.

    jsonmpd_gui_record.py <out> <seconds of playback each run reports>

Every value in the record is read from a run's own files: player.log (gui_run.py's, each line with the
seconds since the process started), av.json (the player's --av-report), net.json (--net-report) and
outcome.txt. Exit status 0 when the check passes, 1 when it does not; the script's header says what passing is.
"""
import json
import os
import re
import sys

ANSI = re.compile(r"\x1b\[[0-9;]*m")
PLAYED = ("xml_public", "xml_local", "json_local")


def read_run(path):
    r = {"name": os.path.basename(path), "log": [], "av": None, "net": None, "outcome": {}}
    p = os.path.join(path, "player.log")
    if os.path.exists(p):
        r["log"] = [ANSI.sub("", ln.rstrip("\n")) for ln in open(p, errors="replace")]
    for key, fn in (("av", "av.json"), ("net", "net.json")):
        p = os.path.join(path, fn)
        if os.path.exists(p):
            try:
                r[key] = json.load(open(p))
            except ValueError:
                r[key] = None
    p = os.path.join(path, "outcome.txt")
    if os.path.exists(p):
        for ln in open(p):
            k, _, v = ln.partition(":")
            r["outcome"][k.strip()] = v.strip()
    p = os.path.join(path, "command.txt")
    r["command"] = [ln.rstrip("\n") for ln in open(p)] if os.path.exists(p) else []
    p = os.path.join(path, "uptime.txt")
    r["uptime"] = open(p).read().strip() if os.path.exists(p) else ""
    p = os.path.join(path, "crash.txt")
    r["crash"] = [ln.rstrip("\n") for ln in open(p)] if os.path.exists(p) else []
    p = os.path.join(path, "shots.txt")
    r["shots"] = [ln.rstrip("\n") for ln in open(p)] if os.path.exists(p) else []
    return r


def first(log, pattern, group=1):
    for ln in log:
        m = re.search(pattern, ln)
        if m:
            return m.group(group)
    return None


def count(log, text):
    return sum(1 for ln in log if text in ln)


def facts(r):
    log = r["log"]
    f = {}
    f["exit"] = r["outcome"].get("exit status", "?")
    f["ended"] = r["outcome"].get("how it ended", "?")
    f["gone"] = r["outcome"].get("process gone after the wait", "?")
    f["open_ms"] = first(log, r"Demuxer: avformat_open_input (\d+) ms")
    f["streams"] = first(log, r"Demuxer: avformat_open_input \d+ ms \((\d+) streams")
    f["given_text"] = any("manifest text given in place of an input FFmpeg does not read" in ln for ln in log)
    f["json_line"] = first(log, r"(ManifestParser: \S+ is a JSON MPD .*)")
    f["refused"] = first(log, r"(ManifestParser: \S+ is taken for a JSON MPD .*)")
    f["duration"] = first(log, r"\] +Duration: +(\S+)")
    f["video"] = first(log, r"\] +Video: +(.*)")
    f["audio"] = first(log, r"\] +Audio: +(.*)")
    f["first_at"] = first(log, r"\[\+\s*([\d.]+)s\] .*first-frame:")
    f["first_pts"] = first(log, r"first-frame: pts=([\d.]+)")
    f["first_after_open_ms"] = first(log, r"first-frame: .*?, (\d+) ms after open")
    f["snap"] = first(log, r"ui-snapshot: wrote (\S+) \(\S+\) \S+ pts=[\d.]+")
    f["snap_pts"] = first(log, r"ui-snapshot: wrote \S+ \(\S+\) \S+ pts=([\d.]+)")
    f["launcher_snap"] = first(log, r"ui-snapshot: wrote (\S+) \(launcher, after a failed open\)")
    f["buffering"] = count(log, 'loading-indicator: "Buffering"')
    f["http_404"] = count(log, "HTTP error 404")
    f["errors"] = count(log, "[ERROR]")
    f["stalled"] = count(log, "Open stalled")
    # The known crash at the start of a DASH session (docs/JSON_MPD.md): libxml2's cleanup, called by
    # FFmpeg's DASH demuxer on one thread while another is in the demuxer.
    crashed = []
    for ln in r["crash"]:
        if ln.startswith("other threads"):
            break
        crashed.append(ln)
    f["known_crash"] = any("xmlCleanupParser" in ln for ln in crashed)
    av = r["av"]
    f["played"] = bool(av and av.get("started") and av["overall"].get("frames_presented", 0) > 0)
    if av:
        o = av["overall"]
        f["wall_s"] = av.get("wall_s")
        f["frames"] = o.get("frames_presented")
        f["late"] = o.get("frames_dropped_late")
        f["video_rate"] = o.get("video_rate")
        f["audio_media_s"] = o.get("audio_media_s")
        f["audio_rate"] = o.get("audio_rate")
        f["underruns"] = av.get("audio_underruns")
        f["avdiff"] = o.get("av_diff_wall_ms", {})
        f["has_audio"] = av.get("has_audio")
        f["hw"] = av.get("hw_decode")
    if r["net"]:
        f["net_initiators"] = {k: v.get("requests", 0) for k, v in (r["net"].get("by_initiator") or {}).items()}
        reqs = r["net"].get("requests", [])
        f["net_requests"] = len(reqs)
        f["net_hosts"] = sorted({re.sub(r"^(\w+://[^/]+).*", r"\1", q.get("url", "")) for q in reqs
                                 if not q.get("url", "").startswith("data:")})
    return f


def num(v, fmt="{}"):
    return "-" if v is None else fmt.format(v)


def main():
    out, secs = sys.argv[1], sys.argv[2]
    runs_dir = os.path.join(out, "runs")
    # In the order they were made: each input's first attempt, then its further ones.
    order = PLAYED + ("json_dynamic",)

    def made(n):
        base, _, again = n.partition("_retry")
        return (order.index(base) if base in order else len(order), int(again or 0), n)

    runs = [read_run(os.path.join(runs_dir, n)) for n in sorted(os.listdir(runs_dir), key=made)
            if os.path.isdir(os.path.join(runs_dir, n))]
    by = {r["name"]: (r, facts(r)) for r in runs}

    # The attempt that counts for an input: its last.
    def final(name):
        names = [n for n in by if n == name or re.fullmatch(re.escape(name) + r"_retry\d+", n)]
        return by[sorted(names, key=lambda n: (len(n), n))[-1]] if names else (None, None)

    lines = []
    w = lines.append
    w("The JSON MPD in the player's window: the record of tests/jsonmpd_gui.sh")
    w("")
    w("environment.txt has the commit, the build, the system, FFmpeg and the public MPD; this record depends on")
    w("that public server and on the network of the day of the run. Every value below is read from the files")
    w("of runs/<run>/: player.log, av.json (the player's --av-report), net.json (--net-report), outcome.txt.")
    w("")
    w(f"Each played run reports {secs} s of playback from its first picture.")
    w("  first picture: seconds from the start of the process to the player's \"first-frame:\" log line,")
    w("    and the milliseconds it names after the open")
    w("  frames: frames presented in the reported seconds; late: frames dropped as late")
    w("  audio clock: seconds the audio clock advanced in the reported seconds, and its rate against the wall clock")
    w("  A/V: presented video time minus audible audio time in ms: mean / 95th percentile of the absolute value / maximum")
    w("")
    for r in runs:
        f = by[r["name"]][1]
        w("=" * 100)
        w(f"run {r['name']}")
        for ln in r["command"]:
            w("  " + ln)
        if r["uptime"]:
            w("  uptime before: " + r["uptime"])
        w(f"  exit status: {f['exit']}; {f['ended']}; process gone after the wait: {f['gone']}")
        if f["open_ms"]:
            w(f"  opened: avformat_open_input {f['open_ms']} ms, {f['streams']} streams"
              + ("; the manifest's text was given in place of the input (a JSON MPD converted)" if f["given_text"] else ""))
        if f["json_line"]:
            w("  " + f["json_line"])
        if f["refused"]:
            w("  " + f["refused"])
        if f["duration"]:
            w(f"  duration {f['duration']}; video {f['video']}; audio {f['audio']}")
        if f["first_at"]:
            w(f"  first picture: {f['first_at']} s after the start of the process, {f['first_after_open_ms']} ms after the open, pts {f['first_pts']}")
        else:
            w("  first picture: none")
        if r["av"]:
            d = f["avdiff"]
            w(f"  frames presented: {num(f['frames'])} in {num(f['wall_s'], '{:.3f}')} s (video rate {num(f['video_rate'], '{:.4f}')}); late: {num(f['late'])}; hardware decode: {num(f['hw'])}")
            w(f"  audio clock: advanced {num(f['audio_media_s'], '{:.3f}')} s (rate {num(f['audio_rate'], '{:.4f}')}); underruns: {num(f['underruns'])}; audio: {num(f['has_audio'])}")
            w(f"  A/V difference: mean {num(d.get('mean'), '{:.3f}')} ms, p95 {num(d.get('p95_abs'), '{:.3f}')} ms, max {num(d.get('max_abs'), '{:.3f}')} ms, over {num(d.get('n'))} frames")
        else:
            w("  no --av-report was written")
        if f["snap"]:
            w(f"  the player's snapshot: snapshots/{r['name']}_{os.path.basename(f['snap'])} at pts {f['snap_pts']} (half size)")
        if f["launcher_snap"]:
            w(f"  the player's snapshot: snapshots/{r['name']}_{os.path.basename(f['launcher_snap'])}, of the launch screen after the failed open (half size)")
        for ln in r["shots"]:
            m = re.search(r"(shot_\d+s\.png) rc=(\d+)", ln)
            if m:
                w(f"  capture of the player's window from outside: snapshots/{r['name']}_{m.group(1)}, screencapture exit status {m.group(2)} (half size)")
        if r["net"]:
            w(f"  requests in net.json: {num(f.get('net_requests'))}; hosts: {', '.join(f.get('net_hosts', [])) or '-'}")
            w("  by initiator: " + (", ".join(f"{k} {v}" for k, v in f.get("net_initiators", {}).items()) or "-"))
            mpd = r["command"][-1].split()[-1] if r["command"] else ""
            asked = [q.get("initiator", "?") for q in r["net"].get("requests", []) if q.get("url") == mpd]
            w(f"  requests for the manifest's own address: {len(asked)} ({', '.join(asked) or '-'})")
        w(f"  in the log: {f['buffering']} \"Buffering\" indicators, {f['http_404']} HTTP 404, {f['errors']} [ERROR] lines"
          + (f", {f['stalled']} \"Open stalled\" (the open watchdog)" if f["stalled"] else ""))
        if r["crash"]:
            w("  ENDED BY A CRASH" + (": the known crash at the start of a DASH session (libxml2's cleanup, called by FFmpeg's"
                                      if f["known_crash"] else ": not the known one; crash.txt:"))
            if f["known_crash"]:
                w("  DASH demuxer on the thread of one of the two helpers that open the MPD again); crash.txt:")
            for ln in r["crash"]:
                w("    " + ln)
        for ln in r["log"]:
            if "[ERROR]" in ln or "JSON MPD not played" in ln:
                w("    " + re.sub(r"^\[\+\s*[\d.]+s\] ", "", ln))
    w("=" * 100)
    w("")

    # The check.
    fails = []
    finals = {}
    for name in PLAYED:
        r, f = final(name)
        finals[name] = f
        if not f:
            fails.append(f"{name}: no run")
            continue
        if f["exit"] != "0":
            fails.append(f"{name}: exit status {f['exit']}")
        if not f["played"] or not f["first_at"]:
            fails.append(f"{name}: no picture presented")
        if not f["snap"]:
            fails.append(f"{name}: no snapshot of the player's")
        if f["gone"] != "yes":
            fails.append(f"{name}: the player's process was still there")
    if all(finals.get(n) for n in PLAYED):
        j, x, c = finals["json_local"], finals["xml_public"], finals["xml_local"]
        if not (j["given_text"] and j["json_line"]):
            fails.append("json_local: its log does not say that a JSON MPD was converted")
        for name in ("xml_public", "xml_local"):
            if finals[name]["given_text"] or finals[name]["json_line"]:
                fails.append(f"{name}: its log speaks of a JSON MPD")
        for key in ("streams", "duration", "video", "audio"):
            if not (j[key] == x[key] == c[key]):
                fails.append(f"{key} differs: xml_public {x[key]}, xml_local {c[key]}, json_local {j[key]}")
    r, f = final("json_dynamic")
    if not f:
        fails.append("json_dynamic: no run")
    else:
        if f["first_at"]:
            fails.append("json_dynamic: a picture was presented")
        if not (f["refused"] and "dynamic" in f["refused"]):
            fails.append("json_dynamic: its log does not say that it was refused as dynamic")
        if f["exit"] != "0" or not f["launcher_snap"]:
            fails.append(f"json_dynamic: exit status {f['exit']}, launch-screen snapshot {'written' if f['launcher_snap'] else 'missing'}")

    retried = [n for n in by if re.search(r"_retry\d+$", n)]
    w("Attempts made again: " + (", ".join(sorted(retried)) + " (each attempt is a run above; the last counts)" if retried else "none"))
    crashes = [n for n in sorted(by) if by[n][0]["crash"]]
    w(f"Runs ended by a crash: {len(crashes)} of {len(by)}"
      + (" (" + ", ".join(n + (": the known crash" if by[n][1]["known_crash"] else ": NOT the known crash") for n in crashes) + ")" if crashes else ""))
    vol = os.path.join(out, "volume.txt")
    if os.path.exists(vol):
        for ln in open(vol):
            w(ln.rstrip("\n"))
    w("")
    if fails:
        for x in fails:
            w("FAIL: " + x)
    else:
        w("PASS: the public MPD played from its own address, as XML from 127.0.0.1 and as a JSON MPD from 127.0.0.1,")
        w("      with the same streams and duration; the JSON run converted a JSON MPD in memory and the XML runs did not;")
        w("      the dynamic JSON MPD was refused with its reason")
    open(os.path.join(out, "record.txt"), "w").write("\n".join(lines) + "\n")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
