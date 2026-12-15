#!/usr/bin/env python3
"""Extracts what mediastreamvalidator and hlsreport said about each manifest of a run of msv.py.

usage: python3 -I msv_extract.py <msv dir> --out <dir>

Reads <id>.msv.json (the validator's data file) and <id>.hlsreport.html
(hlsreport's page) of each line of the run's index.tsv, and writes, in <out>:

  files.tsv      one line per manifest of the run: id, the validator's exit
                 status, seconds and whether it was stopped at the time limit,
                 whether a data file and a page were written, the data file's
                 layout (version 1: one playlist with its variants; the layout
                 for interstitials, data version 2.1, which lists validations
                 and is not read further), its playlist kind and URL, and for
                 a media playlist its fetch count and its parsed and processed
                 segment counts; a data file with the header alone is what the
                 validator writes for a URL it could not fetch
  messages.tsv   one line per message of a data file: id, where (root, or
                 variant <n>), level (errorRequirementLevel), status code,
                 domain, comment, detail, and the data id of the variant a
                 root message names (errorReferenceDataID)
  variants.tsv   one line per variant of a data file: id, n, url, playlist
                 kind and type, declared peak (playlistMaxBitrate), measured
                 peak and mean, parsed and processed segment counts, whether
                 it is an I-frame playlist, its data id
  issues.tsv     one line per issue of an hlsreport page: id, class
                 (must or should), number, title
  issue_details.tsv  the same lines with what the page prints under the
                 title: which variants, and the values it found (the lines
                 up to the next issue or heading, joined with " | ")
  page_variants.tsv  one line per row of a page's "Variant Overview" table:
                 id, the number the page gives the variant (the "Variant #n"
                 of its issues; release 1.24.5 numbers the variants in the
                 data file's order, release 2.0.284 by rising bit rate), and
                 the table's resolution, frame rate, peak and average rate
                 in kb/s, and share of the playlist processed
  summary.txt    the counts: data files, pages, and each distinct message and
                 issue title with its number of manifests

The pages are read as text: the titles are the numbered lines after the
"Must Fix Issues" and "Should Fix Issues" headings. A line of variants.tsv
without a URL is a rendition that the validator supplies itself, which
release 2.0 lists in this data format.
"""
import collections, html, json, os, re, sys


def page_issues(path):
    s = open(path, encoding="utf-8", errors="replace").read()
    s = re.sub(r"<script.*?</script>|<style.*?</style>", "", s, flags=re.S)
    s = re.sub(r"<[^>]+>", "\n", s)
    lines = [html.unescape(l).strip() for l in s.split("\n")]
    lines = [l for l in lines if l]
    out, cls = [], None
    for l in lines:
        if l == "Must Fix Issues":
            cls = "must"
        elif l == "Should Fix Issues":
            cls = "should"
        elif l == "Report Information":
            break                       # the page's footer: versions and the time of the report
        else:
            m = re.match(r"^(\d+)\.\s+(.*)$", l)
            if m and cls:
                out.append((cls, int(m.group(1)), m.group(2), []))
            elif out and cls and not l.startswith("Additional requirements"):
                out[-1][3].append(l)
    return out


def page_variants(path):
    """The rows of the page's Variant Overview table, as dictionaries by column heading."""
    s = open(path, encoding="utf-8", errors="replace").read()
    s = re.sub(r"<script.*?</script>|<style.*?</style>", "", s, flags=re.S)
    m = re.search(r"<h3[^>]*>\s*Variant Overview\s*</h3>", s)
    if not m:
        return []
    nxt = re.search(r"<h[23][^>]*>", s[m.end():])
    t = re.search(r"<table.*?</table>", s[m.end(): m.end() + nxt.start()] if nxt else s[m.end():], flags=re.S)
    if not t:
        return []
    rows = [[re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", " ", c))).strip()
             for c in re.findall(r"<t[hd][^>]*>(.*?)</t[hd]>", row, flags=re.S)]
            for row in re.findall(r"<tr[^>]*>(.*?)</tr>", t.group(0), flags=re.S)]
    rows = [r for r in rows if r]
    if not rows or "#" not in rows[0]:
        return []
    return [dict(zip(rows[0], r)) for r in rows[1:] if len(r) == len(rows[0])]


def main():
    d = sys.argv[1]
    out = sys.argv[sys.argv.index("--out") + 1]
    os.makedirs(out, exist_ok=True)
    rows = []
    with open(os.path.join(d, "index.tsv"), encoding="utf-8") as f:
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) >= 9:
                rows.append(p)
    msgs, variants, issues, files, details, pvars = [], [], [], [], [], []
    n_json = n_page = 0
    by_msg = collections.defaultdict(set)
    by_issue = collections.defaultdict(set)
    kinds = collections.Counter()
    for p in rows:
        ident = p[0]
        js = os.path.join(d, ident + ".msv.json")
        frow = [ident, p[1], p[2], p[3], "0", "0", "", "", "", "", "", "", ""]
        files.append(frow)
        if os.path.exists(js) and os.path.getsize(js) > 0:
            try:
                doc = json.load(open(js, encoding="utf-8"))
            except ValueError:
                doc = None
            if doc is not None:
                n_json += 1
                kinds[doc.get("playlistKind")] += 1
                frow[4] = "1"
                frow[6] = "interstitials" if "validations" in doc else "1"
                frow[7] = "" if doc.get("playlistKind") is None else str(doc.get("playlistKind"))
                frow[8] = str(doc.get("url", ""))
                for k, key in ((9, "fetchCount"), (10, "parsedSegmentsCount"), (11, "processedSegmentsCount")):
                    frow[k] = "" if doc.get(key) is None else str(doc.get(key))
                frow[12] = str(len(doc.get("variants", []) or []))
                for m in doc.get("messages", []):
                    msgs.append([ident, "root", str(m.get("errorRequirementLevel")),
                                 str(m.get("errorStatusCode", m.get("errorParserCode"))),
                                 str(m.get("errorDomain")), str(m.get("errorComment")),
                                 str(m.get("errorDetail", "")).replace("\n", " "),
                                 "" if m.get("errorReferenceDataID") is None else str(m.get("errorReferenceDataID"))])
                    by_msg[(m.get("errorRequirementLevel"), m.get("errorComment"))].add(ident)
                for n, v in enumerate(doc.get("variants", [])):
                    variants.append([ident, str(n), str(v.get("url")), str(v.get("playlistKind")),
                                     str(v.get("playlistType")), str(v.get("playlistMaxBitrate")),
                                     str(v.get("measuredMaxBitrate")), str(v.get("measuredMeanBitrate")),
                                     str(v.get("parsedSegmentsCount")),
                                     str(v.get("processedSegmentsCount")),
                                     str(v.get("iframeOnly")),
                                     "" if v.get("dataID") is None else str(v.get("dataID"))])
                    for m in v.get("messages", []):
                        msgs.append([ident, f"variant {n}", str(m.get("errorRequirementLevel")),
                                     str(m.get("errorStatusCode", m.get("errorParserCode"))),
                                     str(m.get("errorDomain")), str(m.get("errorComment")),
                                     str(m.get("errorDetail", "")).replace("\n", " "), ""])
                        by_msg[(m.get("errorRequirementLevel"), m.get("errorComment"))].add(ident)
        pg = os.path.join(d, ident + ".hlsreport.html")
        if os.path.exists(pg) and os.path.getsize(pg) > 0:
            n_page += 1
            frow[5] = "1"
            for cls, num, title, under in page_issues(pg):
                issues.append([ident, cls, str(num), title])
                details.append([ident, cls, str(num), title, " | ".join(under)])
                by_issue[(cls, title)].add(ident)
            for r in page_variants(pg):
                pvars.append([ident] + [r.get(k, "") for k in ("#", "Resolution", "Framerate", "Max Rate",
                                                                "Avg Rate", "% Proc.")])

    def write(name, head, lines):
        with open(os.path.join(out, name), "w", encoding="utf-8") as f:
            f.write("\t".join(head) + "\n")
            for l in lines:
                f.write("\t".join(x.replace("\t", " ") for x in l) + "\n")

    write("files.tsv", ["id", "exit", "seconds", "stopped_at_limit", "data_file", "page", "layout",
                        "playlist_kind", "url", "fetch_count", "parsed_segments", "processed_segments",
                        "variants"], files)
    write("messages.tsv", ["id", "where", "level", "code", "domain", "comment", "detail", "ref_data_id"], msgs)
    write("variants.tsv", ["id", "n", "url", "kind", "type", "declared_peak", "measured_peak",
                           "measured_mean", "parsed_segments", "processed_segments", "iframe_only",
                           "data_id"], variants)
    write("issues.tsv", ["id", "class", "number", "title"], issues)
    write("issue_details.tsv", ["id", "class", "number", "title", "under_the_title"], details)
    write("page_variants.tsv", ["id", "number", "resolution", "frame_rate", "max_rate_kbps", "avg_rate_kbps",
                                "processed"], pvars)
    with open(os.path.join(out, "summary.txt"), "w", encoding="utf-8") as f:
        f.write(f"lines in the index: {len(rows)}\n")
        f.write(f"data files read: {n_json} ({dict(kinds)})\n")
        f.write(f"hlsreport pages read: {n_page}\n\n")
        f.write("mediastreamvalidator messages: manifests, level, comment\n")
        for (lvl, com), ids in sorted(by_msg.items(), key=lambda kv: (-len(kv[1]), str(kv[0]))):
            f.write(f"{len(ids):4d}  {lvl}  {com}\n")
        f.write("\nhlsreport issues: manifests, class, title\n")
        for (cls, title), ids in sorted(by_issue.items(), key=lambda kv: (-len(kv[1]), str(kv[0]))):
            f.write(f"{len(ids):4d}  {cls:6s}  {title}\n")
    print(open(os.path.join(out, "summary.txt"), encoding="utf-8").read())


if __name__ == "__main__":
    main()
