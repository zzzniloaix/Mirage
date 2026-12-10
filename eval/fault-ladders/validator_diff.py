#!/usr/bin/env python3
"""What Apple's tools say about each fault ladder that they do not say about the ladder without a fault.

usage: python3 -I validator_diff.py <list.tsv> <extract dir> [--json FILE]

<list.tsv> is the list msv.py ran (eval/public-survey/validator/msv.py: url <TAB> kind <TAB>
sources), with the ladders' master playlists, the ladder without a fault first; <extract dir> is
msv_extract.py's output for that run. A ladder's name is the directory of its master playlist.
For every other ladder it sets, against the first: the validator's messages (where, level, code,
comment and detail, with the count of each) and hlsreport's issues (class and title), and prints
those on one of the two alone; and, per variant, the peak and the mean the validator measured.
Python 3 standard library.
"""
import collections, json, sys


def rows(path):
    lines = open(path, encoding="utf-8").read().splitlines()
    head = lines[0].split("\t")
    return [dict(zip(head, l.split("\t"))) for l in lines[1:]]


def main():
    args = sys.argv[1:]
    if len(args) < 2 or "--help" in args:
        print(__doc__)
        return 2
    out = args[args.index("--json") + 1] if "--json" in args else None
    urls = [l.split("\t") for l in open(args[0], encoding="utf-8").read().splitlines() if l.strip()]
    names = {f"h{i + 1:03d}": u[0].rstrip("/").split("/")[-2] for i, u in enumerate(urls) if u[1] == "hls"}
    msgs, issues, peaks = (collections.defaultdict(collections.Counter), collections.defaultdict(set),
                           collections.defaultdict(dict))
    for m in rows(args[1] + "/messages.tsv"):
        msgs[names[m["id"]]][(m["where"].split()[0], m["level"], m["code"], m["comment"], m["detail"])] += 1
    for i in rows(args[1] + "/issues.tsv"):
        issues[names[i["id"]]].add((i["class"], i["title"]))
    for v in rows(args[1] + "/variants.tsv"):
        peaks[names[v["id"]]][v["url"]] = {"declared_peak": int(v["declared_peak"]), "measured_peak": int(v["measured_peak"]),
                                          "measured_mean": int(v["measured_mean"]),
                                          "segments": int(v["processed_segments"])}
    order = [names[k] for k in sorted(names)]
    first = order[0]
    doc = {"without_a_fault": first, "messages": sum(msgs[first].values()), "issues": len(issues[first]), "ladders": []}
    print(f"{first}: {sum(msgs[first].values())} messages of the validator ({len(msgs[first])} distinct), "
          f"{len(issues[first])} issues of hlsreport")
    for name in order[1:]:
        more = sorted(k for k in msgs[name] if msgs[name][k] != msgs[first].get(k, 0))
        fewer = sorted(k for k in msgs[first] if k not in msgs[name])
        i_more, i_fewer = sorted(issues[name] - issues[first]), sorted(issues[first] - issues[name])
        doc["ladders"].append({"ladder": name, "messages": sum(msgs[name].values()), "issues": len(issues[name]),
                               "messages_not_as_without_a_fault": [list(k) + [msgs[name][k]] for k in more],
                               "messages_without_a_fault_alone": [list(k) for k in fewer],
                               "issues_not_without_a_fault": [list(k) for k in i_more],
                               "issues_without_a_fault_alone": [list(k) for k in i_fewer]})
        print(f"{name}: {sum(msgs[name].values())} messages, {len(issues[name])} issues; messages that differ from "
              f"{first}'s: {len(more) + len(fewer)}; issues that differ: {len(i_more) + len(i_fewer)}")
        for k in more:
            print(f"    message {msgs[name][k]} x ({msgs[first].get(k, 0)} on {first}): {k}")
        for k in fewer:
            print(f"    message on {first} alone: {k}")
        for k in i_more:
            print(f"    issue: {k}")
        for k in i_fewer:
            print(f"    issue on {first} alone: {k}")
    print("measured by the validator, per variant: peak and mean in bits per second, segments read")
    for url in sorted(peaks[first]):
        print("  " + url + ": " + "; ".join(f"{n} {peaks[n][url]['measured_peak']} {peaks[n][url]['measured_mean']} "
                                             f"{peaks[n][url]['segments']}" for n in order))
    doc["variants"] = {n: peaks[n] for n in order}
    if out:
        with open(out, "w", encoding="utf-8") as f:
            json.dump(doc, f, indent=1, sort_keys=True)
            f.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
