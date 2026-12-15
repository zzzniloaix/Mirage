#!/usr/bin/env python3
"""Scores public HLS ladders with mirage_vmaf, builds each one's timeline and asks for its drops.

usage: python3 -I ladders.py --list candidates.tsv --bin <build dir> --out <dir> --ids h001,h016,...
                             [--jobs 3] [--threshold 6] [--window 50] [--min-points 12]
                             [--limit 7200] [--attempts 1] [--pause 120]

Per id, in <out>/<id>/: report.json (mirage_vmaf --ladder), timeline.json
(mirage_vmaf timeline with the detection parameters), drops.txt and drops.json
(mirage_vmaf attribute --auto, as text and as a document), the three logs, and
steps.tsv: step, exit, seconds, command. An id whose steps.tsv already lists
the three steps is skipped. A step that fails stops that id; with --attempts N
the id is then run again, up to N times in all, after --pause seconds, and the
files of each failed attempt are kept in <out>/<id>/failed-attempt-K/: a read of
a public stream that times out fails its pair, as it should, and says nothing
about the stream.
"""
import argparse, os, shlex, signal, subprocess, time


def run(cmd, log, cwd, limit):
    t0 = time.monotonic()
    with open(log, "wb") as lf:
        p = subprocess.Popen(cmd, stdout=lf, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                             cwd=cwd, start_new_session=True)
        try:
            status = p.wait(timeout=limit)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(p.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            p.wait()
            status = -1
    return status, time.monotonic() - t0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", required=True)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--ids", required=True)
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument("--threshold", default="6")
    ap.add_argument("--window", default="50")
    ap.add_argument("--min-points", default="12")
    ap.add_argument("--limit", type=float, default=7200.0)
    ap.add_argument("--attempts", type=int, default=1)
    ap.add_argument("--pause", type=float, default=120.0)
    a = ap.parse_args()

    tool = os.path.abspath(os.path.join(a.bin, "mirage_vmaf"))
    urls = {}
    with open(a.list, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if line:
                url, kind, _ = line.split("\t")
                urls[f"{kind[0]}{n:03d}"] = url
    det = ["--threshold", a.threshold, "--window", a.window, "--min-points", a.min_points]
    for ident in a.ids.split(","):
        d = os.path.abspath(os.path.join(a.out, ident))
        os.makedirs(d, exist_ok=True)
        steps = os.path.join(d, "steps.tsv")
        if os.path.exists(steps) and sum(1 for _ in open(steps, encoding="utf-8")) >= 4:
            print(ident, "already done", flush=True)
            continue
        plan = [
            ("ladder", [tool, "--ladder", urls[ident], "--jobs", str(a.jobs), "--out", "report.json"],
             "ladder.log"),
            ("timeline", [tool, "timeline", "--report", "report.json", "--out", "timeline.json", *det],
             "timeline.log"),
            ("attribute", [tool, "attribute", "--timeline", "timeline.json", "--auto", *det,
                           "--out", "drops.txt"], "attribute.log"),
            ("attribute-json", [tool, "attribute", "--timeline", "timeline.json", "--auto", *det,
                                "--format", "json", "--out", "drops.json"], "attribute-json.log"),
        ]
        for attempt in range(1, a.attempts + 1):
            ok = True
            with open(steps, "w", encoding="utf-8") as sf:
                sf.write(f"started_utc {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}\n")
                for name, cmd, log in plan:
                    status, secs = run(cmd, os.path.join(d, log), d, a.limit)
                    shown = " ".join(shlex.quote(c) for c in ["mirage_vmaf", *cmd[1:]])
                    sf.write(f"{name}\t{status}\t{secs:.1f}\t{shown}\n")
                    sf.flush()
                    print(f"{ident} attempt {attempt} {name} exit {status} {secs:.1f}s", flush=True)
                    if status != 0:
                        ok = False
                        break
            if ok or attempt == a.attempts:
                break
            # Keep what the failed attempt left, apart, and try again.
            kept = os.path.join(d, f"failed-attempt-{attempt}")
            os.makedirs(kept, exist_ok=True)
            for name in os.listdir(d):
                if not name.startswith("failed-attempt-"):
                    os.replace(os.path.join(d, name), os.path.join(kept, name))
            time.sleep(a.pause)
    print("done", flush=True)


if __name__ == "__main__":
    main()
