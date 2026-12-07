#!/usr/bin/env python3
"""The frame-rate findings of manifests before and after the estimate of D-133 (f).

usage: python3 -I framerate_effect.py --before <scan dir> [--before <scan dir> ...]
                                      --after <scan dir> [--after <scan dir> ...] --out <file.json>

For every manifest a rerun (--after; of several, the last that has it) reported
on, takes its earlier report (the last --before directory that has one) and
lists the frame-rate findings
of both: for HLS "FRAME-RATE <declared>, the video is <measured> fps", for DASH
"@frameRate <declared> but the video runs at <measured> fps", each distinct
pair of declared and measured values once per manifest. Prints the lines and
writes the counts: manifests with such a finding before and after, and the
findings whose measured value differs from the declared one by less than
0.25%, the size of the differences an irregular timestamp made.
"""
import json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
sys.dont_write_bytecode = True
import reports  # noqa: E402

PATTERNS = (r"FRAME-RATE ([\d.]+), the video is ([\d.]+) fps",
            r"@frameRate (\S+) but the video runs at ([\d.]+) fps")


def value(text):
    if "/" in text:
        a, b = text.split("/")
        return float(a) / float(b)
    return float(text)


def findings(doc):
    out = set()
    for f in doc.get("findings", []):
        if f.get("severity") not in ("error", "warning"):
            continue
        for p in PATTERNS:
            m = re.search(p, f.get("title", ""))
            if m:
                out.add((m.group(1), m.group(2)))
    return sorted(out)


def small(pair):
    d, m = value(pair[0]), float(pair[1])
    return abs(m - d) / d < 0.0025


def main():
    a = sys.argv[1:]
    before = [a[i + 1] for i, x in enumerate(a) if x == "--before"]
    after = [a[i + 1] for i, x in enumerate(a) if x == "--after"]
    out = a[a.index("--out") + 1]
    rows = []
    for ident in sorted({i for d in after for i in reports.report_ids(d)}):
        old = None
        for d in reversed(before):
            p = reports.report_path(d, ident)
            if p:
                old = reports.load(p)
                break
        if old is None:
            continue
        last = next(d for d in reversed(after) if reports.report_path(d, ident))
        fb, fa = findings(old), findings(reports.load(reports.report_path(last, ident)))
        rows.append({"id": ident, "after_scan": os.path.basename(os.path.normpath(last)),
                     "before": [list(x) for x in fb], "after": [list(x) for x in fa]})
        print(f"{ident}: before {['%s vs %s' % x for x in fb]}; after {['%s vs %s' % x for x in fa]}")
    doc = {"before": [os.path.basename(os.path.normpath(d)) for d in before],
           "after": [os.path.basename(os.path.normpath(d)) for d in after],
           "manifests_rerun": len(rows),
           "manifests_with_a_finding_before": sum(1 for r in rows if r["before"]),
           "manifests_with_a_finding_after": sum(1 for r in rows if r["after"]),
           "findings_before": sum(len(r["before"]) for r in rows),
           "findings_after": sum(len(r["after"]) for r in rows),
           "findings_before_within_0.25_percent": sum(1 for r in rows for x in r["before"] if small(x)),
           "findings_after_within_0.25_percent": sum(1 for r in rows for x in r["after"] if small(x)),
           "manifests": rows}
    with open(out, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1, sort_keys=True)
        f.write("\n")
    print(json.dumps({k: v for k, v in doc.items() if k != "manifests"}, sort_keys=True))


if __name__ == "__main__":
    main()
