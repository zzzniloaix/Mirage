#!/usr/bin/python3
"""One run of the player's window, with a hard time limit, for the window checks (tests/jsonmpd_gui.sh).

    gui_run.py --bin <mirage> --home <dir> --dir <run dir> --limit <seconds>
               [--winid <program>] [--shots <times>] -- <player arguments>

It starts the player in <run dir>, so that relative paths among its arguments are files of that directory,
and writes there:
  command.txt   the command, the time limit, and the system's output volume when it started
  player.log    the player's standard output and error, each line with the seconds since the process started
                (the output is a pseudo-terminal, so that the player's log is line-buffered and survives a kill)
  windows.txt   the window ids of the player's process, where --winid is given
  shots.txt     each `screencapture -x -o -l <window id>` and its result: of the player's own window only
  outcome.txt   the exit status, how the run ended, its wall time, and whether the process is gone
  crash.txt     when the player ended by a signal and macOS wrote a crash report for its process id: the
                exception, the frames of the thread that crashed, and the other threads that were in the
                player's own code (program and function names only; nothing else of the report is copied)

What it will not do:
  - start unless the system's output volume is 0 or the output is muted;
  - let the player read or write the user's own preferences: HOME is <dir>;
  - touch any process but the one it started: at the time limit it sends SIGTERM to that process id, and
    SIGKILL three seconds later if it is still there;
  - capture anything but a window of that process, and it sends no key and no click.

--shots: seconds since the process started, comma-separated, or "f+N" for N seconds after the player's
"first-frame:" log line; "-" or nothing for none. --winid: a program that prints, for a process id, a line
"<window id> <layer> <x> <y> <width> <height> <on screen>" per window (tests/gui_winid.swift, compiled).

Its exit status is 0 when the run was made, whatever the player's was; outcome.txt has the player's.
"""
import argparse
import hashlib
import os
import pty
import shlex
import signal
import subprocess
import sys
import threading
import time


def osa(expr):
    return subprocess.run(["osascript", "-e", expr], capture_output=True, text=True).stdout.strip()


def crash_summary(pid, since, wait_s=12.0):
    """What the system's crash report says of process `pid`, or None: waits for a report written after
    `since` (time.time()) whose process id is `pid`, in the user's DiagnosticReports."""
    import glob
    import json
    import pwd
    d = os.path.join(pwd.getpwuid(os.getuid()).pw_dir, "Library", "Logs", "DiagnosticReports")
    deadline = time.monotonic() + wait_s
    while True:
        for fn in sorted(glob.glob(os.path.join(d, "*.ips")), key=os.path.getmtime, reverse=True):
            if os.path.getmtime(fn) < since - 1:
                break
            try:
                head, _, body = open(fn, errors="replace").read().partition("\n")
                rep = json.loads(body)
            except (OSError, ValueError):
                continue
            if rep.get("pid") != pid:
                continue
            images = rep.get("usedImages", [])

            def frames(t, n):
                out = []
                for f in t.get("frames", [])[:n]:
                    i = f.get("imageIndex", -1)
                    out.append(f"{images[i].get('name', '?') if 0 <= i < len(images) else '?'}  {f.get('symbol', '?')}")
                return out

            ex = rep.get("exception", {})
            lines = [f"exception: {ex.get('type', '?')}, signal: {ex.get('signal', '?')}", "the thread that crashed:"]
            for t in rep.get("threads", []):
                if t.get("triggered"):
                    lines += ["  " + x for x in frames(t, 14)]
            lines.append("other threads in the player's own code:")
            for t in rep.get("threads", []):
                own = [x for x in frames(t, 40) if x.startswith("mirage  ")]
                if not t.get("triggered") and own:
                    lines.append("  " + own[0])
            return "\n".join(lines) + "\n"
        if time.monotonic() >= deadline:
            return None
        time.sleep(0.5)


def main():
    ap = argparse.ArgumentParser(add_help=True)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--home", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--limit", type=float, required=True)
    ap.add_argument("--winid", default="")
    ap.add_argument("--shots", default="-")
    ap.add_argument("args", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    args = a.args[1:] if a.args and a.args[0] == "--" else a.args
    shots = [] if a.shots in ("-", "") else a.shots.split(",")
    shot_abs = [float(s) for s in shots if not s.startswith("f+")]
    shot_rel = [float(s[2:]) for s in shots if s.startswith("f+")]

    os.makedirs(a.dir, exist_ok=True)
    os.makedirs(a.home, exist_ok=True)
    os.chdir(a.dir)
    vol, muted = osa("output volume of (get volume settings)"), osa("output muted of (get volume settings)")
    with open("command.txt", "w") as f:
        f.write(f"date: {time.strftime('%Y-%m-%d %H:%M:%S %Z')}\n")
        f.write(f"system output volume at start: {vol}, muted: {muted}\n")
        f.write(f"hard time limit: {a.limit:g} s (SIGTERM to the process id, SIGKILL 3 s later)\n")
        f.write("command: HOME=" + shlex.quote(a.home) + " " + " ".join(shlex.quote(x) for x in [a.bin] + args) + "\n")
    if vol != "0" and muted != "true":
        print("gui_run.py: the system's output volume is not 0 and the output is not muted: not started", file=sys.stderr)
        return 9

    master, slave = pty.openpty()
    started = time.time()
    t0 = time.monotonic()
    p = subprocess.Popen([a.bin] + args, stdin=subprocess.DEVNULL, stdout=slave, stderr=slave,
                         env=dict(os.environ, HOME=a.home), cwd=a.dir)
    os.close(slave)
    first_frame_at = [None]

    def pump():
        buf = b""
        with open("player.log", "wb") as log:
            while True:
                try:
                    d = os.read(master, 65536)
                except OSError:
                    d = b""
                if not d:
                    break
                buf += d
                *lines, buf = buf.split(b"\n")
                for ln in lines:
                    if first_frame_at[0] is None and b"first-frame:" in ln:
                        first_frame_at[0] = time.monotonic() - t0
                    log.write(b"[+%8.3fs] " % (time.monotonic() - t0) + ln.rstrip(b"\r") + b"\n")
                log.flush()
            if buf:
                log.write(b"[+%8.3fs] " % (time.monotonic() - t0) + buf + b"\n")

    th = threading.Thread(target=pump, daemon=True)
    th.start()

    def windows():
        if not a.winid:
            return []
        return subprocess.run([a.winid, str(p.pid)], capture_output=True, text=True).stdout.strip().splitlines()

    def main_window():
        # The player's main window: layer 0, on screen, the largest. A focused player also owns helper
        # windows that are off screen.
        best = None
        for ln in windows():
            f = ln.split()
            if len(f) >= 7 and f[1] == "0" and f[6] == "true" and float(f[4]) >= 200:
                area = float(f[4]) * float(f[5])
                if best is None or area > best[0]:
                    best = (area, f[0])
        return best[1] if best else None

    wlog, slog = open("windows.txt", "w"), open("shots.txt", "w")
    if not a.winid:
        wlog.write("no --winid program: the player's window was not looked for\n")
    pending, rel_added, first_seen = sorted(shot_abs), False, None
    how = "exited by itself"
    while p.poll() is None:
        el = time.monotonic() - t0
        if not rel_added and first_frame_at[0] is not None:
            rel_added = True
            wlog.write(f"first-frame log line seen at t={first_frame_at[0]:.1f}s\n")
            wlog.flush()
            pending = sorted(pending + [first_frame_at[0] + r for r in shot_rel])
        if a.winid and first_seen is None:
            w = main_window()
            if w:
                first_seen = el
                wlog.write(f"t={el:.1f}s first window seen: id={w}\n")
                wlog.flush()
        if pending and el >= pending[0]:
            s = pending.pop(0)
            wlog.write(f"t={el:.1f}s windows of the player's process (id layer x y w h onscreen): {'; '.join(windows())}\n")
            wlog.flush()
            w = main_window()
            if w:
                fn = f"shot_{int(s):03d}s.png"
                r = subprocess.run(["screencapture", "-x", "-o", "-l", w, fn], capture_output=True, text=True)
                info = ""
                if os.path.exists(fn):
                    b = open(fn, "rb").read()
                    info = f"{len(b)} bytes sha256={hashlib.sha256(b).hexdigest()[:16]}"
                slog.write(f"t={el:.1f}s screencapture -x -o -l {w} {fn} rc={r.returncode} {info} {r.stderr.strip()}\n")
            else:
                slog.write(f"t={el:.1f}s no window of the player's process found\n")
            slog.flush()
        if el >= a.limit:
            how = "stopped at the hard time limit: SIGTERM to its process id"
            p.send_signal(signal.SIGTERM)
            try:
                p.wait(3)
            except subprocess.TimeoutExpired:
                how += ", then SIGKILL"
                p.kill()
            break
        time.sleep(0.2)
    rc = p.wait()
    wall = time.monotonic() - t0
    th.join(3)
    gone = subprocess.run(["kill", "-0", str(p.pid)], capture_output=True).returncode != 0
    with open("outcome.txt", "w") as f:
        f.write(f"exit status: {rc}\nhow it ended: {how}\nwall: {wall:.1f} s\n"
                f"process gone after the wait: {'yes' if gone else 'NO'}\n")
    if rc < 0 and not how.startswith("stopped"):
        summary = crash_summary(p.pid, started)
        with open("crash.txt", "w") as f:
            f.write(summary if summary else f"ended by signal {-rc}; no crash report for its process id was found\n")
    sys.stdout.write(open("outcome.txt").read())
    return 0


if __name__ == "__main__":
    sys.exit(main())
