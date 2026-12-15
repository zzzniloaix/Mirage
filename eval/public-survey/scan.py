#!/usr/bin/env python3
"""Runs mirage_hlscheck / mirage_dashcheck over a list of public manifests.

usage: python3 -I scan.py --list candidates.tsv --bin <build dir> --out <dir>
                          [--timeout 300] [--jobs 2] [--only hls|dash]
                          [--ids N,N,...] [--extra "--segments 3"] [--interleave]

The list has one manifest per line: url <TAB> kind <TAB> sources. A manifest's
id is its kind's letter and its line number in the list (h017, d203), so ids
stay the same between runs of one list. Per manifest the output directory
gets <id>.json (the checker's report, when it wrote one), <id>.log (its
stdout and stderr) and one line in index.tsv:

  id, kind, exit, seconds, timed_out, json, last line of the log, sources, url

exit is the checker's status (0 no error, 1 errors, 2 not checked), or -1
when it was stopped at the time limit. A manifest whose line is already in
index.tsv is skipped, so an interrupted run can be started again.
"""
import argparse, concurrent.futures, hashlib, os, signal, subprocess, sys, threading, time
import urllib.parse


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", required=True)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--timeout", type=float, default=300.0)
    ap.add_argument("--jobs", type=int, default=2)
    ap.add_argument("--only", choices=["hls", "dash"])
    ap.add_argument("--ids", default="")
    ap.add_argument("--extra", default="")
    ap.add_argument("--interleave", action="store_true",
                    help="order the manifests round-robin by host, so that the "
                         "jobs running at one time are on different hosts where they can be")
    a = ap.parse_args()

    os.makedirs(a.out, exist_ok=True)
    tools = {"hls": os.path.join(a.bin, "mirage_hlscheck"),
             "dash": os.path.join(a.bin, "mirage_dashcheck")}
    items = []
    with open(a.list, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line:
                continue
            url, kind, sources = line.split("\t")
            items.append((f"{kind[0]}{n:03d}", kind, url, sources))
    if a.only:
        items = [i for i in items if i[1] == a.only]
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
            by_host.setdefault(urllib.parse.urlsplit(i[2]).netloc, []).append(i)
        queues = sorted(by_host.values(), key=len, reverse=True)
        todo = []
        while queues:
            for q in queues:
                todo.append(q.pop(0))
            queues = [q for q in queues if q]

    with open(os.path.join(a.out, "run.txt"), "a", encoding="utf-8") as f:
        f.write(f"started_utc {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}\n")
        f.write(f"list {a.list} sha256 {sha256(a.list)}\n")
        for k, t in tools.items():
            f.write(f"tool {k} {t} sha256 {sha256(t)}\n")
        f.write(f"timeout_s {a.timeout} jobs {a.jobs} extra '{a.extra}' "
                f"manifests {len(items)} todo {len(todo)}\n")

    lock = threading.Lock()
    extra = a.extra.split() if a.extra else []

    def run(item):
        ident, kind, url, sources = item
        js = os.path.join(a.out, ident + ".json")
        log = os.path.join(a.out, ident + ".log")
        cmd = [tools[kind], *extra, "--json", js, url]
        t0 = time.monotonic()
        timed_out = 0
        with open(log, "wb") as lf:
            p = subprocess.Popen(cmd, stdout=lf, stderr=subprocess.STDOUT,
                                 stdin=subprocess.DEVNULL, start_new_session=True)
            try:
                status = p.wait(timeout=a.timeout)
            except subprocess.TimeoutExpired:
                timed_out = 1
                try:
                    os.killpg(p.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                p.wait()
                status = -1
        secs = time.monotonic() - t0
        last = ""
        try:
            with open(log, "rb") as lf:
                lines = [l for l in lf.read().decode("utf-8", "replace").splitlines() if l.strip()]
            last = lines[-1].replace("\t", " ")[:200] if lines else ""
        except OSError:
            pass
        has_json = int(os.path.exists(js) and os.path.getsize(js) > 0)
        row = [ident, kind, str(status), f"{secs:.1f}", str(timed_out), str(has_json),
               last, sources, url]
        with lock:
            with open(index, "a", encoding="utf-8") as f:
                f.write("\t".join(row) + "\n")
            print(f"{ident} exit {status} {secs:.1f}s {'TIMEOUT ' if timed_out else ''}{last[:100]}",
                  flush=True)

    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as ex:
        list(ex.map(run, todo))

    with open(os.path.join(a.out, "run.txt"), "a", encoding="utf-8") as f:
        f.write(f"finished_utc {time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}\n")
    print("done", len(todo))


if __name__ == "__main__":
    main()
