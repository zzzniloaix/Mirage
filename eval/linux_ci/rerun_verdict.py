#!/usr/bin/env python3
"""The hosted Linux build's verdict on its rerun (docs/DECISIONS.md D-145).

usage: python3 -I -B eval/linux_ci/rerun_verdict.py <rerun_dir>

<rerun_dir> is the output directory of eval/run_all.sh. eval/run_all.sh exits
1 when a step failed or when an output is not as committed, and the committed
outputs were made on macOS on Apple Silicon: on another machine the scores
differ (eval/linux_ci/README.md, "The run of 2026-12-25"), so that status
alone cannot tell a rerun that broke from one that ran.

The verdict here is PASS when
  1. every step of the rerun ran, and no command of it timed out or could not
     start (run_all.json), and
  2. every comparison of Mirage with FFmpeg made in the rerun, each delta.json
     under <rerun_dir>/consistency/, has the status PASS, and there is at
     least one.
What differs from the committed outputs, and every other check's own verdict
(ladder_check.py's), is listed and does not change the verdict. It is still
in rerun_check.md and still eval/run_all.sh's exit status, which run.txt
keeps as rerun_exit.

It is for the default rerun, the three 300-frame steps: the committed runs
of other steps have pairs that fail by design, which rule 2 would refuse.

Prints the verdict and its reasons. Exit status: 0 PASS, 1 FAIL, 2 the
directory or its reports cannot be read.
"""

import json
import os
import sys


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def main(argv):
    if len(argv) != 2:
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    out = argv[1]
    try:
        run_all = load(os.path.join(out, "run_all.json"))
    except (OSError, ValueError) as e:
        print(f"rerun_verdict: cannot read run_all.json: {e}", file=sys.stderr)
        return 2

    failures, notes = [], []

    # 1. Every step ran.
    steps = run_all.get("steps") or []
    if not steps:
        failures.append("run_all.json lists no step")
    for s in steps:
        if not s.get("ran"):
            failures.append(f"step {s.get('name')}: did not run to the end")
    for c in run_all.get("commands") or []:
        if c.get("timed_out"):
            failures.append(f"step {c.get('step')}: a command timed out")
        if c.get("error"):
            failures.append(f"step {c.get('step')}: a command could not start: {c['error']}")

    # 2. Mirage against FFmpeg, on this machine.
    deltas = []
    consistency = os.path.join(out, "consistency")
    for root, dirs, files in os.walk(consistency):
        dirs.sort()
        if "delta.json" in files:
            path = os.path.join(root, "delta.json")
            try:
                d = load(path)
            except (OSError, ValueError) as e:
                failures.append(f"{os.path.relpath(path, out)}: cannot be read: {e}")
                continue
            if d.get("tool") != "eval/consistency/run_delta.py" or "pairs_total" not in d:
                continue  # a pair's own report, not a run's
            deltas.append((os.path.relpath(path, out), d))
    if not deltas:
        failures.append("no comparison of Mirage with FFmpeg (delta.json) in the rerun")
    for rel, d in deltas:
        pairs = d.get("pairs") or []
        largest = max((p.get("max_abs") or 0.0 for p in pairs), default=0.0)
        line = (f"{rel}: {d.get('status')}, {d.get('pairs_total')} pairs, "
                f"largest |Mirage - FFmpeg| {largest:.6f}")
        if d.get("status") == "PASS":
            notes.append("Mirage against FFmpeg on this machine: " + line)
        else:
            failures.append("Mirage against FFmpeg on this machine: " + line
                            + f"; failed: {', '.join(d.get('pairs_failed') or []) or '?'}")

    # Listed, not counted.
    listed = []
    for s in steps:
        cmp_ = s.get("comparison") or {}
        if s.get("ran") and cmp_ and not cmp_.get("identical", True):
            listed.append(f"step {s.get('name')}: not as committed ({cmp_.get('what', '?')})")
    for root, dirs, files in os.walk(consistency):
        dirs.sort()
        if "check.json" in files:
            path = os.path.join(root, "check.json")
            try:
                c = load(path)
            except (OSError, ValueError):
                continue
            if c.get("tool") == "eval/consistency/ladder_check.py" and c.get("status") != "PASS":
                keys = sorted({k for p in c.get("pairs") or [] for k in p.get("differing") or []})
                frames = sum(p.get("differing_frames") or 0 for p in c.get("pairs") or [])
                listed.append(f"{os.path.relpath(path, out)}: ladder_check.py {c.get('status')}; "
                              f"keys that differ: {', '.join(keys) or '-'}; "
                              f"frames that differ: {frames}")

    verdict = "FAIL" if failures else "PASS"
    print(f"rerun verdict (D-145): {verdict}")
    for f in failures:
        print(f"  failed: {f}")
    for n in notes:
        print(f"  {n}")
    if listed:
        print("  listed, not counted (rerun_check.md has the detail):")
        for item in listed:
            print(f"    {item}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
