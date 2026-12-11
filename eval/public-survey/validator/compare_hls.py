#!/usr/bin/env python3
"""Sets mirage_hlscheck's findings beside mediastreamvalidator's and hlsreport's, manifest by manifest.

usage: python3 -I compare_hls.py --scan <scan dir> [--scan <second pass dir> ...]
                                 --extract <dir of msv_extract.py> --out <dir>

--scan: directories of scan.py; a manifest's line in a later one replaces its
line in an earlier one. --extract: what msv_extract.py wrote from a run of
msv.py (files.tsv, variants.tsv, messages.tsv, issues.tsv); the validator's
data files and hlsreport's pages themselves are not read here. Writes, in <out>:

  coverage.txt     how many HLS manifests each tool reported on, and why not
  rates.tsv        one line per variant both tools measured: the declared peak,
                   each tool's measured peak and average, and their differences
  categories.tsv   one line per manifest and category: whether Mirage has a
                   finding of it, whether Apple's tools have one
  table.txt        per category, over the manifests both tools reported on:
                   manifests with a finding from both, from Mirage only, from
                   Apple's tools only; then the messages of Apple's tools and
                   the findings of Mirage that fall in no category
  rates.txt        how closely the measured rates agree
  peak_messages.tsv  one line per message of the validator that prints a
                   measured peak for a variant (it prints one where the peak is
                   outside its tolerance of BANDWIDTH, for the variant alone
                   or combined with a named audio rendition), beside the peak
                   mirage_hlscheck has for that variant; I-frame variants,
                   which mirage_hlscheck does not read, are left out
  summary.json     the counts of coverage.txt, rates.txt, table.txt and
                   one_sided.txt for a program to read
  one_sided.txt    for the two categories where Apple's tools alone report most
                   often on a declared value, what their messages say: a
                   RESOLUTION that differs by one or two pixels, one on an
                   I-frame playlist, a playlist with video and no RESOLUTION;
                   a target duration that differs through an I-frame playlist

A category pairs a finding of mirage_hlscheck with the message of
mediastreamvalidator (its data file) or the issue of hlsreport (its page)
that states the same defect; CATEGORIES below is the whole mapping, by the
tools' own words. For the peak bit rate the direction is read from the
validator's detail (measured above declared), since mirage_hlscheck reports a
declared peak below the measured one as an error and one above it as a note.

The mapping holds the words of two releases of Apple's tools, 1.24.5 and
2.0.284 (the latter run with --compatible-output=full, so that hlsreport reads
its data file): release 2.0.284 words several messages anew, splits some by
direction or by where the media was found, checks CODECS and FRAME-RATE
against the media in rule sets of their own, and appends a rule number in
brackets to a title of hlsreport, which is left out here.
"""
import collections, json, os, re, sys, urllib.parse

HERE = os.path.dirname(os.path.realpath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]   # reports.py is beside this script or one directory up
sys.dont_write_bytecode = True
import reports  # noqa: E402

# release 1.24.5's message on a RESOLUTION that is not the video's, and release 2.0.284's two
RESOLUTION_COMMENTS = ["Playlist video resolution doesn't match parsed video resolution",
                       "Variant declared video resolution doesn't match resolution found in variant playlist track",
                       "Variant declared video resolution doesn't match resolution found in rendition playlist track"]
# release 2.0.284's messages on a CODECS attribute against the media (its rule set 35001): a codec
# of the media that is not declared, a declared codec whose attributes are not the media's, a
# declared codec that no playlist holds; each for any codec, for video and for audio, and the
# first two for a variant's own playlist and for a rendition's
CODECS_COMMENTS_2 = (
    [f"Variant CODECS attribute does not declare {c}codec found in {w}playlist track"
     for c in ("", "video ", "audio ") for w in ("", "rendition ")]
    + [f"Variant CODECS attribute declares {c}codec with attributes that don't match codec attributes found in {w}playlist track"
       for c in ("", "video ", "audio ") for w in ("", "rendition ")]
    + [f"Variant CODECS attribute declares {c}codec that was not found in any associated playlist track"
       for c in ("", "video ", "audio ")])

# category: (regexes on mirage_hlscheck's finding titles, with the severities that count;
#            comments of mediastreamvalidator; titles of hlsreport)
CATEGORIES = [
    ("peak bit rate above BANDWIDTH",
     [(r"BANDWIDTH .* below the measured peak", ("error",))],
     ["Measured peak bitrate compared to multivariant playlist declared value exceeds error tolerance",
      "Measured peak bitrate is too far above the multivariant playlist declared value",
      "Measured peak bitrate is too far below the multivariant playlist declared value"],
     []),
    ("average bit rate off AVERAGE-BANDWIDTH",
     [(r"AVERAGE-BANDWIDTH .* off the measured average", ("error", "warning"))],
     ["Measured average bitrate compared to multivariant playlist declared value exceeds error tolerance",
      "Measured average bitrate is too far above the multivariant playlist declared value",
      "Measured average bitrate is too far below the multivariant playlist declared value"],
     []),
    ("target durations differ between playlists",
     [(r"EXT-X-TARGETDURATION differ", ("error",))],
     ["Different target durations detected"], []),
    ("RESOLUTION is not the video's",
     [(r"RESOLUTION .*, the video is", ("error", "warning"))],
     RESOLUTION_COMMENTS, []),
    ("CODECS is not the media's formats",
     [(r"CODECS level .* below the stream's", ("error", "warning")),
      (r"CODECS names another profile", ("error", "warning")),
      (r"CODECS does not list", ("error", "warning")),
      (r"CODECS HE-AAC but the audio is AAC-LC", ("error", "warning")),
      (r"CODECS lists .* but no segment read holds it", ("error", "warning"))],
     ["Playlist video level doesn't match video content level",
      "Playlist video profile doesn't match video content profile"] + CODECS_COMMENTS_2,
     ["The CODECS attribute MUST include every media format present"]),
    ("no CODECS",
     [(r"no CODECS", ("error", "warning"))],
     [], ["Your EXT-X-STREAM-INF and EXT-X-I-FRAME-STREAM-INF tags MUST always provide CODECS attribute"]),
    ("no FRAME-RATE",
     [(r"no FRAME-RATE", ("error", "warning", "info"))],
     [], ["Each EXT-X-STREAM-INF tag MUST have a FRAME-RATE attribute"]),
    ("FRAME-RATE is not the video's",
     [(r"FRAME-RATE .*, the video is", ("error", "warning"))],
     ["Detected variant segment video frame rate exceeds variant declared frame rate",
      "Detected rendition segment video frame rate exceeds variant declared frame rate"], []),
    ("a segment does not start on a key frame",
     [(r"segments read start with a (P/B picture|picture without the keyframe flag)",
       ("error", "warning"))],
     [], ["Video segments MUST start with an IDR frame"]),
    ("a segment's duration is not its EXTINF",
     [(r"pictures span .* off (its|their) EXTINF", ("error", "warning"))],
     [], ["(Segment) Playlist vs segment duration mismatch"]),
    ("segment boundaries differ between variants",
     [], [],
     ["All video variants and renditions MUST have segment boundaries at the same points in time",
      "All video variants and renditions SHOULD have segment boundaries at the same points in time"]),
    ("content duration differs between discontinuities",
     [], ["Different content duration detected between discontinuities"], []),
]


def tsv_rows(path):
    with open(path, encoding="utf-8") as f:
        head = f.readline().rstrip("\n").split("\t")
        return [dict(zip(head, l.rstrip("\n").split("\t"))) for l in f]


def num_or_none(x):
    if x in ("", "None", None):
        return None
    try:
        return int(x)
    except ValueError:
        return float(x)


def load_extract(d):
    """Per manifest, the validator's data file as far as the extract holds it, and hlsreport's issues.

    The documents have the data file's own keys, so that the comparison reads them as it read the
    files: playlistKind, url, fetchCount, processedSegmentsCount, variants (url, iframeOnly, dataID,
    the rates and counts, messages) and messages (errorComment, errorDetail, errorReferenceDataID).
    """
    docs, issues = {}, collections.defaultdict(list)
    for r in tsv_rows(os.path.join(d, "files.tsv")):
        if r["data_file"] != "1":
            docs[r["id"]] = None
            continue
        doc = {"variants": [], "messages": []}
        if r["layout"] == "interstitials":
            doc["validations"] = True
        if r["playlist_kind"]:
            doc["playlistKind"] = r["playlist_kind"]
        if r["url"]:
            doc["url"] = r["url"]
        for key, col in (("fetchCount", "fetch_count"), ("parsedSegmentsCount", "parsed_segments"),
                         ("processedSegmentsCount", "processed_segments")):
            if r[col] != "":
                doc[key] = num_or_none(r[col])
        docs[r["id"]] = doc
    for r in tsv_rows(os.path.join(d, "variants.tsv")):
        doc = docs.get(r["id"])
        if doc is None:
            continue
        doc["variants"].append({
            "url": r["url"], "playlistKind": r["kind"],
            "playlistType": None if r["type"] == "None" else r["type"],
            "playlistMaxBitrate": num_or_none(r["declared_peak"]),
            "measuredMaxBitrate": num_or_none(r["measured_peak"]),
            "measuredMeanBitrate": num_or_none(r["measured_mean"]),
            "parsedSegmentsCount": num_or_none(r["parsed_segments"]),
            "processedSegmentsCount": num_or_none(r["processed_segments"]),
            "iframeOnly": r["iframe_only"] == "True",
            "dataID": num_or_none(r["data_id"]), "messages": []})
    for r in tsv_rows(os.path.join(d, "messages.tsv")):
        doc = docs.get(r["id"])
        if doc is None:
            continue
        m = {"errorComment": r["comment"], "errorDetail": r["detail"],
             "errorRequirementLevel": num_or_none(r["level"])}
        if r.get("ref_data_id"):
            m["errorReferenceDataID"] = num_or_none(r["ref_data_id"])
        if r["where"] == "root":
            doc["messages"].append(m)
        else:
            doc["variants"][int(r["where"].split()[1])]["messages"].append(m)
    for r in tsv_rows(os.path.join(d, "issues.tsv")):
        issues[r["id"]].append((r["class"], re.sub(r"\s*\[#-?\d+\]$", "", r["title"])))
    return docs, issues


def strip_title(t):
    """A finding's title without the playlist it names."""
    return re.sub(r"^[^\s:]+\.m3u8[^:]*:\s*", "", t)


def main():
    args = sys.argv[1:]
    scans = [args[i + 1] for i, a in enumerate(args) if a == "--scan"]
    extract = args[args.index("--extract") + 1]
    out = args[args.index("--out") + 1]
    os.makedirs(out, exist_ok=True)

    mirage = {}   # id -> (exit, last line, url, report path or None)
    for d in scans:
        with open(os.path.join(d, "index.tsv"), encoding="utf-8") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 9 and p[1] == "hls":
                    js = reports.report_path(d, p[0])
                    mirage[p[0]] = (p[2], p[6], p[8], js if p[5] == "1" else None)
    apple, apple_issues = load_extract(extract)   # id -> the data file's document or None; id -> issues

    ids = sorted(set(mirage) | set(apple))
    cover = collections.Counter()
    both = []
    docs = {}
    for i in ids:
        m_ok = i in mirage and mirage[i][3] is not None
        a_doc = apple.get(i)
        a_kind = a_doc.get("playlistKind") if a_doc else None
        a_ok = a_doc is not None and a_kind == "multivariant" and len(a_doc.get("variants", [])) > 0
        if not a_doc:
            a_what = "no validator data file"
        elif a_kind == "multivariant":
            a_what = "validator data file, multivariant" + ("" if a_ok else ", no variant")
        elif a_kind == "media":
            # For a URL it could not fetch the validator writes the header alone.
            if a_doc.get("processedSegmentsCount"):
                a_what = "validator data file, media playlist, segments processed"
            elif "fetchCount" in a_doc:
                a_what = "validator data file, media playlist, fetched, no segment processed"
            else:
                a_what = "validator data file, the header alone (nothing fetched)"
        elif a_kind == "unknown":
            # Release 2.0.284 on a URL it could not fetch: the kind is unknown and one message
            # gives the reason (an HTTP status, a certificate).
            a_what = "validator data file, kind unknown (the playlist was not fetched)"
        elif "validations" in a_doc:
            # A stream with interstitials: data version 2.1, one validation per stream; not read here.
            a_what = "validator data file in the layout for interstitials (not read by this script)"
        else:
            a_what = f"validator data file, {a_kind}"
        cover[("mirage report" if m_ok else "no mirage report", a_what)] += 1
        if m_ok and a_ok:
            both.append(i)
            docs[i] = (reports.load(mirage[i][3]), a_doc)
    with open(os.path.join(out, "coverage.txt"), "w", encoding="utf-8") as f:
        f.write(f"HLS manifests: {len(ids)} (in a scan: {len(mirage)}, in the validator's run: {len(apple)})\n")
        for k, n in sorted(cover.items()):
            f.write(f"{n:4d}  {k[0]}; {k[1]}\n")
        f.write(f"reported on by both (a mirage report, and a multivariant data file with variants): {len(both)}\n")
        why = collections.Counter()
        for i in ids:
            if i in mirage and mirage[i][3] is None:
                why[re.sub(r"\d+", "<n>", mirage[i][1])[:110] if mirage[i][0] != "-1" else "time limit"] += 1
        f.write("\nno mirage report, by the log's last line:\n")
        for k, n in why.most_common():
            f.write(f"{n:4d}  {k}\n")
    summary = {
        "hls_manifests": len(ids),
        "coverage": [{"mirage": k[0], "validator": k[1], "manifests": n} for k, n in sorted(cover.items())],
        "mirage_reports": sum(n for k, n in cover.items() if k[0] == "mirage report"),
        "reported_on_by_both": len(both),
        "no_mirage_report": [{"last_line": k, "manifests": n} for k, n in why.most_common()],
    }

    # the measured rates, variant by variant
    rate_rows = []
    for i in both:
        m, a = docs[i]
        root = a.get("url") or mirage[i][2]
        by_url = {}
        for v in a.get("variants", []):
            if v.get("iframeOnly"):
                continue
            by_url.setdefault(urllib.parse.urljoin(root, v.get("url", "")), v)
        for v in m.get("variants", []):
            av = by_url.get(v.get("uri"))
            if not av:
                continue
            me = v.get("measured") or {}
            if not me.get("peak_bps") or not av.get("measuredMaxBitrate"):
                continue
            complete = (av.get("processedSegmentsCount") == av.get("parsedSegmentsCount")
                        and av.get("processedSegmentsCount", 0) > 0)
            rate_rows.append([i, str(v.get("index")), v["uri"], str(v["declared"].get("bandwidth")),
                              str(av.get("playlistMaxBitrate")), str(me.get("peak_bps")),
                              str(av.get("measuredMaxBitrate")), str(me.get("average_bps")),
                              str(av.get("measuredMeanBitrate")),
                              "1" if me.get("rates_complete") else "0", "1" if complete else "0",
                              str(av.get("playlistType")),
                              "1" if v["declared"].get("audio") else "0"])
    # each video playlist's average bit rate: its bytes over its duration in mirage_hlscheck's
    # report, measuredMeanBitrate in the validator's data file. A variant's measured peak is
    # not the same quantity in the two where the variant has an audio group: the report
    # adds the audio rendition's peak (RFC 8216 section 4.3.4.2), the data file gives the
    # video playlist's alone.
    pl_rows = []
    for i in both:
        m, a = docs[i]
        root = a.get("url") or mirage[i][2]
        by_url = {}
        for v in a.get("variants", []):
            if not v.get("iframeOnly"):
                by_url.setdefault(urllib.parse.urljoin(root, v.get("url", "")), v)
        for p in m.get("playlists", []):
            av = by_url.get(p.get("uri"))
            if not av or not p.get("duration") or not av.get("measuredMeanBitrate"):
                continue
            if p.get("sized") != p.get("segments") or not p.get("segments"):
                continue
            if av.get("processedSegmentsCount") != av.get("parsedSegmentsCount"):
                continue
            if av.get("parsedSegmentsCount") != p.get("segments"):
                continue   # a playlist that grew between the two runs
            mine = p["bytes"] * 8 / p["duration"]
            pl_rows.append([i, p["uri"], f"{mine:.1f}", str(av["measuredMeanBitrate"]),
                            str(p["segments"])])
    with open(os.path.join(out, "playlist_averages.tsv"), "w", encoding="utf-8") as f:
        f.write("id\turi\taverage_mirage\taverage_validator\tsegments\n")
        for r in pl_rows:
            f.write("\t".join(r) + "\n")

    with open(os.path.join(out, "rates.tsv"), "w", encoding="utf-8") as f:
        f.write("\t".join(["id", "variant", "uri", "declared_mirage", "declared_validator",
                           "peak_mirage", "peak_validator", "average_mirage", "average_validator",
                           "mirage_sized_every_segment", "validator_processed_every_segment",
                           "playlist_type", "variant_has_audio_group"]) + "\n")
        for r in rate_rows:
            f.write("\t".join(r) + "\n")
    rate_stats = {}
    with open(os.path.join(out, "rates.txt"), "w", encoding="utf-8") as f:
        def stats(rows, what, a, b):
            diffs = []
            for r in rows:
                try:
                    x, y = float(r[a]), float(r[b])
                except ValueError:
                    continue
                if y > 0:
                    diffs.append(abs(x - y) / y)
            if not diffs:
                f.write(f"{what}: no variant\n")
                return
            diffs.sort()
            rate_stats[what] = {"n": len(diffs), "equal": sum(1 for d in diffs if d == 0),
                                "within_0.1_percent": sum(1 for d in diffs if d <= 0.001),
                                "within_1_percent": sum(1 for d in diffs if d <= 0.01),
                                "within_5_percent": sum(1 for d in diffs if d <= 0.05),
                                "median": diffs[len(diffs) // 2], "largest": diffs[-1]}
            f.write(f"{what}: {len(diffs)} variants; equal to the bit/s: "
                    f"{sum(1 for d in diffs if d == 0)}; within 0.1%: "
                    f"{sum(1 for d in diffs if d <= 0.001)}; within 1%: "
                    f"{sum(1 for d in diffs if d <= 0.01)}; within 5%: "
                    f"{sum(1 for d in diffs if d <= 0.05)}; median {diffs[len(diffs) // 2]:.6f}; "
                    f"largest {diffs[-1]:.6f}\n")
        f.write(f"variants both tools measured: {len(rate_rows)}, of {len(both)} manifests\n")
        full = [r for r in rate_rows if r[9] == "1" and r[10] == "1"]
        f.write(f"of them, with every segment sized by mirage_hlscheck and processed by the validator: {len(full)}\n")
        stats(pl_rows, "average of a video playlist, every segment in both, the same number "
                       "of segments", 2, 3)
        for name, rows in (("all", rate_rows), ("every segment in both", full),
                           ("every segment in both, no audio group", [r for r in full if r[12] == "0"]),
                           ("every segment in both, with an audio group", [r for r in full if r[12] == "1"])):
            stats(rows, f"peak, {name}", 5, 6)
            stats(rows, f"average, {name}", 7, 8)

    # the validator's own printed peaks: a top-level message names its variant by data id and gives
    # "Measured: <kb/s>", for the variant's playlist alone or combined with an audio rendition
    msg_rows = []
    msg_skipped = collections.Counter()
    for i in both:
        m, a = docs[i]
        root = a.get("url") or mirage[i][2]
        by_id = {v.get("dataID"): v for v in a.get("variants", [])}
        for x in a.get("messages", []):
            if not str(x.get("errorComment", "")).startswith("Measured peak bitrate"):
                continue
            det = x.get("errorDetail") or ""
            mm = re.search(r"Measured: ([\d.]+) kb/s, Multivariant playlist: ([\d.]+) kb/s", det)
            av = by_id.get(x.get("errorReferenceDataID"))
            if not mm or not av:
                msg_skipped["no measured value or no variant named"] += 1
                continue
            if av.get("iframeOnly"):
                msg_skipped["an I-frame variant"] += 1
                continue
            uri = urllib.parse.urljoin(root, av.get("url", ""))
            meas, decl = float(mm.group(1)) * 1000.0, float(mm.group(2)) * 1000.0
            # the report's variant with this playlist and this BANDWIDTH (printed in kb/s to two decimals);
            # where no variant has the playlist's URI (a host that puts a token of the request into
            # its playlists' names), the one variant with that BANDWIDTH
            with_bw = [v for v in m.get("variants", [])
                       if abs((v["declared"].get("bandwidth") or -1) - decl) <= 5.1
                       and (v.get("measured") or {}).get("peak_bps")]
            cands = [v for v in with_bw if v.get("uri") == uri]
            matched_by = "playlist and BANDWIDTH"
            if not cands and len(with_bw) == 1 and not any(v.get("uri") == uri for v in m.get("variants", [])):
                cands = with_bw
                matched_by = "BANDWIDTH alone"
            if not cands:
                msg_skipped["no variant of the report with that playlist and BANDWIDTH"] += 1
                continue
            v = min(cands, key=lambda c: abs(c["measured"]["peak_bps"] - meas))
            complete = (av.get("processedSegmentsCount") == av.get("parsedSegmentsCount")
                        and bool(v["measured"].get("rates_complete")))
            msg_rows.append([i, str(v.get("index")), uri,
                             "combined" if "Combined rendition name" in det else "alone",
                             f"{decl:.0f}", f"{meas:.0f}", str(v["measured"]["peak_bps"]),
                             "1" if complete else "0", matched_by])
    with open(os.path.join(out, "peak_messages.tsv"), "w", encoding="utf-8") as f:
        f.write("id\tvariant\turi\tvalidator_measured\tdeclared\tpeak_validator\tpeak_mirage\tevery_segment_in_both\t"
                "matched_by\n")
        for r in msg_rows:
            f.write("\t".join(r) + "\n")
    with open(os.path.join(out, "rates.txt"), "a", encoding="utf-8") as f:
        f.write(f"\nthe validator's printed peaks (kb/s to two decimals) against the report's: {len(msg_rows)} messages, "
                f"{sum(1 for r in msg_rows if r[8] == 'BANDWIDTH alone')} of them matched by BANDWIDTH alone; "
                f"left out: {dict(msg_skipped)}\n")
        for kind in ("combined", "alone"):
            diffs = sorted(abs(float(r[6]) - float(r[5])) / float(r[5]) for r in msg_rows if r[3] == kind)
            what = ("a variant combined with an audio rendition" if kind == "combined" else "a variant's playlist alone")
            if diffs:
                rate_stats[f"printed peak, {what}"] = {
                    "n": len(diffs), "within_0.1_percent": sum(1 for d in diffs if d <= 0.001),
                    "within_1_percent": sum(1 for d in diffs if d <= 0.01), "largest": diffs[-1]}
                f.write(f"  {what}: {len(diffs)}; within 0.1%: {sum(1 for d in diffs if d <= 0.001)}; "
                        f"within 1%: {sum(1 for d in diffs if d <= 0.01)}; largest {diffs[-1]:.6f}\n")
    summary["printed_peaks_left_out"] = dict(msg_skipped)

    # the categories
    cat_rows = []
    table = []
    m_unmapped = collections.defaultdict(set)
    a_unmapped = collections.defaultdict(set)
    for i in both:
        m, a = docs[i]
        m_find = [(f.get("severity"), strip_title(f.get("title", ""))) for f in m.get("findings", [])]
        a_msgs = []   # (comment, detail)
        for x in a.get("messages", []):
            a_msgs.append((x.get("errorComment"), x.get("errorDetail") or ""))
        for v in a.get("variants", []):
            for x in v.get("messages", []):
                a_msgs.append((x.get("errorComment"), x.get("errorDetail") or ""))
        a_issues = apple_issues.get(i, [])
        used_m, used_a, used_i = set(), set(), set()
        for name, m_pats, a_comments, a_titles in CATEGORIES:
            has_m = False
            for k, (sev, title) in enumerate(m_find):
                for pat, sevs in m_pats:
                    if sev in sevs and re.search(pat, title):
                        has_m = True
                        used_m.add(k)
            has_a = False
            for k, (com, det) in enumerate(a_msgs):
                if com in a_comments:
                    used_a.add(k)
                    if name.startswith("peak bit rate"):
                        mm = re.search(r"Measured: ([\d.]+) kb/s, Multivariant playlist: ([\d.]+) kb/s", det)
                        if (mm and float(mm.group(1)) <= float(mm.group(2))) or " too far below " in com:
                            continue   # declared above measured: the other direction
                    has_a = True
            for k, (cls, title) in enumerate(a_issues):
                if title in a_titles:
                    has_a = True
                    used_i.add(k)
            cat_rows.append([i, name, "1" if has_m else "0", "1" if has_a else "0"])
        for k, (sev, title) in enumerate(m_find):
            if k not in used_m and sev in ("error", "warning"):
                m_unmapped[(sev, re.sub(r"[-+]?\d+(\.\d+)?", "<n>", title)[:100])].add(i)
        for k, (com, det) in enumerate(a_msgs):
            if k not in used_a:
                a_unmapped[("validator", str(com))].add(i)
        for k, (cls, title) in enumerate(a_issues):
            if k not in used_i:
                a_unmapped[(f"hlsreport {cls}", title)].add(i)
    with open(os.path.join(out, "categories.tsv"), "w", encoding="utf-8") as f:
        f.write("id\tcategory\tmirage\tapple\n")
        for r in cat_rows:
            f.write("\t".join(r) + "\n")
    with open(os.path.join(out, "table.txt"), "w", encoding="utf-8") as f:
        f.write(f"manifests both tools reported on: {len(both)}\n\n")
        f.write(f"{'category':52s} {'both':>5s} {'mirage only':>12s} {'apple only':>11s}\n")
        summary["categories"] = []
        for name, *_ in CATEGORIES:
            rows = [r for r in cat_rows if r[1] == name]
            b = sum(1 for r in rows if r[2] == "1" and r[3] == "1")
            mo = sum(1 for r in rows if r[2] == "1" and r[3] == "0")
            ao = sum(1 for r in rows if r[2] == "0" and r[3] == "1")
            f.write(f"{name:52s} {b:5d} {mo:12d} {ao:11d}\n")
            summary["categories"].append({"category": name, "both": b, "mirage_only": mo, "apple_only": ao})
        f.write("\nmirage_hlscheck errors and warnings in no category: manifests, severity, title\n")
        for (sev, title), s in sorted(m_unmapped.items(), key=lambda kv: -len(kv[1])):
            f.write(f"{len(s):4d}  {sev:8s} {title}\n")
        f.write("\nmessages and issues of Apple's tools in no category: manifests, tool, text\n")
        for (tool, text), s in sorted(a_unmapped.items(), key=lambda kv: -len(kv[1])):
            f.write(f"{len(s):4d}  {tool:16s} {text[:150]}\n")
    # what Apple's messages say where mirage_hlscheck has no finding of the category
    def apple_messages(i):
        a = docs[i][1]
        out = [("", False, x) for x in a.get("messages", [])]
        for v in a.get("variants", []):
            out += [(v.get("url", ""), bool(v.get("iframeOnly")), x) for x in v.get("messages", [])]
        return out

    res = collections.Counter()
    tgt = collections.Counter()
    for r in cat_rows:
        if not (r[2] == "0" and r[3] == "1"):
            continue
        if r[1] == "RESOLUTION is not the video's":
            kinds = set()
            for url, iframe, x in apple_messages(r[0]):
                if x.get("errorComment") not in RESOLUTION_COMMENTS:
                    continue
                det = x.get("errorDetail") or ""
                mm = re.search(r"Playlist: ([\d.]+) x ([\d.]+), Video: ([\d.]+) x ([\d.]+)", det)
                m2 = re.search(r"foundValue:([\d.]+) x ([\d.]+), declaredValue:([\d.]+) x ([\d.]+)", det)
                if mm:
                    pw, ph, vw, vh = (float(g) for g in mm.groups())
                elif m2:   # release 2.0.284: the video's size first, then the declared one
                    vw, vh, pw, ph = (float(g) for g in m2.groups())
                else:
                    kinds.add("no detail")
                    continue
                if iframe or "iframe" in url.lower():
                    kinds.add("on an I-frame playlist")
                elif pw == 0 and ph == 0:
                    kinds.add("no RESOLUTION on a playlist with video")
                elif abs(pw - vw) <= 2 and abs(ph - vh) <= 2:
                    kinds.add("one or two pixels")
                else:
                    kinds.add("more than two pixels")
            res[" and ".join(sorted(kinds)) or "an issue of hlsreport alone"] += 1
        elif r[1] == "target durations differ between playlists":
            kinds = set()
            for url, iframe, x in apple_messages(r[0]):
                if x.get("errorComment") != "Different target durations detected":
                    continue
                det = x.get("errorDetail") or ""
                kinds.add("through an I-frame playlist"
                          if iframe or "iframe" in url.lower() or "Target duration: 0" in det
                          else "between other playlists")
            tgt[" and ".join(sorted(kinds)) or "an issue of hlsreport alone"] += 1
    with open(os.path.join(out, "one_sided.txt"), "w", encoding="utf-8") as f:
        f.write("RESOLUTION, reported by Apple's tools alone: manifests, what the messages say\n")
        for k, n in res.most_common():
            f.write(f"{n:4d}  {k}\n")
        f.write("\ntarget durations, reported by Apple's tools alone: manifests, what the messages say\n")
        for k, n in tgt.most_common():
            f.write(f"{n:4d}  {k}\n")

    summary["variants_both_measured"] = len(rate_rows)
    summary["rates"] = rate_stats
    summary["apple_only"] = {
        "RESOLUTION is not the video's": dict(res.most_common()),
        "target durations differ between playlists": dict(tgt.most_common()),
    }
    with open(os.path.join(out, "summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1, sort_keys=True)
        f.write("\n")

    for name in ("coverage.txt", "rates.txt", "table.txt", "one_sided.txt"):
        print(f"--- {name}")
        print(open(os.path.join(out, name), encoding="utf-8").read())


if __name__ == "__main__":
    main()
