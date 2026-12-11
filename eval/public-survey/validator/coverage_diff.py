#!/usr/bin/env python3
"""Sets how far Apple's validator got in two runs over the same manifests side by side.

usage: python3 -I coverage_diff.py <extract A> <extract B> [--limit 300] [--out DIR]

<extract A> and <extract B> are outputs of msv_extract.py for two runs of msv.py with the same
ids. The validator stops at its time limit and writes what it has, so what it says of a manifest
depends on how many segments it had read by then, and that depends on the connection of the day.
Per id that both runs have, one line of coverage.tsv:

  id, the playlist kind in A and in B, the seconds each run took, whether each ran to the limit
  (it took the limit less one second, or longer), the media playlists each data file names with
  a URL, the segments parsed and processed in them, the playlists processed to the last segment,
  whether the two processed alike (the same playlist URLs, each with the same two counts), and,
  of the playlists named alike, how many have the same measured peak and average in both.

A manifest that is itself a media playlist counts as one playlist, with the counts of its own
line in files.tsv. coverage.txt has the totals. Without --out both are printed.
Python 3 standard library.
"""
import collections, os, sys


def rows(path):
    lines = open(path, encoding="utf-8").read().splitlines()
    head = lines[0].split("\t")
    return [dict(zip(head, l.split("\t"))) for l in lines[1:]]


def num(x):
    try:
        return int(x)
    except (TypeError, ValueError):
        return None


def load(d):
    files = {r["id"]: r for r in rows(os.path.join(d, "files.tsv"))}
    lists = collections.defaultdict(dict)   # id -> url -> (parsed, processed, peak, mean)
    for r in rows(os.path.join(d, "variants.tsv")):
        if r["url"] not in ("", "None"):
            lists[r["id"]].setdefault(r["url"], (num(r["parsed_segments"]), num(r["processed_segments"]),
                                                 r["measured_peak"], r["measured_mean"]))
    for i, r in files.items():
        if r["playlist_kind"] == "media" and num(r["parsed_segments"]) is not None:
            lists[i][""] = (num(r["parsed_segments"]), num(r["processed_segments"]), "", "")
    return files, lists


def main():
    args = sys.argv[1:]
    if len(args) < 2 or "--help" in args:
        print(__doc__)
        return 2
    limit = float(args[args.index("--limit") + 1]) if "--limit" in args else 300.0
    out = args[args.index("--out") + 1] if "--out" in args else None
    fa, la = load(args[0])
    fb, lb = load(args[1])
    ids = sorted(set(fa) & set(fb))
    head = ["id", "kind_a", "kind_b", "seconds_a", "seconds_b", "at_limit_a", "at_limit_b",
            "playlists_a", "parsed_a", "processed_a", "complete_a",
            "playlists_b", "parsed_b", "processed_b", "complete_b",
            "processed_alike", "named_alike", "measured_the_same"]
    table, tot = [], collections.Counter()
    for i in ids:
        a, b = la.get(i, {}), lb.get(i, {})
        lim_a = float(fa[i]["seconds"]) >= limit - 1
        lim_b = float(fb[i]["seconds"]) >= limit - 1

        def counts(pl):
            return (len(pl), sum(v[0] or 0 for v in pl.values()), sum(v[1] or 0 for v in pl.values()),
                    sum(1 for v in pl.values() if v[0] and v[0] == v[1]))
        ca, cb = counts(a), counts(b)
        alike = bool(a) and set(a) == set(b) and all(a[u][:2] == b[u][:2] for u in a)
        named = sorted(set(a) & set(b))
        same = sum(1 for u in named if u and a[u] == b[u])
        table.append([i, fa[i]["playlist_kind"] or "-", fb[i]["playlist_kind"] or "-",
                      fa[i]["seconds"], fb[i]["seconds"], str(int(lim_a)), str(int(lim_b)),
                      *map(str, ca), *map(str, cb), str(int(alike)), str(len(named)), str(same)])
        tot["manifests"] += 1
        tot["at the limit in A"] += lim_a
        tot["at the limit in B"] += lim_b
        tot["at the limit in A alone"] += lim_a and not lim_b
        tot["at the limit in B alone"] += lim_b and not lim_a
        tot["complete playlists in A"] += ca[3]
        tot["complete playlists in B"] += cb[3]
        if a or b:
            tot["manifests with a playlist in either"] += 1
            tot["manifests processed alike"] += alike
        if alike:
            with_rates = [u for u in named if u]
            tot["playlists with rates in the manifests processed alike"] += len(with_rates)
            tot["of them measured the same"] += sum(1 for u in with_rates if a[u] == b[u])
        short_b = sorted(u for u in named if (a[u][1] or 0) > (b[u][1] or 0))
        short_a = sorted(u for u in named if (b[u][1] or 0) > (a[u][1] or 0))
        tot["manifests where B processed less of a playlist than A"] += bool(short_b)
        tot["manifests where A processed less of a playlist than B"] += bool(short_a)
    text = [f"A: {args[0]}", f"B: {args[1]}", f"limit: {limit:g} s", ""]
    for k in ("manifests", "at the limit in A", "at the limit in B", "at the limit in A alone",
              "at the limit in B alone", "complete playlists in A", "complete playlists in B",
              "manifests with a playlist in either", "manifests processed alike",
              "playlists with rates in the manifests processed alike", "of them measured the same",
              "manifests where B processed less of a playlist than A",
              "manifests where A processed less of a playlist than B"):
        text.append(f"{tot[k]:5d}  {k}")
    lines = ["\t".join(head)] + ["\t".join(r) for r in table]
    if out:
        os.makedirs(out, exist_ok=True)
        with open(os.path.join(out, "coverage.tsv"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
        with open(os.path.join(out, "coverage.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(text) + "\n")
    else:
        print("\n".join(lines))
        print()
    print("\n".join(text))
    return 0


if __name__ == "__main__":
    sys.exit(main())
