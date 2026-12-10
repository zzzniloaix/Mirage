#!/usr/bin/env python3
"""Sets what two releases of Apple's tools said about the same manifests side by side.

usage: python3 -I versions_diff.py <extract A> <extract B> [--ids ID,ID,...] [--json FILE]

<extract A> and <extract B> are outputs of msv_extract.py for two runs of msv.py over the same
manifests, with the same ids, made with two releases of mediastreamvalidator and hlsreport (B's
validator writing the earlier data format, --compatible-output=full). Per id that both have, it
prints:

  - the variants' measured peak and mean, per media playlist URL: whether both releases measured
    the same, and the playlists where they did not;
  - hlsreport's issues by title, a rule number in brackets at a title's end left out ("[#1019]",
    which the later release appends): the titles on both pages, with those whose class or whose
    lines under the title differ, and the titles on one page alone;
  - the validator's messages by level and text: those in one data file alone.

A title that one release words differently counts as two titles; the lists are short enough to
read. Python 3 standard library.
"""
import collections, json, re, sys


def rows(path):
    lines = open(path, encoding="utf-8").read().splitlines()
    head = lines[0].split("\t")
    return [dict(zip(head, l.split("\t"))) for l in lines[1:]]


def bare(title):
    return re.sub(r"\s*\[#-?\d+\]$", "", title)


def load(d):
    issues, msgs, peaks = collections.defaultdict(dict), collections.defaultdict(collections.Counter), collections.defaultdict(dict)
    for i in rows(d + "/issue_details.tsv"):
        issues[i["id"]][bare(i["title"])] = (i["class"], i.get("under_the_title", ""))
    for m in rows(d + "/messages.tsv"):
        msgs[m["id"]][(m["level"], m["comment"])] += 1
    for v in rows(d + "/variants.tsv"):
        if v["url"] != "None":
            peaks[v["id"]][v["url"]] = (v["measured_peak"], v["measured_mean"], v["processed_segments"])
    return issues, msgs, peaks


def main():
    args = sys.argv[1:]
    if len(args) < 2 or "--help" in args:
        print(__doc__)
        return 2
    ia, ma, pa = load(args[0])
    ib, mb, pb = load(args[1])
    ids = sorted(set(pa) & set(pb))
    if "--ids" in args:
        want = args[args.index("--ids") + 1].split(",")
        ids = [i for i in ids if i in want]
    doc = {}
    for ident in ids:
        same = sorted(u for u in pa[ident] if pb[ident].get(u) == pa[ident][u])
        other = sorted(set(pa[ident]) | set(pb[ident]))
        other = [u for u in other if u not in same]
        both = sorted(set(ia[ident]) & set(ib[ident]))
        a_only = sorted(set(ia[ident]) - set(ib[ident]))
        b_only = sorted(set(ib[ident]) - set(ia[ident]))
        cls = [t for t in both if ia[ident][t][0] != ib[ident][t][0]]
        under = [t for t in both if ia[ident][t][1] != ib[ident][t][1]]
        m_a = sorted(k for k in ma[ident] if k not in mb[ident])
        m_b = sorted(k for k in mb[ident] if k not in ma[ident])
        doc[ident] = {"playlists_measured_the_same": len(same), "playlists_measured_otherwise": other,
                      "issues_a": len(ia[ident]), "issues_b": len(ib[ident]), "issues_on_both": both,
                      "issues_a_alone": a_only, "issues_b_alone": b_only,
                      "class_differs": {t: [ia[ident][t][0], ib[ident][t][0]] for t in cls},
                      "under_the_title_differs": {t: [ia[ident][t][1], ib[ident][t][1]] for t in under},
                      "messages_a": sum(ma[ident].values()), "messages_b": sum(mb[ident].values()),
                      "messages_a_alone": [list(k) + [ma[ident][k]] for k in m_a],
                      "messages_b_alone": [list(k) + [mb[ident][k]] for k in m_b]}
        print(f"{ident}: measured peak, mean and segments the same on {len(same)} of "
              f"{len(same) + len(other)} media playlists" + (f"; otherwise on {', '.join(other)}" if other else ""))
        print(f"  hlsreport issues: {len(ia[ident])} in A, {len(ib[ident])} in B, {len(both)} titles on both pages")
        for t in both:
            marks = []
            if t in cls:
                marks.append(f"class {ia[ident][t][0]} in A, {ib[ident][t][0]} in B")
            print(f"    both: {t}" + (f"  ({'; '.join(marks)})" if marks else ""))
            if t in under:
                print(f"        A: {ia[ident][t][1]}")
                print(f"        B: {ib[ident][t][1]}")
        for t in a_only:
            print(f"    A alone ({ia[ident][t][0]}): {t}  [{ia[ident][t][1]}]")
        for t in b_only:
            print(f"    B alone ({ib[ident][t][0]}): {t}  [{ib[ident][t][1]}]")
        print(f"  validator messages: {sum(ma[ident].values())} in A, {sum(mb[ident].values())} in B")
        for k in m_a:
            print(f"    A alone, {ma[ident][k]} x: level {k[0]}: {k[1]}")
        for k in m_b:
            print(f"    B alone, {mb[ident][k]} x: level {k[0]}: {k[1]}")
    if "--json" in args:
        with open(args[args.index("--json") + 1], "w", encoding="utf-8") as f:
            json.dump(doc, f, indent=1, sort_keys=True)
            f.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
