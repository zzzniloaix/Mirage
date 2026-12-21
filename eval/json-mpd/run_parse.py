#!/usr/bin/env python3
"""The sizes and the parse times of the XML and the JSON form of the same MPDs
(DECISIONS.md D-141, its order of work; P-107): the harness mpd_parse_bench
(tests/mpd_parse_bench.cpp) over the well-formed test vectors of the one draft
Mirage reads, tag v0.9-cr, commit 3ea53ad of Dash-Industry-Forum/dash-json-schema.

usage: python3 -I eval/json-mpd/run_parse.py --harness <mpd_parse_bench> --out <run dir>
           (--cache <dir> | --clone <dir>) --kind pilot|definitive
           --machine "<what else was running>" [--allow-dirty]

  --harness  the built mpd_parse_bench (its build directory's CMakeCache.txt
             and build.ninja name the compiler and its flags)
  --out      the run directory to write: new or empty
  --cache, --clone   the specification's repository, fetched and verified as
             run_vectors.py does (its functions are used)
  --kind     what the run is, in the record: "pilot", a run that tries the
             method, or "definitive", a run for the result, made with nothing
             else running (P-107)
  --machine  the operator's statement, in plain words, of what else was
             running on the machine as far as they know; written to the
             record as given. The script cannot know it and does not list
             other programs.
  --allow-dirty  run although the repository's working tree is not clean; the
             record says so

What it does, in this order:
  1. verifies the clone, and that every .mpd under test-vectors/ has the
     SHA-256, the size and the well-formedness (xmllint --nonet --noout) that
     the committed record of run_vectors.py gives it (REFERENCE below);
  2. runs the harness once without timing over the well-formed vectors, for
     the sizes, the two JSON texts of each and the checks; compresses the XML
     and the two JSON texts of each vector with the system's gzip at its
     default level (gzip -n -c), for the compressed sizes;
  3. checks that the model dash::parse_mpd reads from the JSON MPD is the one
     it reads from the XML MPD, but for the vectors and the fields REFERENCE
     lists as differing (segment_alignment);
  4. notes the load averages and the power source, runs the harness once more
     with timing and nothing else beside it, and notes them again;
  5. writes the run directory: environment.txt, vectors.tsv (a row a vector:
     sizes, checks, times) and summary.json (totals, and the distribution of
     the JSON-to-XML ratios over the vectors, of all and by size class).
The JSON texts stay in a temporary directory, which is removed: no file of the
specification's repository, and none made from one, is written to the run
directory; a vector is named by its path and its SHA-256.

What the record is and is not: eval/json-mpd/README.md.

Standard library only. Run it isolated (-I), with the paths as arguments.
"""
import collections
import concurrent.futures
import csv
import datetime
import importlib.util
import json
import os
import re
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
# The record of run_vectors.py that this run's vectors and model checks are held against.
REFERENCE = os.path.join("eval", "json-mpd", "vectors-2026-12-22-954f311", "vectors.tsv")

# The repetition rule (tests/ParseBench.h), given to the harness in full so that the record's command states it.
RULE = collections.OrderedDict([("--batch-seconds", "5e-05"), ("--warmup", "3"), ("--min-batches", "30"),
                                ("--min-seconds", "0.1")])
# The clock dash::parse_mpd lists a dynamic MPD's segments at: fixed, 2026-12-22T00:00:00Z, so that every run lists
# the same ones.
NOW = "1797897600"

OPERATIONS = ("xml_tree", "json_tree", "xml_model", "json_model_convention", "json_model_table", "xml_to_json")
FORMS = ("xml", "json_indented", "json_compact", "xml_gzip", "json_indented_gzip", "json_compact_gzip")
BYTE_RATIOS = (("json_indented", "xml"), ("json_compact", "xml"), ("json_indented_gzip", "xml_gzip"),
               ("json_compact_gzip", "xml_gzip"))
TIME_RATIOS = (("json_tree", "xml_tree"), ("json_model_convention", "xml_model"), ("json_model_table", "xml_model"))
# By the size of the XML, in bytes: the lower bound included, the upper not.
SIZE_CLASSES = (("under_4KiB", 0, 4096), ("4KiB_to_64KiB", 4096, 65536), ("64KiB_to_1MiB", 65536, 1 << 20),
                ("1MiB_and_over", 1 << 20, None))


def load_run_vectors():
    """run_vectors.py, beside this file: with -I the directory of a script is not searched, so it is loaded by its path."""
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("run_vectors", os.path.join(HERE, "run_vectors.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


rv = load_run_vectors()


def size_class(xml_bytes):
    for name, low, high in SIZE_CLASSES:
        if xml_bytes >= low and (high is None or xml_bytes < high):
            return name
    raise ValueError(xml_bytes)


def five(values):
    """The minimum, the quartiles and the maximum; the quartiles by linear interpolation between the closest ranks."""
    v = sorted(values)
    q = [v[0]] * 3 if len(v) == 1 else statistics.quantiles(v, n=4, method="inclusive")
    return collections.OrderedDict([("min", round(v[0], 4)), ("q1", round(q[0], 4)), ("median", round(q[1], 4)),
                                    ("q3", round(q[2], 4)), ("max", round(v[-1], 4))])


def gzip_size(path):
    done = subprocess.run(["gzip", "-n", "-c", path], capture_output=True, timeout=600)
    if done.returncode != 0:
        raise SystemExit("gzip -n -c: %s" % done.stderr.decode("utf-8", "replace").strip())
    return len(done.stdout)


def harness_table(text, what):
    rows = list(csv.DictReader(text.splitlines(), delimiter="\t"))
    if not rows:
        raise SystemExit("the harness wrote no table (%s)" % what)
    return rows


def summarise(rows):
    """The totals and the distributions of `rows`, which are of all vectors or of one size class."""
    s = collections.OrderedDict()
    s["vectors"] = len(rows)
    total = collections.OrderedDict((f, sum(r[f + "_bytes"] for r in rows)) for f in FORMS)
    s["bytes_total"] = total
    s["bytes_ratio_of_totals"] = collections.OrderedDict(
        ("%s/%s" % (a, b), round(total[a] / total[b], 4)) for a, b in BYTE_RATIOS)
    s["bytes_ratio_per_vector"] = collections.OrderedDict(
        ("%s/%s" % (a, b), five([r[a + "_bytes"] / r[b + "_bytes"] for r in rows])) for a, b in BYTE_RATIOS)
    # Of a vector's two statistics: its minimum ("of_minima") and its median ("of_medians").
    stats = (("of_minima", "min"), ("of_medians", "median"))
    sums = collections.OrderedDict(
        (op, collections.OrderedDict((key, round(sum(r["%s_%s_ns" % (op, stat)] for r in rows), 1))
                                     for key, stat in stats)) for op in OPERATIONS)
    s["time_ns_sum_over_vectors"] = sums
    s["time_ratio_of_sums"] = collections.OrderedDict(
        ("%s/%s" % (a, b), collections.OrderedDict((key, round(sums[a][key] / sums[b][key], 4)) for key, _ in stats))
        for a, b in TIME_RATIOS)
    s["time_ratio_per_vector"] = collections.OrderedDict(
        ("%s/%s" % (a, b), collections.OrderedDict(
            (key, five([r["%s_%s_ns" % (a, stat)] / r["%s_%s_ns" % (b, stat)] for r in rows]))
            for key, stat in stats)) for a, b in TIME_RATIOS)
    s["median_over_min_per_vector"] = collections.OrderedDict(
        (op, five([r[op + "_median_ns"] / r[op + "_min_ns"] for r in rows])) for op in OPERATIONS)
    s["repetitions_counted"] = collections.OrderedDict(
        (op, collections.OrderedDict([("fewest", min(r[op + "_repetitions"] for r in rows)),
                                      ("most", max(r[op + "_repetitions"] for r in rows)),
                                      ("total", sum(r[op + "_repetitions"] for r in rows))])) for op in OPERATIONS)
    return s


def build_facts(harness, redact):
    """The build type, the compiler and the flags the harness and pugixml were compiled with, from the build
    directory of the harness."""
    lines = []
    directory = os.path.dirname(os.path.realpath(harness))
    compiler = None
    cache = os.path.join(directory, "CMakeCache.txt")
    if os.path.exists(cache):
        with open(cache, "r", encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith(("CMAKE_BUILD_TYPE:", "MIRAGE_HEADLESS:", "CMAKE_CXX_FLAGS:", "CMAKE_CXX_FLAGS_RELEASE:",
                                    "CMAKE_OSX_DEPLOYMENT_TARGET:", "CMAKE_INTERPROCEDURAL_OPTIMIZATION:")):
                    lines.append("build: " + line.strip())
                if line.startswith("CMAKE_CXX_COMPILER:"):
                    compiler = line.strip().split("=", 1)[1]
    ninja = os.path.join(directory, "build.ninja")
    wanted = collections.OrderedDict([
        ("CMakeFiles/mpd_parse_bench.dir/tests/mpd_parse_bench.cpp.o", "tests/mpd_parse_bench.cpp"),
        ("CMakeFiles/mpd_parse_bench.dir/src/JsonRead.cpp.o", "src/JsonRead.cpp, as every source of src/ in the harness"),
        ("pugixml.cpp.o", "pugixml")])
    found = {}
    if os.path.exists(ninja):
        with open(ninja, "r", encoding="utf-8", errors="replace") as f:
            current = None
            for line in f:
                if line.startswith("build "):
                    target = line.split(":", 1)[0][len("build "):].strip()
                    current = next((name for suffix, name in wanted.items() if target.endswith(suffix)), None) \
                        if "CXX_COMPILER" in line else None
                elif current and line.startswith("  ") and line.strip().startswith(("FLAGS =", "DEFINES =")):
                    found.setdefault(current, []).append(line.strip())
                elif not line.startswith(" "):
                    current = None
    for name in wanted.values():
        if name in found:
            for entry in found[name]:
                lines.append("compiled, %s: %s" % (name, redact(entry)))
        else:
            lines.append("compiled, %s: not found in build.ninja" % name)
    return lines, compiler


def machine_state():
    """The load averages, the power source and what macOS says of power and heat, at one moment."""
    state = collections.OrderedDict()
    state["load averages (1, 5, 15 min)"] = " ".join("%.2f" % x for x in os.getloadavg())
    code, out, _ = rv.run(["pmset", "-g", "batt"])
    lines = out.splitlines() if code == 0 else []
    state["power source"] = lines[0].strip() if lines else "unknown (pmset -g batt gave nothing)"
    m = re.search(r"(\d+)%; ([a-zA-Z ]+);", out)
    if m:
        state["battery"] = "%s%%, %s" % (m.group(1), m.group(2).strip())
    code, out, _ = rv.run(["pmset", "-g"])
    m = re.search(r"^\s*lowpowermode\s+(\d+)", out, re.M)
    state["pmset -g, lowpowermode"] = m.group(1) if m else "not reported"
    code, out, _ = rv.run(["pmset", "-g", "therm"])
    state["pmset -g therm"] = "; ".join(l.strip() for l in out.splitlines() if l.strip()) or "nothing"
    return state


def main(argv):
    opts = {"--harness": None, "--out": None, "--cache": None, "--clone": None, "--kind": None, "--machine": None}
    dirty_ok = False
    i = 1
    while i < len(argv):
        if argv[i] in opts and i + 1 < len(argv):
            opts[argv[i]] = argv[i + 1]
            i += 2
        elif argv[i] == "--allow-dirty":
            dirty_ok = True
            i += 1
        else:
            sys.stderr.write(__doc__)
            return 2
    if (not opts["--harness"] or not opts["--out"] or bool(opts["--cache"]) == bool(opts["--clone"])
            or opts["--kind"] not in ("pilot", "definitive") or not (opts["--machine"] or "").strip()):
        sys.stderr.write(__doc__)
        return 2
    harness = os.path.abspath(opts["--harness"])
    out = os.path.abspath(opts["--out"])
    if os.path.isdir(out) and os.listdir(out):
        raise SystemExit("%s is not empty" % out)
    dirty = rv.git(rv.REPO, "status", "--porcelain")
    if dirty and not dirty_ok:
        raise SystemExit("the repository's working tree is not clean: commit first, so that the record names a commit "
                         "that holds the code it ran (or --allow-dirty)")

    clone, cache, how = rv.pinned_clone(opts["--cache"], opts["--clone"])
    redact = rv.redactor(clone, cache)
    paths = rv.vector_paths(clone)
    root = os.path.join(clone, "test-vectors")
    names = [os.path.relpath(p, root) for p in paths]

    # 1. The vectors are those of the committed record.
    with open(os.path.join(rv.REPO, REFERENCE), "r", encoding="ascii", newline="") as f:
        reference = collections.OrderedDict((r["vector"], r) for r in csv.DictReader(f, delimiter="\t"))
    if list(reference) != names:
        raise SystemExit("the .mpd files under test-vectors/ are not those %s lists" % REFERENCE)
    digests = {}
    well_formed = []
    for name, path in zip(names, paths):
        digests[name] = rv.sha256(path)
        code, _, _ = rv.run(["xmllint", "--nonet", "--noout", path])
        ref = reference[name]
        if (digests[name], str(os.path.getsize(path)), "yes" if code == 0 else "no") != (ref["sha256"], ref["bytes"],
                                                                                         ref["well_formed"]):
            raise SystemExit("%s is not as %s has it: its SHA-256, its size or whether xmllint reads it" % (name, REFERENCE))
        if code == 0:
            well_formed.append(name)

    work = tempfile.mkdtemp(prefix="mirage-json-mpd-parse-")
    try:
        listing = os.path.join(work, "list.txt")
        with open(listing, "w", encoding="utf-8", newline="\n") as f:
            f.write("".join(n + "\n" for n in well_formed))
        texts = os.path.join(work, "texts")
        os.mkdir(texts)
        base = [harness, "--root", root, "--list", listing, "--now", NOW]

        # 2. The sizes, the JSON texts and the checks, without timing; then gzip.
        code, table, err = rv.run(base + ["--no-timing", "--texts", texts], timeout=3600)
        if code != 0:
            raise SystemExit("the harness, without timing: exit status %d: %s" % (code, err.strip()))
        first = harness_table(table, "without timing")
        if [r["vector"] for r in first] != well_formed:
            raise SystemExit("the harness's table, without timing, is not of the vectors it was given")
        jobs = []
        for n, name in enumerate(well_formed):
            stem = os.path.join(texts, "%06d" % (n + 1))
            jobs += [os.path.join(root, name), stem + ".json", stem + ".compact.json"]
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as pool:
            zipped = list(pool.map(gzip_size, jobs))
        on_disk = [os.path.getsize(j) for j in jobs]
        shutil.rmtree(texts)

        # 3. The model read from the JSON MPD against the one read from the XML MPD.
        differing = 0
        for r in first:
            ref = reference[r["vector"]]
            want = (int(ref["model_differences"] or 0), int(ref["model_alignment"] or 0))
            by_table = (int(r["model_table_differences"]), int(r["model_table_alignment"]))
            by_convention = (int(r["model_convention_differences"]), int(r["model_convention_alignment"]))
            if by_table != want or want[0] != want[1]:
                raise SystemExit("%s: by the table the model differs in %d fields, %d of them alignment fields; %s has "
                                 "%d and %d" % ((r["vector"],) + by_table + (REFERENCE,) + want))
            if by_convention[0] != by_convention[1] or (by_convention[0] > 0) != (want[0] > 0):
                raise SystemExit("%s: by the naming convention the model differs in %d fields, %d of them alignment "
                                 "fields" % ((r["vector"],) + by_convention))
            differing += 1 if want[0] else 0

        # 4. The timed pass, alone.
        before = machine_state()
        started = datetime.datetime.now(datetime.timezone.utc)
        t0 = time.monotonic()
        timed_args = [a for pair in RULE.items() for a in pair]
        code, table, harness_said = rv.run(base + timed_args, timeout=6 * 3600)
        elapsed = time.monotonic() - t0
        ended = datetime.datetime.now(datetime.timezone.utc)
        after = machine_state()
        if code != 0:
            raise SystemExit("the harness, with timing: exit status %d: %s" % (code, harness_said.strip()))
        timed = harness_table(table, "with timing")
    finally:
        shutil.rmtree(work, ignore_errors=True)

    same = ("vector", "xml_bytes", "json_indented_bytes", "json_compact_bytes", "model_read",
            "model_convention_differences", "model_convention_alignment", "model_table_differences", "model_table_alignment")
    if [[r[c] for c in same] for r in timed] != [[r[c] for c in same] for r in first]:
        raise SystemExit("the two passes of the harness disagree on a size or a check")

    rows = []
    for n, r in enumerate(timed):
        row = collections.OrderedDict()
        row["vector"] = r["vector"]
        row["sha256"] = digests[r["vector"]]
        row["xml_bytes"] = int(r["xml_bytes"])
        row["size_class"] = size_class(row["xml_bytes"])
        row["json_indented_bytes"] = int(r["json_indented_bytes"])
        row["json_compact_bytes"] = int(r["json_compact_bytes"])
        if on_disk[3 * n:3 * n + 3] != [row["xml_bytes"], row["json_indented_bytes"], row["json_compact_bytes"]]:
            raise SystemExit("%s: a text that was compressed has not the size the harness gives" % r["vector"])
        row["xml_gzip_bytes"], row["json_indented_gzip_bytes"], row["json_compact_gzip_bytes"] = zipped[3 * n:3 * n + 3]
        for c in same[4:]:
            row[c] = r[c] if c == "model_read" else int(r[c])
        for op in OPERATIONS:
            row[op + "_min_ns"] = float(r[op + "_min_ns"])
            row[op + "_median_ns"] = float(r[op + "_median_ns"])
            for c in ("_batch", "_batches", "_repetitions"):
                row[op + c] = int(r[op + c])
            if not row[op + "_min_ns"] > 0:
                raise SystemExit("%s: %s was timed at %s ns" % (r["vector"], op, r[op + "_min_ns"]))
        rows.append(row)

    os.makedirs(out, exist_ok=True)
    rv.tsv(os.path.join(out, "vectors.tsv"), list(rows[0].keys()), [list(r.values()) for r in rows])

    commit = rv.git(rv.REPO, "rev-parse", "HEAD")
    summary = collections.OrderedDict()
    summary["kind"] = opts["--kind"]
    summary["what_is_measured"] = ("on one machine, in one process and one thread: the bytes of the XML MPD and of the "
                                   "JSON MPD Mirage writes from it, and the time pugixml and Mirage's own JSON reader "
                                   "and MPD reader take on them; no browser, no other parser")
    summary["draft"] = {"repository": rv.URL, "tag": rv.TAG, "commit": rv.COMMIT}
    summary["mirage_commit"] = commit
    summary["vectors"] = len(names)
    summary["well_formed_and_measured"] = len(rows)
    summary["rule"] = collections.OrderedDict(
        (k.lstrip("-").replace("-", "_"), int(v) if v.isdigit() else float(v)) for k, v in RULE.items())
    summary["statistics"] = ("per vector and operation, the minimum and the median over the counted batches of a "
                             "batch's time per repetition; of_minima and of_medians say which of the two a sum or a "
                             "ratio is made of; min, q1, median, q3 and max are over the vectors, the quartiles by "
                             "linear interpolation between the closest ranks")
    summary["operations"] = collections.OrderedDict([
        ("xml_tree", "pugixml reads the XML text into its tree"),
        ("json_tree", "json::parse reads the compact JSON text into its tree"),
        ("xml_model", "dash::parse_mpd on the XML text"),
        ("json_model_convention", "dashjson::to_xml on the compact JSON text by the naming convention, then "
                                  "dash::parse_mpd"),
        ("json_model_table", "dashjson::to_xml on the compact JSON text by the table of the MPD schema, then "
                             "dash::parse_mpd"),
        ("xml_to_json", "dashjson::to_json on the XML text, compact")])
    summary["size_classes"] = collections.OrderedDict(
        (name, "XML of %d bytes and more" % low if high is None else "XML of %d to %d bytes" % (low, high - 1))
        for name, low, high in SIZE_CLASSES)
    summary["model_check"] = collections.OrderedDict([
        ("reference", REFERENCE.replace(os.sep, "/")),
        ("vectors_whose_model_differs", differing),
        ("differences_other_than_alignment_fields", 0)])
    summary["all"] = summarise(rows)
    summary["by_size_class"] = collections.OrderedDict(
        (name, summarise([r for r in rows if r["size_class"] == name]))
        for name, _, _ in SIZE_CLASSES if any(r["size_class"] == name for r in rows))
    with open(os.path.join(out, "summary.json"), "w", encoding="ascii", newline="\n") as f:
        json.dump(summary, f, indent=2)
        f.write("\n")

    # environment.txt
    lines = []
    w = lines.append

    def fact(cmd, stderr=False):
        code, o, e = rv.run(cmd)
        w("$ " + redact(" ".join(cmd)))
        for line in ((o + e) if stderr else o).rstrip().splitlines():
            w(redact(line))
        w("")

    given = []
    for n, a in enumerate(argv[1:]):
        previous = argv[n] if n else ""
        if previous in ("--cache", "--clone"):
            a = os.path.abspath(a)
        given.append('"%s"' % a if previous == "--machine" else a)
    w("# The sizes and the parse times of the XML and the JSON form of the draft's test vectors: the environment")
    w("")
    w("date (UTC): %s" % ended.strftime("%Y-%m-%dT%H:%M:%SZ"))
    w("date (local): %s" % ended.astimezone().strftime("%Y-%m-%d %H:%M:%S %z"))
    w("command: python3 -I eval/json-mpd/run_parse.py " + redact(" ".join(given)))
    w("")
    w("## What this run is")
    w("")
    w("kind: %s" % opts["--kind"])
    if opts["--kind"] == "pilot":
        w("A pilot: a run that tries the method of DECISIONS.md P-107. Its numbers are not the result of the measurement.")
    w("what else was running, as the operator states it: %s" % redact(opts["--machine"].strip()))
    w("The script lists no other program. During the timed pass it started nothing but the harness; before it, it ran "
      "xmllint, the harness without timing and gzip, and waited for each to end.")
    w("What is measured: one machine, one process, one thread; pugixml for the XML and Mirage's own reader for the JSON, "
      "which was written to be correct and not to be fast. Not measured: a browser's JSON.parse or DOMParser, or any "
      "other parser.")
    w("")
    w("## Mirage")
    w("")
    w("commit: %s" % commit)
    w("working tree: %s" % ("clean" if not dirty else "NOT CLEAN (--allow-dirty):"))
    for line in dirty.splitlines():
        w("  " + line)
    w("harness: %s" % redact(os.path.realpath(harness)))
    w("harness SHA-256: %s" % rv.sha256(harness))
    facts, compiler = build_facts(harness, redact)
    lines += facts
    w("")
    if compiler:
        fact([compiler, "--version"])
    else:
        w("compiler: not found (no CMakeCache.txt beside the harness)")
        w("")
    fact([harness, "--describe"])
    w("## The measurement")
    w("")
    w("the harness, with timing: %s" % redact(" ".join(base + timed_args).replace(work, "<work>")))
    w("what it said:")
    for line in harness_said.rstrip().splitlines():
        w("  " + redact(line))
    w("the clock a dynamic MPD's segments are listed at (--now): %s, 2026-12-22T00:00:00Z, fixed" % NOW)
    w("operations, in the order they are timed for each vector: %s" % ", ".join(OPERATIONS))
    w("vectors, in the order they are timed: that of vectors.tsv")
    w("timed pass: from %s to %s (UTC), %.1f s" % (started.strftime("%Y-%m-%dT%H:%M:%SZ"),
                                                    ended.strftime("%Y-%m-%dT%H:%M:%SZ"), elapsed))
    w("compressed sizes: the system's gzip, gzip -n -c <file>, its default level, on the XML as fetched and on the "
      "two JSON texts the harness wrote")
    w("")
    w("## The machine")
    w("")
    for key in ("hw.model", "machdep.cpu.brand_string", "hw.physicalcpu", "hw.logicalcpu", "hw.perflevel0.name",
                "hw.perflevel0.physicalcpu", "hw.perflevel1.name", "hw.perflevel1.physicalcpu", "hw.memsize"):
        code, o, _ = rv.run(["sysctl", "-n", key])
        w("%s: %s" % (key, o.strip() if code == 0 else "not reported"))
    w("")
    fact(["sw_vers"])
    fact(["uname", "-m"])
    for title, state in (("before the timed pass", before), ("after the timed pass", after)):
        w("%s:" % title)
        for key, value in state.items():
            w("  %s: %s" % (key, value))
    w("")
    w("## The vectors")
    w("")
    w("repository: %s" % rv.URL)
    w("tag: %s" % rv.TAG)
    w("commit: %s" % rv.COMMIT)
    w("clone: %s" % how)
    w("verified: HEAD and the tag are that commit; git status reports nothing under test-vectors/ and schemas/")
    w(".mpd files under test-vectors/: %d, each with the SHA-256, the size and the well-formedness that %s gives it"
      % (len(names), REFERENCE.replace(os.sep, "/")))
    w("well-formed, and measured: %d" % len(rows))
    w("")
    w("## Tools")
    w("")
    fact(["xmllint", "--version"], stderr=True)
    fact(["gzip", "--version"], stderr=True)
    code, o, _ = rv.run(["which", "xmllint", "gzip"])
    for line in o.split():
        w(line)
    w("python: %s" % sys.version.split()[0])
    fact(["git", "--version"])
    with open(os.path.join(out, "environment.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write(rv.plain_lines(lines))

    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
