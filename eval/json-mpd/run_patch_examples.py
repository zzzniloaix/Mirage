#!/usr/bin/env python3
"""mirage_mpdjson patch over the patch examples of the one draft Mirage reads
(DECISIONS.md D-141): tag v0.9-cr, commit 3ea53ad of Dash-Industry-Forum/dash-json-schema.
The tag has no patch test vector, in XML or in JSON: the examples in the
specification's own text are all there is, and this runs them.

usage: python3 -I eval/json-mpd/run_patch_examples.py --tool <mirage_mpdjson> --out <run dir>
           (--cache <dir> | --clone <dir>) [--jobs N] [--allow-dirty]

  --tool   the built mirage_mpdjson
  --out    the run directory to write: new or empty
  --cache, --clone   the specification's repository, fetched and verified as
           run_vectors.py does (its functions are used); spec/ is verified too
  --jobs   vectors at a time, for the second part (default: the machine's
           processors)
  --allow-dirty  run although the repository's working tree is not clean; the
           record says so

The clone is data: nothing in it is run or built, and nothing of it is written
to the run directory. An example is named by the line of spec/dash-json.md it
starts at and by its SHA-256; a record holds no text of the specification.

Part 1, the examples. From spec/dash-json.md, the part "MPD Patch Documents"
(from that heading to the next of its level): every fenced block marked json.
A block that is an object with "operations" is a patch document; one that is
an object with the one property add, replace or remove is an operation; any
other is counted and not used. For each patch document and each operation:
  1. the tag's patch JSON Schema, schemas/json/dash-mpd-patch.schema.json: a
     patch document against the schema, an operation against the schema of an
     item of "operations". The validator is this script's (validate() below):
     the keywords that schema uses, and it stops at any other. "pattern" is
     searched for with Python's re, not anchored, as JSON Schema has it;
     "format" asserts nothing, as JSON Schema has it by default.
  2. mirage_mpdjson patch: the example applied to FIXTURE, a JSON MPD written
     for this script. The text gives no document for any of its patch
     examples, so the script brings one that holds what their selectors name;
     an operation is wrapped in a patch document that names the fixture.
     Accepted (exit status 0), refused (1, with the reason's word) or no
     patch (2).
  3. where it was accepted: does the patched MPD differ from the fixture, as
     parsed JSON; does mirage_mpdjson to-xml convert it; and is that XML valid
     against the tag's MPD XSD (xmllint --nonet --noout --schema), as the
     fixture's own XML is.
The text gives no expected document either, only a line of JavaScript for the
effect, which is not run: Mirage's result is compared with nothing.

Part 2, the writer. For every .mpd under test-vectors/ that mirage_mpdjson
to-json converts: a patch without operations applied to that JSON MPD must
write it back byte for byte. It reads every vector's JSON into the document
the patch processor changes and writes it out again.

It writes, into the run directory: environment.txt, examples.tsv (a row an
example), summary.json (the counts). Temporary files are removed.

Standard library only. Run it isolated (-I), with the paths as arguments.
"""
import collections
import concurrent.futures
import datetime
import hashlib
import importlib.util
import json
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = os.path.join("spec", "dash-json.md")
PATCH_SCHEMA = os.path.join("schemas", "json", "dash-mpd-patch.schema.json")
MPD_XSD = os.path.join("schemas", "xsd", "DASH-MPD.xsd")
PART = "MPD Patch Documents"

# The JSON MPD the examples are applied to. Written for this script, and no
# part of the specification: a live presentation that has what the selectors
# of the text's examples name, and lacks what they add. Valid against the MPD
# XSD of the tag when converted (checked at each run).
FIXTURE = {
    "id": "live-stream-001",
    "profiles": "urn:mpeg:dash:profile:isoff-live:2011",
    "type": "dynamic",
    "availabilityStartTime": "2026-01-15T10:00:00Z",
    "publishTime": "2026-01-15T12:00:00Z",
    "minimumUpdatePeriod": "PT2S",
    "minBufferTime": "PT2S",
    "PatchLocation": [{"$value": "patch.json?t=0", "ttl": 60}],
    "Period": [
        {"id": "1", "start": "PT0S",
         "AdaptationSet": [
             {"id": 1, "mimeType": "video/mp4",
              "SegmentBase": {"indexRange": "0-99"},
              "SegmentTemplate": {
                  "timescale": 90000, "media": "s-$Time$.m4s", "initialization": "i.mp4",
                  "SegmentTimeline": {"S": [{"t": 5490000000, "d": 360360, "r": 3}, {"d": 360360}, {"d": 360360}]}},
              "Representation": [{"id": "v0", "bandwidth": 1000000}]}]},
        {"id": "old", "start": "PT100S"},
    ],
}
# What a patch document made around one operation says of itself: the fixture's id and publishTime.
WRAPPER = {"mpdId": "live-stream-001", "publishTime": "2026-01-15T12:00:02Z", "originalPublishTime": "2026-01-15T12:00:00Z"}

# Strings of this script's own, held against the pattern the patch schema
# gives "sel": searched for, as JSON Schema applies a pattern, and matched
# whole, as XML Schema applies the pattern it was taken from.
PROBES = ("/MPD/Period[1]", "/MPD/Period[1]/@id", "/MPD/Period[1]/text()", "//Period", "not a selector", "!", "")

KEYWORDS_APPLIED = ("$ref", "type", "properties", "additionalProperties", "required", "items", "minItems", "oneOf", "anyOf",
                    "not", "enum", "pattern")
KEYWORDS_WITHOUT_EFFECT = ("$schema", "$defs", "description", "format")


def load_run_vectors():
    """run_vectors.py, beside this file: with -I the directory of a script is not searched, so it is loaded by its path."""
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("run_vectors", os.path.join(HERE, "run_vectors.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


rv = load_run_vectors()


# ── The examples in the text ────────────────────────────────────────────────


def part_lines(lines):
    """The first and the last line, from 1, of the part "MPD Patch Documents": its heading, and the line before the
    next heading of its level. Headings inside a fenced block are not headings."""
    start, fenced = None, False
    for n, line in enumerate(lines, 1):
        if line.startswith("```"):
            fenced = not fenced
        if fenced or not line.startswith("# "):
            continue
        if start is not None:
            return start, n - 1
        if line[2:].strip().startswith(PART):
            start = n
    if start is None:
        raise SystemExit("%s has no part \"%s\"" % (SPEC, PART))
    return start, len(lines)


def fenced_blocks(lines):
    """Every fenced block: (the line of its opening fence, its info string, its text)."""
    blocks, opened, info, body = [], None, "", []
    for n, line in enumerate(lines, 1):
        if opened is None:
            m = re.match(r"^```\s*([A-Za-z0-9_+-]*)\s*$", line)
            if m:
                opened, info, body = n, m.group(1), []
        elif line.strip() == "```":
            blocks.append((opened, info, "\n".join(body)))
            opened = None
        else:
            body.append(line)
    return blocks


def kind_of(value):
    """patch, operation, or other: what a JSON block of the part is."""
    if isinstance(value, dict) and "operations" in value:
        return "patch"
    if isinstance(value, dict) and len(value) == 1 and next(iter(value)) in ("add", "replace", "remove"):
        return "operation"
    return "other"


def operations_of(value, kind):
    """ "replace:3 remove:1 add:3": the operations by their key, in the order they first appear."""
    items = value.get("operations", []) if kind == "patch" else [value]
    counts = collections.OrderedDict()
    for item in items if isinstance(items, list) else []:
        key = next(iter(item)) if isinstance(item, dict) and len(item) == 1 else "other"
        key = key if key in ("add", "replace", "remove") else "other"
        counts[key] = counts.get(key, 0) + 1
    return " ".join("%s:%d" % kv for kv in counts.items())


# ── A JSON Schema validator for the keywords the patch schema uses ──────────


def keywords(schema, found):
    """Every keyword of `schema` and of the schemas inside it."""
    if isinstance(schema, bool):
        return
    for key, value in schema.items():
        found.add(key)
        if key in ("properties", "$defs"):
            for sub in value.values():
                keywords(sub, found)
        elif key in ("oneOf", "anyOf"):
            for sub in value:
                keywords(sub, found)
        elif key in ("items", "not") or (key == "additionalProperties" and isinstance(value, dict)):
            keywords(value, found)


def is_type(value, name):
    if name == "object":
        return isinstance(value, dict)
    if name == "array":
        return isinstance(value, list)
    if name == "string":
        return isinstance(value, str)
    if name == "boolean":
        return isinstance(value, bool)
    if name == "null":
        return value is None
    number = isinstance(value, (int, float)) and not isinstance(value, bool)
    if name == "number":
        return number
    if name == "integer":
        return number and float(value).is_integer()
    raise SystemExit("type %s: not a type this script knows" % name)


def validate(value, schema, root, at="", where="#"):
    """The first failure of `value` against `schema`: (the instance's JSON Pointer, the keyword's place in the
    schema), or None when it is valid."""
    if schema is True:
        return None
    if schema is False:
        return (at, where)
    if "$ref" in schema:
        ref = schema["$ref"]
        if not ref.startswith("#/"):
            raise SystemExit("$ref %s: only references into the schema itself are followed" % ref)
        target = root
        for step in ref[2:].split("/"):
            target = target[step.replace("~1", "/").replace("~0", "~")]
        failure = validate(value, target, root, at, ref)
        if failure:
            return failure
    if "type" in schema and not is_type(value, schema["type"]):
        return (at, where + "/type")
    if "enum" in schema and value not in schema["enum"]:
        return (at, where + "/enum")
    if "pattern" in schema and isinstance(value, str) and not re.search(schema["pattern"], value):
        return (at, where + "/pattern")
    if isinstance(value, dict):
        for name in schema.get("required", []):
            if name not in value:
                return (at, where + "/required")
        properties = schema.get("properties", {})
        for name, item in value.items():
            here = at + "/" + name.replace("~", "~0").replace("/", "~1")
            if name in properties:
                failure = validate(item, properties[name], root, here, where + "/properties/" + name)
            else:
                failure = validate(item, schema.get("additionalProperties", True), root, here, where + "/additionalProperties")
            if failure:
                return failure
    if isinstance(value, list):
        if len(value) < schema.get("minItems", 0):
            return (at, where + "/minItems")
        if "items" in schema:
            for i, item in enumerate(value):
                failure = validate(item, schema["items"], root, "%s/%d" % (at, i), where + "/items")
                if failure:
                    return failure
    if "anyOf" in schema and all(validate(value, sub, root, at, "%s/anyOf/%d" % (where, i))
                                 for i, sub in enumerate(schema["anyOf"])):
        return (at, where + "/anyOf")
    if "oneOf" in schema:
        failures = [validate(value, sub, root, at, "%s/oneOf/%d" % (where, i)) for i, sub in enumerate(schema["oneOf"])]
        valid = [i for i, failure in enumerate(failures) if failure is None]
        if len(valid) != 1:
            # Of an alternative that goes deeper than the item itself, the failure there says more.
            deeper = [f for f in failures if f and f[0] != at]
            return deeper[0] if len(valid) == 0 and len(deeper) == 1 else (at, where + "/oneOf")
    if "not" in schema and validate(value, schema["not"], root, at, where + "/not") is None:
        return (at, where + "/not")
    return None


def schema_check(schema):
    """None when validate() applies every keyword of `schema` that asserts something; else why it does not."""
    found = set()
    keywords(schema, found)
    unknown = sorted(k for k in found if k not in KEYWORDS_APPLIED + KEYWORDS_WITHOUT_EFFECT and not k.startswith("x-"))
    return "keywords this script does not apply: " + ", ".join(unknown) if unknown else None


# ── One example ──────────────────────────────────────────────────────────────


def run_example(tool, work, xsd, fixture, schema, usable, block):
    line, text, value, kind = block
    row = collections.OrderedDict()
    row["line"] = line
    row["lines"] = text.count("\n") + 1
    row["sha256"] = hashlib.sha256(text.encode("utf-8")).hexdigest()
    row["kind"] = kind
    row["operations"] = operations_of(value, kind)
    for column in ("schema", "schema_instance", "schema_keyword", "mirage", "refusal", "refused_operation", "notes", "changed",
                   "converts", "xsd"):
        row[column] = ""

    if usable:
        item = schema["$defs"]["PatchType"]["properties"]["operations"]["items"]
        failure = (validate(value, schema, schema) if kind == "patch"
                   else validate(value, item, schema, where="#/$defs/PatchType/properties/operations/items"))
        row["schema"] = "valid" if failure is None else "invalid"
        if failure:
            row["schema_instance"], row["schema_keyword"] = failure[0] or "/", failure[1]
    else:
        row["schema"] = "not validated"

    patch = value if kind == "patch" else dict(WRAPPER, operations=[value])
    stem = os.path.join(work, "example-%d" % line)
    with open(stem + ".patch.json", "w", encoding="utf-8") as f:
        json.dump(patch, f)
    code, _, err = rv.run([tool, "patch", fixture, stem + ".patch.json", "-o", stem + ".json"])
    row["mirage"] = {0: "accepted", 1: "refused", 2: "no patch"}.get(code, "exit status %d" % code)
    row["notes"] = sum(1 for l in err.splitlines() if l.startswith("mirage_mpdjson: patch note"))
    if code != 0:
        m = re.search(r" \[([a-z-]+)\]$", err, re.M)
        row["refusal"] = m.group(1) if m else "?"
        m = re.search(r": operation (\d+) of \d+", err)
        row["refused_operation"] = m.group(1) if m else ""
        return row
    row["changed"] = "no" if rv.same_json(rv.load_json(stem + ".json"), rv.load_json(fixture)) else "yes"
    code, _, _ = rv.run([tool, "to-xml", stem + ".json", "-o", stem + ".mpd"])
    row["converts"] = "yes" if code == 0 else "no"
    if code == 0:
        code, _, _ = rv.run(["xmllint", "--nonet", "--noout", "--schema", xsd, stem + ".mpd"])
        row["xsd"] = "valid" if code == 0 else "invalid" if code in (3, 4) else "error %d" % code
    return row


def identity(tool, work, empty, path):
    """A vector's JSON MPD through a patch without operations: converted, and written back byte for byte?"""
    key = hashlib.sha256(path.encode()).hexdigest()[:16]
    before, after = os.path.join(work, key + ".json"), os.path.join(work, key + ".out.json")
    code, _, _ = rv.run([tool, "to-json", path, "-o", before])
    if code != 0:
        return "not converted"
    code, _, _ = rv.run([tool, "patch", before, empty, "-o", after])
    if code != 0:
        result = "refused"
    else:
        with open(before, "rb") as a, open(after, "rb") as b:
            result = "identical" if a.read() == b.read() else "differs"
    for f in (before, after):
        if os.path.exists(f):
            os.remove(f)
    return result


# ── The record ───────────────────────────────────────────────────────────────


def environment(args, clone, cache, how, tool, out, facts):
    lines = []
    w = lines.append
    redact = rv.redactor(clone, cache)

    def fact(cmd, stderr=False):
        code, o, e = rv.run(cmd)
        w("$ " + redact(" ".join(cmd)))
        for line in ((o + e) if stderr else o).rstrip().splitlines():
            w(redact(line))
        w("")

    w("# mirage_mpdjson patch over the patch examples of the draft's text: the environment")
    w("")
    now = datetime.datetime.now(datetime.timezone.utc)
    w("date (UTC): %s" % now.strftime("%Y-%m-%dT%H:%M:%SZ"))
    w("date (local): %s" % now.astimezone().strftime("%Y-%m-%d %H:%M:%S %z"))
    w("command: python3 -I eval/json-mpd/run_patch_examples.py " + redact(" ".join(args)))
    w("")
    w("## Mirage")
    w("")
    w("commit: %s" % rv.git(rv.REPO, "rev-parse", "HEAD"))
    dirty = rv.git(rv.REPO, "status", "--porcelain")
    w("working tree: %s" % ("clean" if not dirty else "NOT CLEAN (--allow-dirty):"))
    for line in dirty.splitlines():
        w("  " + line)
    w("tool: %s" % redact(os.path.realpath(tool)))
    w("tool SHA-256: %s" % rv.sha256(tool))
    cmake = os.path.join(os.path.dirname(os.path.realpath(tool)), "CMakeCache.txt")
    compiler = None
    if os.path.exists(cmake):
        with open(cmake, "r", encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith(("CMAKE_BUILD_TYPE:", "MIRAGE_HEADLESS:")):
                    w("build: " + line.strip())
                if line.startswith("CMAKE_CXX_COMPILER:"):
                    compiler = line.strip().split("=", 1)[1]
    w("")
    if compiler:
        fact([compiler, "--version"])
    w("## The specification")
    w("")
    w("repository: %s" % rv.URL)
    w("tag: %s" % rv.TAG)
    w("commit: %s" % rv.COMMIT)
    w("clone: %s" % how)
    w("verified: HEAD and the tag are that commit; git status reports nothing under spec/, schemas/ and test-vectors/")
    for name in (SPEC, PATCH_SCHEMA, MPD_XSD):
        w("%s: SHA-256 %s" % (name, rv.sha256(os.path.join(clone, name))))
    for line in facts:
        w(line)
    w("")
    w("## The fixture")
    w("")
    w("FIXTURE of the script, a JSON MPD written for it: SHA-256 %s of its text as written to the temporary directory"
      % facts.fixture_sha256)
    w("its XML against %s: %s" % (MPD_XSD, facts.fixture_xsd))
    w("")
    w("## Tools")
    w("")
    fact(["sw_vers"])
    fact(["uname", "-m"])
    fact(["xmllint", "--version"], stderr=True)
    w("python: %s" % sys.version.split()[0])
    w("the JSON Schema validator: validate() of the script; \"pattern\" by Python's re.search")
    fact(["git", "--version"])
    with open(os.path.join(out, "environment.txt"), "w", encoding="ascii", newline="\n") as f:
        f.write(rv.plain_lines(lines))


class Facts(list):
    fixture_sha256 = ""
    fixture_xsd = ""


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
    if rv.git(rv.REPO, "status", "--porcelain") and not dirty_ok:
        raise SystemExit("the repository's working tree is not clean: commit first, so that the record names a commit "
                         "that holds the code it ran (or --allow-dirty)")

    clone, cache, how = rv.pinned_clone(opts["--cache"], opts["--clone"])
    if rv.git(clone, "status", "--porcelain", "--", "spec"):
        raise SystemExit("spec/ of %s differs from the commit" % clone)
    xsd = os.path.join(clone, MPD_XSD)

    with open(os.path.join(clone, SPEC), "r", encoding="utf-8") as f:
        lines = f.read().split("\n")
    first, last = part_lines(lines)
    blocks = fenced_blocks(lines)
    inside = [b for b in blocks if first <= b[0] <= last]
    examples, other_json, not_json = [], 0, 0
    for line, info, text in inside:
        if info != "json":
            continue
        try:
            value = json.loads(text)
        except ValueError:
            not_json += 1
            continue
        kind = kind_of(value)
        if kind == "other":
            other_json += 1
        else:
            examples.append((line, text, value, kind))
    # Patch documents and operations the text may give outside the part.
    outside = 0
    for line, info, text in blocks:
        if info == "json" and not first <= line <= last:
            try:
                outside += kind_of(json.loads(text)) != "other"
            except ValueError:
                pass

    schema = rv.load_json(os.path.join(clone, PATCH_SCHEMA))
    unusable = schema_check(schema)
    sel_pattern = schema["$defs"]["xpath"]["pattern"]

    os.makedirs(out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="mirage-json-patch-")
    try:
        fixture = os.path.join(work, "fixture.json")
        with open(fixture, "w", encoding="utf-8") as f:
            json.dump(FIXTURE, f, indent=2)
            f.write("\n")
        facts = Facts()
        facts.fixture_sha256 = rv.sha256(fixture)
        code, _, err = rv.run([tool, "to-xml", fixture, "-o", os.path.join(work, "fixture.mpd")])
        if code != 0:
            raise SystemExit("the fixture does not convert: %s" % err.strip())
        code, _, _ = rv.run(["xmllint", "--nonet", "--noout", "--schema", xsd, os.path.join(work, "fixture.mpd")])
        facts.fixture_xsd = "valid" if code == 0 else "invalid" if code in (3, 4) else "error %d" % code
        if code != 0:
            raise SystemExit("the fixture's XML is not valid against the MPD XSD of the tag")
        facts.append("the part \"%s\": lines %d to %d of %s" % (PART, first, last, SPEC))
        facts.append("the patch JSON Schema: %s" % (unusable or "every keyword that asserts something is applied by validate()"))

        given = [os.path.abspath(a) if i and argv[i] in ("--cache", "--clone") else a for i, a in enumerate(argv[1:])]
        environment(given, clone, cache, how, tool, out, facts)

        rows = [run_example(tool, work, xsd, fixture, schema, unusable is None, b) for b in examples]

        empty = os.path.join(work, "empty.patch.json")
        with open(empty, "w", encoding="utf-8") as f:
            json.dump({"operations": []}, f)
        paths = rv.vector_paths(clone)
        with concurrent.futures.ThreadPoolExecutor(int(opts["--jobs"])) as pool:
            identities = list(pool.map(lambda p: identity(tool, work, empty, p), paths))
    finally:
        shutil.rmtree(work, ignore_errors=True)

    rv.tsv(os.path.join(out, "examples.tsv"), list(rows[0].keys()) if rows else ["line"], [list(r.values()) for r in rows])

    def count(column, of=None):
        return dict(collections.Counter(r[column] for r in rows if r[column] != "" and (of is None or r["kind"] == of)))

    summary = collections.OrderedDict()
    summary["draft"] = {"repository": rv.URL, "tag": rv.TAG, "commit": rv.COMMIT}
    summary["mirage_commit"] = rv.git(rv.REPO, "rev-parse", "HEAD")
    summary["patch_test_vectors_in_the_tag"] = "none: the examples of the text are what this run has"
    summary["part"] = {"heading": PART, "first_line": first, "last_line": last}
    summary["fenced_blocks_in_the_part"] = collections.OrderedDict([
        ("all", len(inside)),
        ("by_info_string", dict(collections.Counter(info or "(none)" for _, info, _ in inside))),
        ("json_that_is_a_patch_document", sum(1 for e in examples if e[3] == "patch")),
        ("json_that_is_one_operation", sum(1 for e in examples if e[3] == "operation")),
        ("json_that_is_neither", other_json),
        ("marked_json_and_not_json", not_json)])
    summary["patch_documents_and_operations_in_json_blocks_outside_the_part"] = outside
    summary["examples"] = len(rows)
    summary["examples_for_which_the_text_gives_an_mpd_to_apply_them_to"] = 0
    summary["examples_for_which_the_text_gives_the_expected_mpd"] = 0
    summary["mirage_result_compared_with_an_expected_mpd"] = "not compared: the text gives none (other JSON blocks in the part: %d)" % other_json
    summary["operations_in_the_examples"] = dict(collections.Counter(
        key for r in rows for item in r["operations"].split() for key in [item.split(":")[0]] * int(item.split(":")[1])))
    summary["schema_validation"] = collections.OrderedDict([
        ("validator", "validate() of the script" if unusable is None else "not validated: " + unusable),
        ("all", count("schema")), ("patch_documents", count("schema", "patch")), ("operations", count("schema", "operation")),
        ("invalid_by_keyword", dict(collections.Counter(r["schema_keyword"] for r in rows if r["schema"] == "invalid")))])
    summary["sel_pattern_of_the_patch_schema"] = collections.OrderedDict([
        ("probes", "strings of the script's own, not of the specification"),
        ("searched_as_json_schema_applies_a_pattern", collections.OrderedDict(
            (json.dumps(p), bool(re.search(sel_pattern, p))) for p in PROBES)),
        ("matched_whole_as_xml_schema_applies_it", collections.OrderedDict(
            (json.dumps(p), bool(re.fullmatch(sel_pattern, p))) for p in PROBES))])
    summary["mirage"] = collections.OrderedDict([
        ("applied_to", "the script's FIXTURE; an operation wrapped in a patch document that names it"),
        ("all", count("mirage")), ("patch_documents", count("mirage", "patch")), ("operations", count("mirage", "operation")),
        ("refused_by_reason", count("refusal")),
        ("accepted_and_the_mpd_changed", count("changed")),
        ("accepted_and_converted_by_to_xml", count("converts")),
        ("accepted_and_xsd_valid_when_converted", count("xsd")),
        ("patch_notes", sum(r["notes"] for r in rows if isinstance(r["notes"], int)))])
    summary["schema_invalid_and_accepted_by_mirage"] = sum(1 for r in rows if r["schema"] == "invalid" and r["mirage"] == "accepted")
    summary["schema_valid_and_refused_by_mirage"] = sum(1 for r in rows if r["schema"] == "valid" and r["mirage"] != "accepted")
    summary["patch_without_operations_over_the_vectors"] = collections.OrderedDict([
        ("vectors", len(paths)), ("results", dict(collections.Counter(identities)))])
    with open(os.path.join(out, "summary.json"), "w", encoding="ascii", newline="\n") as f:
        json.dump(summary, f, indent=2)
        f.write("\n")
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
