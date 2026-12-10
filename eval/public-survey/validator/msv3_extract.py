#!/usr/bin/env python3
"""Extracts what mediastreamvalidator 2.x said, in its own data format, about each manifest of a run of msv.py.

usage: python3 -I msv3_extract.py <msv dir> --out <dir>

From version 2.0 the validator writes data version 3.x unless it is given
--compatible-output: its messages keyed by error code, and the stream as a
tree of objects (multivariant playlist, pathway, variant, rendition group,
media playlist, discontinuity, segment). hlsreport does not read that format,
so a run of this kind has no pages (msv.py --no-report). This script reads
<id>.msv.json of each line of the run's index.tsv and writes, in <out>, tables
with the columns of msv_extract.py's and a few more at the end, so that what
reads those reads these:

  files.tsv     one line per manifest: id, exit, seconds, stopped at the
                limit, whether a data file was read, its data version and the
                validator's version, the root playlist's kind and URL, and
                the numbers of variants, media playlists and segments in the
                tree, and of segments marked as processed
  messages.tsv  one line per message: id, where (the kind of the object the
                message names, and its id: root /M01, playlist /M01/P03,
                segment /M01/P03/DC00/S12, ...), level (the subtype:
                Advisory, ShouldAuth, Should, MustAuth, Must, Critical,
                Failure), code, domain (empty), comment (the message), detail
                (the details as JSON with sorted keys, or empty), ref_data_id
                (the references, joined with a space), repetitions (as JSON,
                or empty)
  variants.tsv  one line per variant of the tree: id, n, the URL of its media
                playlist, kind and type, declared peak, measured peak and
                mean, parsed and processed segment counts, whether it is an
                I-frame playlist, the variant's object id, and the declared
                mean
  summary.txt   the counts: data files, and each distinct message (level,
                code, text) with its numbers of manifests and of messages

Python 3 standard library.
"""
import collections, json, os, re, sys

KINDS = (("PW", "pathway"), ("VA", "variant"), ("RG", "group"), ("RE", "rendition"),
         ("DC", "discontinuity"), ("M", "root"), ("P", "playlist"), ("S", "segment"))


def kind(oid):
    last = oid.rstrip("/").split("/")[-1]
    for prefix, name in KINDS:
        if re.fullmatch(re.escape(prefix) + r"\d+", last):
            return name
    return "object"


def walk(node, path):
    """Yields (object id, details) for every object of the tree under node."""
    if not isinstance(node, dict):
        return
    yield path, node.get("details") or {}
    for k, v in node.items():
        if k != "details":
            yield from walk(v, path + "/" + k)


def main():
    args = sys.argv[1:]
    if len(args) < 3 or "--out" not in args or "--help" in args:
        print(__doc__)
        return 2
    d = args[0]
    out = args[args.index("--out") + 1]
    os.makedirs(out, exist_ok=True)
    rows = []
    with open(os.path.join(d, "index.tsv"), encoding="utf-8") as f:
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) >= 9:
                rows.append(p)
    files, msgs, variants = [], [], []
    n_json = 0
    by_msg = collections.defaultdict(lambda: [set(), 0])
    for p in rows:
        ident = p[0]
        frow = [ident, p[1], p[2], p[3], "0", "", "", "", "", "", "", "", ""]
        files.append(frow)
        js = os.path.join(d, ident + ".msv.json")
        if not (os.path.exists(js) and os.path.getsize(js) > 0):
            continue
        try:
            doc = json.load(open(js, encoding="utf-8"))
        except ValueError:
            continue
        if "structure" not in doc or not isinstance(doc.get("messages"), dict):
            raise SystemExit(f"{js}: not data version 3.x (dataVersion {doc.get('dataVersion')}); "
                             "msv_extract.py reads the earlier format")
        n_json += 1
        objs = {}
        for root, node in doc["structure"].items():
            for oid, det in walk(node, "/" + root):
                objs[oid] = det
        roots = [o for o in objs if kind(o) == "root" and o.count("/") == 1]
        rdet = objs[roots[0]] if roots else {}
        segs = [o for o in objs if kind(o) == "segment"]
        vas = [o for o in objs if kind(o) == "variant"]
        frow[4] = "1"
        frow[5] = str(doc.get("dataVersion"))
        frow[6] = str(doc.get("validatorVersion"))
        frow[7] = str(rdet.get("playlistKind", ""))
        frow[8] = str(rdet.get("url", ""))
        frow[9] = str(len(vas))
        frow[10] = str(sum(1 for o in objs if kind(o) == "playlist"))
        frow[11] = str(len(segs))
        frow[12] = str(sum(1 for o in segs if objs[o].get("processed") is True))
        for code in sorted(doc["messages"], key=lambda c: (len(c), c)):
            for m in doc["messages"][code]:
                src = str(m.get("sourceID", ""))
                det = m.get("details")
                rep = m.get("repetitions")
                msgs.append([ident, f"{kind(src)} {src}", str(m.get("subtype")), str(m.get("errorCode", code)), "",
                             str(m.get("message")),
                             "" if det is None else json.dumps(det, sort_keys=True, ensure_ascii=False),
                             " ".join(str(r) for r in (m.get("references") or [])),
                             "" if rep is None else json.dumps(rep, sort_keys=True)])
                key = (str(m.get("subtype")), str(m.get("errorCode", code)), str(m.get("message")))
                by_msg[key][0].add(ident)
                by_msg[key][1] += 1
        for n, o in enumerate(sorted(vas)):
            v = objs[o]
            pl = objs.get(str(v.get("mediaPlaylistOID")), {})
            variants.append([ident, str(n), str(pl.get("url")), str(pl.get("playlistKind")),
                             str(pl.get("playlistType")), str(v.get("maxBitrate")),
                             str(pl.get("measuredMaxBitrate")), str(pl.get("measuredMeanBitrate")),
                             str(pl.get("parsedSegmentsCount")), str(pl.get("processedSegmentsCount")),
                             str(pl.get("iframeOnly")), o, str(v.get("meanBitrate"))])

    def write(name, head, lines):
        with open(os.path.join(out, name), "w", encoding="utf-8") as f:
            f.write("\t".join(head) + "\n")
            for l in lines:
                f.write("\t".join(x.replace("\t", " ").replace("\n", " ") for x in l) + "\n")

    write("files.tsv", ["id", "exit", "seconds", "stopped_at_limit", "data_file", "data_version",
                        "validator_version", "playlist_kind", "url", "variants", "playlists", "segments",
                        "processed_segments"], files)
    write("messages.tsv", ["id", "where", "level", "code", "domain", "comment", "detail", "ref_data_id",
                           "repetitions"], msgs)
    write("variants.tsv", ["id", "n", "url", "kind", "type", "declared_peak", "measured_peak",
                           "measured_mean", "parsed_segments", "processed_segments", "iframe_only",
                           "data_id", "declared_mean"], variants)
    with open(os.path.join(out, "summary.txt"), "w", encoding="utf-8") as f:
        f.write(f"lines in the index: {len(rows)}\n")
        f.write(f"data files read: {n_json}\n\n")
        f.write("mediastreamvalidator messages: manifests, messages, level, code, text\n")
        for (lvl, code, text), (ids, n) in sorted(by_msg.items(), key=lambda kv: (-len(kv[1][0]), kv[0])):
            f.write(f"{len(ids):4d} {n:5d}  {lvl}  {code}  {text}\n")
    print(open(os.path.join(out, "summary.txt"), encoding="utf-8").read())
    return 0


if __name__ == "__main__":
    sys.exit(main())
