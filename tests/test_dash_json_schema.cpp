// The table of the MPD schema behind the JSON MPD (src/DashJsonModel.h,
// DECISIONS.md D-141, point 5): entries of the generated table against what
// the draft's text says of the schema, the lexical forms it reads, and a JSON
// MPD written as XML with the table as the Model (dashjson::schema_model):
// attribute or element as the schema has it, child elements in the schema's
// order.
//
// Every JSON text here was written for this file. None is the
// specification's, and no file of its repository is read.

#include <catch2/catch_test_macros.hpp>

#include "DashJson.h"
#include "DashJsonModel.h"

#include <pugixml.hpp>

#include <algorithm>
#include <string>
#include <string_view>

using namespace std::string_literals;
namespace schema = dashjson::schema;

namespace {

bool contains(std::string_view s, std::string_view part) { return s.find(part) != std::string_view::npos; }

// The XML of `json` by the schema's table, which must convert.
dashjson::Converted xml_of(const std::string& json)
{
    dashjson::Converted c = dashjson::to_xml(json, dashjson::schema_model());
    INFO(json);
    INFO(dashjson::error_text(c));
    REQUIRE(c.ok);
    return c;
}

struct Xml {
    pugi::xml_document doc;
    pugi::xml_node     mpd;
    explicit Xml(const std::string& xml)
    {
        const pugi::xml_parse_result res = doc.load_buffer(xml.data(), xml.size());
        INFO(xml);
        REQUIRE(res);
        mpd = doc.child("MPD");
        REQUIRE(mpd);
    }
};

std::string child_names(pugi::xml_node n)
{
    std::string s;
    for (const pugi::xml_node c : n.children())
        if (c.type() == pugi::node_element) s += (s.empty() ? "" : " ") + std::string(c.name());
    return s;
}

const schema::Complex& type(std::string_view name)
{
    const int i = schema::find_complex(name);
    INFO(name);
    REQUIRE(i >= 0);
    return schema::complex(i);
}

const schema::Simple& type_of(const schema::Complex& c, std::string_view attribute)
{
    const schema::Attribute* a = schema::attribute(c, "", attribute);
    INFO(c.name << " @" << attribute);
    REQUIRE(a);
    return schema::simple(a->type);
}

const schema::Particle& child(const schema::Complex& c, std::string_view name)
{
    const schema::Particle* p = schema::element(c, name);
    INFO(c.name << " / " << name);
    REQUIRE(p);
    return *p;
}

int place(const schema::Complex& c, std::string_view name)
{
    int at = -1;
    REQUIRE(schema::element(c, name, &at));
    return at;
}

} // namespace

// ── The table ────────────────────────────────────────────────────────────────

TEST_CASE("dashjson::schema: the table names the draft it was made from", "[dash_json][dash_json_schema]")
{
    CHECK(schema::tag() == dashjson::kDraftTag);
    CHECK(schema::commit().starts_with(dashjson::kDraftCommit));
    CHECK(schema::commit().size() == 40);
    REQUIRE(schema::xsd_files().size() == 3);
    CHECK(schema::xsd_files()[0].name == "DASH-MPD.xsd");
    for (const schema::XsdFile& f : schema::xsd_files()) {
        INFO(f.name);
        CHECK(f.sha256.size() == 64);
        CHECK(std::all_of(f.sha256.begin(), f.sha256.end(),
                          [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }));
    }
    CHECK(schema::complex(schema::root()).name == "MPDtype");
}

TEST_CASE("dashjson::schema: entries of the table against what the draft says of the schema", "[dash_json][dash_json_schema]")
{
    // "Complex Types": PeriodType's BaseURL and AdaptationSet are unbounded and in that
    // order; id is xs:string, start and duration xs:duration.
    const schema::Complex& period = type("PeriodType");
    CHECK(child(period, "BaseURL").array());
    CHECK(child(period, "BaseURL").max == schema::kUnbounded);
    CHECK(child(period, "AdaptationSet").array());
    CHECK(place(period, "BaseURL") < place(period, "AdaptationSet"));
    CHECK(type_of(period, "id").builtin == "string");
    CHECK(type_of(period, "start").builtin == "duration");
    CHECK(type_of(period, "start").json == schema::Json::String);
    CHECK(type_of(period, "duration").builtin == "duration");

    // "Complete Example": AdaptationSet@id is xs:unsignedInt, Representation@id a string,
    // frameRate a string by FrameRateType, width an integer; "Complex Content and
    // Inheritance": AdaptationSetType extends RepresentationBaseType.
    const schema::Complex& set = type("AdaptationSetType");
    CHECK(type_of(set, "id").builtin == "unsignedInt");
    CHECK(type_of(set, "id").json == schema::Json::Integer);
    CHECK(type_of(set, "frameRate").name == "FrameRateType");
    CHECK(type_of(set, "frameRate").json == schema::Json::String);
    CHECK(type_of(set, "width").json == schema::Json::Integer);
    CHECK(type_of(set, "codecs").json == schema::Json::String);
    CHECK(type_of(set, "segmentAlignment").json == schema::Json::Boolean);
    REQUIRE(set.base >= 0);
    CHECK(schema::complex(set.base).name == "RepresentationBaseType");
    CHECK(child(set, "Representation").array());
    // The inherited particles come first.
    CHECK(place(set, "ContentProtection") < place(set, "Representation"));
    const schema::Complex& rep = type("RepresentationType");
    CHECK(type_of(rep, "id").json == schema::Json::String);
    CHECK(type_of(rep, "bandwidth").json == schema::Json::Integer);

    // "XSD List Types Are Arrays": UIntVectorType is a list of xs:unsignedInt, which
    // audioSamplingRate has; StringVectorType a list of strings.
    const schema::Simple& rate = type_of(set, "audioSamplingRate");
    REQUIRE(rate.variety == schema::Variety::List);
    REQUIRE(schema::refs(rate).size() == 1);
    CHECK(schema::simple(schema::refs(rate)[0]).builtin == "unsignedInt");
    const int strings = schema::find_simple("StringVectorType");
    REQUIRE(strings >= 0);
    REQUIRE(schema::simple(strings).variety == schema::Variety::List);
    CHECK(schema::simple(schema::refs(schema::simple(strings))[0]).json == schema::Json::String);

    // "Simple Content": BaseURLType is xs:anyURI with serviceLocation, byteRange and
    // availabilityTimeOffset, an xs:double.
    const schema::Complex& base = type("BaseURLType");
    REQUIRE(base.simple_content >= 0);
    CHECK(schema::simple(base.simple_content).builtin == "anyURI");
    CHECK(type_of(base, "serviceLocation").json == schema::Json::String);
    CHECK(type_of(base, "byteRange").json == schema::Json::String);
    CHECK(type_of(base, "availabilityTimeOffset").builtin == "double");
    CHECK(type_of(base, "availabilityTimeOffset").json == schema::Json::Number);
    CHECK(schema::particles(base).empty());

    // "Singleton Elements Are Objects": SegmentBase and its Initialization; "Text Content
    // Uses $value": Title is text alone, ProgramInformation an array.
    CHECK_FALSE(child(rep, "SegmentBase").array());
    CHECK_FALSE(child(type("SegmentBaseType"), "Initialization").array());
    CHECK(type_of(type("SegmentBaseType"), "indexRange").json == schema::Json::String);
    const schema::Complex& root = schema::complex(schema::root());
    CHECK(child(root, "ProgramInformation").array());
    const schema::Particle& title = child(type("ProgramInformationType"), "Title");
    CHECK(title.complex < 0);
    REQUIRE(title.simple >= 0);
    CHECK(schema::simple(title.simple).name == "xs:string");
    CHECK(schema::simple(title.simple).space == schema::Space::Preserve);
    CHECK_FALSE(title.array());

    // "Text Content": "the only mixed-content type is EventType".
    for (const schema::Complex& c : schema::complexes()) {
        INFO(c.name);
        CHECK(c.mixed == (c.name == "EventType"));
    }

    // "JSON Representation of XLink Attributes": xlink:type and xlink:show are fixed to
    // simple and embed, xlink:actuate defaults to onRequest.
    const schema::Attribute* fixed = schema::attribute(period, dashjson::kXlinkNamespace, "type");
    REQUIRE(fixed);
    CHECK(fixed->has_fixed);
    CHECK(fixed->fixed == "simple");
    fixed = schema::attribute(period, dashjson::kXlinkNamespace, "show");
    REQUIRE(fixed);
    CHECK(fixed->fixed == "embed");
    const schema::Attribute* actuate = schema::attribute(period, dashjson::kXlinkNamespace, "actuate");
    REQUIRE(actuate);
    CHECK(actuate->has_default);
    CHECK(actuate->default_value == "onRequest");
    // Not an attribute without a namespace, and not on a type without XLink.
    CHECK(schema::attribute(period, "", "href") == nullptr);
    CHECK(schema::attribute(rep, dashjson::kXlinkNamespace, "href") == nullptr);

    // "Extension Points": the xs:any of a type is the last of its particles here, and a
    // type without one has no place for it.
    CHECK(schema::any_place(period) == period.particle_count - 1);
    CHECK(schema::any_place(type("SubsetType")) == -1);
    CHECK(period.any_attribute);
}

TEST_CASE("dashjson::schema: arrays, singletons, and the two names that are either by their parent",
          "[dash_json][dash_json_schema]")
{
    // "Array Elements vs. Singletons" lists these as arrays ...
    for (const char* name : { "Period", "AdaptationSet", "Representation", "BaseURL", "S", "SegmentURL", "ContentProtection",
                              "Event", "EventStream", "Location", "PatchLocation", "Subset", "Label", "ProgramInformation" }) {
        INFO(name);
        CHECK(schema::shape(name) == schema::Shape::Array);
    }
    // ... and these as singletons.
    for (const char* name : { "SegmentBase", "SegmentTemplate", "SegmentTimeline", "SegmentList", "Initialization",
                              "RepresentationIndex", "BitstreamSwitching", "AssetIdentifier" }) {
        INFO(name);
        CHECK(schema::shape(name) == schema::Shape::Singleton);
    }
    CHECK_FALSE(schema::shape("Nothing"));
    CHECK_FALSE(schema::shape("id"));
    // It lists UTCTiming among the arrays too. The schema of the tag has it unbounded in
    // the MPD and once at most in a ProducerReferenceTime, and ServiceDescription
    // unbounded in the MPD and in a Period and once at most in an Event: the only two
    // names whose shape the parent decides.
    std::string either;
    for (const schema::ElementName& e : schema::element_names())
        if (e.shape == schema::Shape::ByParent) either += std::string(e.name) + " ";
    CHECK(either == "ServiceDescription UTCTiming ");
    CHECK(child(schema::complex(schema::root()), "UTCTiming").array());
    CHECK_FALSE(child(type("ProducerReferenceTimeType"), "UTCTiming").array());
    CHECK(child(schema::complex(schema::root()), "ServiceDescription").array());
    CHECK(child(type("PeriodType"), "ServiceDescription").array());
    const schema::Particle& in_event = child(type("EventType"), "ServiceDescription");
    CHECK_FALSE(in_event.array());
    // An alternative of a choice, and so not required.
    CHECK(in_event.choice != 0);
    CHECK(in_event.choice == child(type("EventType"), "SelectionInfo").choice);
    CHECK(in_event.min == 0);
    CHECK(child(type("EventType"), "SupplementalProperty").choice == 0);
    // Sorted, for the lookup.
    CHECK(std::is_sorted(schema::element_names().begin(), schema::element_names().end(),
                         [](const schema::ElementName& a, const schema::ElementName& b) { return a.name < b.name; }));
    // Names of the schema, of any type.
    CHECK(schema::any_name("Period"));
    CHECK(schema::any_name("schemeIdUri"));
    CHECK_FALSE(schema::any_name("href"));
    CHECK_FALSE(schema::any_name("pro"));
}

TEST_CASE("dashjson::schema: lexical forms and the whiteSpace facet", "[dash_json][dash_json_schema]")
{
    CHECK(schema::integer_text("42") == "42"s);
    CHECK(schema::integer_text("+007") == "7"s);
    CHECK(schema::integer_text("-0") == "0"s);
    CHECK(schema::integer_text("-0012") == "-12"s);
    CHECK(schema::integer_text("000") == "0"s);
    CHECK(schema::integer_text("123456789012345678901234567890") == "123456789012345678901234567890"s);
    for (const char* bad : { "", "+", "-", "1.0", "1e3", " 1", "0x10", "1 2" }) {
        INFO(bad);
        CHECK_FALSE(schema::integer_text(bad));
    }
    CHECK(schema::decimal_text("7.500") == "7.500"s);
    CHECK(schema::decimal_text("+.5") == "0.5"s);
    CHECK(schema::decimal_text("5.") == "5"s);
    CHECK(schema::decimal_text("-1E+3") == "-1e3"s);
    CHECK(schema::decimal_text("2e-3") == "2e-3"s);
    for (const char* bad : { "", ".", "-", "e3", "1e", "1e+", "INF", "NaN", "1.2.3", "1,5" }) {
        INFO(bad);
        CHECK_FALSE(schema::decimal_text(bad));
    }
    CHECK(schema::spaced(" a\tb\n c ", schema::Space::Preserve) == " a\tb\n c ");
    CHECK(schema::spaced(" a\tb\n c ", schema::Space::Replace) == " a b  c ");
    CHECK(schema::spaced(" a\tb\n c ", schema::Space::Collapse) == "a b c");
    CHECK(schema::spaced("  \n ", schema::Space::Collapse).empty());
}

// ── JSON to XML, by the table ────────────────────────────────────────────────

TEST_CASE("dashjson::to_xml with schema_model: child elements in the schema's order", "[dash_json][dash_json_schema]")
{
    const dashjson::Converted c = xml_of(R"({
        "$ns": {"urn:example:e": "e"},
        "UTCTiming": [{"schemeIdUri": "urn:example:clock"}],
        "Period": [{
            "e": {"Ext": {}},
            "AdaptationSet": [{
                "Representation": [{"SegmentBase": {"e": {"X": {}}, "Initialization": {"range": "0-9"}}, "BaseURL": ["r/"],
                                    "bandwidth": 1, "id": "r"}],
                "SegmentTemplate": {"BitstreamSwitching": {}, "SegmentTimeline": {"S": [{"d": 1}]}, "Initialization": {}},
                "Role": [{"schemeIdUri": "urn:example:role"}],
                "ContentProtection": [{"schemeIdUri": "urn:example:drm"}],
                "Unknown": {"k": 1}
            }],
            "BaseURL": [{"$value": "p/"}],
            "EventStream": [{"schemeIdUri": "urn:example:ev", "Event": [{
                "ReplacePresentation": {"SupplementalProperty": [{"schemeIdUri": "urn:example:s"}], "e": {"First": {}},
                                        "uri": "https://a.example.test/alt.mpd"}}]}]
        }],
        "minBufferTime": "PT2S",
        "ProgramInformation": [{"Copyright": "c", "Title": "t", "Source": "s"}],
        "BaseURL": [{"$value": "m/"}],
        "profiles": "urn:mpeg:dash:profile:isoff-on-demand:2011"
    })");
    const Xml x(c.xml);
    CHECK(child_names(x.mpd) == "ProgramInformation BaseURL Period UTCTiming");
    CHECK(child_names(x.mpd.child("ProgramInformation")) == "Title Source Copyright");
    const pugi::xml_node period = x.mpd.child("Period");
    // The other namespaces' elements at the type's xs:any, here its last particle.
    CHECK(child_names(period) == "BaseURL EventStream AdaptationSet e:Ext");
    const pugi::xml_node set = period.child("AdaptationSet");
    // The inherited content model first; what the schema does not declare last.
    CHECK(child_names(set) == "ContentProtection Role SegmentTemplate Representation Unknown");
    CHECK(child_names(set.child("SegmentTemplate")) == "Initialization SegmentTimeline BitstreamSwitching");
    CHECK(child_names(set.child("Representation")) == "BaseURL SegmentBase");
    CHECK(child_names(set.child("Representation").child("SegmentBase")) == "Initialization e:X");
    // A string where the schema has a simple-content element is its text.
    CHECK(set.child("Representation").child("BaseURL").child_value() == "r/"s);
    // A type whose xs:any stands before a declared element.
    const pugi::xml_node replace = period.child("EventStream").child("Event").child("ReplacePresentation");
    CHECK(child_names(replace) == "e:First SupplementalProperty");
    // Nothing to note: an object is a child element also under a name the table does not know.
    CHECK(c.notes.empty());
}

TEST_CASE("dashjson::to_xml with schema_model: attribute or element by the schema, not by the look of the name",
          "[dash_json][dash_json_schema]")
{
    // An element under a name the schema has as an attribute, and the reverse.
    dashjson::Converted r = dashjson::to_xml(R"({"Period": [{"id": {"x": 1}}]})", dashjson::schema_model());
    REQUIRE_FALSE(r.ok);
    CHECK(r.where == "/Period/0/id");
    CHECK(contains(r.why, "id is an attribute of this element"));
    // What it does not declare falls to the naming convention, with its notes.
    const dashjson::Converted c = xml_of(R"({"Period": [{"custom": "a", "Custom": "b", "nested": {"Deep": "x", "attr": 1}}]})");
    const Xml x(c.xml);
    const pugi::xml_node period = x.mpd.child("Period");
    CHECK(period.attribute("custom").value() == "a"s);
    CHECK(period.child("Custom").child_value() == "b"s);
    CHECK(period.child("nested").attribute("attr").value() == "1"s);
    CHECK(period.child("nested").child("Deep").child_value() == "x"s);
    CHECK(c.notes.size() == 3);
    // The fixed XLink attributes only where the type has them: an InitializationSet has
    // xlink:type and no xlink:show; a Representation has neither.
    const dashjson::Converted l = xml_of(R"({
        "$ns": {"http://www.w3.org/1999/xlink": "xlink"},
        "InitializationSet": [{"id": 1, "xlink": {"href": "i.json"}}],
        "Period": [{"xlink": {"href": "p.json"},
                    "AdaptationSet": [{"Representation": [{"id": "r", "bandwidth": 1, "xlink": {"href": "r.json"}}]}]}]
    })");
    const Xml y(l.xml);
    CHECK(y.mpd.child("InitializationSet").attribute("xlink:type").value() == "simple"s);
    CHECK_FALSE(y.mpd.child("InitializationSet").attribute("xlink:show"));
    CHECK(y.mpd.child("Period").attribute("xlink:type").value() == "simple"s);
    CHECK(y.mpd.child("Period").attribute("xlink:show").value() == "embed"s);
    const pugi::xml_node rep = y.mpd.child("Period").child("AdaptationSet").child("Representation");
    CHECK(rep.attribute("xlink:href").value() == "r.json"s);
    CHECK_FALSE(rep.attribute("xlink:type"));
    CHECK_FALSE(rep.attribute("xlink:show"));
}

TEST_CASE("dashjson::to_xml with schema_model: a prefix that is a DASH name", "[dash_json][dash_json_schema]")
{
    // Where the element's type has an attribute of the prefix's name, a primitive value
    // under it is that attribute; the prefix key stands where the type has no such name.
    const dashjson::Converted c = xml_of(R"({
        "$ns": {"urn:example:a": {"prefix": "id", "attributes": ["x"]}},
        "Period": [{"id": "p", "AdaptationSet": [{"SegmentTemplate": {"SegmentTimeline": {"S": [{"d": 1, "id": {"x": "1"}}]}}}]}]
    })");
    const Xml x(c.xml);
    CHECK(x.mpd.child("Period").attribute("id").value() == "p"s);
    const pugi::xml_node s = x.mpd.child("Period").child("AdaptationSet").child("SegmentTemplate").child("SegmentTimeline").child("S");
    CHECK(s.attribute("id:x").value() == "1"s);
    // An object under it, where it is a DASH name, could be either: refused.
    dashjson::Converted r = dashjson::to_xml(R"({"$ns": {"urn:example:a": "id"}, "Period": [{"id": {"x": {}}}]})",
                                             dashjson::schema_model());
    REQUIRE_FALSE(r.ok);
    CHECK(r.where == "/Period/0/id");
    CHECK(contains(r.why, "the namespace prefix id is also the name of a DASH property of this element"));
    r = dashjson::to_xml(R"({"$ns": {"urn:example:a": "Period"}, "Period": [{"id": "p"}]})", dashjson::schema_model());
    REQUIRE_FALSE(r.ok);
    CHECK(contains(r.why, "the namespace prefix Period is also the name of a DASH property"));
    // A defaultNs prefix must not be a DASH name of any type; without the table none is known.
    const std::string named = R"({"$ns": {"urn:example:a": {"prefix": "Role", "defaultNs": true}}, "Period": [{"id": "p"}]})";
    r = dashjson::to_xml(named, dashjson::schema_model());
    REQUIRE_FALSE(r.ok);
    CHECK(r.where == "/$ns/urn:example:a");
    CHECK(contains(r.why, "the defaultNs prefix Role is the name of a DASH attribute or element"));
    CHECK(dashjson::to_xml(named).ok);
}
