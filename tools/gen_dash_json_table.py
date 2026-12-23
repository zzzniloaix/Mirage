#!/usr/bin/env python3
"""The table src/DashJsonModelTable.inc, made from the MPEG-DASH XSD of the one
draft Mirage reads (DECISIONS.md D-141, point 5): tag v0.9-cr, commit 3ea53ad of
Dash-Industry-Forum/dash-json-schema. The XSD files are not in this repository
(point 4); this script and the table it writes are.

usage: python3 -I tools/gen_dash_json_table.py <clone> [-o FILE] [--check FILE]

  <clone>       a clone of the specification's repository whose HEAD is the
                pinned commit and whose schemas/xsd is unchanged; both are
                verified with git before a file is read
  -o FILE       write the table to FILE (default: standard output)
  --check FILE  write nothing; exit 0 if FILE is byte for byte what would be
                written, 1 if not

It reads schemas/xsd/DASH-MPD.xsd, DASH-MPD-UP.xsd and xlink.xsd as data, with
the standard library's XML parser, and runs nothing from the clone. What it
understands of XML Schema is what these three files use: named and anonymous
complex and simple types, xs:sequence and xs:choice, xs:any with
namespace="##other", extension of complex and of simple content, attributes
with use, default and fixed, references to the XLink attributes,
xs:restriction, xs:list and xs:union of simple types, the whiteSpace facet.
Anything else it stops at, with the place: a table made by guessing would be
worse than none.

Standard library only. Run it isolated (-I), with the paths as arguments.
"""
import hashlib
import os
import subprocess
import sys
import xml.etree.ElementTree as ET

TAG = "v0.9-cr"
COMMIT = "3ea53adae4aa9296c534aed53122bb05b5f1605e"
FILES = ("DASH-MPD.xsd", "DASH-MPD-UP.xsd", "xlink.xsd")

XS = "http://www.w3.org/2001/XMLSchema"
DASH = "urn:mpeg:dash:schema:mpd:2011"
PREFIX = {DASH: "", "urn:mpeg:dash:schema:urlparam:2016": "up:", "http://www.w3.org/1999/xlink": "xlink:", XS: "xs:"}

# The built-in types, by what an atomic value of each is in JSON (the draft's
# "Built-in Type Mapping") and by their whiteSpace facet (XML Schema part 2).
INTEGERS = ("integer", "int", "long", "short", "byte", "unsignedInt", "unsignedLong", "unsignedShort",
            "unsignedByte", "nonNegativeInteger", "positiveInteger", "negativeInteger", "nonPositiveInteger")
NUMBERS = ("double", "float")     # xs:decimal is not used by the schema: its digits would need another path
STRINGS = ("anyURI", "duration", "dateTime", "date", "time", "token", "language", "ID", "IDREF", "NCName",
           "Name", "NMTOKEN", "QName", "base64Binary", "hexBinary")
UNBOUNDED = 0xFFFFFFFF


class Stop(Exception):
    pass


def xs(tag):
    return "{%s}%s" % (XS, tag)


def local(el):
    return el.tag.split("}", 1)[1] if el.tag.startswith("{") else el.tag


class Simple:
    def __init__(self, name, variety, json, space, builtin, refs=()):
        self.name, self.variety, self.json, self.space, self.builtin = name, variety, json, space, builtin
        self.refs = list(refs)      # List: the item type; Union: the member types (indices of simples)


class Attribute:
    def __init__(self, ns, name, simple, required, default, fixed):
        self.ns, self.name, self.simple, self.required, self.default, self.fixed = ns, name, simple, required, default, fixed


class Particle:
    def __init__(self, name, complex_, simple, lo, hi, choice):
        self.name, self.complex, self.simple, self.min, self.max, self.choice = name, complex_, simple, lo, hi, choice


class Complex:
    def __init__(self, name):
        self.name = name
        self.base = -1
        self.attributes = []
        self.particles = []
        self.simple_content = -1
        self.mixed = False
        self.any_attribute = False


class Schema:
    def __init__(self):
        self.types = {}        # (namespace, name) -> (element, context)
        self.attributes = {}   # (namespace, name) -> (element, context): the global attributes
        self.root = None       # the type of the element MPD
        self.simples = []
        self.simple_index = {}
        self.complexes = []
        self.complex_index = {}
        self.choices = 0

    # ── Reading the files ────────────────────────────────────────────────────

    def load(self, path):
        prefixes = {}
        root = None
        for event, item in ET.iterparse(path, events=("start-ns", "start")):
            if event == "start-ns":
                if root is None:
                    prefixes[item[0]] = item[1]
            elif root is None:
                root = item
        if root is None or root.tag != xs("schema"):
            raise Stop("%s: not an XML Schema document" % path)
        target = root.get("targetNamespace")
        if root.get("elementFormDefault") not in ("qualified", None) or (target == DASH and root.get("elementFormDefault") != "qualified"):
            raise Stop("%s: elementFormDefault is not qualified" % path)
        if root.get("attributeFormDefault", "unqualified") != "unqualified":
            raise Stop("%s: attributeFormDefault is not unqualified" % path)
        context = (target, prefixes, os.path.basename(path))
        for child in root:
            kind, name = local(child), child.get("name")
            if kind in ("complexType", "simpleType"):
                self.types[(target, name)] = (child, context)
            elif kind == "attribute":
                self.attributes[(target, name)] = (child, context)
            elif kind == "element":
                if target == DASH:
                    if name != "MPD" or self.root is not None or not child.get("type"):
                        raise Stop("%s: a global element other than MPD with a named type" % path)
                    self.root = self.qname(child.get("type"), context)
            elif kind in ("import", "annotation", "attributeGroup", "group"):
                pass    # a group is not read: a type that refers to one is stopped at
            else:
                raise Stop("%s: xs:%s at the top level is not understood" % (path, kind))

    @staticmethod
    def qname(text, context):
        target, prefixes, _ = context
        if ":" in text:
            prefix, name = text.split(":", 1)
            if prefix not in prefixes:
                raise Stop("%s: the prefix of %s is not declared" % (context[2], text))
            return (prefixes[prefix], name)
        return (prefixes.get("", target), text)

    @staticmethod
    def shown(ref):
        ns, name = ref
        if ns not in PREFIX:
            raise Stop("a type of the namespace %s, which has no prefix here" % ns)
        return PREFIX[ns] + name

    # ── Simple types ─────────────────────────────────────────────────────────

    def add_simple(self, simple):
        self.simples.append(simple)
        return len(self.simples) - 1

    def builtin(self, name):
        if name in INTEGERS:
            return Simple("xs:" + name, "Atomic", "Integer", "Collapse", name)
        if name in NUMBERS:
            return Simple("xs:" + name, "Atomic", "Number", "Collapse", name)
        if name == "boolean":
            return Simple("xs:" + name, "Atomic", "Boolean", "Collapse", name)
        if name == "string":
            return Simple("xs:" + name, "Atomic", "String", "Preserve", name)
        if name == "normalizedString":
            return Simple("xs:" + name, "Atomic", "String", "Replace", name)
        if name in STRINGS:
            return Simple("xs:" + name, "Atomic", "String", "Collapse", name)
        raise Stop("the built-in type xs:%s is not understood" % name)

    def simple(self, ref):
        """The index of the simple type `ref`; None if `ref` names a complex type."""
        if ref in self.simple_index:
            return self.simple_index[ref]
        if ref[0] == XS:
            index = self.add_simple(self.builtin(ref[1]))
        else:
            if ref not in self.types:
                raise Stop("the type %s is not defined in the files read" % self.shown(ref))
            el, context = self.types[ref]
            if local(el) != "simpleType":
                return None
            index = self.simple_of(el, context, self.shown(ref))
        self.simple_index[ref] = index
        return index

    def simple_ref(self, text, context, what):
        index = self.simple(self.qname(text, context))
        if index is None:
            raise Stop("%s: %s is not a simple type" % (what, text))
        return index

    def simple_of(self, el, context, name):
        """The simple type defined by the xs:simpleType `el`, added under `name`."""
        kinds = [c for c in el if local(c) != "annotation"]
        if len(kinds) != 1:
            raise Stop("%s: a simple type with %d definitions" % (name, len(kinds)))
        body = kinds[0]
        if local(body) == "restriction":
            if not body.get("base"):
                raise Stop("%s: a restriction without base" % name)
            base = self.simples[self.simple_ref(body.get("base"), context, name)]
            space = base.space
            for facet in body:
                if local(facet) == "whiteSpace":
                    space = {"preserve": "Preserve", "replace": "Replace", "collapse": "Collapse"}[facet.get("value")]
                elif local(facet) not in ("enumeration", "pattern", "minInclusive", "maxInclusive", "minExclusive",
                                          "maxExclusive", "minLength", "maxLength", "length", "annotation"):
                    raise Stop("%s: the facet xs:%s is not understood" % (name, local(facet)))
            return self.add_simple(Simple(name, base.variety, base.json, space, base.builtin, base.refs))
        if local(body) == "list":
            if body.get("itemType"):
                item = self.simple_ref(body.get("itemType"), context, name)
            else:
                item = self.simple_of(self.only(body, "simpleType", name), context, name + "/item")
            if self.simples[item].variety == "List":
                raise Stop("%s: a list of lists" % name)
            return self.add_simple(Simple(name, "List", "String", "Collapse", "", [item]))
        if local(body) == "union":
            members = [self.simple_ref(m, context, name) for m in (body.get("memberTypes") or "").split()]
            for i, inner in enumerate(c for c in body if local(c) == "simpleType"):
                members.append(self.simple_of(inner, context, "%s/member%d" % (name, i + 1)))
            if not members:
                raise Stop("%s: a union without members" % name)
            return self.add_simple(Simple(name, "Union", "String", "Collapse", "", members))
        raise Stop("%s: xs:%s in a simple type is not understood" % (name, local(body)))

    @staticmethod
    def only(el, kind, name):
        found = [c for c in el if local(c) == kind]
        if len(found) != 1:
            raise Stop("%s: expected one xs:%s" % (name, kind))
        return found[0]

    # ── Complex types ────────────────────────────────────────────────────────

    def complex(self, ref):
        if ref in self.complex_index:
            index = self.complex_index[ref]
            if index is None:
                raise Stop("the type %s is defined by itself" % self.shown(ref))
            return index
        if ref not in self.types:
            raise Stop("the type %s is not defined in the files read" % self.shown(ref))
        el, context = self.types[ref]
        self.complex_index[ref] = None
        index = self.complex_of(el, context, self.shown(ref))
        self.complex_index[ref] = index
        return index

    def complex_of(self, el, context, name):
        # The type gets its index before its content is read, so that the
        # types are numbered in the order they are met, a base before the
        # types that extend it only where it was met first.
        c = Complex(name)
        self.complexes.append(c)
        index = len(self.complexes) - 1
        c.mixed = el.get("mixed") == "true"
        for flag in ("abstract", "block", "final"):
            if el.get(flag) not in (None, "false"):
                raise Stop("%s: %s is not understood" % (name, flag))
        body = el
        for child in el:
            kind = local(child)
            if kind in ("simpleContent", "complexContent"):
                if child.get("mixed") == "true":
                    c.mixed = True
                inner = [x for x in child if local(x) != "annotation"]
                if len(inner) != 1 or local(inner[0]) != "extension":
                    raise Stop("%s: xs:%s other than by extension is not understood" % (name, kind))
                body = inner[0]
                base = self.qname(body.get("base"), context)
                simple = self.simple(base)
                if kind == "simpleContent" and simple is not None:
                    c.simple_content = simple
                else:
                    c.base = self.complex(base)
                    b = self.complexes[c.base]
                    if kind == "simpleContent" and b.simple_content < 0:
                        raise Stop("%s: simple content from a type that has none" % name)
                    c.attributes = [Attribute(a.ns, a.name, a.simple, a.required, a.default, a.fixed) for a in b.attributes]
                    c.particles = [Particle(p.name, p.complex, p.simple, p.min, p.max, p.choice) for p in b.particles]
                    c.simple_content, c.any_attribute = b.simple_content, b.any_attribute
                    c.mixed = c.mixed or b.mixed
        for child in body:
            kind = local(child)
            if kind in ("sequence", "choice"):
                self.group(child, context, c, 1, 1, 0)
            elif kind == "attribute":
                self.attribute(child, context, c)
            elif kind == "anyAttribute":
                if child.get("namespace") != "##other":
                    raise Stop("%s: xs:anyAttribute of a namespace other than ##other" % name)
                c.any_attribute = True
            elif kind not in ("annotation", "simpleContent", "complexContent"):
                raise Stop("%s: xs:%s is not understood" % (name, kind))
        names = [p.name for p in c.particles]
        for n in names:
            if names.count(n) > 1:
                raise Stop("%s: %s twice in one content model" % (name, n or "xs:any"))
        return index

    @staticmethod
    def occurs(el):
        lo = int(el.get("minOccurs", "1"))
        hi = el.get("maxOccurs", "1")
        return lo, (UNBOUNDED if hi == "unbounded" else int(hi))

    def group(self, group, context, c, lo, hi, choice):
        """The particles of a sequence or a choice that itself occurs `lo` to
        `hi` times: each element's own occurrence times the group's, and none
        required in a choice of several."""
        glo, ghi = self.occurs(group)
        lo, hi = lo * glo, (UNBOUNDED if UNBOUNDED in (hi, ghi) else hi * ghi)
        members = [x for x in group if local(x) != "annotation"]
        if local(group) == "choice":
            if choice:
                raise Stop("%s: a choice in a choice" % c.name)
            if len(members) > 1:
                self.choices += 1
                choice = self.choices
                lo = 0
        for child in members:
            kind = local(child)
            if kind in ("sequence", "choice"):
                self.group(child, context, c, lo, hi, choice)
                continue
            elo, ehi = self.occurs(child)
            plo, phi = lo * elo, (UNBOUNDED if UNBOUNDED in (hi, ehi) else hi * ehi)
            if kind == "any":
                if child.get("namespace") != "##other":
                    raise Stop("%s: xs:any of a namespace other than ##other" % c.name)
                c.particles.append(Particle("", -1, -1, plo, phi, choice))
            elif kind == "element":
                name = child.get("name")
                if not name or child.get("ref") or child.get("substitutionGroup") or child.get("form"):
                    raise Stop("%s: an element by reference, in a substitution group or with a form" % c.name)
                if child.get("type"):
                    ref = self.qname(child.get("type"), context)
                    simple = self.simple(ref)
                    complex_ = -1 if simple is not None else self.complex(ref)
                else:
                    inner = [x for x in child if local(x) != "annotation"]
                    if len(inner) != 1 or local(inner[0]) not in ("complexType", "simpleType"):
                        raise Stop("%s: the element %s has no type" % (c.name, name))
                    anonymous = "%s/%s" % (c.name, name)
                    if local(inner[0]) == "complexType":
                        simple, complex_ = None, self.complex_of(inner[0], context, anonymous)
                    else:
                        simple, complex_ = self.simple_of(inner[0], context, anonymous), -1
                c.particles.append(Particle(name, complex_, -1 if simple is None else simple, plo, phi, choice))
            else:
                raise Stop("%s: xs:%s in a content model is not understood" % (c.name, kind))

    def attribute(self, a, context, c):
        use = a.get("use", "optional")
        if a.get("ref"):
            ref = self.qname(a.get("ref"), context)
            if ref not in self.attributes:
                raise Stop("%s: the attribute %s is not defined in the files read" % (c.name, a.get("ref")))
            decl, dcontext = self.attributes[ref]
            if not decl.get("type"):
                raise Stop("%s: the attribute %s has no named type" % (c.name, a.get("ref")))
            ns, name = ref
            simple = self.simple_ref(decl.get("type"), dcontext, c.name)
        else:
            ns, name = "", a.get("name")
            if a.get("form"):
                raise Stop("%s: the attribute %s has a form" % (c.name, name))
            if a.get("type"):
                simple = self.simple_ref(a.get("type"), context, c.name)
            else:
                inner = [x for x in a if local(x) == "simpleType"]
                if len(inner) == 1:
                    simple = self.simple_of(inner[0], context, "%s/@%s" % (c.name, name))
                elif use == "prohibited":
                    simple = -1
                else:
                    raise Stop("%s: the attribute %s has no type" % (c.name, name))
        have = [i for i, x in enumerate(c.attributes) if (x.ns, x.name) == (ns, name)]
        if use == "prohibited":
            # Declared only to forbid it: the type has no such attribute.
            for i in have:
                del c.attributes[i]
            return
        made = Attribute(ns, name, simple, use == "required", a.get("default"), a.get("fixed"))
        if have:
            c.attributes[have[0]] = made
        else:
            c.attributes.append(made)

    # ── The table ────────────────────────────────────────────────────────────

    def build(self):
        if self.root is None:
            raise Stop("no element MPD")
        self.root_index = self.complex(self.root)
        # Every other named type of the DASH schema, in the file's order: a
        # type no element uses is still a type of the schema.
        for ref, (el, _) in list(self.types.items()):
            if ref[0] == DASH:
                if local(el) == "complexType":
                    self.complex(ref)
                else:
                    self.simple(ref)


def literal(text):
    if text is None:
        return '""'
    out = '"'
    for ch in text:
        if ch in '"\\':
            out += "\\" + ch
        elif " " <= ch <= "~":
            out += ch
        else:
            raise Stop("a character outside printable ASCII in %r" % text)
    return out + '"'


def flag(value):
    return "true" if value else "false"


def render(schema, hashes):
    out = []
    w = out.append
    w("// GENERATED by tools/gen_dash_json_table.py: do not edit; regenerate (docs/JSON_MPD.md).")
    w("//")
    w("// The types of the MPEG-DASH MPD schema as the JSON representation of the MPD")
    w("// needs them (src/DashJsonModel.h; DECISIONS.md D-141, point 5), made from the")
    w("// XSD files of Dash-Industry-Forum/dash-json-schema at")
    w("//   tag    %s" % TAG)
    w("//   commit %s" % COMMIT)
    for name, digest in hashes:
        w("//   schemas/xsd/%s" % name)
        w("//     SHA-256 %s" % digest)
    w("// The XSD files themselves are not in this repository (D-141, point 4).")
    w("//")
    w("// Included once, by src/DashJsonModel.cpp, inside namespace dashjson::schema.")
    w("")
    w("constexpr std::string_view kTableTag    = %s;" % literal(TAG))
    w("constexpr std::string_view kTableCommit = %s;" % literal(COMMIT))
    w("")
    w("// The files the table was made from: name, SHA-256.")
    w("constexpr XsdFile kXsdFiles[] = {")
    for name, digest in hashes:
        w("    { %s, %s }," % (literal(name), literal(digest)))
    w("};")
    w("")

    refs = []
    w("// The simple types: name, variety, what an atomic value is in JSON, the")
    w("// whiteSpace facet, the built-in type an atomic one restricts, and where in")
    w("// kRefs a list's item type or a union's member types stand (first, count).")
    w("constexpr Simple kSimples[] = {")
    for i, s in enumerate(schema.simples):
        first = len(refs)
        refs.extend(s.refs)
        w("    /* %3d */ { %s, Variety::%s, Json::%s, Space::%s, %s, %d, %d }," % (
            i, literal(s.name), s.variety, s.json, s.space, literal(s.builtin), first if s.refs else 0, len(s.refs)))
    w("};")
    w("")
    w("// Indices of kSimples: list items and union members.")
    w("constexpr int kRefs[] = { %s };" % ", ".join(str(r) for r in refs) if refs else "constexpr int kRefs[] = { -1 };")
    w("")

    attributes, particles = [], []
    rows = []
    for c in schema.complexes:
        rows.append((c, len(attributes), len(particles)))
        attributes.extend((c, a) for a in c.attributes)
        particles.extend((c, p) for p in c.particles)

    w("// The attributes of each complex type, inherited ones first, in the schema's")
    w("// order: namespace (\"\" = none), name, simple type, required, has a default,")
    w("// the default, has a fixed value, the fixed value.")
    w("constexpr Attribute kAttributes[] = {")
    last = None
    for c, a in attributes:
        if c is not last:
            w("    // %s" % c.name)
            last = c
        w("    { %s, %s, %d, %s, %s, %s, %s, %s }," % (
            literal(a.ns), literal(a.name), a.simple, flag(a.required), flag(a.default is not None), literal(a.default),
            flag(a.fixed is not None), literal(a.fixed)))
    w("};")
    w("")
    w("// The content model of each complex type, inherited particles first, in the")
    w("// schema's order: element name (\"\" = xs:any, elements of other namespaces),")
    w("// its complex type or -1, its simple type or -1, minimum and maximum")
    w("// occurrence (kUnbounded), and the xs:choice it is an alternative of (0 = none).")
    w("constexpr Particle kParticles[] = {")
    last = None
    for c, p in particles:
        if c is not last:
            w("    // %s" % c.name)
            last = c
        w("    { %s, %d, %d, %d, %s, %d }," % (
            literal(p.name), p.complex, p.simple, p.min, "kUnbounded" if p.max == UNBOUNDED else str(p.max), p.choice))
    w("};")
    w("")
    w("// The complex types: name, the type it extends or -1, its attributes and its")
    w("// particles (first, count), the simple type of its text or -1, mixed content,")
    w("// xs:anyAttribute.")
    w("constexpr Complex kComplexes[] = {")
    for i, (c, afirst, pfirst) in enumerate(rows):
        w("    /* %3d */ { %s, %d, %d, %d, %d, %d, %d, %s, %s }," % (
            i, literal(c.name), c.base, afirst, len(c.attributes), pfirst, len(c.particles), c.simple_content,
            flag(c.mixed), flag(c.any_attribute)))
    w("};")
    w("")
    w("// The type of the root element, MPD.")
    w("constexpr int kRoot = %d;" % schema.root_index)
    w("")

    shapes = {}
    for c in schema.complexes:
        for p in c.particles:
            if p.name:
                shapes.setdefault(p.name, set()).add(p.max > 1)
    w("// Every child element name of the schema: an array in JSON wherever it stands")
    w("// (maxOccurs above 1), a single value wherever it stands, or one or the other")
    w("// by the type of its parent.")
    w("constexpr ElementName kElementNames[] = {")
    for name in sorted(shapes):
        shape = "ByParent" if len(shapes[name]) == 2 else ("Array" if True in shapes[name] else "Singleton")
        w("    { %s, Shape::%s }," % (literal(name), shape))
    w("};")
    return "\n".join(out) + "\n"


def git(clone, *args):
    # No hook, no file-system monitor and no pager of the clone's own configuration is run.
    cmd = ["git", "-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", "-C", clone, "--no-pager"] + list(args)
    done = subprocess.run(cmd, capture_output=True, text=True)
    if done.returncode != 0:
        raise Stop("git %s: %s" % (" ".join(args), done.stderr.strip()))
    return done.stdout.strip()


def main(argv):
    out_path = check_path = None
    positional = []
    i = 1
    while i < len(argv):
        if argv[i] in ("-o", "--check") and i + 1 < len(argv):
            if argv[i] == "-o":
                out_path = argv[i + 1]
            else:
                check_path = argv[i + 1]
            i += 2
        elif argv[i].startswith("-"):
            sys.stderr.write(__doc__)
            return 2
        else:
            positional.append(argv[i])
            i += 1
    if len(positional) != 1:
        sys.stderr.write(__doc__)
        return 2
    clone = positional[0]
    try:
        head = git(clone, "rev-parse", "HEAD")
        if head != COMMIT:
            raise Stop("HEAD of %s is %s, not the pinned commit %s" % (clone, head, COMMIT))
        if git(clone, "rev-parse", TAG + "^{commit}") != COMMIT:
            raise Stop("the tag %s of %s is not the pinned commit" % (TAG, clone))
        if git(clone, "status", "--porcelain", "--", "schemas/xsd"):
            raise Stop("schemas/xsd of %s differs from the commit" % clone)
        schema = Schema()
        hashes = []
        for name in FILES:
            path = os.path.join(clone, "schemas", "xsd", name)
            with open(path, "rb") as f:
                hashes.append((name, hashlib.sha256(f.read()).hexdigest()))
            schema.load(path)
        schema.build()
        text = render(schema, hashes)
    except Stop as stop:
        sys.stderr.write("gen_dash_json_table.py: %s\n" % stop)
        return 2
    if check_path is not None:
        with open(check_path, "r", encoding="utf-8") as f:
            same = f.read() == text
        print("%s: %s" % (check_path, "as generated" if same else "NOT what the generator writes"))
        return 0 if same else 1
    if out_path is None:
        sys.stdout.write(text)
    else:
        with open(out_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
