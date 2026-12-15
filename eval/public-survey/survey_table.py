#!/usr/bin/env python3
"""The survey's table: what the two checkers found over the manifests of one or more scans.

usage: python3 -I survey_table.py --scan <scan dir> [--scan <later pass> ...] --out <dir>

A manifest's line in a later scan replaces its line in an earlier one, so a
second pass with a longer time limit, a retry of a refused request, or a rerun
with a corrected checker counts in place of the first. Writes, in <out>:

  outcome.tsv      one line per manifest: id, kind, host, outcome, the scan
                   its line comes from, errors, warnings, how many of them
                   state a limit of the check, url
  categories.tsv   one line per manifest and category it has a finding of,
                   with the highest severity of those findings
  shortfalls.tsv   one line per variant or Representation whose declared bit
                   rate the check reports as an error: declared, measured,
                   and the excess as a fraction of the declared value
  survey.txt       the counts: manifests by kind and outcome; reports with at
                   least one error, and one error or warning; each category
                   with its manifests and its hosts, at error severity and in
                   all; the bit-rate shortfalls by size; the hosts; the errors
                   and warnings that fall in no category
  summary.json     the same counts for a program to read

An outcome is "report" (the checker wrote one), "not a master playlist" (an HLS
media playlist, which mirage_hlscheck does not take), "time limit", or
"unreachable" with what the request answered.

A category groups the findings that state one defect of the stream, by the
checkers' own titles; CATEGORIES below is the whole mapping. A finding counts
at the severity the checker gave it: "error" where the checker cites a
requirement of the specification, "warning" otherwise.

Findings that state a limit of the check are listed apart, are not counted as
defects of a stream, and do not make a report one "with an error or a warning":
a format the check does not know (also where it says the @codecs string of such
a format "does not parse": the detail then reads "The stream is unknown."), a
segment that could not be read, an index whose subsegments are not listed.

The excess of a bit-rate finding is (measured - declared) / declared, so that
"more than 10%" is the tolerance of Apple's authoring specification for VOD
("the measured peak bit rate MUST be within 10% of the BANDWIDTH attribute").
For HLS the measured value is the variant's peak segment bit rate as the report
has it; for DASH it is the bit rate the Representation's segments need with the
MPD's @minBufferTime (need_bps).

How much the count of reports with an error owes to that one rule and to a few
hosts is counted too ("what the count of reports with an error rests on"): the
reports whose every error is of the bit-rate category, and those of them whose
largest excess is no more than 10%; the reports that still hold an error when
the rule allows 10%, and when the rule is left out; the hosts with the most
reports with an error; and the reports for which no segment was read (no
playlist of an HLS report has a read, of a variant or of a rendition, and no
Representation of a DASH report a segment read), where the checks of sizes
and of the manifest alone ran.
"""
import collections, json, os, re, sys, urllib.parse

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
sys.dont_write_bytecode = True
import reports as report_files  # noqa: E402

# kind, category, severities that count, regexes on the finding's title
CATEGORIES = [
    ("hls", "BANDWIDTH below the measured peak", ("error",),
     [r"BANDWIDTH .* below the measured peak"]),
    ("hls", "target durations differ between playlists", ("error",),
     [r"EXT-X-TARGETDURATION differ"]),
    ("hls", "CODECS is not the media's", ("error", "warning"),
     [r"CODECS names another profile", r"CODECS level .* below the stream's",
      r"CODECS does not list", r"CODECS HE-AAC but the audio is AAC-LC",
      r"CODECS lists .* but no segment read holds it", r"CODECS .* but the init segment's"]),
    ("hls", "no CODECS", ("error", "warning"), [r"^no CODECS"]),
    ("hls", "RESOLUTION is not the video's", ("error", "warning"),
     [r"RESOLUTION .*, the video is"]),
    ("hls", "FRAME-RATE is not the video's", ("error", "warning"),
     [r"FRAME-RATE .*, the video is"]),
    ("hls", "AVERAGE-BANDWIDTH off the measured average", ("error", "warning"),
     [r"AVERAGE-BANDWIDTH .* off the measured average"]),
    ("hls", "a segment does not start on a key frame", ("error", "warning"),
     [r"segments read start with a"]),
    ("hls", "a segment's pictures do not span its EXTINF", ("error", "warning"),
     [r"pictures span .* off (its|their) EXTINF"]),
    ("dash", "@bandwidth below what the segments need", ("error",),
     [r"@bandwidth .* below the .* its segments need"]),
    ("dash", "@codecs is not the media's", ("error", "warning"),
     [r"@codecs names another profile", r"@codecs level .* below the stream's",
      r"@codecs HE-AAC but the audio is AAC-LC", r"@codecs .* does not parse"]),
    ("dash", "no @codecs", ("error", "warning"), [r"^no @codecs"]),
    ("dash", "@width, @height or @sar is not the video's", ("error", "warning"),
     [r"@width×@height .*, the video decodes at", r"@sar .*, the stream's is"]),
    ("dash", "@frameRate is not the video's", ("error", "warning"),
     [r"@frameRate .* but the video runs at"]),
    ("dash", "a segment longer than @maxSegmentDuration", ("error", "warning"),
     [r"segments up to .*, above @maxSegmentDuration"]),
    ("dash", "segments are not where or as long as the MPD says", ("error", "warning"),
     [r"segments last up to .* more or less than the MPD says",
      r"segments start up to .* off where", r"segments start up to .* from their @duration slot",
      r"SegmentTimeline S #\d+ has no valid @d", r"SegmentTemplate has neither"]),
    ("dash", "the segments end before the Period does", ("error", "warning"),
     [r"the segments end .* before the Period does"]),
    ("dash", "PQ video without a TransferCharacteristics descriptor", ("error",),
     [r"PQ video without a TransferCharacteristics descriptor"]),
    ("dash", "the Segment Index's SAP flags differ from the segments", ("error", "warning"),
     [r"Segment Index's SAP flags differ"]),
]
# findings that state a limit of the check, not a defect of the stream: by title, or by title and detail
LIMITS = [r"is not one this check knows", r"could not be read",
          r"points to further sidx boxes"]
LIMITS_WITH_DETAIL = [(r"@codecs .* does not parse", r"^The stream is unknown\.")]
BANDS = (0.01, 0.10, 0.25, 0.50)


def strip_title(t):
    t = re.sub(r"^[^\s:]+\.(m3u8|mpd|mp4|ts|m4s)[^:]*:\s*", "", t)
    return re.sub(r"^(Representation|AdaptationSet|Period)\s+\S+(\s+in\s+\S+\s+\S+)*:\s*", "", t)


def is_limit(title, detail):
    if any(re.search(x, title) for x in LIMITS):
        return True
    return any(re.search(t, title) and re.search(d, detail or "") for t, d in LIMITS_WITH_DETAIL)


def outcome_of(p):
    if p[5] == "1":
        return "report"
    if p[2] == "-1":
        return "time limit"
    last = p[6]
    if "not a master playlist" in last or "not a multivariant playlist" in last:   # the message before and after the rename
        return "not a master playlist"
    m = re.search(r"Server returned (\d\w\w)", last)
    if m:
        return f"unreachable: HTTP {m.group(1)}"
    if "timed out" in last:
        return "unreachable: timed out"
    return "unreachable: " + re.sub(r".*: ", "", last)[:40]


def shortfalls_of(kind, doc):
    """(name, track kind, declared, measured) of each variant or Representation with a bit-rate error."""
    out = []
    if kind == "hls":
        for v in doc.get("variants", []):
            chk = ((v.get("checks") or {}).get("BANDWIDTH") or {})
            d = (v.get("declared") or {}).get("bandwidth")
            pk = (v.get("measured") or {}).get("peak_bps")
            if chk.get("severity") == "error" and d and pk and pk > d:
                out.append((str(v.get("index")), "variant", d, pk))
    else:
        flagged = set()
        for f in doc.get("findings", []):
            if f.get("severity") == "error" and re.search(r"@bandwidth .* below the .* its segments need",
                                                           f.get("title", "")):
                m = re.match(r"^Representation\s+(\S+?)(\s+in\s+\S+\s+\S+)*:", f.get("title", ""))
                flagged.add((m.group(1), (m.group(2) or "").strip()) if m else (None, ""))
        for r in doc.get("representations", []):
            d = (r.get("declared") or {}).get("bandwidth")
            need = (r.get("measured") or {}).get("need_bps")
            if not d or not need or need <= d:
                continue
            # the check reports a shortfall of more than 1% of the need as an error (kPeakSlack)
            if (need - d) / need > 0.01:
                out.append((str(r.get("id")), r.get("kind") or "unknown", d, need))
    return out


def main():
    args = sys.argv[1:]
    scans = [args[i + 1] for i, a in enumerate(args) if a == "--scan"]
    out = args[args.index("--out") + 1]
    os.makedirs(out, exist_ok=True)
    rows = {}
    for d in scans:
        with open(os.path.join(d, "index.tsv"), encoding="utf-8") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 9:
                    rows[p[0]] = (p, d)

    outcome_rows, cat_rows, short_rows = [], [], []
    by_out = collections.Counter()
    reports = collections.Counter()
    with_error = collections.Counter()
    with_error_or_warning = collections.Counter()
    cat_ids = collections.defaultdict(set)        # (kind, name) -> manifests with a finding of it
    cat_err_ids = collections.defaultdict(set)    # ... at error severity
    cat_hosts = collections.defaultdict(set)
    cat_err_hosts = collections.defaultdict(set)
    err_cats_of = collections.defaultdict(set)    # manifest -> categories it has an error of
    hosts_all = collections.defaultdict(set)
    hosts_report = collections.defaultdict(set)
    hosts_error = collections.defaultdict(set)
    unmapped = collections.defaultdict(set)
    limits = collections.defaultdict(set)
    limit_errors = collections.Counter()
    worst_short = {}                              # manifest -> largest excess over the declared rate
    short_kinds = collections.defaultdict(set)    # manifest -> track kinds with a shortfall
    bitrate_cat = {"hls": "BANDWIDTH below the measured peak", "dash": "@bandwidth below what the segments need"}
    rate_errors, other_errors = collections.Counter(), collections.Counter()   # manifest -> error findings
    error_host = {}                               # manifest with an error -> host
    nothing_read = []                             # reports for which no segment was read
    for ident in sorted(rows):
        p, d = rows[ident]
        kind, url = p[1], p[8]
        host = urllib.parse.urlsplit(url).netloc
        oc = outcome_of(p)
        by_out[(kind, oc)] += 1
        hosts_all[kind].add(host)
        errors = warnings = limit_findings = 0
        if oc == "report":
            path = report_files.report_path(d, ident)
            try:
                doc = report_files.load(path) if path else {"findings": []}
            except (OSError, ValueError):
                doc = {"findings": []}
            reports[kind] += 1
            hosts_report[kind].add(host)
            found = {}
            for f in doc.get("findings", []):
                sev = f.get("severity")
                title = strip_title(f.get("title", ""))
                if sev == "error":
                    errors += 1
                elif sev == "warning":
                    warnings += 1
                if sev not in ("error", "warning"):
                    continue
                if is_limit(title, f.get("detail")):
                    limits[(kind, re.sub(r"[-+]?\d+(\.\d+)?", "<n>", title)[:90])].add(ident)
                    limit_findings += 1
                    limit_errors[kind] += 1 if sev == "error" else 0
                    continue
                hit = of_the_rate = False
                for ck, name, sevs, pats in CATEGORIES:
                    if ck == kind and sev in sevs and any(re.search(x, title) for x in pats):
                        if sev == "error" or name not in found:
                            found[name] = sev
                        hit = True
                        of_the_rate = of_the_rate or name == bitrate_cat[kind]
                if sev == "error":
                    (rate_errors if of_the_rate else other_errors)[ident] += 1
                if not hit:
                    unmapped[(kind, sev, re.sub(r"[-+]?\d+(\.\d+)?", "<n>", title)[:90])].add(ident)
            for name in sorted(found):
                cat_rows.append([ident, kind, host, name, found[name]])
                cat_ids[(kind, name)].add(ident)
                cat_hosts[(kind, name)].add(host)
                if found[name] == "error":
                    cat_err_ids[(kind, name)].add(ident)
                    cat_err_hosts[(kind, name)].add(host)
                    err_cats_of[ident].add(name)
            for name, track, declared, measured in shortfalls_of(kind, doc):
                excess = (measured - declared) / declared
                short_rows.append([ident, kind, host, name, track, str(declared), f"{measured:.0f}", f"{excess:.6f}"])
                worst_short[ident] = max(worst_short.get(ident, 0.0), excess)
                short_kinds[ident].add(track)
            if errors:
                with_error[kind] += 1
                hosts_error[kind].add(host)
                error_host[ident] = host
            if not (sum((x.get("measured") or {}).get("segments_read") or 0 for x in doc.get("representations", []))
                    + sum(len(x.get("reads") or []) for x in doc.get("playlists", []))):
                nothing_read.append(ident)
            if errors + warnings - limit_findings > 0:
                with_error_or_warning[kind] += 1
        outcome_rows.append([ident, kind, host, oc, os.path.basename(os.path.normpath(d)),
                             str(errors), str(warnings), str(limit_findings), url])

    kind_of = {r[0]: r[1] for r in outcome_rows}
    bands = {}
    for kind in ("hls", "dash"):
        ids = cat_err_ids[(kind, bitrate_cat[kind])]
        missing = sorted(i for i in ids if i not in worst_short)
        bands[kind] = {
            "manifests_with_the_error": len(ids),
            "manifests_without_a_listed_shortfall": missing,
            "largest_excess_over_declared_above": {f"{int(b * 100)}%": sum(1 for i in ids if worst_short.get(i, 0.0) > b)
                                                   for b in BANDS},
            "entries": sum(1 for r in short_rows if r[1] == kind),
            "entries_above": {f"{int(b * 100)}%": sum(1 for r in short_rows if r[1] == kind and float(r[7]) > b)
                              for b in BANDS},
        }
        if kind == "dash":
            audio_only = {i for i in ids if short_kinds.get(i) == {"audio"}}
            bands[kind]["manifests_where_only_audio_falls_short"] = len(audio_only)
            ex = sorted(float(r[7]) for r in short_rows if r[1] == kind and r[0] in audio_only)
            # the middle value of the excesses of those manifests' entries (the lower middle of an even count)
            bands[kind]["median_excess_where_only_audio_falls_short"] = ex[(len(ex) - 1) // 2] if ex else None
            bands[kind]["largest_excess_where_only_audio_falls_short"] = ex[-1] if ex else None
            bands[kind]["entries_by_track"] = dict(collections.Counter(
                r[4] for r in short_rows if r[1] == kind))
    solo = collections.Counter()
    for ident, names in err_cats_of.items():
        if len(names) == 1:
            solo[(kind_of[ident], next(iter(names)))] += 1
    rate_alone = sorted(i for i in error_host if rate_errors[i] and not other_errors[i])
    by_host = collections.Counter(error_host.values()).most_common()
    rests_on = {
        "reports_with_an_error": len(error_host),
        "the_bit_rate_is_their_only_error": len(rate_alone),
        "of_them_with_no_excess_above_10%": sum(1 for i in rate_alone if worst_short.get(i, 0.0) <= 0.10),
        "with_an_error_when_the_bit_rate_rule_allows_10%": sum(1 for i in error_host
                                                               if other_errors[i] or worst_short.get(i, 0.0) > 0.10),
        "with_an_error_without_the_bit_rate_rule": sum(1 for i in error_host if other_errors[i]),
        "hosts_by_reports_with_an_error": [{"host": h, "reports_with_an_error": n} for h, n in by_host],
        "reports_for_which_no_segment_was_read": {"all": len(nothing_read),
                                                  "hls": sum(1 for i in nothing_read if kind_of[i] == "hls"),
                                                  "dash": sum(1 for i in nothing_read if kind_of[i] == "dash")},
    }

    with open(os.path.join(out, "outcome.tsv"), "w", encoding="utf-8") as f:
        f.write("id\tkind\thost\toutcome\tscan\terrors\twarnings\tof_them_limits_of_the_check\turl\n")
        for r in outcome_rows:
            f.write("\t".join(r) + "\n")
    with open(os.path.join(out, "categories.tsv"), "w", encoding="utf-8") as f:
        f.write("id\tkind\thost\tcategory\tseverity\n")
        for r in cat_rows:
            f.write("\t".join(r) + "\n")
    with open(os.path.join(out, "shortfalls.tsv"), "w", encoding="utf-8") as f:
        f.write("id\tkind\thost\tvariant_or_representation\ttrack\tdeclared_bps\tmeasured_bps\texcess_over_declared\n")
        for r in short_rows:
            f.write("\t".join(r) + "\n")
    per_host = collections.Counter((r[1], r[2]) for r in outcome_rows if r[3] == "report")
    with open(os.path.join(out, "survey.txt"), "w", encoding="utf-8") as f:
        n = len(rows)
        f.write(f"manifests: {n} (hls {sum(1 for r in rows.values() if r[0][1] == 'hls')}, "
                f"dash {sum(1 for r in rows.values() if r[0][1] == 'dash')}); hosts: "
                f"{len(hosts_all['hls'] | hosts_all['dash'])} (hls {len(hosts_all['hls'])}, "
                f"dash {len(hosts_all['dash'])})\n\noutcome by kind:\n")
        for (kind, oc), c in sorted(by_out.items()):
            f.write(f"{c:5d}  {kind:4s} {oc}\n")
        f.write("\nreports, and reports with at least one error, with one error or warning "
                "(findings that state a limit of the check left out):\n")
        for kind in ("hls", "dash"):
            f.write(f"  {kind:4s} {reports[kind]:4d} reports on {len(hosts_report[kind])} hosts; "
                    f"with an error {with_error[kind]} (on {len(hosts_error[kind])} hosts); "
                    f"with an error or a warning {with_error_or_warning[kind]}\n")
        f.write(f"  all  {reports['hls'] + reports['dash']:4d} reports; with an error "
                f"{with_error['hls'] + with_error['dash']}\n")
        f.write("\ncategories: manifests with an error of it (hosts; manifests with no error of another category), "
                "manifests with a finding of it at any severity (hosts), kind, category\n")
        for kind, name, _, _ in CATEGORIES:
            f.write(f"{len(cat_err_ids[(kind, name)]):5d} ({len(cat_err_hosts[(kind, name)]):3d}; {solo[(kind, name)]:4d}) "
                    f"{len(cat_ids[(kind, name)]):5d} ({len(cat_hosts[(kind, name)]):3d})  {kind:4s} {name}\n")
        f.write("\nbit-rate errors by the largest excess of the measured rate over the declared one, per manifest:\n")
        for kind in ("hls", "dash"):
            b = bands[kind]
            f.write(f"  {kind:4s} {b['manifests_with_the_error']} manifests with the error; largest excess above "
                    + ", ".join(f"{k}: {v}" for k, v in b["largest_excess_over_declared_above"].items())
                    + f"; entries {b['entries']} (above "
                    + ", ".join(f"{k}: {v}" for k, v in b["entries_above"].items()) + ")"
                    + (f"; manifests where only audio falls short: {b['manifests_where_only_audio_falls_short']} "
                       f"(their entries' median excess {b['median_excess_where_only_audio_falls_short']:.4f}, largest "
                       f"{b['largest_excess_where_only_audio_falls_short']:.4f}); "
                       f"entries by track: {b['entries_by_track']}" if kind == "dash" else "")
                    + (f"; without a listed shortfall: {b['manifests_without_a_listed_shortfall']}"
                       if b["manifests_without_a_listed_shortfall"] else "") + "\n")
        f.write("\nwhat the count of reports with an error rests on:\n")
        f.write(f"  {rests_on['reports_with_an_error']} reports with an error; the bit rate is the only error of "
                f"{rests_on['the_bit_rate_is_their_only_error']}, and {rests_on['of_them_with_no_excess_above_10%']} of "
                f"those have no excess above 10%\n")
        f.write(f"  with an error when the bit-rate rule allows 10%: "
                f"{rests_on['with_an_error_when_the_bit_rate_rule_allows_10%']}; without the bit-rate rule: "
                f"{rests_on['with_an_error_without_the_bit_rate_rule']}\n")
        f.write("  hosts by their reports with an error: " + ", ".join(f"{h} {n}" for h, n in by_host) + "\n")
        f.write(f"  reports for which no segment was read: {len(nothing_read)} "
                f"(hls {rests_on['reports_for_which_no_segment_was_read']['hls']}, "
                f"dash {rests_on['reports_for_which_no_segment_was_read']['dash']})\n")
        f.write("\nthe bit-rate category of each kind, by host: manifests with it / reports\n")
        for kind in ("hls", "dash"):
            c = collections.Counter(r[2] for r in cat_rows if r[1] == kind and r[3] == bitrate_cat[kind])
            for host, k in c.most_common():
                f.write(f"  {kind:4s} {k:4d} / {per_host[(kind, host)]:4d}  {host}\n")
        f.write("\nfindings that state a limit of the check: manifests, kind, title\n")
        for (kind, title), ids in sorted(limits.items(), key=lambda kv: -len(kv[1])):
            f.write(f"{len(ids):5d}  {kind:4s} {title}\n")
        f.write("\nerrors and warnings in no category: manifests, kind, severity, title\n")
        for (kind, sev, title), ids in sorted(unmapped.items(), key=lambda kv: -len(kv[1])):
            f.write(f"{len(ids):5d}  {kind:4s} {sev:8s} {title}\n")

    summary = {
        "scans": [os.path.basename(os.path.normpath(d)) for d in scans],
        "manifests": {"all": len(rows),
                      "hls": sum(1 for r in rows.values() if r[0][1] == "hls"),
                      "dash": sum(1 for r in rows.values() if r[0][1] == "dash")},
        "hosts": {"all": len(hosts_all["hls"] | hosts_all["dash"]),
                  "hls": len(hosts_all["hls"]), "dash": len(hosts_all["dash"])},
        "outcomes": {kind: {oc: c for (k, oc), c in sorted(by_out.items()) if k == kind}
                     for kind in ("hls", "dash")},
        "reports": {"hls": reports["hls"], "dash": reports["dash"],
                    "all": reports["hls"] + reports["dash"]},
        "report_hosts": {"hls": len(hosts_report["hls"]), "dash": len(hosts_report["dash"]),
                         "all": len(hosts_report["hls"] | hosts_report["dash"])},
        "with_error": {"hls": with_error["hls"], "dash": with_error["dash"],
                       "all": with_error["hls"] + with_error["dash"]},
        "with_error_hosts": {"hls": len(hosts_error["hls"]), "dash": len(hosts_error["dash"]),
                             "all": len(hosts_error["hls"] | hosts_error["dash"])},
        "with_error_or_warning": {"hls": with_error_or_warning["hls"],
                                  "dash": with_error_or_warning["dash"],
                                  "all": with_error_or_warning["hls"] + with_error_or_warning["dash"]},
        "limit_findings_with_severity_error": {"hls": limit_errors["hls"], "dash": limit_errors["dash"]},
        "categories": [{"kind": kind, "category": name,
                        "manifests": len(cat_ids[(kind, name)]), "hosts": len(cat_hosts[(kind, name)]),
                        "manifests_with_an_error": len(cat_err_ids[(kind, name)]),
                        "hosts_with_an_error": len(cat_err_hosts[(kind, name)]),
                        "manifests_with_no_error_of_another_category": solo[(kind, name)]}
                       for kind, name, _, _ in CATEGORIES],
        "bit_rate_errors": bands,
        "what_the_count_of_reports_with_an_error_rests_on": rests_on,
        "category_by_host": {
            f"{kind}: {name}": [{"host": host, "manifests": k, "reports": per_host[(kind, host)]}
                                for host, k in collections.Counter(
                                    r[2] for r in cat_rows if r[1] == kind and r[3] == name).most_common()]
            for kind, name, _, _ in CATEGORIES},
        "limits_of_the_check": [{"kind": kind, "title": title, "manifests": len(ids)}
                                for (kind, title), ids in sorted(limits.items(), key=lambda kv: -len(kv[1]))],
        "errors_and_warnings_in_no_category": [
            {"kind": kind, "severity": sev, "title": title, "manifests": len(ids)}
            for (kind, sev, title), ids in sorted(unmapped.items(), key=lambda kv: -len(kv[1]))],
    }
    with open(os.path.join(out, "summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1, sort_keys=True)
        f.write("\n")
    print(open(os.path.join(out, "survey.txt"), encoding="utf-8").read())


if __name__ == "__main__":
    main()
