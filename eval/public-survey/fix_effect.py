#!/usr/bin/env python3
"""What a corrected checker changed: the reports of a rerun beside the earlier reports of the same manifests.

usage: python3 -I fix_effect.py --before <scan dir> [--before <scan dir> ...] --after <scan dir> --out <file.json>

For every manifest the rerun reported on, takes its earlier report (the last
--before directory that has one) and compares, variant by variant (HLS) the
measured peak and the BANDWIDTH check's severity, and the findings' titles
with their severities. Prints the lines and writes the counts.
"""
import json, os, sys

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
sys.dont_write_bytecode = True
import reports  # noqa: E402


def main():
    a = sys.argv[1:]
    before = [a[i + 1] for i, x in enumerate(a) if x == "--before"]
    after = a[a.index("--after") + 1]
    out = a[a.index("--out") + 1]
    manifests = variants = err_gone = err_new = 0
    changed_manifests = []
    for ident in reports.report_ids(after):
        old = None
        for d in reversed(before):
            p = reports.report_path(d, ident)
            if p:
                old = reports.load(p)
                break
        if old is None:
            continue
        new = reports.load(reports.report_path(after, ident))
        manifests += 1
        n = 0
        for vo, vn in zip(old.get("variants", []), new.get("variants", [])):
            po, pn = (vo.get("measured") or {}).get("peak_bps"), (vn.get("measured") or {}).get("peak_bps")
            so = ((vo.get("checks") or {}).get("BANDWIDTH") or {}).get("severity")
            sn = ((vn.get("checks") or {}).get("BANDWIDTH") or {}).get("severity")
            if po != pn:
                n += 1
                print(f"{ident} variant {vo.get('index')}: peak {po} ({so}) -> {pn} ({sn})")
        to = sorted((f.get("severity"), f.get("title")) for f in old.get("findings", []))
        tn = sorted((f.get("severity"), f.get("title")) for f in new.get("findings", []))
        gone = [t for t in to if t not in tn and t[0] == "error"]
        came = [t for t in tn if t not in to and t[0] == "error"]
        err_gone += len(gone)
        err_new += len(came)
        if n:
            variants += n
            changed_manifests.append(ident)
        eo = sum(1 for t in to if t[0] == "error")
        en = sum(1 for t in tn if t[0] == "error")
        print(f"{ident}: errors {eo} -> {en}; error findings gone {len(gone)}, new {len(came)}")
    doc = {"before": [os.path.basename(os.path.normpath(d)) for d in before],
           "after": os.path.basename(os.path.normpath(after)),
           "manifests_rerun": manifests,
           "manifests_with_a_changed_peak": len(changed_manifests),
           "variants_with_a_changed_peak": variants,
           "error_findings_gone": err_gone, "error_findings_new": err_new,
           "manifests": changed_manifests}
    with open(out, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1, sort_keys=True)
        f.write("\n")
    print(json.dumps(doc, sort_keys=True))


if __name__ == "__main__":
    main()
