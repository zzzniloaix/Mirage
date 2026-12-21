#!/usr/bin/env python3
"""mirage_mpdjson over the test vectors of the one draft Mirage reads (DECISIONS.md
D-141): tag v0.9-cr, commit 3ea53ad of Dash-Industry-Forum/dash-json-schema.

usage: python3 -I eval/json-mpd/run_vectors.py --tool <mirage_mpdjson> --out <run dir>
           (--cache <dir> | --clone <dir>) [--jobs N] [--allow-dirty]

  --tool   the built mirage_mpdjson (its build directory's CMakeCache.txt names
           the compiler)
  --out    the run directory to write: new or empty
  --cache  a directory outside this repository; the specification's repository
           is cloned to <dir>/dash-json-schema over https if it is not there,
           and checked out at the pinned commit
  --clone  an existing clone to use as it is, instead of --cache
  --jobs   vectors at a time (default: the machine's processors)
  --allow-dirty  run although the repository's working tree is not clean; the
           record says so

Either way the clone is verified with git before a file of it is read: HEAD is
the pinned commit, the tag is that commit, and nothing under test-vectors/ or
schemas/ differs from it. The clone is data: nothing in it is run or built.

For every .mpd under test-vectors/:
  1. well-formed XML?            xmllint --nonet --noout
  2. XML to JSON                 mirage_mpdjson to-json
  3. JSON to XML                 mirage_mpdjson to-xml
  4. the round trip's structure  mirage_mpdjson check --compare structure
  5. the round trip's model      mirage_mpdjson check --compare model
  6. the JSON of the XML of 3 against the JSON of 2, as parsed JSON
  7. XSD validation of the vector and of the XML of 3
                                 xmllint --nonet --noout --schema DASH-MPD.xsd
  8. the JSON of 2 against <vector>.json where the tag commits one, as parsed
     JSON

It writes, into the run directory: environment.txt, vectors.tsv (a row a
vector), summary.json (the counts), differences.tsv (the structural differences
but the dropped XSI attributes, with their place), model.tsv (the model's
differences), notes.tsv (the conversions' notes, by message). The converted
files stay in a temporary directory, which is removed: no file of the
specification's repository, and none made from one, is written to the run
directory; a vector is named by its path and its SHA-256.

Standard library only. Run it isolated (-I), with the paths as arguments.
"""
import collections
import concurrent.futures
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

URL = "https://github.com/Dash-Industry-Forum/dash-json-schema"
TAG = "v0.9-cr"
COMMIT = "3ea53adae4aa9296c534aed53122bb05b5f1605e"
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

MANDATED = ("xsi-attribute", "xlink-fixed-attribute")
ORDERING = ("sibling-order",)
ALIGNMENT = ("segment_alignment", "subsegment_alignment")


def run(cmd, timeout=600):
    done = subprocess.run(cmd, capture_output=True, timeout=timeout)
    return done.returncode, done.stdout.decode("utf-8", "replace"), done.stderr.decode("utf-8", "replace")


def git(directory, *args):
    # No hook, no file-system monitor and no pager of the directory's own configuration is run.
    code, out, err = run(["git", "-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", "-C", directory,
                          "--no-pager"] + list(args))
    if code != 0:
        raise SystemExit("git %s in %s: %s" % (" ".join(args), directory, err.strip()))
    return out.strip()


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def plain(text):
    """Printable ASCII only: what a record of this repository holds."""
    return text.encode("ascii", "backslashreplace").decode("ascii").replace("\t", " ").replace("\r", " ").replace("\n", " ")


def same_json(a, b):
    """Two parsed JSON values: the members of an object in any order, a number by
    its value (5 and 5.0 are one number), true and false not numbers."""
    if isinstance(a, dict) or isinstance(b, dict):
        return (isinstance(a, dict) and isinstance(b, dict) and a.keys() == b.keys()
                and all(same_json(a[k], b[k]) for k in a))
    if isinstance(a, list) or isinstance(b, list):
        return (isinstance(a, list) and isinstance(b, list) and len(a) == len(b)
                and all(same_json(x, y) for x, y in zip(a, b)))
    if isinstance(a, bool) or isinstance(b, bool):
        return isinstance(a, bool) and isinstance(b, bool) and a == b
    if isinstance(a, (int, float)) and isinstance(b, (int, float)):
        return a == b
    return type(a) is type(b) and a == b


def load_json(path):
    with open(path, "r", encoding="utf-8") as f:
        return json.load(f)


def normal_note(line):
    """A note without its place and its values: the kind of thing it says."""
    m = re.match(r"^(?:mirage_mpdjson: |  )conversion note, (\S+): (.*)$", line)
    if not m:
        return None
    what = re.sub(r'"(?:[^"\\]|\\.)*"', '"..."', m.group(2))
    what = re.sub(r"\b(of|type,) [A-Za-z:/@]+Type\b", r"\1 <type>", what)
    what = re.sub(r"^[A-Za-z]+ (stands more than once|is a text-only element)", r"<element> \1", what)
    what = re.sub(r"^(INF|-INF|\+INF|NaN) has no", "INF, -INF or NaN has no", what)
    return what


class Vector:
    def __init__(self, tool, clone, work, path):
        self.tool, self.clone, self.work, self.path = tool, clone, work, path
        self.name = os.path.relpath(path, os.path.join(clone, "test-vectors"))
        self.row = collections.OrderedDict()
        self.differences = []    # (class, where, first, second)
        self.model = []          # (field, xml, json)
        self.notes = []          # (direction, message)

    def detail(self, text):
        text = text.replace(self.path, "<vector>").replace(self.work, "<work>").strip()
        text = re.sub(r"^mirage_mpdjson: ", "", text)
        return plain(text.splitlines()[0] if text else "")

    def go(self):
        r = self.row
        key = hashlib.sha256(self.name.encode()).hexdigest()[:16]
        j1 = os.path.join(self.work, key + ".json")
        x1 = os.path.join(self.work, key + ".rt.mpd")
        j2 = os.path.join(self.work, key + ".rt.json")
        xsd = os.path.join(self.clone, "schemas", "xsd", "DASH-MPD.xsd")
        r["vector"] = self.name
        r["sha256"] = sha256(self.path)
        r["bytes"] = os.path.getsize(self.path)
        code, _, _ = run(["xmllint", "--nonet", "--noout", self.path])
        r["well_formed"] = "yes" if code == 0 else "no"
        for column in ("to_json", "to_json_notes", "to_xml", "to_xml_notes", "structure", "round_trip", "xsi_attribute",
                       "xlink_fixed_attribute", "sibling_order", "other_differences", "equal_boolean", "equal_number",
                       "equal_white_space", "model", "model_differences", "model_alignment", "json_fixpoint", "xsd_input",
                       "xsd_round_trip", "expected_json", "detail"):
            r[column] = ""
        if code == 0:
            code, _, _ = run(["xmllint", "--nonet", "--noout", "--schema", xsd, self.path])
            r["xsd_input"] = "valid" if code == 0 else "invalid" if code in (3, 4) else "error %d" % code

        code, _, err = run([self.tool, "to-json", self.path, "-o", j1])
        if code != 0:
            r["to_json"] = "refused"
            r["detail"] = self.detail(err)
            return self
        r["to_json"] = "ok"
        notes = [n for n in (normal_note(l) for l in err.splitlines()) if n]
        r["to_json_notes"] = len(notes)
        self.notes += [("to-json", n) for n in notes]

        expected = self.path + ".json"
        if os.path.exists(expected):
            r["expected_json"] = "equal" if same_json(load_json(j1), load_json(expected)) else "differs"
        else:
            r["expected_json"] = "none"

        code, _, err = run([self.tool, "to-xml", j1, "-o", x1])
        if code != 0:
            r["to_xml"] = "refused"
            r["detail"] = self.detail(err)
            return self
        r["to_xml"] = "ok"
        notes = [n for n in (normal_note(l) for l in err.splitlines()) if n]
        r["to_xml_notes"] = len(notes)
        self.notes += [("to-xml", n) for n in notes]

        code, out, err = run([self.tool, "check", "--compare", "structure", self.path, j1])
        if code == 2:
            r["structure"], r["round_trip"] = "not compared", "not compared"
            r["detail"] = self.detail(err)
        else:
            kinds = collections.Counter()
            for line in out.splitlines():
                m = re.match(r"^STRUCT  (\S+)  (.*?): (.*) \(XML\), (.*) \(JSON\)$", line)
                if m:
                    kinds[m.group(1)] += 1
                    if m.group(1) != "xsi-attribute":
                        shown = m.group(1) in ORDERING
                        self.differences.append((m.group(1), plain(m.group(2)), plain(m.group(3)) if shown else "",
                                                 plain(m.group(4)) if shown else ""))
            m = re.search(r"^structure: equal by type, written differently: boolean (\d+), number (\d+), white space (\d+)$",
                          out, re.M)
            equal = [int(x) for x in m.groups()] if m else [0, 0, 0]
            if not re.search(r"^structure: \d+ difference", out, re.M) or sum(kinds.values()) == 0 and code != 0:
                raise SystemExit("%s: the output of check --compare structure is not as this script reads it" % self.name)
            other = sum(n for k, n in kinds.items() if k not in MANDATED + ORDERING)
            r["structure"] = "same" if code == 0 else "differs"
            r["xsi_attribute"], r["xlink_fixed_attribute"] = kinds["xsi-attribute"], kinds["xlink-fixed-attribute"]
            r["sibling_order"], r["other_differences"] = kinds["sibling-order"], other
            r["equal_boolean"], r["equal_number"], r["equal_white_space"] = equal
            # One class a vector: the furthest from identical that it shows.
            r["round_trip"] = ("other" if other else "ordering" if kinds["sibling-order"] else "lexical" if sum(equal)
                               else "mandated" if sum(kinds.values()) else "identical")

        code, out, err = run([self.tool, "check", "--compare", "model", self.path, j1])
        if code == 2:
            r["model"] = "not compared"
            r["detail"] = r["detail"] or self.detail(err)
        else:
            fields = []
            for line in out.splitlines():
                m = re.match(r"^DIFF  (.*): (.*) \(XML\), (.*) \(JSON\)$", line)
                if m:
                    field = m.group(1).rsplit(": ", 1)[-1]
                    fields.append(field)
                    self.model.append((plain(field), plain(m.group(2)), plain(m.group(3))))
            r["model"] = "same" if code == 0 else "differs"
            r["model_differences"] = len(fields)
            r["model_alignment"] = sum(1 for f in fields if f in ALIGNMENT)

        code, _, err = run([self.tool, "to-json", x1, "-o", j2])
        if code != 0:
            r["json_fixpoint"] = "refused"
            r["detail"] = r["detail"] or self.detail(err)
        else:
            r["json_fixpoint"] = "yes" if same_json(load_json(j1), load_json(j2)) else "no"

        code, _, _ = run(["xmllint", "--nonet", "--noout", "--schema", xsd, x1])
        r["xsd_round_trip"] = "valid" if code == 0 else "invalid" if code in (3, 4) else "error %d" % code
        for f in (j1, x1, j2):
            if os.path.exists(f):
                os.remove(f)
        return self


def redactor(clone, cache):
    """Local paths are placeholders in a record: <clone>, <repo>, <home> and, with
    --cache, <cache>. The longest path first."""
    places = [(clone, "<clone>"), (REPO, "<repo>"), (os.path.expanduser("~"), "<home>")]
    if cache:
        places += [(os.path.join(cache, "dash-json-schema"), "<cache>/dash-json-schema"), (cache, "<cache>")]
    places += [(os.path.realpath(path), name) for path, name in places]
    places.sort(key=lambda p: -len(p[0]))

    def redact(text):
        for path, name in places:
            text = text.replace(path, name)
        return text
    return redact


def pinned_clone(cache, clone):
    """The specification's repository at the pinned commit, from --cache (cloned
    there if it is not) or from --clone (as it is), verified with git before a
    file of it is read. Returns the clone's directory, the cache directory or
    None, and how the clone was come by, for the record."""
    if clone:
        clone = os.path.abspath(clone)
        cache = None
        how = "an existing clone, given with --clone; nothing was fetched"
    else:
        cache = os.path.abspath(cache)
        if os.path.commonpath([os.path.realpath(cache), os.path.realpath(REPO)]) == os.path.realpath(REPO):
            raise SystemExit("--cache is inside this repository: the vectors are not committed (D-141, point 4)")
        clone = os.path.join(cache, "dash-json-schema")
        if os.path.isdir(clone):
            how = "found in the cache directory; nothing was fetched"
        else:
            os.makedirs(cache, exist_ok=True)
            code, _, err = run(["git", "clone", "--quiet", URL + ".git", clone], timeout=1800)
            if code != 0:
                raise SystemExit("git clone %s: %s" % (URL, err.strip()))
            git(clone, "checkout", "--quiet", "--detach", COMMIT)
            how = "cloned by this run from %s.git, and checked out at the commit" % URL
    if os.path.commonpath([os.path.realpath(clone), os.path.realpath(REPO)]) == os.path.realpath(REPO):
        raise SystemExit("the clone is inside this repository: the vectors are not committed (D-141, point 4)")
    if git(clone, "rev-parse", "HEAD") != COMMIT:
        raise SystemExit("HEAD of %s is not the pinned commit %s" % (clone, COMMIT))
    if git(clone, "rev-parse", TAG + "^{commit}") != COMMIT:
        raise SystemExit("the tag %s of %s is not the pinned commit" % (TAG, clone))
    if git(clone, "status", "--porcelain", "--", "test-vectors", "schemas"):
        raise SystemExit("test-vectors/ or schemas/ of %s differs from the commit" % clone)
    return clone, cache, how


def vector_paths(clone):
    """Every .mpd under test-vectors/ of the clone, in the order of their paths."""
    paths = []
    for directory, _, files in os.walk(os.path.join(clone, "test-vectors")):
        paths += [os.path.join(directory, f) for f in files if f.endswith(".mpd")]
    paths.sort(key=lambda p: os.path.relpath(p, clone))
    return paths


def environment(args, clone, cache, how, vectors, tool, out):
    lines = []
    w = lines.append
    redact = redactor(clone, cache)

    def fact(cmd, stderr=False):
        code, o, e = run(cmd)
        w("$ " + redact(" ".join(cmd)))
        for line in ((o + e) if stderr else o).rstrip().splitlines():
            w(redact(line))
        w("")

    w("# mirage_mpdjson over the test vectors of the draft: the environment")
    w("")
    now = datetime.datetime.now(datetime.timezone.utc)
    w("date (UTC): %s" % now.strftime("%Y-%m-%dT%H:%M:%SZ"))
    w("date (local): %s" % now.astimezone().strftime("%Y-%m-%d %H:%M:%S %z"))
    w("command: python3 -I eval/json-mpd/run_vectors.py " + redact(" ".join(args)))
    w("")
    w("## Mirage")
    w("")
    w("commit: %s" % git(REPO, "rev-parse", "HEAD"))
    dirty = git(REPO, "status", "--porcelain")
    w("working tree: %s" % ("clean" if not dirty else "NOT CLEAN (--allow-dirty):"))
    for line in dirty.splitlines():
        w("  " + line)
    w("tool: %s" % redact(os.path.realpath(tool)))
    w("tool SHA-256: %s" % sha256(tool))
    cache = os.path.join(os.path.dirname(os.path.realpath(tool)), "CMakeCache.txt")
    compiler = None
    if os.path.exists(cache):
        with open(cache, "r", encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith(("CMAKE_BUILD_TYPE:", "MIRAGE_HEADLESS:")):
                    w("build: " + line.strip())
                if line.startswith("CMAKE_CXX_COMPILER:"):
                    compiler = line.strip().split("=", 1)[1]
    w("")
    if compiler:
        fact([compiler, "--version"])
    else:
        w("compiler: not found (no CMakeCache.txt beside the tool)")
        w("")
    w("## The table of the MPD schema (src/DashJsonModelTable.inc)")
    w("")
    table = os.path.join(REPO, "src", "DashJsonModelTable.inc")
    with open(table, "r", encoding="utf-8") as f:
        header = f.read()
    stated = dict(re.findall(r'\{ "([^"]+\.xsd)", "([0-9a-f]{64})" \}', header))
    for name, digest in stated.items():
        actual = sha256(os.path.join(clone, "schemas", "xsd", name))
        w("%s: SHA-256 %s, %s" % (name, actual, "as the table states" if actual == digest else "NOT what the table states"))
        if actual != digest:
            raise SystemExit("the table was not made from this clone's %s" % name)
    code, o, e = run([sys.executable, "-I", os.path.join(REPO, "tools", "gen_dash_json_table.py"), clone, "--check", table])
    w("tools/gen_dash_json_table.py <clone> --check src/DashJsonModelTable.inc: %s (exit status %d)" % (redact((o + e).strip()), code))
    if code != 0:
        raise SystemExit("the committed table is not what the generator makes from this clone")
    w("")
    w("## The vectors")
    w("")
    w("repository: %s" % URL)
    w("tag: %s" % TAG)
    w("commit: %s" % COMMIT)
    w("clone: %s" % how)
    w("verified: HEAD and the tag are that commit; git status reports nothing under test-vectors/ and schemas/")
    w(".mpd files under test-vectors/: %d" % vectors)
    w("")
    w("## Tools")
    w("")
    fact(["sw_vers"])
    fact(["uname", "-m"])
    fact(["xmllint", "--version"], stderr=True)
    code, o, _ = run(["which", "xmllint"])
    w("xmllint: %s" % o.strip())
    w("python: %s" % sys.version.split()[0])
    fact(["git", "--version"])
    with open(os.path.join(out, "environment.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write(plain_lines(lines))


def plain_lines(lines):
    return "\n".join(l.encode("ascii", "backslashreplace").decode("ascii") for l in lines).rstrip("\n") + "\n"


def tsv(path, header, rows):
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write("\t".join(header) + "\n")
        for row in rows:
            f.write("\t".join(plain(str(c)) for c in row) + "\n")


def main(argv):
    opts = {"--tool": None, "--out": None, "--cache": None, "--clone": None, "--jobs": str(os.cpu_count() or 4)}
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
    if not opts["--tool"] or not opts["--out"] or bool(opts["--cache"]) == bool(opts["--clone"]):
        sys.stderr.write(__doc__)
        return 2
    tool = os.path.abspath(opts["--tool"])
    out = os.path.abspath(opts["--out"])
    if os.path.isdir(out) and os.listdir(out):
        raise SystemExit("%s is not empty" % out)
    if git(REPO, "status", "--porcelain") and not dirty_ok:
        raise SystemExit("the repository's working tree is not clean: commit first, so that the record names a commit "
                         "that holds the code it ran (or --allow-dirty)")

    clone, cache, how = pinned_clone(opts["--cache"], opts["--clone"])
    paths = vector_paths(clone)
    os.makedirs(out, exist_ok=True)
    # The command as it was given, its paths made absolute so that they are recognised.
    given = [os.path.abspath(a) if i and argv[i] in ("--cache", "--clone") else a for i, a in enumerate(argv[1:])]
    environment(given, clone, cache, how, len(paths), tool, out)

    work = tempfile.mkdtemp(prefix="mirage-json-mpd-")
    try:
        with concurrent.futures.ThreadPoolExecutor(int(opts["--jobs"])) as pool:
            done = list(pool.map(lambda p: Vector(tool, clone, work, p).go(), paths))
    finally:
        shutil.rmtree(work, ignore_errors=True)

    rows = [v.row for v in done]
    tsv(os.path.join(out, "vectors.tsv"), list(rows[0].keys()), [list(r.values()) for r in rows])
    tsv(os.path.join(out, "differences.tsv"), ["vector", "class", "where", "xml", "json"],
        [(v.name,) + d for v in done for d in v.differences])
    tsv(os.path.join(out, "model.tsv"), ["vector", "field", "xml", "json"], [(v.name,) + d for v in done for d in v.model])
    notes = collections.OrderedDict()
    for v in done:
        for key in v.notes:
            notes.setdefault(key, []).append(v.name)
    tsv(os.path.join(out, "notes.tsv"), ["conversion", "note", "vectors", "occurrences"],
        [(k[0], k[1], len(set(names)), len(names)) for k, names in sorted(notes.items(), key=lambda kv: (kv[0][0], -len(kv[1])))])

    def count(column, value=None):
        if value is None:
            return dict(collections.Counter(r[column] for r in rows if r[column] != ""))
        return sum(1 for r in rows if r[column] == value)

    def spread(column):
        values = [r[column] for r in rows if isinstance(r[column], int) and r[column] > 0]
        return {"vectors": len(values), "occurrences": sum(values)}

    converted = [r for r in rows if r["to_xml"] == "ok"]
    summary = collections.OrderedDict()
    summary["draft"] = {"repository": URL, "tag": TAG, "commit": COMMIT}
    summary["mirage_commit"] = git(REPO, "rev-parse", "HEAD")
    summary["vectors"] = len(rows)
    summary["well_formed_by_xmllint"] = count("well_formed")
    summary["to_json"] = count("to_json")
    summary["to_json_refused_and_well_formed"] = sum(1 for r in rows if r["to_json"] == "refused" and r["well_formed"] == "yes")
    summary["to_json_converted_and_not_well_formed"] = sum(1 for r in rows if r["to_json"] == "ok" and r["well_formed"] == "no")
    summary["to_xml"] = count("to_xml")
    summary["round_trip_structure"] = collections.OrderedDict(
        (k, count("round_trip", k)) for k in ("identical", "mandated", "lexical", "ordering", "other", "not compared"))
    summary["round_trip_structure_classes"] = {
        "identical": "no difference, and no value written differently",
        "mandated": "only what the draft's mapping does itself: XSI attributes dropped, fixed XLink attributes added",
        "lexical": "besides, values equal by their type and written differently; no other difference",
        "ordering": "besides, sibling elements of different names in another order; no other difference",
        "other": "any other difference"}
    summary["structure_differences"] = collections.OrderedDict(
        (k, spread(k)) for k in ("xsi_attribute", "xlink_fixed_attribute", "sibling_order", "other_differences"))
    summary["equal_by_type_written_differently"] = collections.OrderedDict(
        (k, spread("equal_" + k)) for k in ("boolean", "number", "white_space"))
    summary["model"] = count("model")
    summary["model_differences"] = spread("model_differences")
    summary["model_differences_of_alignment_fields"] = spread("model_alignment")
    summary["model_vectors_differing_only_in_alignment_fields"] = sum(
        1 for r in rows if r["model"] == "differs" and r["model_differences"] == r["model_alignment"])
    summary["json_fixpoint"] = count("json_fixpoint")
    summary["xsd_inputs"] = count("xsd_input")
    summary["xsd_round_trip_of_valid_inputs"] = dict(collections.Counter(
        r["xsd_round_trip"] for r in converted if r["xsd_input"] == "valid"))
    summary["xsd_round_trip_of_invalid_inputs"] = dict(collections.Counter(
        r["xsd_round_trip"] for r in converted if r["xsd_input"] == "invalid"))
    summary["expected_json"] = count("expected_json")
    summary["notes"] = {"to_json": spread("to_json_notes"), "to_xml": spread("to_xml_notes")}
    with open(os.path.join(out, "summary.json"), "w", encoding="ascii", newline="\n") as f:
        json.dump(summary, f, indent=2)
        f.write("\n")
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
