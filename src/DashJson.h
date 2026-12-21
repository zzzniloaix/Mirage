#pragma once

// The JSON MPD (DECISIONS.md D-141): the DASH-IF document "JSON
// Representation of DASH MPD", Community Review draft v0.9, as its text
// stands at tag v0.9-cr (commit 3ea53ad) of Dash-Industry-Forum/
// dash-json-schema, and no other version. Written from that text; where the
// text does not decide, docs/JSON_MPD.md lists the reading taken.
//
// Both directions: to_xml(), a JSON MPD as an XML MPD, and to_json(), an XML
// MPD as a JSON MPD (further down). What to_xml() asks of the MPD schema is
// behind one interface, Model, with two implementations:
//
// - naming_convention(), the default, which needs no table: a name with an
//   upper-case initial is a child element, any other an attribute, and child
//   elements come out in the order of the JSON text's members. What it
//   writes is for dash::parse_mpd (src/DashMpd.h), which reads elements by
//   name wherever they stand; IT IS NOT GUARANTEED TO VALIDATE AGAINST THE
//   MPD XSD, which wants them in the order of its xs:sequence. This is what
//   mirage_dashcheck and mirage_crosscheck read a JSON MPD with
//   (read_mpd_text() below).
// - schema_model() (src/DashJsonModel.h), the table generated from the XSD
//   of the tag: attribute or element as the schema declares it, and child
//   elements in the order of the content model, so that the JSON of an
//   XSD-valid MPD comes back XSD-valid. mirage_mpdjson converts with it.
//
// to_xml():
// - What is converted: a property with a primitive value to an attribute, or
//   to a text-only child element where its name says so; an object to a child
//   element; an array to one child element per item, or, where its items are
//   primitive and its name an attribute's, to one attribute whose values a
//   space separates (an xs:list); "$value" to the element's text, before its
//   child elements; the root's "$ns" registry in its simple and its extended
//   form (prefix, attributes, defaultNs) to namespace declarations, and the
//   content under a prefix key to qualified attributes and elements; the
//   fixed xlink:type and xlink:show of an element with an xlink:href.
// - Numbers are written as the JSON text has them where that matters: an
//   integer of any length digit for digit (json::BigIntegers::AsText), a
//   number with a fraction or an exponent as the shortest text that reads
//   back as the same double.
// - What is refused, with the place and the reason: text that is not JSON; a
//   root that is not an object; null; an array in an array; a name that
//   cannot be an XML name; a character XML 1.0 cannot hold; a "$ns" that is
//   not a registry as the draft describes one; a prefix bound to two
//   namespaces; a prefix that is "$ns", "$value", "xmlns", or names a DASH
//   property (as far as the Model knows the DASH names: without a table, where
//   the value under the prefix key is not an object; with it, where the
//   element's type has a property of that name, unless that is an attribute
//   and the value a primitive, which is then the attribute); a defaultNs
//   prefix that is a DASH name of any type (with the table); the DASH
//   namespace declared in "$ns"; an "xlink" key without the XLink namespace in
//   "$ns"; an xlink:type or xlink:show other than the fixed value.
// - What is dropped or chosen is said in a note: a "$ns" below the root and
//   an unknown member of a "$ns" entry (ignored), the fixed XLink attributes
//   added, a name taken as an element or an attribute against the look of its
//   value.
//
// No FFmpeg. to_xml() needs no pugixml; the JSON is read by json::parse
// (src/JsonRead.h). Unit-tested in tests/test_dash_json.cpp, and with the
// table and to_json() in tests/test_dash_json_schema.cpp and
// tests/test_dash_json_from_xml.cpp.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dashjson {

// The one version of the draft this reads, and what the tools' output names.
inline constexpr std::string_view kDraftTag    = "v0.9-cr";
inline constexpr std::string_view kDraftCommit = "3ea53ad";
inline constexpr std::string_view kDashNamespace  = "urn:mpeg:dash:schema:mpd:2011";
inline constexpr std::string_view kXlinkNamespace = "http://www.w3.org/1999/xlink";

// Is `text` a JSON MPD and not an XML one? Its first byte that is not white
// space (after a UTF-8 byte order mark) is '{': an XML document starts with
// '<', so no XML MPD is taken for one. Nothing more is read.
bool looks_like_json(std::string_view text);

// What decides, for a property of an element of the DASH namespace, whether
// it is an attribute or a child element, and where a child element goes.
// to_xml() asks nothing else about the schema.
class Model {
public:
    virtual ~Model() = default;

    // An element type of the model; kNoType: an element the model has no
    // type for, whose properties the naming convention decides.
    using Type = int;
    static constexpr Type kNoType = -1;

    enum class Kind : std::uint8_t { Attribute, Element };
    struct Property {
        Kind kind  = Kind::Element;
        bool known = false;      // the model declares it; false: the naming convention decided
        Type type  = kNoType;    // a child element's own type
        int  order = 0;          // a child element's place among its siblings: lower first, and
                                 // equal ones in the JSON text's order
    };

    // The type of the root element, MPD.
    virtual Type root() const = 0;
    // The property `name` of an element of type `parent`. `primitive`: its
    // value is a string, a number or a boolean, or an array of them; false:
    // an object, or an array with one.
    virtual Property property(Type parent, std::string_view name, bool primitive) const = 0;
    // Is `name` an attribute or a child element the schema gives an element
    // of type `parent`? A namespace prefix must not be one (the draft's "No
    // Prefix Collision with Reserved or DASH Keys").
    virtual bool dash_name(Type parent, std::string_view name) const = 0;
    // Is `name` an attribute or a child element of any type of the schema?
    // The name of a defaultNs element must not be one ("Constraints on
    // defaultNs Usage"). A model without the schema's names knows none.
    virtual bool any_dash_name(std::string_view) const { return false; }
    // Where the elements of other namespaces go among the child elements of
    // an element of type `parent` (its xs:any), as Property::order.
    virtual int extension_order(Type parent) const = 0;
    // Does the schema give an element of type `element` the fixed attribute
    // xlink:`local` ("type" or "show")?
    virtual bool xlink_fixed(Type element, std::string_view local) const = 0;
};

// The model without a table: the draft's
// naming convention ("attributes are lower camelCase; elements are
// UpperCamelCase"). A primitive value under a name with an upper-case
// initial is a text-only child element, under any other name an attribute;
// an object is a child element; nothing is known, no name is a DASH name, the
// order is the JSON text's, and every element with an xlink:href gets both
// fixed attributes.
const Model& naming_convention();

struct Note {
    std::string path;    // a JSON Pointer (RFC 6901) to the value; "" = the root
    std::string what;
};

struct Converted {
    bool        ok = false;
    std::string xml;     // the XML MPD, UTF-8, with its XML declaration
    // Not ok. `where`: "line 3, column 14" of a text that is not JSON, else a
    // JSON Pointer to the value at fault ("" = the root). `why`: the reason.
    std::string where, why;
    std::vector<Note> notes;   // what was dropped or chosen, in the text's order
};

// "line 3, column 14: expected ..." or "/Period/0/foo: null has no ...";
// "the root: ..." for the root.
std::string error_text(const Converted& c);

// The XML MPD of the JSON MPD `json_text`. With schema_model()
// (src/DashJsonModel.h) as the Model, in the MPD schema's order.
Converted to_xml(std::string_view json_text, const Model& model = naming_convention());

// ── XML to JSON ──────────────────────────────────────────────────────────────

// The other direction (src/DashJsonFromXml.cpp), which cannot be taken
// without the schema: it is the table of src/DashJsonModel.h that says which
// value is an integer, a number, a boolean or a list, which element is an
// array even when it stands once, and which has its text in "$value".
//
// - A value is coerced by the type of its attribute or element: an integer
//   to its digits, of any length (so that an xs:unsignedLong above 2^63 - 1,
//   and any longer integer, is written as a JSON number digit for digit); an
//   xs:double or xs:float to the shortest text that reads back as the same
//   double; "true" and "1", "false" and "0" to true and false; a list to an
//   array of its items; any other to a string, as its whiteSpace facet
//   leaves it. A value that is not of its type, and INF, -INF and NaN, stay
//   strings, with a note.
// - A child element is an array where the schema lets more than one stand,
//   else a single value; the text of a type with simple content is "$value",
//   also when it is empty; a text-only element (Title) is a string; mixed
//   content has its text in "$value" unless it is white space alone.
// - Every namespace declaration, at any depth, is one entry of the root's
//   "$ns": the simple form, or the extended form where the namespace has
//   attributes to list or stands as xmlns="…" on its element (defaultNs).
//   The DASH namespace is not listed; the XML Schema Instance namespace and
//   its attributes are dropped. Attributes and elements of another namespace
//   are grouped under their prefix; their values are strings.
// - What is refused, with the place and the reason: text that is not XML as
//   src/DashXmlTree.h reads it; a root that is not MPD in the DASH
//   namespace; the namespace patterns the draft rejects (a prefix bound to
//   two namespaces, a namespace with two prefixes or with a prefix and as a
//   default, a prefix that is the name of a DASH property of the element it
//   is used in, two element names declaring one default namespace, a default
//   namespace's element name that is a DASH name or a declared prefix); and
//   what has no place in the JSON that converts back to it (docs/JSON_MPD.md
//   lists each).
// - What is not as the schema has it, and can still be written so that it
//   converts back unchanged, is written, with a note: an attribute or a child
//   element the type does not declare, an element repeated where the schema
//   allows one, text where the type has none.
//
// The JSON written has its members in the order the draft recommends: "$ns",
// then "$value", the attributes in the schema's order, the child elements in
// the schema's, and the other namespaces' groups last.

struct ConvertedJson {
    bool        ok = false;
    std::string json;    // the JSON MPD, UTF-8, ending with a line feed
    // Not ok. `where`: "line 3, column 14" of a text that is not XML, else the
    // place in the XML: "/MPD/Period[2]/@start". `why`: the reason.
    std::string where, why;
    std::vector<Note> notes;   // what was dropped or chosen; `path` is a place in the XML
};

std::string error_text(const ConvertedJson& c);

enum class JsonLayout : std::uint8_t {
    Indented,   // two spaces a level, an array of numbers or strings on one line
    Compact,    // no white space
};

// The JSON MPD of the XML MPD `xml_text`.
ConvertedJson to_json(std::string_view xml_text, JsonLayout layout = JsonLayout::Indented);

// ── For the tools that read an MPD ───────────────────────────────────────────

// What became of MPD text a tool fetched (mirage_dashcheck, mirage_crosscheck):
// an XML MPD is left as it is; a JSON MPD is replaced by the XML it converts to.
struct MpdInput {
    bool        json = false;    // the text was a JSON MPD
    std::string error;           // json, and it could not be converted: error_text()
    std::vector<Note> notes;     // json: the conversion's
    bool ok() const { return error.empty(); }
};
// `text` as dash::parse_mpd reads it: untouched unless looks_like_json(),
// then converted in place (on an error, left as it was).
MpdInput read_mpd_text(std::string& text);

// What a report says of a JSON MPD: "a JSON MPD (DASH-IF JSON Representation
// of DASH MPD, draft v0.9-cr), converted to XML in memory".
std::string input_line();
// A tool's JSON report (an object whose text ends "\n}\n", as
// dash::conformance_json and xman::report_json write) with one more member,
// "mpd_input", when the MPD was a JSON MPD: the draft's tag and commit, how
// it was read, and the conversion's notes. Unchanged for an XML MPD.
std::string with_input(std::string report_json, const MpdInput& in);

} // namespace dashjson
