# The JSON MPD in Mirage

Mirage reads the JSON representation of an MPEG-DASH MPD that the DASH Industry Forum has put out for review (`docs/DECISIONS.md` D-141). This file says which version, what is built and what is not, and where the text of that version does not decide and which reading Mirage takes.

## The version

- The document: "JSON Representation of DASH MPD", DASH-IF Community Review draft v0.9, the file `spec/dash-json.md` of the repository `Dash-Industry-Forum/dash-json-schema`.
- The pin: tag `v0.9-cr`, commit `3ea53ad`. No other version is read. The tools' help, their reports and the XML that `mirage_mpdjson to-xml` writes name it; in the code it is `dashjson::kDraftTag` and `dashjson::kDraftCommit` (`src/DashJson.h`).
- The draft is not a final specification: its review is open (D-141), and its text may change. A JSON MPD written to a later text may not be read, or may be read differently.
- The code is written from the text of that tag and from the Python code of an exploratory implementation that was itself written from the text (D-141, point 3). The reference implementation under `tools/` of the specification's repository was not read. The specification's test vectors, its JSON Schemas and the MPEG-DASH XSD files are not in this repository (point 4); every text in `tests/test_dash_json.cpp` was written for it.

## What is built

Work package 1 of D-141's order: JSON to XML, the tools, the check of equivalence.

- **`dashjson::to_xml`** (`src/DashJson.h`): the text of a JSON MPD to the text of an XML MPD, or an error with its place (the line and column of text that is not JSON, else a JSON Pointer to the value) and its reason, and notes for what was dropped or chosen. The JSON is read by the repository's reader (`src/JsonRead.h`, D-079); nothing was added to the build's dependencies.
- **`dashjson::looks_like_json`**: the detection. A text whose first byte that is not white space is `{` is taken for a JSON MPD. The draft defines no media type and no file extension, so neither is looked at.
- **`mirage_dashcheck` and `mirage_crosscheck`** read a JSON MPD: where they have fetched the MPD's text, a JSON MPD is converted in memory and read as the XML it converts to (`dashjson::read_mpd_text`, in `src/DashConformProbe.cpp` and `tools/mirage_crosscheck.cpp`). The report says so in a line, and in a member `mpd_input` of the JSON report that holds the draft's tag and commit and the conversion's notes. For an XML MPD nothing changes, neither what is printed nor the JSON report.
- **`mirage_mpdjson`** (`tools/mirage_mpdjson.cpp`, `src/MpdJsonCli.h`), with two subcommands:
  - `to-xml <JSON MPD>` writes the XML to standard output or, with `-o`, to a file, and the notes to standard error.
  - `check <XML MPD> <JSON MPD>` reads both with `dash::parse_mpd` (`src/DashMpd.h`), the JSON MPD converted in memory, and compares the two models field by field: the MPD's attributes, every Period, AdaptationSet and Representation with its descriptors and addressing, and every segment's address, byte range, number, times and length. Both are resolved against the XML MPD's address and listed at one clock. It prints each difference with its place. Exit status 0 when they are the same, 1 when they differ, 2 when they were not compared.
  - What `check` compares is what `dash::parse_mpd` reads, and no more: an element or attribute that the model does not hold (an EventStream, a Label, a ServiceDescription) is not compared, and the Segment Index of a SegmentBase Representation is not fetched.

### The XML it writes is not ordered as the XSD wants

`to_xml` writes child elements in the order of the JSON text's members. The draft leaves that order free ("there is no required ordering of properties within a JSON object"), and the MPD XSD wants its `xs:sequence`. So the XML is well-formed, and `dash::parse_mpd`, which finds elements by name wherever they stand, reads it; but it is **not guaranteed to validate against the MPD XSD**. Without the schema the converter also cannot tell what the draft's own converter tells from it: it decides attribute or element by the draft's naming convention (point 2 below).

The schema's part is behind one interface, `dashjson::Model`: for a property of an element, whether it is an attribute or a child element, the child element's own type and its place among its siblings, the place of the elements of other namespaces, which names are DASH names, and which elements have the fixed XLink attributes. This package has one implementation, `dashjson::naming_convention()`. The table generated from the XSD (D-141, point 5) is to be a second.

## What is not built yet

- **XML to JSON.** Nothing in Mirage writes a JSON MPD.
- **XSD-ordered, XSD-valid XML output**, and with it the generated table of element names, cardinalities and types.
- **Checks that need that table**: that a value has the type the schema gives it, that an array stands where the schema has `maxOccurs` above 1, that a required property is present, validation against the draft's JSON Schema, and the refusal of a namespace prefix that is a DASH name wherever the JSON alone does not show it (point 8 below).
- **MPD Patch documents** in JSON.
- **Remote element loading**: an `xlink:href` is written to the XML and not resolved.
- **Playback.** The player does not open a JSON MPD. The inspector's DASH check runs through the same code as `mirage_dashcheck` and so converts a JSON MPD too; its panel and its exports do not say so yet.
- **A measurement.** No run of this code over the specification's test vectors, and no timing, is committed: MEASUREMENT PENDING.

## Where the text does not decide

D-141, point 2: where the text does not decide, Mirage takes the reading under which every test vector of the tag converts and converts back without a change of content. Only one direction is built, so no committed record shows that yet (MEASUREMENT PENDING); the readings below are the exploratory implementation's, taken over, and those this direction needed besides. Each names the clause, by the heading it stands under in the text.

1. **Attributes of elements of another namespace.**
   - Extended Form: "`attributes` (optional): An array of local names that are XML attributes (not child elements)."
   - Extension Content Reconstruction: "If the property name is in the `attributes` list, emit it as an XML attribute: `prefix:name="value"`."
   - The text shows a qualified attribute on a DASH element (`cenc:default_KID` on ContentProtection) and says nothing of an attribute of an element that is itself of another namespace, where XML documents write it without a prefix.
   - Reading: under a prefix key in an element of the DASH namespace, a listed name with a primitive value is the attribute `prefix:name`. In an element of another namespace, a listed name of that namespace with a primitive value is that element's attribute, written without a prefix.
   - What it costs: an attribute written with a prefix on such an element comes out without one, and a text-only child element whose name is in its namespace's list comes out as an attribute. The list is one per namespace and holds bare names, so no reading keeps both.

2. **Attribute or element, without the schema.**
   - Properties to Attributes and Elements: "For primitive values, implementations typically distinguish attributes from elements using DASH naming conventions (attributes are lower `camelCase`; elements are `UpperCamelCase`) plus a small set of known exceptions for simple-content elements."
   - The exceptions are not listed.
   - Reading: a primitive value under a name with an upper-case initial is a text-only child element, under any other name an attribute; no exception. `Title`, `Source` and `Copyright`, the MPD schema's elements of type `xs:string`, are converted without a note, any other such element with one. An object under a name without an upper-case initial is a child element, with a note.

3. **An array of primitives: a list, or repeated elements.**
   - Properties to Attributes and Elements: "**Array properties**: Each array item becomes a child element occurrence."
   - Type Serialization: "**Arrays** (for list types): Items are joined with a single space character."
   - Which arrays are lists is the schema's to say.
   - Reading: an array whose items are all primitive, under an attribute's name, is one attribute with a space between its values; under an element's name, one text-only element per item. An empty array is an empty attribute, or no element. An array as `$value` is the element's text, joined the same way.

4. **The order of child elements.**
   - Sibling Order of Distinct Child Elements: "Since the JSON specification does not define ordering for object properties, this sibling order between different element types cannot be guaranteed."
   - Conforming JSON-to-XML Converter: "Produces XML output that validates against the MPD XSD."
   - The text does not say that the converter must put the elements back into the schema's order, though the second clause needs it.
   - Reading, for this package only: the order of the JSON text's members. See "The XML it writes is not ordered as the XSD wants".

5. **Where the text of mixed content goes.**
   - Text Content: "**Mixed content**: Text goes in `$value` alongside child elements."
   - Reading: the text is written first, before every child element, with no white space added.

6. **The fixed XLink attributes.**
   - JSON Representation of XLink Attributes: "If present, they SHALL have their fixed values. A conforming JSON-to-XML converter SHALL reconstruct these fixed values when converting back to XML regardless of whether they appear in the JSON."
   - Conforming JSON-to-XML Converter: "the converter SHOULD reconstruct them with their XSD-defined fixed values to produce XSD-valid output."
   - The two clauses differ in strength, and neither says on which elements.
   - Reading: the first. An element of the DASH namespace that has an `href` under the XLink prefix key and lacks `type` or `show` gets `xlink:type="simple"` and `xlink:show="embed"`, with a note; an element without an `href` gets nothing; a `type` or `show` with another value is refused. Without the schema both are added to every such element, also to one whose type the XSD gives only one of the two.
   - The text writes the key as `"xlink"`. Reading: the key is whatever prefix `$ns` gives the XLink namespace.

7. **A `$ns` below the root.**
   - Namespace Reconstruction: "Nested `$ns` objects are invalid input. Implementations MAY emit a warning and ignore nested `$ns` declarations."
   - Reading: ignored, with a note, and not refused.

8. **The namespace patterns to refuse, seen from the JSON.**
   - Summary of Rejected Patterns: "The following XML namespace patterns are rejected during XML-to-JSON conversion".
   - The text states them for the other direction. A JSON MPD can still hold a registry that no conversion under those constraints would have written.
   - Reading: such a registry is refused.
     - One prefix for two namespace URIs (prefix rebinding).
     - One URI with two prefixes, or with two `defaultNs` entries: `$ns` is an object keyed by the URI, so this is a key given twice, which the JSON reader refuses.
     - A prefix that is `$ns` or `$value`.
     - A prefix that names a DASH property "at the same object level where the prefix key would appear": this needs the schema's names. Without them it is refused where it shows, which is where the value under the prefix key is not an object (an attribute's value, an array of elements). A prefix equal to the name of a DASH element that holds one object, and a `defaultNs` prefix equal to a DASH name, are not caught in this package.
   - Besides, and without a clause: the DASH namespace as an entry of `$ns` (the text: "The DASH `xmlns` declaration is not included in the JSON output"), the prefix `xmlns`, a prefix or a name that cannot be an XML name, and an entry that is neither a prefix nor an object with one are refused; a member of an entry other than `prefix`, `attributes` and `defaultNs` is ignored, with a note.

9. **What stands under a `defaultNs` prefix key.**
   - Default Namespace Redeclaration: "In JSON, the element's local name (`pro`) is used as a synthetic prefix".
   - Under any other prefix key stands an object of that namespace's attributes and elements. The text's example has the element's own content there, and no sentence says so.
   - Reading: the value is the element itself: an object is its content, an array one element per item, a primitive its text. The element is written without a prefix, with `xmlns="…"` on it, and its child elements of the same namespace without a prefix.

10. **Content of a second namespace inside an element of another namespace.**
    - Extension Content Representation: "**Children within extension content inherit the namespace.** Nested extension elements do not repeat the prefix in their JSON key names."
    - Reading: inside such an element, a key that is the prefix of a different namespace, with an object or an array as its value, is that namespace's content, as it would be in a DASH element. With a primitive value, or when it is the element's own prefix, the key is a name of the element's own namespace: its attribute if the namespace's list has it and the value is primitive, else its child element.
    - What it costs: a child element named like another namespace's prefix is read as that namespace.

11. **`xml:` attributes, and the namespaces of attributes.**
    - Extension Content Reconstruction: "For well-known attribute namespaces (XLink, XSI), all primitive values default to attributes."
    - The text says nothing of `xml:lang` or `xml:base`.
    - Reading: the XML namespace may be an entry of `$ns` with the prefix `xml`, and only with it. It is never declared in the XML, and like XLink and XSI every primitive value under its key is an attribute.

12. **Values the text does not name.**
    - Properties to Attributes and Elements: "**Primitive properties** (string, number, boolean)".
    - Reading: `null` and an array inside an array have no counterpart and are refused, each with its place.

13. **Numbers.**
    - Type Serialization: "**Integers and numbers**: Converted to decimal string representation."
    - Types Are Coerced: "Implementations MAY lose numeric precision for sufficiently large values".
    - Reading: none is lost for integers. An integer literal of any length is written digit for digit; for that the JSON reader got an option that keeps an integer beyond 64 bits as its text (`json::BigIntegers::AsText`). A number with a fraction or an exponent is written as the shortest text that reads back as the same double, so `7.500` comes out as `7.5` and `1e21` as `1e+21`. A number beyond the range of a double that is not an integer literal is not JSON to the reader.

14. **An `xlink` property without the XLink namespace.**
    - JSON Representation of XLink Attributes: "The XLink namespace MUST be declared in the root `$ns` property whenever any element carries an `"xlink"` property".
    - The text does not say what a converter does with a document that breaks this.
    - Reading: refused. Any other object under a name without an upper-case initial that is no declared prefix is a child element with a note (point 2), as the text has it: "For DASH namespace content, objects/arrays are always child elements."

15. **What XML cannot hold.** No clause. A property name that cannot be an XML name, the name `xmlns`, and a string with a character XML 1.0 excludes are refused, each with its place.

## A lexical difference that `check` reports

This rests on the code of `src/DashMpd.cpp`, not on a committed run. `mirage_mpdjson check` compares what `dash::parse_mpd` keeps as written, and one such field shows a difference that is lexical in the MPD and not in the reader: `AdaptationSet@segmentAlignment` and `@subsegmentAlignment` are kept as text, and `dash::AdaptationSet::aligned()` takes any text but `false` as aligned. An XML MPD may write the boolean false as `0`, which the JSON MPD of the same document gives as `false`. `check` then reports the field, and the reader takes the XML MPD's AdaptationSet as declared aligned and the JSON MPD's as not. The reader is unchanged in this package.
