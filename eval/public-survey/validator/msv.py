#!/usr/bin/env python3
"""Runs Apple's mediastreamvalidator, then hlsreport, over the HLS manifests of a list.

usage: python3 -I msv.py --list candidates.tsv --out <dir>
                         [--timeout 300] [--grace 180] [--jobs 2]
                         [--ids N,N,...] [--interleave]
                         [--tool-dir DIR] [--validator-option=OPT ...] [--no-report]

The list and the ids are scan.py's: url <TAB> kind <TAB> sources, a manifest's
id is its kind's letter and its line number. Only the HLS lines are run.
Per manifest the output directory gets <id>.msv.json (the validator's data
file, when it wrote one), <id>.msv.log (its stdout and stderr),
<id>.hlsreport.html (hlsreport's page, when there was a data file) and one
line in index.tsv:

  id, exit, seconds, killed, json, report, attempts, sources, url

--timeout is the validator's own -t (its default, 300 s: it stops validating
then and writes what it has). A process still running --grace seconds after
that is killed (exit -1, killed 1). The validator sometimes dies on a signal
within a second of its start when another copy starts at the same moment
(seen 2026-12-04: exit -11): starts are spaced 3 s apart, and a run that ends
on a signal within 10 s is started again, up to 3 attempts in all (the
attempts column). A manifest whose line is already in index.tsv is skipped,
so an interrupted run can be started again.

The two tools are taken from the PATH, or from --tool-dir (a copy of the tools
that is not installed). --validator-option, which may be given more than once
and takes its value after an equals sign, is passed to the validator before
its -O; run.txt records the options. --no-report leaves hlsreport out: from
version 2.0 the validator writes a data file that hlsreport does not read,
unless --compatible-output is among its options.
"""
import argparse, concurrent.futures, hashlib, os, shutil, signal, subprocess, threading, time
import urllib.parse


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def run_limited(cmd, log, limit):
    """Runs cmd with stdout and stderr in the file log; kills its process group at limit seconds."""
    killed = 0
    with open(log, "wb") as lf:
        p = subprocess.Popen(cmd, stdout=lf, stderr=subprocess.STDOUT,
                             stdin=subprocess.DEVNULL, start_new_session=True)
        try:
            status = p.wait(timeout=limit)
        except subprocess.TimeoutExpired:
            killed = 1
            try:
                os.killpg(p.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            p.wait()
            status = -1
    return status, killed


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--timeout", type=int, default=300)
    ap.add_argument("--grace", type=int, default=180)
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--ids", default="")
    ap.add_argument("--interleave", action="store_true")
    ap.add_argument("--tool-dir", default="")
    ap.add_argument("--validator-option", action="append", default=[])
    ap.add_argument("--no-report", action="store_true")
    a = ap.parse_args()

    msv = shutil.which("mediastreamvalidator", path=a.tool_dir or None)
    rep = shutil.which("hlsreport", path=a.tool_dir or None)
    if not msv or not rep:
        raise SystemExit("mediastreamvalidator and hlsreport must be on the PATH or in --tool-dir")
    os.makedirs(a.out, exist_ok=True)

    items = []
    with open(a.list, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line:
                continue
            url, kind, sources = line.split("\t")
            if kind == "hls":
                items.append((f"h{n:03d}", url, sources))
    if a.ids:
        want = set(a.ids.split(","))
        items = [i for i in items if i[0] in want]

    index = os.path.join(a.out, "index.tsv")
    done = set()
    if os.path.exists(index):
        with open(index, encoding="utf-8") as f:
            done = {l.split("\t", 1)[0] for l in f if l.strip()}
    todo = [i for i in items if i[0] not in done]
    if a.interleave:
        by_host = {}
        for i in todo:
            by_host.setdefault(urllib.parse.urlsplit(i[1]).netloc, []).append(i)
        queues = sorted(by_host.values(), key=len, reverse=True)
        todo = []
        while queues:
            for q in queues:
                todo.append(q.pop(0))
            queues = [q for q in queues if q]

    def version(tool):
        try:
            out = subprocess.run([tool, "--version"], capture_output=True, text=True, timeout=30)
            lines = [l for l in (out.stdout + out.stderr).splitlines()
                     if l.strip() and not l.startswith("objc[")]
            return lines[0].strip() if lines else "?"
        except (OSError, subprocess.SubprocessError):
            return "?"

    with open(os.path.join(a.out, "run.txt"), "a", encoding="utf-8") as f:
        f.write(f"started_utc {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}\n")
        f.write(f"list {a.list} sha256 {sha256(a.list)}\n")
        f.write(f"tool mediastreamvalidator sha256 {sha256(msv)} version '{version(msv)}'\n")
        f.write(f"tool hlsreport sha256 {sha256(rep)} version '{version(rep)}'\n")
        f.write(f"validator_timeout_s {a.timeout} grace_s {a.grace} jobs {a.jobs} "
                f"manifests {len(items)} todo {len(todo)}\n")
        if a.validator_option or a.no_report:
            f.write(f"validator_options {' '.join(a.validator_option) or '-'} "
                    f"hlsreport {'not run' if a.no_report else 'run'}\n")

    lock = threading.Lock()
    start_lock = threading.Lock()

    def run(item):
        ident, url, sources = item
        js = os.path.join(a.out, ident + ".msv.json")
        log = os.path.join(a.out, ident + ".msv.log")
        page = os.path.join(a.out, ident + ".hlsreport.html")
        attempts = 0
        while True:
            attempts += 1
            with start_lock:
                time.sleep(3)
            t0 = time.monotonic()
            status, killed = run_limited([msv, "-t", str(a.timeout), *a.validator_option, "-O", js, url],
                                         log, a.timeout + a.grace)
            secs = time.monotonic() - t0
            if not (status < 0 and not killed and secs < 10 and attempts < 3):
                break
        has_json = int(os.path.exists(js) and os.path.getsize(js) > 0)
        has_page = 0
        if has_json and not a.no_report:
            run_limited([rep, "-o", page, js], os.path.join(a.out, ident + ".hlsreport.log"), 120)
            has_page = int(os.path.exists(page) and os.path.getsize(page) > 0)
        row = [ident, str(status), f"{secs:.1f}", str(killed), str(has_json), str(has_page),
               str(attempts), sources, url]
        with lock:
            with open(index, "a", encoding="utf-8") as f:
                f.write("\t".join(row) + "\n")
            print(f"{ident} exit {status} {secs:.1f}s {'KILLED ' if killed else ''}"
                  f"json {has_json} report {has_page} attempts {attempts}", flush=True)

    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as ex:
        list(ex.map(run, todo))

    with open(os.path.join(a.out, "run.txt"), "a", encoding="utf-8") as f:
        f.write(f"finished_utc {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}\n")
    print("done", len(todo))


if __name__ == "__main__":
    main()
