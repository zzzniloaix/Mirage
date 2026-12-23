// The MPD Patch profile of the JSON MPD (src/DashJsonPatch.h, DECISIONS.md
// D-141): each selector form, each operation with each of its parameters,
// the coercion of predicate values and of "$value" payloads, the order of
// application, every reason for a refusal, and that a refusal is of the whole
// patch. A patched document is checked twice: as JSON, and as the XML the
// converter makes of it with the table (dashjson::to_xml with schema_model).
//
// Every document and every patch here was written for this file. None is the
// specification's, and no file of its repository is read: the draft's tag
// has no patch test vector.

#include <catch2/catch_test_macros.hpp>

#include "DashJson.h"
#include "DashJsonModel.h"
#include "DashJsonPatch.h"
#include "DashXmlCompare.h"
#include "JsonDoc.h"
#include "MpdJsonCli.h"
#include "TestTemp.h"

#include <pugixml.hpp>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace std::string_literals;
using dashjson::PatchRefusal;
namespace fs = std::filesystem;

namespace {

bool contains(std::string_view s, std::string_view part) { return s.find(part) != std::string_view::npos; }

// A live presentation with most of what a selector can name: arrays and
// single elements, an element that is one or the other by its parent
// (UTCTiming), text in "$value", a text-only element, a list, a boolean, a
// double, integers beyond 64 bits, mixed content, and content of two other
// namespaces, one of them declared as a default namespace.
const std::string kMpd = R"({
  "$ns": {
    "urn:example:keys:2026": {"prefix": "kx", "attributes": ["level", "kind"]},
    "urn:example:memo:2026": {"prefix": "memo", "defaultNs": true}
  },
  "id": "show-7",
  "profiles": "urn:mpeg:dash:profile:isoff-live:2011",
  "type": "dynamic",
  "availabilityStartTime": "2026-03-01T10:00:00Z",
  "publishTime": "2026-03-01T10:05:00Z",
  "minimumUpdatePeriod": "PT4S",
  "minBufferTime": "PT2S",
  "ProgramInformation": [{"lang": "en", "Title": "A patched show", "Source": "nowhere"}],
  "BaseURL": [
    {"$value": "https://cdn-a.example/live/", "serviceLocation": "a", "availabilityTimeOffset": 1.50,
     "availabilityTimeComplete": false},
    {"$value": "https://cdn-b.example/live/", "serviceLocation": "b"}
  ],
  "PatchLocation": [{"$value": "patch.json?since=5", "ttl": 60}],
  "Period": [
    {
      "id": "p1", "start": "PT0S",
      "AdaptationSet": [
        {
          "id": 1, "contentType": "video", "mimeType": "video/mp4", "segmentAlignment": true,
          "ContentProtection": [
            {"schemeIdUri": "urn:example:drm:2026", "value": "kx",
             "kx": {"level": "3", "box": {"kind": "a", "$value": "AAAA", "inner": "deep"}},
             "memo": {"$value": "kept"}}
          ],
          "ProducerReferenceTime": [
            {"id": 7, "wallClockTime": "2026-03-01T10:00:00Z", "presentationTime": 0,
             "UTCTiming": {"schemeIdUri": "urn:mpeg:dash:utc:direct:2014", "value": "2026-03-01T10:00:00Z"}}
          ],
          "SegmentTemplate": {
            "timescale": 90000, "media": "v-$Time$.m4s", "initialization": "v-init.mp4",
            "SegmentTimeline": {"S": [{"t": 0, "d": 180000, "r": 2}, {"d": 180000}, {"d": 90000}]}
          },
          "Representation": [
            {"id": "v1", "bandwidth": 800000, "width": 1280, "height": 720, "codecs": "avc1.64001f"},
            {"id": "v2", "bandwidth": 400000, "width": 640, "height": 360, "codecs": "avc1.64001e"}
          ]
        },
        {
          "id": 2, "contentType": "audio", "mimeType": "audio/mp4", "lang": "en", "audioSamplingRate": [44100, 48000],
          "SegmentBase": {"indexRange": "800-1199", "Initialization": {"range": "0-799"}},
          "Representation": [{"id": "a1", "bandwidth": 96000, "codecs": "mp4a.40.2", "BaseURL": [{"$value": "audio.mp4"}]}]
        }
      ]
    },
    {
      "id": "p2", "start": "PT60S",
      "EventStream": [
        {"schemeIdUri": "urn:example:events:2026", "timescale": 1000,
         "Event": [{"presentationTime": 18446744073709551615, "id": 1, "$value": "first"},
                   {"presentationTime": 5, "id": 2}]}
      ],
      "AdaptationSet": [{"id": 1, "mimeType": "video/mp4", "Representation": [{"id": "w1", "bandwidth": 500000}]}]
    }
  ],
  "UTCTiming": [{"schemeIdUri": "urn:mpeg:dash:utc:http-iso:2014", "value": "https://time.example/now"}]
}
)";

// Selectors of kMpd that the tests use more than once.
const std::string kSet1 = "/MPD/Period[1]/AdaptationSet[1]";
const std::string kTimeline = kSet1 + "/SegmentTemplate/SegmentTimeline";
const std::string kProtection = kSet1 + "/ContentProtection[1]";

// A patch document for kMpd with these operations.
std::string patch_of(const std::string& operations)
{
    return R"({"mpdId": "show-7", "publishTime": "2026-03-01T10:05:04Z", "originalPublishTime": "2026-03-01T10:05:00Z",
               "operations": [)" + operations + "]}";
}

std::string remove_op(const std::string& sel) { return R"({"remove": {"sel": ")" + sel + R"("}})"; }
// replace or add with further members, written as JSON after "sel".
std::string op(const std::string& kind, const std::string& sel, const std::string& members)
{
    return "{\"" + kind + "\": {\"sel\": \"" + sel + "\"" + (members.empty() ? "" : ", " + members) + "}}";
}

json::Node doc(const std::string& text)
{
    json::Error err;
    std::optional<json::Node> n = json::read(text, err);
    INFO(text);
    REQUIRE(n);
    return *n;
}

// The value at a JSON Pointer of plain names and indices, or nullptr.
const json::Node* at(const json::Node& root, std::string_view pointer)
{
    const json::Node* n = &root;
    while (n && !pointer.empty()) {
        pointer.remove_prefix(1);
        const std::size_t end = std::min(pointer.find('/'), pointer.size());
        const std::string_view key = pointer.substr(0, end);
        pointer.remove_prefix(end);
        if (const json::Node::Array* a = n->array()) {
            std::size_t i = 0;
            std::from_chars(key.data(), key.data() + key.size(), i);
            n = i < a->size() ? &(*a)[i] : nullptr;
        } else {
            n = n->find(key);
        }
    }
    return n;
}

// The compact JSON of the value at `pointer`, "" when there is none.
std::string json_at(const json::Node& root, std::string_view pointer)
{
    const json::Node* n = at(root, pointer);
    return n ? json::write(*n, json::Layout::Compact) : std::string();
}

std::string member_names(const json::Node& object)
{
    std::string s;
    for (const auto& m : *object.object()) s += (s.empty() ? "" : " ") + m.first;
    return s;
}

// A patched document: as JSON, and as the XML the converter makes of it.
struct Done {
    dashjson::Patched  patched;
    json::Node         json;
    pugi::xml_document xml;

    // The value of the attribute or the text of the element an XPath names.
    std::string x(const char* xpath) const
    {
        const pugi::xpath_node n = xml.select_node(xpath);
        if (n.attribute()) return n.attribute().value();
        return n.node().text().get();
    }
    std::size_t count(const char* xpath) const { return xml.select_nodes(xpath).size(); }
    std::string j(std::string_view pointer) const { return json_at(json, pointer); }
};

// `operations` applied to `mpd`, which must be accepted and must leave a
// JSON MPD the converter accepts.
Done applied(const std::string& operations, const std::string& mpd = kMpd)
{
    Done d;
    d.patched = dashjson::apply_patch(mpd, patch_of(operations));
    INFO(operations);
    INFO(dashjson::error_text(d.patched));
    REQUIRE(d.patched.ok);
    REQUIRE(d.patched.json.ends_with("}\n"));
    d.json = doc(d.patched.json);
    const dashjson::Converted c = dashjson::to_xml(d.patched.json, dashjson::schema_model());
    INFO(dashjson::error_text(c));
    REQUIRE(c.ok);
    REQUIRE(d.xml.load_buffer(c.xml.data(), c.xml.size()));
    return d;
}

// `operations` applied to `mpd`, which must be refused for `why`, with
// `part` in the reason.
dashjson::Patched refused(const std::string& operations, PatchRefusal why, std::string_view part = {}, const std::string& mpd = kMpd)
{
    dashjson::Patched p = dashjson::apply_patch(mpd, patch_of(operations));
    INFO(operations);
    INFO(dashjson::error_text(p));
    REQUIRE_FALSE(p.ok);
    CHECK(dashjson::refusal_name(p.refusal) == dashjson::refusal_name(why));
    CHECK(p.json.empty());
    CHECK(contains(p.why, part));
    return p;
}

std::string replaced(std::string text, std::string_view what, std::string_view with)
{
    const std::size_t i = text.find(what);
    REQUIRE(i != std::string::npos);
    return text.replace(i, what.size(), with);
}

} // namespace

// ── The whole of it, once ────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: a patch of every operation, against the XML it should leave", "[dash_json][dash_json_patch]")
{
    const std::string mpd = R"({
      "id": "m", "type": "dynamic", "profiles": "urn:mpeg:dash:profile:isoff-live:2011", "minBufferTime": "PT2S",
      "publishTime": "2026-03-01T10:00:00Z", "minimumUpdatePeriod": "PT2S",
      "PatchLocation": [{"$value": "p.json?v=1", "ttl": 30}],
      "Period": [
        {"id": "a", "start": "PT0S", "AdaptationSet": [{"id": 1, "mimeType": "video/mp4",
           "SegmentTemplate": {"timescale": 10, "media": "$Time$.m4s",
             "SegmentTimeline": {"S": [{"t": 0, "d": 20}, {"d": 20}, {"d": 20}]}},
           "Representation": [{"id": "r", "bandwidth": 1000}]}]},
        {"id": "gone", "start": "PT1S"}
      ]
    })";
    const std::string patch = R"({
      "mpdId": "m", "originalPublishTime": "2026-03-01T10:00:00Z", "publishTime": "2026-03-01T10:00:02Z",
      "operations": [
        {"replace": {"sel": "/MPD/@publishTime", "$value": "2026-03-01T10:00:02Z"}},
        {"replace": {"sel": "/MPD/PatchLocation[1]", "$value": "p.json?v=2"}},
        {"remove": {"sel": "/MPD/Period[@id='a']/AdaptationSet[@id='1']/SegmentTemplate/SegmentTimeline/S[1]"}},
        {"add": {"sel": "/MPD/Period[@id='a']/AdaptationSet[@id='1']/SegmentTemplate/SegmentTimeline", "S": {"d": 20, "r": 1}}},
        {"add": {"sel": "/MPD/Period[@id='a']/AdaptationSet[@id='1']/SegmentTemplate/SegmentTimeline/S[1]", "type": "@t", "$value": "20"}},
        {"add": {"sel": "/MPD", "type": "@mediaPresentationDuration", "$value": "PT9S"}},
        {"remove": {"sel": "/MPD/@minimumUpdatePeriod", "ws": "both"}},
        {"remove": {"sel": "/MPD/Period[@id='gone']"}},
        {"add": {"sel": "/MPD", "Period": {"id": "b", "start": "PT8S"}}},
        {"add": {"sel": "/MPD/Period[@id='a']", "pos": "before", "Period": {"id": "first", "start": "PT0S", "duration": "PT0S"}}},
        {"replace": {"sel": "/MPD/Period[@id='a']/AdaptationSet[1]/Representation[1]",
                     "Representation": {"id": "r2", "bandwidth": 2000}}}
      ]
    })";
    const std::string expected = R"(<?xml version="1.0" encoding="UTF-8"?>
<MPD xmlns="urn:mpeg:dash:schema:mpd:2011" id="m" type="dynamic" profiles="urn:mpeg:dash:profile:isoff-live:2011"
     minBufferTime="PT2S" publishTime="2026-03-01T10:00:02Z" mediaPresentationDuration="PT9S">
  <PatchLocation ttl="30">p.json?v=2</PatchLocation>
  <Period id="first" start="PT0S" duration="PT0S"/>
  <Period id="a" start="PT0S">
    <AdaptationSet id="1" mimeType="video/mp4">
      <SegmentTemplate timescale="10" media="$Time$.m4s">
        <SegmentTimeline><S t="20" d="20"/><S d="20"/><S d="20" r="1"/></SegmentTimeline>
      </SegmentTemplate>
      <Representation id="r2" bandwidth="2000"/>
    </AdaptationSet>
  </Period>
  <Period id="b" start="PT8S"/>
</MPD>
)";
    const dashjson::Patched p = dashjson::apply_patch(mpd, patch);
    INFO(dashjson::error_text(p));
    REQUIRE(p.ok);
    CHECK(p.operations == 11);
    CHECK(p.notes.empty());
    const dashjson::Converted c = dashjson::to_xml(p.json, dashjson::schema_model());
    REQUIRE(c.ok);
    const dashjson::XmlComparison same = dashjson::compare_xml(expected, c.xml);
    INFO(c.xml);
    REQUIRE(same.ok);
    for (const auto& d : same.differences) UNSCOPED_INFO(d.kind << " " << d.where << ": " << d.first << " / " << d.second);
    CHECK(same.differences.empty());
    // The string "20" became the integer its attribute is.
    const json::Node j = doc(p.json);
    CHECK(json_at(j, "/Period/1/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") == R"([{"t":20,"d":20},{"d":20},{"d":20,"r":1}])");
}

// ── Selectors ────────────────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: child steps, positions from 1, and the attribute step", "[dash_json][dash_json_patch]")
{
    // A single element is a step without a predicate; an array's item is counted from 1.
    Done d = applied(remove_op(kTimeline + "/S[2]"));
    CHECK(d.count("/MPD/Period[1]/AdaptationSet[1]/SegmentTemplate/SegmentTimeline/S") == 2);
    CHECK(d.j("/Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") == R"([{"t":0,"d":180000,"r":2},{"d":90000}])");
    d = applied(remove_op("/MPD/Period[2]/AdaptationSet[1]/Representation[1]/@bandwidth"));
    CHECK(d.x("/MPD/Period[2]/AdaptationSet/Representation/@id") == "w1"s);
    CHECK(d.count("/MPD/Period[2]/AdaptationSet/Representation/@bandwidth") == 0);
    CHECK(d.count("/MPD/Period[1]/AdaptationSet/Representation/@bandwidth") == 3);
    // Leading zeros are a position like any other.
    d = applied(remove_op("/MPD/Period[002]"));
    CHECK(d.count("/MPD/Period") == 1);
    CHECK(d.x("/MPD/Period/@id") == "p1"s);
    // The attribute step on the root, and on a single element.
    d = applied(remove_op("/MPD/@minimumUpdatePeriod") + "," + remove_op(kSet1 + "/SegmentTemplate/@initialization"));
    CHECK(d.count("/MPD/@minimumUpdatePeriod") == 0);
    CHECK(d.count("//SegmentTemplate/@initialization") == 0);
    CHECK(d.x("//SegmentTemplate/@media") == "v-$Time$.m4s"s);
}

TEST_CASE("dashjson::apply_patch: an attribute predicate's value is coerced to what the attribute is", "[dash_json][dash_json_patch]")
{
    // A string: as it is, in either kind of quotes.
    CHECK(applied(remove_op("/MPD/Period[@id='p2']")).x("/MPD/Period/@id") == "p1"s);
    CHECK(applied(remove_op(R"(/MPD/Period[@id=\"p1\"])")).x("/MPD/Period/@id") == "p2"s);
    CHECK(applied(remove_op("/MPD/Period[@id='p1']/AdaptationSet[@contentType='audio']")).count("/MPD/Period[1]/AdaptationSet") == 1);
    // An integer: by its value, however the predicate writes it.
    for (const char* two : { "2", "02", "+2" }) {
        const Done d = applied(remove_op("/MPD/Period[1]/AdaptationSet[@id='"s + two + "']"));
        CHECK(d.x("/MPD/Period[1]/AdaptationSet/@id") == "1"s);
        CHECK(d.count("/MPD/Period[1]/AdaptationSet") == 1);
    }
    // ... and nothing else: no element matches what is no integer.
    for (const char* not_two : { "2.0", "2e0", " 2", "two", "" })
        refused(remove_op("/MPD/Period[1]/AdaptationSet[@id='"s + not_two + "']"), PatchRefusal::NotFound, "satisfies [@id=");
    // A number: by its value.
    for (const char* sixty : { "60", "60.0", "6e1", "+60", "060" })
        CHECK(applied(remove_op("/MPD/PatchLocation[@ttl='"s + sixty + "']")).count("/MPD/PatchLocation") == 0);
    CHECK(applied(remove_op("/MPD/BaseURL[@availabilityTimeOffset='1.5']")).count("/MPD/BaseURL") == 1);
    refused(remove_op("/MPD/PatchLocation[@ttl='sixty']"), PatchRefusal::NotFound);
    refused(remove_op("/MPD/PatchLocation[@ttl='61']"), PatchRefusal::NotFound);
    // A boolean: true and 1, false and 0.
    for (const char* yes : { "true", "1" })
        CHECK(applied(remove_op("/MPD/Period[1]/AdaptationSet[@segmentAlignment='"s + yes + "']")).x("/MPD/Period[1]/AdaptationSet/@id") == "2"s);
    for (const char* no : { "false", "0" })
        CHECK(applied(remove_op("/MPD/BaseURL[@availabilityTimeComplete='"s + no + "']")).x("/MPD/BaseURL") == "https://cdn-b.example/live/"s);
    refused(remove_op("/MPD/Period[1]/AdaptationSet[@segmentAlignment='yes']"), PatchRefusal::NotFound);
    refused(remove_op("/MPD/Period[1]/AdaptationSet[@segmentAlignment='false']"), PatchRefusal::NotFound);
    // A list: item by item, the predicate's value split at white space.
    CHECK(applied(remove_op("/MPD/Period[1]/AdaptationSet[@audioSamplingRate='44100  48000']")).count("/MPD/Period[1]/AdaptationSet") == 1);
    refused(remove_op("/MPD/Period[1]/AdaptationSet[@audioSamplingRate='48000']"), PatchRefusal::NotFound);
    // An attribute the element has not, and a name that is a child element: no match.
    refused(remove_op("/MPD/Period[@duration='PT1S']"), PatchRefusal::NotFound);
    refused(remove_op("/MPD/ProgramInformation[@Title='A patched show']"), PatchRefusal::NotFound);
    // A predicate on a single element tests that element.
    CHECK(applied(remove_op(kSet1 + "/SegmentTemplate[@timescale='90000']")).count("//SegmentTemplate") == 0);
    refused(remove_op(kSet1 + "/SegmentTemplate[@timescale='1']"), PatchRefusal::NotFound);
}

TEST_CASE("dashjson::apply_patch: a value predicate compares an element's text", "[dash_json][dash_json_patch]")
{
    // Text in "$value"; the value holds the characters a selector is made of.
    Done d = applied(remove_op("/MPD/BaseURL[.='https://cdn-a.example/live/']"));
    CHECK(d.count("/MPD/BaseURL") == 1);
    CHECK(d.x("/MPD/BaseURL/@serviceLocation") == "b"s);
    d = applied(remove_op(R"(/MPD/BaseURL[.=\"https://cdn-b.example/live/\"]/@serviceLocation)"));
    CHECK(d.count("/MPD/BaseURL/@serviceLocation") == 1);
    d = applied(remove_op("/MPD/PatchLocation[.='patch.json?since=5']"));
    CHECK(d.count("/MPD/PatchLocation") == 0);
    // A text-only element is its string.
    d = applied(remove_op("/MPD/ProgramInformation[1]/Title[.='A patched show']"));
    CHECK(d.count("/MPD/ProgramInformation/Title") == 0);
    CHECK(d.x("/MPD/ProgramInformation/Source") == "nowhere"s);
    // Mixed content: the text of an Event.
    d = applied(remove_op("/MPD/Period[2]/EventStream[1]/Event[.='first']"));
    CHECK(d.x("/MPD/Period[2]/EventStream/Event/@id") == "2"s);
    refused(remove_op("/MPD/BaseURL[.='https://cdn-c.example/live/']"), PatchRefusal::NotFound, "satisfies [.=");
    refused(remove_op("/MPD/Period[.='p1']"), PatchRefusal::NotFound);
}

TEST_CASE("dashjson::apply_patch: an array or a single element, by the type of the parent", "[dash_json][dash_json_patch]")
{
    // UTCTiming is an array in the MPD and a single element in a ProducerReferenceTime.
    Done d = applied(remove_op("/MPD/UTCTiming[1]"));
    CHECK(d.count("/MPD/UTCTiming") == 0);
    CHECK(d.count("//ProducerReferenceTime/UTCTiming") == 1);
    d = applied(remove_op(kSet1 + "/ProducerReferenceTime[1]/UTCTiming"));
    CHECK(d.count("//ProducerReferenceTime/UTCTiming") == 0);
    CHECK(d.count("/MPD/UTCTiming") == 1);
    refused(remove_op(kSet1 + "/ProducerReferenceTime[1]/UTCTiming[1]"), PatchRefusal::Shape, "takes no positional predicate");
    d = applied(op("replace", kSet1 + "/ProducerReferenceTime[@id='7']/UTCTiming/@value", R"("$value": "2026-03-01T10:00:01Z")"));
    CHECK(d.x("//ProducerReferenceTime/UTCTiming/@value") == "2026-03-01T10:00:01Z"s);
    CHECK(d.x("/MPD/UTCTiming/@value") == "https://time.example/now"s);
    // Added to the MPD it joins the array; added to a ProducerReferenceTime that has one, it is refused.
    const std::string timing = R"("UTCTiming": {"schemeIdUri": "urn:mpeg:dash:utc:direct:2014", "value": "2026-03-01T10:00:02Z"})";
    d = applied(op("add", "/MPD", timing));
    CHECK(d.count("/MPD/UTCTiming") == 2);
    CHECK(d.x("/MPD/UTCTiming[2]/@value") == "2026-03-01T10:00:02Z"s);
    refused(op("add", kSet1 + "/ProducerReferenceTime[1]", timing), PatchRefusal::Exists, "a single element in the schema");
    // A step without a predicate names the whole array: for remove, and for nothing else.
    d = applied(remove_op("/MPD/BaseURL"));
    CHECK(d.count("/MPD/BaseURL") == 0);
    CHECK(d.json.find("BaseURL") == nullptr);
    refused(op("replace", "/MPD/BaseURL", R"("$value": "x")"), PatchRefusal::Shape, "valid for remove only");
    refused(op("add", "/MPD/Period", R"("AdaptationSet": {"id": 9})"), PatchRefusal::Shape, "valid for remove only");
    refused(remove_op("/MPD/Period/AdaptationSet[1]"), PatchRefusal::Shape, "a step into it needs a predicate");
    refused(remove_op("/MPD/Period/@id"), PatchRefusal::Shape, "is an array");
    // The document's shape against the schema's.
    const std::string single = replaced(kMpd, R"("PatchLocation": [{"$value": "patch.json?since=5", "ttl": 60}])",
                                        R"("PatchLocation": {"$value": "patch.json?since=5", "ttl": 60})");
    refused(remove_op("/MPD/PatchLocation"), PatchRefusal::Shape, "a single value here and an array in the schema", single);
    refused(op("add", "/MPD", R"("PatchLocation": {"$value": "q.json"})"), PatchRefusal::Shape, "", single);
    const std::string many = replaced(kMpd, R"("SegmentBase": {"indexRange": "800-1199", "Initialization": {"range": "0-799"}})",
                                      R"("SegmentBase": [{"indexRange": "800-1199"}, {"indexRange": "1200-1599"}])");
    refused(remove_op("/MPD/Period[1]/AdaptationSet[2]/SegmentBase[2]"), PatchRefusal::Shape,
            "an array here and a single element in the schema", many);
}

TEST_CASE("dashjson::apply_patch: what a selector names is one element, and one that is there", "[dash_json][dash_json_patch]")
{
    // Beyond the array, on either side.
    for (const char* n : { "0", "3", "99", "18446744073709551616", "99999999999999999999999999999999" }) {
        const dashjson::Patched p = refused(remove_op("/MPD/Period["s + n + "]"), PatchRefusal::OutOfBounds, "the array has 2 items");
        CHECK(p.operation == 1);
    }
    refused(remove_op(kTimeline + "/S[4]"), PatchRefusal::OutOfBounds);
    // Names that are not there.
    refused(remove_op("/MPD/Location[1]"), PatchRefusal::NotFound, "MPD has no Location");
    refused(remove_op("/MPD/Period[1]/SegmentBase"), PatchRefusal::NotFound);
    refused(remove_op("/MPD/Period[1]/Nothing"), PatchRefusal::NotFound);
    refused(remove_op("/MPD/@mediaPresentationDuration"), PatchRefusal::NotFound, "has no attribute");
    refused(remove_op("/MPD/Period[1]/@Nothing"), PatchRefusal::NotFound);
    // An attribute where an element is named, and the other way round.
    refused(remove_op("/MPD/publishTime"), PatchRefusal::NotFound, "is an attribute of MPDtype");
    refused(remove_op("/MPD/@Period"), PatchRefusal::NotFound, "is a child element of MPDtype");
    // A step into text.
    refused(remove_op("/MPD/ProgramInformation[1]/Title/Sub"), PatchRefusal::NotFound, "has no child elements");
    refused(remove_op("/MPD/ProgramInformation[1]/Title/@lang"), PatchRefusal::NotFound, "has no attributes");
    // Two elements that satisfy one predicate: the selector names neither.
    const std::string twins = replaced(kMpd, R"("id": "p2", "start": "PT60S")", R"("id": "p1", "start": "PT60S")");
    const dashjson::Patched p = refused(remove_op("/MPD/Period[@id='p1']"), PatchRefusal::Ambiguous, "2 of the 2 Period", twins);
    CHECK(p.kind == "remove");
    CHECK(p.selector == "/MPD/Period[@id='p1']");
    refused(remove_op("/MPD/BaseURL[@serviceLocation='a']/@byteRange"), PatchRefusal::NotFound);
    CHECK(applied(remove_op("/MPD/Period[2]"), twins).count("/MPD/Period") == 1);
}

TEST_CASE("dashjson::apply_patch: a selector outside the profile refuses the patch", "[dash_json][dash_json_patch]")
{
    struct Case {
        const char* sel;
        const char* part;
    };
    const Case cases[] = {
        { "", "an empty selector" },
        { "MPD/Period[1]", "a relative selector" },
        { "Period[1]", "a relative selector" },
        { "id('p1')", "id()" },
        { "/id('p1')/AdaptationSet[1]", "id()" },
        { "//Period", "the descendant axis" },
        { "/MPD//Representation[1]", "the descendant axis" },
        { "/Period[1]", "not MPD" },
        { "/MPDx/Period[1]", "not MPD" },
        { "/mpd:MPD/Period[1]", "not MPD" },
        { "/MPD[1]/Period[1]", "a predicate on the root step" },
        { "/MPD/", "ends with" },
        { "/MPD/Period[1]/", "ends with" },
        { "/MPD/*", "wildcard" },
        { "/MPD/Period[1]/*/Representation[1]", "wildcard" },
        { "/MPD/Period[1]/..", "the parent axis" },
        { "/MPD/./Period[1]", "as a step" },
        { "/MPD/Period[1]/text()", "text()" },
        { "/MPD/BaseURL[1]/text()[1]", "text()" },
        { "/MPD/comment()", "comment()" },
        { "/MPD/processing-instruction('x')", "processing-instruction()" },
        { "/MPD/Period[1]/last()", "functions are not in the profile" },
        { "/MPD/namespace::kx", "namespace::" },
        { "/MPD/Period[1]/parent::MPD", "the axis parent::" },
        { "/MPD/child::Period[1]", "the axis child::" },
        { "/MPD/Period[1]/following-sibling::Period", "the axis following-sibling::" },
        { "/MPD/Period[1][@id='p1']", "a second predicate" },
        { "/MPD/Period[@id='p1'][1]", "a second predicate" },
        { "/MPD/Period[@id='p1' and @start='PT0S']", "no \"and\"" },
        { "/MPD/Period[@id='p1' or @id='p2']", "no \"and\"" },
        { "/MPD/Period[last()]", "a function in a predicate" },
        { "/MPD/Period[position()=1]", "a function in a predicate" },
        { "/MPD/Period[1+1]", "arithmetic" },
        { "/MPD/Period[ 1 ]", "the predicate [ 1 ]" },
        { "/MPD/Period[-1]", "the predicate [-1]" },
        { "/MPD/Period[@id]", "no equality" },
        { "/MPD/Period[@id!='p1']", "no equality" },
        { "/MPD/Period[@id=p1]", "without quotes" },
        { "/MPD/Period[@id='p1]", "closing quote" },
        { "/MPD/Period[@='p1']", "without an attribute name" },
        { "/MPD/Period[@kx:level='3']", "a qualified attribute name" },
        { "/MPD/ProgramInformation[Title='A patched show']", "a predicate on a child element" },
        { "/MPD/BaseURL[..='x']", "the predicate [..='x']" },
        { "/MPD/Period[1", "arithmetic" },
        { "/MPD/Period[]", "the predicate []" },
        { "/MPD/@", "without an attribute name" },
        { "/MPD/@id/x", "a step after an attribute step" },
        { "/MPD/@id[1]", "after the attribute name" },
        { "/MPD/@kx:level", "a qualified attribute name" },
        { "/MPD/Period[1]/@xlink:href", "a qualified attribute name" },
        { "/MPD/kx:", "without a name after its colon" },
        { "/MPD/Period[1]x", "after the step Period[1]" },
        { "/MPD/1Period", "where a step's name is expected" },
        { "/MPD/$value", "where a step's name is expected" },
        { "/MPD/Period[1] ", "after the step Period[1]" },
    };
    for (const Case& c : cases) {
        const std::string sel = c.sel;
        // The same for each operation, and before any other operation is applied.
        const std::string_view part = c.part;
        dashjson::Patched p = refused(remove_op("/MPD/@minimumUpdatePeriod") + "," + remove_op(sel), PatchRefusal::Selector, part);
        CHECK(p.operation == 2);
        CHECK(p.operations == 2);
        CHECK(p.selector == sel);
        refused(op("replace", sel, R"("$value": "x")"), PatchRefusal::Selector, part);
        refused(op("add", sel, R"("Period": {"id": "n"})"), PatchRefusal::Selector, part);
    }
    // In a predicate's value every character but its quote is the value's.
    const std::string odd = replaced(kMpd, R"("serviceLocation": "b")", R"("serviceLocation": "it's [1]/@x")");
    CHECK(applied(remove_op(R"(/MPD/BaseURL[@serviceLocation=\"it's [1]/@x\"])"), odd).count("/MPD/BaseURL") == 1);
    refused(remove_op(R"(/MPD/BaseURL[@serviceLocation='it's [1]/@x'])"), PatchRefusal::Selector, "after a predicate's value");
}

// ── add ──────────────────────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: add puts an attribute on an element, with the value of its type", "[dash_json][dash_json_patch]")
{
    // A string, an integer from a string and from a number, a boolean, a double, a list.
    Done d = applied(op("add", "/MPD", R"("type": "@mediaPresentationDuration", "$value": "PT1H")") + "," +
                     op("add", "/MPD/Period[1]/AdaptationSet[2]", R"("type": "@group", "$value": "3")") + "," +
                     op("add", "/MPD/Period[1]/AdaptationSet[2]", R"("type": "@maxWidth", "$value": 1920)") + "," +
                     op("add", "/MPD/Period[1]/AdaptationSet[2]", R"("type": "@bitstreamSwitching", "$value": "1")") + "," +
                     op("add", "/MPD/BaseURL[2]", R"("type": "@availabilityTimeOffset", "$value": "2.50")") + "," +
                     op("add", "/MPD/Period[2]/AdaptationSet[1]", R"("type": "@audioSamplingRate", "$value": " 22050 44100 ")") + "," +
                     op("add", "/MPD/Period[2]/AdaptationSet[1]/Representation[1]", R"("type": "@codecs", "$value": 7)"));
    CHECK(d.j("/mediaPresentationDuration") == R"("PT1H")");
    CHECK(d.j("/Period/0/AdaptationSet/1/group") == "3");
    CHECK(d.j("/Period/0/AdaptationSet/1/maxWidth") == "1920");
    CHECK(d.j("/Period/0/AdaptationSet/1/bitstreamSwitching") == "true");
    CHECK(d.j("/BaseURL/1/availabilityTimeOffset") == "2.5");
    CHECK(d.j("/Period/1/AdaptationSet/0/audioSamplingRate") == "[22050,44100]");
    CHECK(d.j("/Period/1/AdaptationSet/0/Representation/0/codecs") == R"("7")");
    CHECK(d.x("/MPD/@mediaPresentationDuration") == "PT1H"s);
    CHECK(d.x("/MPD/Period[1]/AdaptationSet[2]/@bitstreamSwitching") == "true"s);
    CHECK(d.x("/MPD/Period[2]/AdaptationSet[1]/@audioSamplingRate") == "22050 44100"s);
    // The new member stands where the schema's order has it: among the attributes, before the child elements.
    CHECK(member_names(d.json).starts_with("$ns id profiles type availabilityStartTime publishTime mediaPresentationDuration "
                                           "minimumUpdatePeriod minBufferTime ProgramInformation"));
    // An attribute that is there, one the type has not, a child element's name, an element that is text.
    refused(op("add", "/MPD", R"("type": "@publishTime", "$value": "2026-03-01T10:05:04Z")"), PatchRefusal::Exists, "already");
    refused(op("add", "/MPD", R"("type": "@colour", "$value": "red")"), PatchRefusal::NotFound, "MPDtype has no attribute colour");
    refused(op("add", "/MPD", R"("type": "@Period", "$value": "x")"), PatchRefusal::NotFound);
    refused(op("add", "/MPD/ProgramInformation[1]/Title", R"("type": "@lang", "$value": "en")"), PatchRefusal::Shape, "takes no attribute");
    // What "type" and its companions may be.
    refused(op("add", "/MPD", R"("type": "@mediaPresentationDuration")"), PatchRefusal::Payload, "without \"$value\"");
    refused(op("add", "/MPD", R"("type": "@mediaPresentationDuration", "$value": "PT1H", "Period": {"id": "n"})"), PatchRefusal::Payload,
            "with \"type\"");
    refused(op("add", "/MPD", R"("type": "@mediaPresentationDuration", "$value": "PT1H", "pos": "prepend")"), PatchRefusal::Feature,
            "an attribute has no position");
    refused(op("add", "/MPD", R"("type": "namespace::kx", "$value": "urn:example:keys:2026")"), PatchRefusal::Feature, "namespace::");
    refused(op("add", "/MPD", R"("type": "mediaPresentationDuration", "$value": "PT1H")"), PatchRefusal::Feature, "\"@\" and its name");
    refused(op("add", "/MPD", R"("type": "@", "$value": "PT1H")"), PatchRefusal::Feature, "without an attribute name");
    refused(op("add", "/MPD/Period[1]", R"("type": "@xlink:href", "$value": "https://example.com/p.json")"), PatchRefusal::Feature,
            "a qualified attribute name");
    refused(op("add", "/MPD", R"("type": "@id x", "$value": "PT1H")"), PatchRefusal::Feature, "after the attribute name");
    refused(op("add", "/MPD", R"("type": 5, "$value": "PT1H")"), PatchRefusal::PatchDocument, "\"type\" is a string");
    refused(op("add", "/MPD/@mediaPresentationDuration", R"("$value": "PT1H")"), PatchRefusal::Selector, "ends in an attribute step");
    refused(op("add", "/MPD", R"("$value": "PT1H")"), PatchRefusal::Feature, "\"$value\" in an add without \"type\"");
    refused(op("add", "/MPD", R"("type": "@mediaPresentationDuration", "$value": ["PT1H"])"), PatchRefusal::Payload, "is a scalar");
}

TEST_CASE("dashjson::apply_patch: add puts an element into its array, or sets a single one", "[dash_json][dash_json_patch]")
{
    // Appended: one object, or every item of an array.
    Done d = applied(op("add", kTimeline, R"("S": {"d": 90000})") + "," + op("add", kTimeline, R"("S": [{"d": 1}, {"d": 2, "r": 3}])"));
    CHECK(d.j("/Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") ==
          R"([{"t":0,"d":180000,"r":2},{"d":180000},{"d":90000},{"d":90000},{"d":1},{"d":2,"r":3}])");
    CHECK(d.count("//SegmentTimeline/S") == 6);
    // A payload is used as it is: what it holds is not coerced.
    d = applied(op("add", kTimeline, R"("S": {"d": "90000", "r": 1.0})"));
    CHECK(d.j("/Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S/3") == R"({"d":"90000","r":1.0})");
    CHECK(d.x("//SegmentTimeline/S[4]/@d") == "90000"s);
    // An empty array adds nothing.
    CHECK(applied(op("add", kTimeline, R"("S": [])")).count("//SegmentTimeline/S") == 3);
    // Where the parent has none yet, the array is made, in the schema's place.
    d = applied(op("add", "/MPD", R"("Location": {"$value": "https://example.com/next.json"})"));
    CHECK(d.j("/Location") == R"([{"$value":"https://example.com/next.json"}])");
    CHECK(contains(member_names(d.json), "BaseURL Location PatchLocation Period"));
    // prepend: at the beginning, an array's items in their order.
    d = applied(op("add", "/MPD", R"("pos": "prepend", "Period": [{"id": "n1", "start": "PT0S"}, {"id": "n2", "start": "PT0S"}])"));
    CHECK(d.x("/MPD/Period[1]/@id") == "n1"s);
    CHECK(d.x("/MPD/Period[2]/@id") == "n2"s);
    CHECK(d.x("/MPD/Period[3]/@id") == "p1"s);
    CHECK(d.count("/MPD/Period") == 4);
    // before and after a sibling the selector names.
    d = applied(op("add", "/MPD/Period[@id='p2']", R"("pos": "before", "Period": {"id": "mid"})") + "," +
                op("add", "/MPD/Period[1]", R"("pos": "after", "Period": [{"id": "x1"}, {"id": "x2"}])") + "," +
                op("add", "/MPD/Period[5]", R"("pos": "after", "Period": {"id": "last"})") + "," +
                op("add", "/MPD/Period[1]", R"("pos": "before", "Period": {"id": "first"})"));
    std::string ids;
    for (const pugi::xpath_node& n : d.xml.select_nodes("/MPD/Period/@id")) ids += n.attribute().value() + " "s;
    CHECK(ids == "first p1 x1 x2 mid p2 last ");
    // A single element: set where there is none, with or without prepend; a text-only one is a string.
    d = applied(op("add", "/MPD/Period[2]/AdaptationSet[1]", R"("SegmentBase": {"indexRange": "0-99"})") + "," +
                op("add", "/MPD/Period[1]/AdaptationSet[2]/SegmentBase", R"("pos": "prepend", "RepresentationIndex": {"range": "5-9"})") + "," +
                op("add", "/MPD/ProgramInformation[1]", R"("Copyright": "nobody")"));
    CHECK(d.j("/Period/1/AdaptationSet/0/SegmentBase") == R"({"indexRange":"0-99"})");
    CHECK(d.x("/MPD/Period[1]/AdaptationSet[2]/SegmentBase/RepresentationIndex/@range") == "5-9"s);
    CHECK(d.j("/ProgramInformation/0") == R"({"lang":"en","Title":"A patched show","Source":"nowhere","Copyright":"nobody"})");
    // ... and refused where there is one.
    refused(op("add", kSet1, R"("SegmentTemplate": {"timescale": 1})"), PatchRefusal::Exists, "replace changes it");
    refused(op("add", "/MPD/ProgramInformation[1]", R"("Title": "another")"), PatchRefusal::Exists);
    refused(op("add", kSet1 + "/SegmentTemplate", R"("pos": "after", "SegmentTemplate": {"timescale": 1})"), PatchRefusal::Exists,
            "another cannot stand after it");
}

TEST_CASE("dashjson::apply_patch: what an add's payload must be", "[dash_json][dash_json_patch]")
{
    refused(op("add", "/MPD", ""), PatchRefusal::Payload, "add without a payload");
    refused(op("add", "/MPD", R"("Period": {"id": "n"}, "Location": {"$value": "x"})"), PatchRefusal::Payload, "2 payload members");
    // The draft's table of add names a property "value"; the property is "$value", and "value" is no element.
    refused(op("add", "/MPD", R"("type": "@mediaPresentationDuration", "value": "PT1H")"), PatchRefusal::Payload, "with \"type\"");
    refused(op("add", "/MPD", R"("Nothing": {"id": "n"})"), PatchRefusal::NotFound, "MPDtype has no child element Nothing");
    refused(op("add", "/MPD", R"("mediaPresentationDuration": "PT1H")"), PatchRefusal::Payload, "is an attribute of MPDtype");
    // The shape of the element in the mapping.
    refused(op("add", "/MPD", R"("Period": "p3")"), PatchRefusal::Payload, "a Period is an object");
    refused(op("add", "/MPD", R"("Period": [{"id": "n"}, 5])"), PatchRefusal::Payload, "a Period is an object");
    refused(op("add", "/MPD", R"("Period": null)"), PatchRefusal::Payload);
    refused(op("add", "/MPD", R"("Period": [[{"id": "n"}]])"), PatchRefusal::Payload);
    refused(op("add", "/MPD/Period[2]/AdaptationSet[1]", R"("SegmentBase": [{"indexRange": "0-99"}])"), PatchRefusal::Payload,
            "one value, not an array");
    refused(op("add", "/MPD/ProgramInformation[1]", R"("Copyright": {"$value": "nobody"})"), PatchRefusal::Payload,
            "a string, a number or a boolean");
    // "pos".
    refused(op("add", "/MPD", R"("pos": "append", "Period": {"id": "n"})"), PatchRefusal::Feature, "before, after or prepend");
    refused(op("add", "/MPD", R"("pos": true, "Period": {"id": "n"})"), PatchRefusal::PatchDocument, "\"pos\" is a string");
    refused(op("add", "/MPD", R"("pos": "before", "Period": {"id": "n"})"), PatchRefusal::Shape, "it has no sibling");
    refused(op("add", "/MPD/Period[1]", R"("pos": "before", "BaseURL": {"$value": "x"})"), PatchRefusal::Payload,
            "no order between elements of different names");
    refused(op("add", "/MPD/Period", R"("pos": "before", "Period": {"id": "n"})"), PatchRefusal::Shape);
    // A parent that has no child elements.
    refused(op("add", "/MPD/ProgramInformation[1]/Title", R"("Title": "x")"), PatchRefusal::Shape, "has no child elements");
}

// ── replace ──────────────────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: replace gives an attribute a value of its type", "[dash_json][dash_json_patch]")
{
    Done d = applied(op("replace", "/MPD/@publishTime", R"("$value": "2026-03-01T10:05:04Z")") + "," +
                     op("replace", kTimeline + "/S[1]/@r", R"("$value": 9)") + "," +
                     op("replace", kTimeline + "/S[2]/@d", R"("$value": " +0180 ")") + "," +
                     op("replace", kTimeline + "/S[3]/@d", R"("$value": 5.0)") + "," +
                     op("replace", "/MPD/PatchLocation[1]/@ttl", R"("$value": "7.50")") + "," +
                     op("replace", "/MPD/BaseURL[1]/@availabilityTimeOffset", R"("$value": 2.50)") + "," +
                     op("replace", "/MPD/BaseURL[1]/@availabilityTimeComplete", R"("$value": "1")") + "," +
                     op("replace", kSet1 + "/@segmentAlignment", R"("$value": false)") + "," +
                     op("replace", "/MPD/Period[1]/AdaptationSet[2]/@audioSamplingRate", R"("$value": 96000)") + "," +
                     op("replace", "/MPD/Period[1]/AdaptationSet[2]/@lang", R"("$value": true)") + "," +
                     op("replace", "/MPD/Period[1]/@id", R"("$value": 12)"));
    CHECK(d.j("/publishTime") == R"("2026-03-01T10:05:04Z")");
    CHECK(d.j("/Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") == R"([{"t":0,"d":180000,"r":9},{"d":180},{"d":5}])");
    CHECK(d.j("/PatchLocation/0/ttl") == "7.5");
    // A number given as a number is written as it was given.
    CHECK(d.j("/BaseURL/0/availabilityTimeOffset") == "2.50");
    CHECK(d.j("/BaseURL/0/availabilityTimeComplete") == "true");
    CHECK(d.j("/Period/0/AdaptationSet/0/segmentAlignment") == "false");
    CHECK(d.j("/Period/0/AdaptationSet/1/audioSamplingRate") == "[96000]");
    CHECK(d.j("/Period/0/AdaptationSet/1/lang") == R"("true")");
    CHECK(d.j("/Period/0/id") == R"("12")");
    CHECK(d.x("/MPD/Period[1]/@id") == "12"s);
    CHECK(d.x("/MPD/BaseURL[1]/@availabilityTimeComplete") == "true"s);
    // What xs:double has and JSON has no number for stays a string.
    d = applied(op("replace", "/MPD/BaseURL[1]/@availabilityTimeOffset", R"("$value": "INF")"));
    CHECK(d.j("/BaseURL/0/availabilityTimeOffset") == R"("INF")");
    CHECK(d.x("/MPD/BaseURL[1]/@availabilityTimeOffset") == "INF"s);
    // A value that is not of the type refuses the operation.
    struct Case {
        const char* sel;
        const char* value;
        const char* part;
    };
    const Case cases[] = {
        { "/S[1]/@r", R"("nine")", "is not an integer (xs:integer)" },
        { "/S[1]/@r", "9.5", "is not an integer" },
        { "/S[1]/@r", "true", "is not an integer" },
        { "/S[1]/@r", R"("9.0")", "is not an integer" },
        { "/S[1]/@r", "1e300", "is not an integer" },
        { "/S[1]/@d", R"("")", "is not an integer (xs:unsignedLong)" },
    };
    for (const Case& c : cases) refused(op("replace", kTimeline + c.sel, "\"$value\": "s + c.value), PatchRefusal::Value, c.part);
    refused(op("replace", "/MPD/PatchLocation[1]/@ttl", R"("$value": "soon")"), PatchRefusal::Value, "is not a number (xs:double)");
    refused(op("replace", "/MPD/PatchLocation[1]/@ttl", R"("$value": false)"), PatchRefusal::Value, "is not a number");
    refused(op("replace", kSet1 + "/@segmentAlignment", R"("$value": "yes")"), PatchRefusal::Value, "is not a boolean (xs:boolean)");
    refused(op("replace", kSet1 + "/@segmentAlignment", R"("$value": 1)"), PatchRefusal::Value, "is not a boolean");
    refused(op("replace", "/MPD/Period[1]/AdaptationSet[2]/@audioSamplingRate", R"("$value": "48000 high")"), PatchRefusal::Value,
            "is not an integer");
    // The attribute must be there, and its value is "$value".
    refused(op("replace", "/MPD/@mediaPresentationDuration", R"("$value": "PT1H")"), PatchRefusal::NotFound, "has no attribute");
    refused(op("replace", "/MPD/@publishTime", ""), PatchRefusal::Payload, "without \"$value\"");
    refused(op("replace", "/MPD/@publishTime", R"("publishTime": "2026-03-01T10:05:04Z")"), PatchRefusal::Payload, "names an attribute");
    refused(op("replace", "/MPD/@publishTime", R"("$value": {"t": 1})"), PatchRefusal::Payload, "is a scalar");
    refused(op("replace", "/MPD/@publishTime", R"("$value": null)"), PatchRefusal::Payload, "is a scalar");
}

TEST_CASE("dashjson::apply_patch: replace with \"$value\" changes an element's text and keeps its attributes",
          "[dash_json][dash_json_patch]")
{
    // Simple content: into "$value". A text-only element: the string itself. Mixed content: "$value" beside the rest.
    Done d = applied(op("replace", "/MPD/PatchLocation[1]", R"("$value": "patch.json?since=9")") + "," +
                     op("replace", "/MPD/BaseURL[@serviceLocation='a']", R"("$value": "https://cdn-z.example/live/")") + "," +
                     op("replace", "/MPD/ProgramInformation[1]/Title", R"("$value": "Another title")") + "," +
                     op("replace", "/MPD/Period[2]/EventStream[1]/Event[1]", R"("$value": "second thoughts")") + "," +
                     op("replace", "/MPD/Period[2]/EventStream[1]/Event[2]", R"("$value": 12)"));
    CHECK(d.j("/PatchLocation/0") == R"({"$value":"patch.json?since=9","ttl":60})");
    CHECK(d.j("/BaseURL/0") ==
          R"({"$value":"https://cdn-z.example/live/","serviceLocation":"a","availabilityTimeOffset":1.50,"availabilityTimeComplete":false})");
    CHECK(d.j("/ProgramInformation/0/Title") == R"("Another title")");
    CHECK(d.j("/Period/1/EventStream/0/Event/0") == R"({"presentationTime":18446744073709551615,"id":1,"$value":"second thoughts"})");
    CHECK(d.j("/Period/1/EventStream/0/Event/1") == R"({"$value":"12","presentationTime":5,"id":2})");
    CHECK(d.x("/MPD/PatchLocation") == "patch.json?since=9"s);
    CHECK(d.x("/MPD/PatchLocation/@ttl") == "60"s);
    CHECK(d.x("/MPD/ProgramInformation/Title") == "Another title"s);
    CHECK(d.x("/MPD/Period[2]/EventStream/Event[2]") == "12"s);
    // Markup in "$value" is text like any other.
    d = applied(op("replace", "/MPD/ProgramInformation[1]/Title", R"("$value": "<Title>a &amp; b</Title>")"));
    CHECK(d.x("/MPD/ProgramInformation/Title") == "<Title>a &amp; b</Title>"s);
    CHECK(d.count("/MPD/ProgramInformation/Title/Title") == 0);
    // An element without text takes none.
    refused(op("replace", "/MPD/Period[1]", R"("$value": "<Period id=\"n\"/>")"), PatchRefusal::Payload, "has no text in the schema");
    refused(op("replace", "/MPD", R"("$value": "x")"), PatchRefusal::Payload, "has no text in the schema");
    refused(op("replace", kSet1 + "/SegmentTemplate", R"("$value": "x")"), PatchRefusal::Payload);
}

TEST_CASE("dashjson::apply_patch: replace with a payload puts an element in the place of one of its name",
          "[dash_json][dash_json_patch]")
{
    Done d = applied(op("replace", kSet1 + "/SegmentTemplate", R"("SegmentTemplate": {"timescale": 1000, "media": "n-$Number$.m4s", "startNumber": 5})") + "," +
                     op("replace", "/MPD/Period[@id='p2']", R"("Period": {"id": "p9", "start": "PT61S"})") + "," +
                     op("replace", "/MPD/ProgramInformation[1]/Source", R"("Source": "somewhere")") + "," +
                     op("replace", "/MPD/BaseURL[2]", R"("BaseURL": {"$value": "https://cdn-y.example/"})"));
    CHECK(d.j("/Period/0/AdaptationSet/0/SegmentTemplate") == R"({"timescale":1000,"media":"n-$Number$.m4s","startNumber":5})");
    CHECK(d.j("/Period/1") == R"({"id":"p9","start":"PT61S"})");
    CHECK(d.count("/MPD/Period") == 2);
    CHECK(d.count("/MPD/Period[2]/*") == 0);
    CHECK(d.x("/MPD/ProgramInformation/Source") == "somewhere"s);
    CHECK(d.j("/BaseURL/1") == R"({"$value":"https://cdn-y.example/"})");
    // The members of the object the payload stands in keep their places.
    CHECK(member_names(*at(d.json, "/Period/0/AdaptationSet/0")) ==
          "id contentType mimeType segmentAlignment ContentProtection ProducerReferenceTime SegmentTemplate Representation");
    refused(op("replace", "/MPD/Period[1]", R"("AdaptationSet": {"id": 9})"), PatchRefusal::Payload, "of its own name");
    refused(op("replace", "/MPD/Period[1]", R"("Period": [{"id": "n"}])"), PatchRefusal::Payload, "an array as the payload of replace");
    refused(op("replace", "/MPD/Period[1]", R"("Period": "n")"), PatchRefusal::Payload, "a Period is an object");
    refused(op("replace", "/MPD/ProgramInformation[1]/Title", R"("Title": {"$value": "n"})"), PatchRefusal::Payload);
    refused(op("replace", "/MPD/Period[1]", R"("Period": {"id": "n"}, "$value": "x")"), PatchRefusal::Payload, "one of the two");
    refused(op("replace", "/MPD/Period[1]", R"("Period": {"id": "n"}, "Other": {"id": "m"})"), PatchRefusal::Payload, "2 payload members");
    refused(op("replace", "/MPD/Period[1]", ""), PatchRefusal::Payload, "without \"$value\" and without an element payload");
    refused(op("replace", "/MPD/Period", R"("Period": {"id": "n"})"), PatchRefusal::Shape, "valid for remove only");
    refused(op("replace", "/MPD", R"("MPD": {"id": "n"})"), PatchRefusal::Feature, "the root element is not replaced");
    // "pos" and "type" are add's: in a replace they are a payload's name like any other.
    refused(op("replace", "/MPD/Period[1]", R"("pos": "before")"), PatchRefusal::Payload, "the payload is named pos");
}

// ── remove ───────────────────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: remove takes an attribute, an item, an array or a single element", "[dash_json][dash_json_patch]")
{
    Done d = applied(remove_op("/MPD/Period[1]/AdaptationSet[2]/SegmentBase") + "," + remove_op("/MPD/@minimumUpdatePeriod") + "," +
                     remove_op("/MPD/ProgramInformation[1]/Source") + "," + remove_op(kTimeline + "/S[1]") + "," +
                     remove_op("/MPD/Period[1]/AdaptationSet[1]/Representation"));
    CHECK(d.count("//SegmentBase") == 0);
    CHECK(d.count("/MPD/@minimumUpdatePeriod") == 0);
    CHECK(d.count("//Source") == 0);
    CHECK(d.count("//SegmentTimeline/S") == 2);
    CHECK(d.count("/MPD/Period[1]/AdaptationSet[1]/Representation") == 0);
    CHECK(d.count("/MPD/Period[1]/AdaptationSet[2]/Representation") == 1);
    CHECK(at(d.json, "/Period/0/AdaptationSet/0/Representation") == nullptr);
    // An array whose last item is removed stays, empty, and converts to no element; a later add fills it,
    // and without a predicate the step still names it.
    d = applied(remove_op("/MPD/PatchLocation[1]") + "," + remove_op("/MPD/Period[2]/AdaptationSet[@id='1']"));
    CHECK(d.j("/PatchLocation") == "[]");
    CHECK(d.j("/Period/1/AdaptationSet") == "[]");
    CHECK(d.count("/MPD/PatchLocation") == 0);
    CHECK(d.count("/MPD/Period[2]/AdaptationSet") == 0);
    d = applied(remove_op("/MPD/PatchLocation[1]") + "," + op("add", "/MPD", R"("PatchLocation": {"$value": "next.json"})"));
    CHECK(d.j("/PatchLocation") == R"([{"$value":"next.json"}])");
    d = applied(remove_op("/MPD/PatchLocation[1]") + "," + remove_op("/MPD/PatchLocation"));
    CHECK(d.json.find("PatchLocation") == nullptr);
    refused(remove_op("/MPD/PatchLocation[1]") + "," + remove_op("/MPD/PatchLocation[1]"), PatchRefusal::OutOfBounds,
            "the array has 0 items");
    // "ws" is accepted, whatever it holds, and changes nothing.
    for (const char* ws : { R"("before")", R"("after")", R"("both")", R"("sideways")", "7", "null" }) {
        d = applied(R"({"remove": {"ws": )"s + ws + R"(, "sel": "/MPD/Period[2]"}})");
        CHECK(d.count("/MPD/Period") == 1);
    }
    // Nothing else belongs in a remove; the root stays.
    refused(R"({"remove": {"sel": "/MPD/Period[2]", "Period": {"id": "n"}}})", PatchRefusal::Feature, "remove takes \"sel\" and \"ws\"");
    refused(R"({"remove": {"sel": "/MPD/Period[2]", "$value": "x"}})", PatchRefusal::Feature);
    refused(R"({"remove": {"sel": "/MPD/Period[2]", "pos": "before"}})", PatchRefusal::Feature);
    refused(remove_op("/MPD"), PatchRefusal::Feature, "the root element is not removed");
}

// ── Content of other namespaces ──────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: elements of another namespace, by the prefix of the MPD's \"$ns\"", "[dash_json][dash_json_patch]")
{
    // Under the prefix key of an element of the DASH namespace; inside it, its own children.
    Done d = applied(op("replace", kProtection + "/kx:box", R"("$value": "BBBB")") + "," +
                     op("replace", kProtection + "/kx:box/@kind", R"("$value": "b")") + "," + remove_op(kProtection + "/kx:box/kx:inner"));
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0/kx") == R"({"level":"3","box":{"kind":"b","$value":"BBBB"}})");
    CHECK(d.x("//ContentProtection/kx:box") == "BBBB"s);
    CHECK(d.x("//ContentProtection/kx:box/@kind") == "b"s);
    CHECK(d.x("//ContentProtection/@kx:level") == "3"s);
    // A text-only element is its string; a predicate tests an attribute of the namespace's list.
    d = applied(op("replace", kProtection + "/kx:box[@kind='a']/kx:inner", R"("$value": "deeper")") + "," +
                op("add", kProtection + "/kx:box", R"("type": "@level", "$value": "9")"));
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0/kx/box") == R"({"kind":"a","$value":"AAAA","inner":"deeper","level":"9"})");
    refused(remove_op(kProtection + "/kx:box[@kind='z']"), PatchRefusal::NotFound);
    refused(remove_op(kProtection + "/kx:box[@inner='deep']"), PatchRefusal::NotFound);
    CHECK(applied(remove_op(kProtection + "/kx:box[.='AAAA']")).count("//kx:box") == 0);
    // One element is a value and takes [1]; with a second it is an array.
    CHECK(applied(remove_op(kProtection + "/kx:box[1]")).count("//kx:box") == 0);
    refused(remove_op(kProtection + "/kx:box[2]"), PatchRefusal::OutOfBounds, "there is one kx:box here");
    d = applied(op("add", kProtection, R"("kx": {"box": {"kind": "b", "$value": "BBBB"}, "seal": "wax"})"));
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0/kx") ==
          R"({"level":"3","box":[{"kind":"a","$value":"AAAA","inner":"deep"},{"kind":"b","$value":"BBBB"}],"seal":"wax"})");
    CHECK(d.x("//ContentProtection/kx:box[2]") == "BBBB"s);
    CHECK(d.x("//ContentProtection/kx:seal") == "wax"s);
    d = applied(op("add", kProtection, R"("pos": "prepend", "kx": {"box": [{"kind": "x"}, {"kind": "y"}]})") + "," +
                remove_op(kProtection + "/kx:box[@kind='a']") + "," +
                op("add", kProtection + "/kx:box[2]", R"("pos": "after", "kx": {"box": {"kind": "z"}})") + "," +
                op("replace", kProtection + "/kx:box[1]", R"("kx": {"box": {"kind": "w", "$value": "WWWW"}})"));
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0/kx/box") == R"([{"kind":"w","$value":"WWWW"},{"kind":"y"},{"kind":"z"}])");
    // Before or after the one element there is: an array of the two.
    d = applied(op("add", kProtection + "/kx:box", R"("pos": "before", "kx": {"box": {"kind": "0"}})"));
    CHECK(d.x("//ContentProtection/kx:box[1]/@kind") == "0"s);
    CHECK(d.x("//ContentProtection/kx:box[2]/@kind") == "a"s);
    // The group goes with its last member; where the element had none, one is made.
    d = applied(remove_op(kProtection + "/kx:box") + "," + remove_op("/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/@value"));
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0/kx") == R"({"level":"3"})");
    const std::string bare = replaced(kMpd, R"("kx": {"level": "3", "box": {"kind": "a", "$value": "AAAA", "inner": "deep"}},)", "");
    d = applied(op("add", kProtection, R"("kx": {"box": "CCCC"})") + "," + op("add", kProtection, R"("kx": {})"), bare);
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0") ==
          R"({"schemeIdUri":"urn:example:drm:2026","value":"kx","memo":{"$value":"kept"},"kx":{"box":"CCCC"}})");
    d = applied(remove_op(kProtection + "/kx:box"), d.patched.json);
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0") == R"({"schemeIdUri":"urn:example:drm:2026","value":"kx","memo":{"$value":"kept"}})");

    // What the text gives no form for, and what names nothing.
    refused(remove_op(kProtection + "/zz:box"), PatchRefusal::NotFound, "declares no prefix zz");
    refused(remove_op(kProtection + "/kx"), PatchRefusal::NotFound, "is a namespace prefix");
    refused(remove_op(kProtection + "/kx:level"), PatchRefusal::NotFound, "is an attribute here");
    refused(remove_op(kProtection + "/kx:lid"), PatchRefusal::NotFound, "has no kx:lid");
    refused(remove_op("/MPD/Period[1]/kx:box"), PatchRefusal::NotFound, "has no content of the namespace prefix kx");
    refused(remove_op(kProtection + "/kx:box/Inner"), PatchRefusal::NotFound, "a step without a prefix names nothing in it");
    refused(remove_op(kProtection + "/kx:box/@inner"), PatchRefusal::NotFound, "is not an attribute of the namespace");
    refused(remove_op(kProtection + "/memo"), PatchRefusal::Feature, "defaultNs");
    refused(remove_op(kProtection + "/memo:memo"), PatchRefusal::Feature, "defaultNs");
    refused(op("add", kProtection, R"("memo": {"$value": "again"})"), PatchRefusal::Feature, "defaultNs");
    refused(op("add", kProtection + "/kx:box", R"("kx": {"inner": "x"})"), PatchRefusal::Feature, "inside kx:box");
    refused(op("add", kProtection + "/kx:box", R"("type": "@inner", "$value": "x")"), PatchRefusal::NotFound, "\"$ns\" is not patchable");
    refused(op("add", kProtection, R"("kx": {"level": "4"})"), PatchRefusal::Payload, "is an attribute of its namespace");
    refused(op("add", kProtection, R"("kx": "box")"), PatchRefusal::Payload, "an object of that namespace's elements");
    refused(op("add", kProtection, R"("kx": {"box": null})"), PatchRefusal::Payload);
    refused(op("replace", kProtection + "/kx:box", R"("box": {"kind": "b"})"), PatchRefusal::Payload, "{\"kx\": {\"box\": ...}}");
    refused(op("replace", kProtection + "/kx:box", R"("kx": {"box": {"kind": "b"}, "seal": "wax"})"), PatchRefusal::Payload);
    refused(op("replace", kProtection + "/kx:box", R"("kx": {"lid": {"kind": "b"}})"), PatchRefusal::Payload);
    refused(op("add", kProtection + "/kx:box", R"("pos": "after", "kx": {"lid": {"kind": "b"}})"), PatchRefusal::Payload);
}

TEST_CASE("dashjson::apply_patch: a patch's own \"$ns\" must agree with the MPD's", "[dash_json][dash_json_patch]")
{
    const auto with_ns = [](const std::string& ns) {
        return R"({"$ns": )" + ns + R"(, "mpdId": "show-7", "publishTime": "2026-03-01T10:05:04Z",
                   "originalPublishTime": "2026-03-01T10:05:00Z", "operations": [{"remove": {"sel": "/MPD/Period[2]"}}]})";
    };
    CHECK(dashjson::apply_patch(kMpd, with_ns(R"({"urn:example:keys:2026": "kx"})")).ok);
    CHECK(dashjson::apply_patch(kMpd, with_ns(R"({"urn:example:keys:2026": {"prefix": "kx", "attributes": ["other"]}})")).ok);
    CHECK(dashjson::apply_patch(kMpd, with_ns("{}")).ok);
    dashjson::Patched p = dashjson::apply_patch(kMpd, with_ns(R"({"urn:example:keys:2026": "keys"})"));
    CHECK_FALSE(p.ok);
    CHECK(p.refusal == PatchRefusal::Namespaces);
    CHECK(p.operation == 0);
    CHECK(contains(dashjson::error_text(p), "the patch: the patch's \"$ns\" gives the namespace urn:example:keys:2026 the prefix keys"));
    p = dashjson::apply_patch(kMpd, with_ns(R"({"urn:example:other:2026": "ox"})"));
    CHECK(p.refusal == PatchRefusal::Namespaces);
    CHECK(contains(p.why, "and the MPD's does not"));
    p = dashjson::apply_patch(kMpd, with_ns(R"(["kx"])"));
    CHECK(p.refusal == PatchRefusal::PatchDocument);
    p = dashjson::apply_patch(kMpd, with_ns(R"({"urn:example:keys:2026": {"attributes": []}})"));
    CHECK(p.refusal == PatchRefusal::PatchDocument);
}

// ── Numbers ──────────────────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: integers beyond 64 bits keep every digit", "[dash_json][dash_json_patch]")
{
    // As a predicate's value: digit for digit, where two doubles would be equal.
    Done d = applied(remove_op("/MPD/Period[2]/EventStream[1]/Event[@presentationTime='18446744073709551615']"));
    CHECK(d.x("/MPD/Period[2]/EventStream/Event/@id") == "2"s);
    refused(remove_op("/MPD/Period[2]/EventStream[1]/Event[@presentationTime='18446744073709551616']"), PatchRefusal::NotFound);
    refused(remove_op("/MPD/Period[2]/EventStream[1]/Event[@presentationTime='18446744073709551615.0']"), PatchRefusal::NotFound);
    // As "$value", a number or a string; and in a payload.
    d = applied(op("replace", kTimeline + "/S[1]/@t", R"("$value": 36893488147419103232)") + "," +
                op("replace", kTimeline + "/S[2]/@d", R"("$value": "+0036893488147419103233")") + "," +
                op("add", kTimeline, R"("S": {"t": 73786976294838206464, "d": 18446744073709551615})") + "," +
                op("replace", "/MPD/Period[2]/EventStream[1]/Event[2]/@presentationTime", R"("$value": "-0")"));
    CHECK(d.j("/Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") ==
          R"([{"t":36893488147419103232,"d":180000,"r":2},{"d":36893488147419103233},{"d":90000},)"
          R"({"t":73786976294838206464,"d":18446744073709551615}])");
    CHECK(d.x("//SegmentTimeline/S[1]/@t") == "36893488147419103232"s);
    CHECK(d.x("//SegmentTimeline/S[2]/@d") == "36893488147419103233"s);
    CHECK(d.x("//SegmentTimeline/S[4]/@t") == "73786976294838206464"s);
    CHECK(d.j("/Period/1/EventStream/0/Event/1/presentationTime") == "0");
    // What the patch did not touch is written as the document had it.
    CHECK(d.j("/Period/1/EventStream/0/Event/0/presentationTime") == "18446744073709551615");
    CHECK(d.j("/BaseURL/0/availabilityTimeOffset") == "1.50");
    CHECK(contains(d.patched.json, "\"presentationTime\": 18446744073709551615,"));
    // A string of digits in the document stays a string.
    const std::string text = replaced(kMpd, R"("value": "kx")", R"("value": "340282366920938463463374607431768211456")");
    d = applied(remove_op("/MPD/Period[2]"), text);
    CHECK(d.j("/Period/0/AdaptationSet/0/ContentProtection/0/value") == R"("340282366920938463463374607431768211456")");
}

// ── A refusal is of the whole patch ──────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: an operation that does not apply refuses the patch, and nothing is changed",
          "[dash_json][dash_json_patch]")
{
    const std::string first = op("replace", "/MPD/@publishTime", R"("$value": "2026-03-01T10:05:04Z")");
    const std::string second = remove_op(kTimeline + "/S[1]");
    // The two apply by themselves.
    const Done two = applied(first + "," + second);
    CHECK(two.x("/MPD/@publishTime") == "2026-03-01T10:05:04Z"s);
    CHECK(two.count("//SegmentTimeline/S") == 2);
    // With a third that does not, none is applied.
    dashjson::Patched p = refused(first + "," + second + "," + remove_op("/MPD/Period[@id='p3']"), PatchRefusal::NotFound);
    CHECK(p.operation == 3);
    CHECK(p.operations == 3);
    CHECK(p.kind == "remove");
    CHECK(p.selector == "/MPD/Period[@id='p3']");
    CHECK(p.json.empty());
    CHECK(dashjson::error_text(p) == "operation 3 of 3 (remove, sel \"/MPD/Period[@id='p3']\"): no Period of MPD satisfies [@id='p3']");
    // Each operation sees what the ones before it left: the third S is gone once the first is removed.
    p = refused(second + "," + remove_op(kTimeline + "/S[3]"), PatchRefusal::OutOfBounds, "the array has 2 items");
    CHECK(p.operation == 2);
    CHECK(applied(second + "," + remove_op(kTimeline + "/S[2]")).j("/Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") ==
          R"([{"d":180000}])");
    CHECK(applied(remove_op("/MPD/Period[1]") + "," + remove_op("/MPD/Period[1]")).j("/Period") == "[]");
    refused(remove_op("/MPD/Period[1]") + "," + remove_op("/MPD/Period[@id='p1']"), PatchRefusal::NotFound);
    // Every operation's form is read before the first is applied: a selector
    // outside the profile is what the patch is refused for, whatever the
    // operations before it would have done.
    p = refused(remove_op("/MPD/Period[@id='p3']") + "," + remove_op("/MPD/Period[1]/text()"), PatchRefusal::Selector, "text()");
    CHECK(p.operation == 2);
}

TEST_CASE("dashjson::apply_patch: the patched document must still convert", "[dash_json][dash_json_patch]")
{
    // A payload the converter refuses: the operation that brought it is named.
    dashjson::Patched p = refused(remove_op("/MPD/@minimumUpdatePeriod") + "," +
                                      op("replace", "/MPD/Period[2]", R"("Period": {"id": "p9", "AdaptationSet": [{"id": null}]})") + "," +
                                      remove_op("/MPD/Period[1]"),
                                  PatchRefusal::Result, "null has no counterpart");
    CHECK(p.operation == 2);
    CHECK(p.kind == "replace");
    CHECK(p.where == "/Period/1/AdaptationSet/0/id");
    CHECK(contains(dashjson::error_text(p), "operation 2 of 3 (replace, sel \"/MPD/Period[2]\"): the JSON MPD no longer converts after "
                                            "it: /Period/1/AdaptationSet/0/id: null"));
    refused(op("replace", "/MPD/ProgramInformation[1]/Title", R"("$value": "a\u0001b")"), PatchRefusal::Result, "XML 1.0 cannot hold");
    // What the converter only notes is noted, once for its kind.
    const Done d = applied(op("add", "/MPD", R"("Period": [{"id": "n1", "extra": {"a": 1}}, {"id": "n2", "extra": {"a": 2}}])"));
    REQUIRE(d.patched.notes.size() == 1);
    CHECK(contains(d.patched.notes[0].what, "converts with 2 notes more than the JSON MPD did"));
    CHECK(contains(d.patched.notes[0].what, "taken as a child element"));
}

// ── The two documents ────────────────────────────────────────────────────────

TEST_CASE("dashjson::apply_patch: what is no JSON MPD and what is no patch document", "[dash_json][dash_json_patch]")
{
    const std::string good = patch_of(remove_op("/MPD/Period[2]"));
    dashjson::Patched p = dashjson::apply_patch("{\"id\": \"m\",}", good);
    CHECK(p.refusal == PatchRefusal::MpdText);
    CHECK(p.where == "line 1, column 12");
    CHECK(contains(dashjson::error_text(p), "the JSON MPD: line 1, column 12: not JSON: "));
    p = dashjson::apply_patch(R"({"id": "m", "Period": [{"id": null}]})", good);
    CHECK(p.refusal == PatchRefusal::MpdDocument);
    CHECK(p.where == "/Period/0/id");
    p = dashjson::apply_patch("[1]", good);
    CHECK(p.refusal == PatchRefusal::MpdDocument);
    CHECK(contains(dashjson::error_text(p), "the JSON MPD: the root: "));
    p = dashjson::apply_patch(kMpd, "{\"operations\": [}");
    CHECK(p.refusal == PatchRefusal::PatchText);
    CHECK(contains(dashjson::error_text(p), "the patch: line 1, column 17: not JSON: "));

    struct Case {
        const char* patch;
        PatchRefusal why;
        std::size_t operation;
        const char* part;
    };
    const Case cases[] = {
        { R"([{"remove": {"sel": "/MPD/Period[2]"}}])", PatchRefusal::PatchDocument, 0, "a patch document is one object" },
        { R"({"mpdId": "show-7"})", PatchRefusal::PatchDocument, 0, "has an \"operations\" array" },
        { R"({"operations": {"remove": {"sel": "/MPD/Period[2]"}}})", PatchRefusal::PatchDocument, 0, "\"operations\" is an array" },
        { R"({"operations": [], "mpdId": 7})", PatchRefusal::PatchDocument, 0, "\"mpdId\" is a string" },
        { R"({"operations": [], "publishTime": null})", PatchRefusal::PatchDocument, 0, "\"publishTime\" is a string" },
        { R"({"operations": ["remove"]})", PatchRefusal::PatchDocument, 1, "an item of \"operations\" is an object" },
        { R"({"operations": [{"remove": {"sel": "/MPD/Period[2]"}}, {"remove": {"sel": "/MPD/@id"}, "add": {"sel": "/MPD"}}]})",
          PatchRefusal::PatchDocument, 2, "more than one property" },
        { R"({"operations": [{"remove": {"sel": "/MPD/@id"}, "note": "x"}]})", PatchRefusal::PatchDocument, 1, "more than one property" },
        { R"({"operations": [{"remove": "/MPD/Period[2]"}]})", PatchRefusal::PatchDocument, 1, "\"remove\" is an object with \"sel\"" },
        { R"({"operations": [{"replace": {"$value": "x"}}]})", PatchRefusal::PatchDocument, 1, "\"replace\" without \"sel\"" },
        { R"({"operations": [{"add": {"sel": ["/MPD"], "Period": {}}}]})", PatchRefusal::PatchDocument, 1, "\"sel\" is a string" },
        // An item the patch schema admits beside the three: an operation the profile has not.
        { R"({"operations": [{"remove": {"sel": "/MPD/Period[2]"}}, {"kx:move": {"sel": "/MPD/Period[1]"}}]})", PatchRefusal::Feature, 2,
          "none of add, replace and remove" },
        { R"({"operations": [{}]})", PatchRefusal::Feature, 1, "none of add, replace and remove" },
        { R"({"operations": [{"move": {"sel": "/MPD/Period[1]"}, "to": "/MPD"}]})", PatchRefusal::Feature, 1, "none of add" },
    };
    for (const Case& c : cases) {
        p = dashjson::apply_patch(kMpd, c.patch);
        INFO(c.patch);
        INFO(dashjson::error_text(p));
        CHECK_FALSE(p.ok);
        CHECK(dashjson::refusal_name(p.refusal) == dashjson::refusal_name(c.why));
        CHECK(p.operation == c.operation);
        CHECK(contains(p.why, c.part));
        CHECK(p.json.empty());
    }
    p = dashjson::apply_patch(kMpd, R"({"operations": [{"remove": {"sel": "/MPD/Period[2]"}}, {"kx:move": {"sel": "/MPD/Period[1]"}}]})");
    CHECK(dashjson::error_text(p) ==
          "operation 2 of 2: an item of \"operations\" that is none of add, replace and remove: an operation outside the profile");
}

TEST_CASE("dashjson::apply_patch: what a patch says of itself and of its MPD is noted, not required", "[dash_json][dash_json_patch]")
{
    // The three members the patch schema requires, as they are for kMpd: no note.
    dashjson::Patched p = dashjson::apply_patch(kMpd, patch_of(remove_op("/MPD/Period[2]")));
    REQUIRE(p.ok);
    CHECK(p.notes.empty());
    // Without them the patch is applied, with a note; so is one for another MPD, or for another state of this one.
    p = dashjson::apply_patch(kMpd, R"({"operations": [{"remove": {"sel": "/MPD/Period[2]"}}], "other": {"a": 1}})");
    REQUIRE(p.ok);
    REQUIRE(p.notes.size() == 1);
    CHECK(contains(p.notes[0].what, "the patch has no \"mpdId\", \"publishTime\", \"originalPublishTime\""));
    p = dashjson::apply_patch(kMpd, replaced(replaced(patch_of(remove_op("/MPD/Period[2]")), "show-7", "show-8"), "10:05:00Z", "10:04:56Z"));
    REQUIRE(p.ok);
    REQUIRE(p.notes.size() == 2);
    CHECK(p.notes[0].path == "/mpdId");
    CHECK(contains(p.notes[0].what, "the patch's \"mpdId\" is \"show-8\" and the MPD has \"id\": \"show-7\""));
    CHECK(p.notes[1].path == "/originalPublishTime");
    CHECK(contains(p.notes[1].what, "\"2026-03-01T10:04:56Z\" and the MPD has \"publishTime\": \"2026-03-01T10:05:00Z\""));
    p = dashjson::apply_patch(replaced(kMpd, R"("id": "show-7",)", ""), patch_of(remove_op("/MPD/Period[2]")));
    REQUIRE(p.ok);
    REQUIRE(p.notes.size() == 1);
    CHECK(contains(p.notes[0].what, "the MPD has no \"id\""));
    // No operation: the document comes back, with a note.
    p = dashjson::apply_patch(kMpd, patch_of(""));
    REQUIRE(p.ok);
    CHECK(p.operations == 0);
    REQUIRE(p.notes.size() == 1);
    CHECK(contains(p.notes[0].what, "the patch has no operation"));
    CHECK(doc(p.json) == doc(kMpd));
    // The layout: indented as to_json writes, or compact.
    CHECK(p.json.starts_with("{\n  \"$ns\": {\n    \"urn:example:keys:2026\": {\n      \"prefix\": \"kx\",\n      \"attributes\": [\"level\", \"kind\"]\n"));
    p = dashjson::apply_patch(kMpd, patch_of(""), dashjson::JsonLayout::Compact);
    REQUIRE(p.ok);
    CHECK(p.json.starts_with("{\"$ns\":{\"urn:example:keys:2026\":{\"prefix\":\"kx\",\"attributes\":[\"level\",\"kind\"]},"));
    CHECK(p.json.ends_with("}\n"));
    CHECK(doc(p.json) == doc(kMpd));
}

TEST_CASE("dashjson::refusal_name: one word for each reason", "[dash_json][dash_json_patch]")
{
    std::vector<std::string_view> seen;
    for (int i = 0; i <= static_cast<int>(PatchRefusal::Result); ++i) {
        const std::string_view name = dashjson::refusal_name(static_cast<PatchRefusal>(i));
        CHECK_FALSE(name.empty());
        CHECK(std::find(seen.begin(), seen.end(), name) == seen.end());
        seen.push_back(name);
    }
    CHECK(seen.front() == "none");
    CHECK(seen.back() == "result");
}

// ── The subcommand ───────────────────────────────────────────────────────────

namespace {

void write_file(const fs::path& path, const std::string& text)
{
    std::ofstream f(path, std::ios::binary);
    f << text;
    REQUIRE(f);
}

std::string read_file(const fs::path& path)
{
    std::ifstream f(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

struct Ran {
    int         status = -1;
    std::string out, err;
};

Ran run(const std::vector<std::string>& args)
{
    Ran r;
    r.status = mpdjsoncli::run(args, r.out, r.err);
    return r;
}

} // namespace

TEST_CASE("mirage_mpdjson patch, on files", "[dash_json][dash_json_patch][mpdjson_cli]")
{
    const fs::path dir = testtemp::path("mpdjson_patch");
    fs::create_directories(dir);
    const std::string mpd = (dir / "manifest.json").string();
    const std::string patch = (dir / "patch.json").string();
    const std::string out = (dir / "patched.json").string();
    write_file(mpd, kMpd);
    write_file(patch, patch_of(op("replace", "/MPD/@publishTime", R"("$value": "2026-03-01T10:05:04Z")") + "," +
                               remove_op(kTimeline + "/S[1]")));

    // To standard output, and to a file.
    Ran r = run({ "patch", mpd, patch });
    CHECK(r.status == 0);
    CHECK(r.err.empty());
    CHECK(json_at(doc(r.out), "/publishTime") == R"("2026-03-01T10:05:04Z")");
    const std::string patched = r.out;
    r = run({ "patch", "-o", out, mpd, patch });
    CHECK(r.status == 0);
    CHECK(r.out.empty());
    CHECK(read_file(out) == patched);
    // What it writes is a JSON MPD for the other subcommands.
    r = run({ "to-xml", out });
    CHECK(r.status == 0);
    CHECK(contains(r.out, "publishTime=\"2026-03-01T10:05:04Z\""));

    // A patch refused: status 1, the operation, its selector and the reason; the file is as it was.
    write_file(patch, patch_of(op("replace", "/MPD/@publishTime", R"("$value": "2026-03-01T10:05:08Z")") + "," +
                               remove_op(kTimeline + "/S[9]")));
    r = run({ "patch", mpd, patch, "-o", out });
    CHECK(r.status == 1);
    CHECK(r.out.empty());
    CHECK(contains(r.err, patch + ": operation 2 of 2 (remove, sel \"" + kTimeline + "/S[9]\"): S[9]: the array has 3 items, counted "
                                  "from 1 [out-of-bounds]\n"));
    CHECK(contains(r.err, "the patch is refused whole: no operation is applied, and nothing is written\n"));
    CHECK(read_file(out) == patched);
    CHECK(read_file(mpd) == kMpd);
    write_file(patch, patch_of(remove_op("/MPD/Period[1]/text()")));
    r = run({ "patch", mpd, patch });
    CHECK(r.status == 1);
    CHECK(contains(r.err, "operation 1 of 1 (remove, sel \"/MPD/Period[1]/text()\"): text(): "));
    CHECK(r.err.ends_with(" [selector]\nmirage_mpdjson: the patch is refused whole: no operation is applied, and nothing is written\n"));
    // Notes go to standard error, and the patch is applied.
    write_file(patch, R"({"operations": [{"remove": {"sel": "/MPD/Period[2]"}}]})");
    r = run({ "patch", mpd, patch });
    CHECK(r.status == 0);
    CHECK(contains(r.err, "mirage_mpdjson: patch note: the patch has no \"mpdId\""));
    CHECK(doc(r.out).find("Period")->array()->size() == 1);

    // Status 2: what is not a JSON MPD or not a patch document, and the command line.
    write_file(patch, R"({"operations": 5})");
    r = run({ "patch", mpd, patch });
    CHECK(r.status == 2);
    CHECK(contains(r.err, patch + ": the patch: \"operations\" is an array, not a number [patch-not-a-patch]\n"));
    CHECK_FALSE(contains(r.err, "refused whole"));
    write_file(patch, "not json");
    r = run({ "patch", mpd, patch });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "the patch: line 1, column 1: not JSON"));
    const std::string xml = (dir / "manifest.mpd").string();
    write_file(xml, "<MPD xmlns=\"urn:mpeg:dash:schema:mpd:2011\"/>");
    r = run({ "patch", xml, patch });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "is not a JSON MPD"));
    write_file(dir / "broken.json", R"({"Period": [null]})");
    r = run({ "patch", (dir / "broken.json").string(), patch });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "broken.json: the JSON MPD: /Period/0: "));
    r = run({ "patch", mpd });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "patch takes a JSON MPD and a JSON MPD patch"));
    r = run({ "patch", mpd, patch, "extra" });
    CHECK(r.status == 2);
    r = run({ "patch", mpd, (dir / "missing.json").string() });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "cannot fetch"));
    r = run({ "patch", "--compare", "model", mpd, patch });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "unknown option --compare"));
    fs::remove_all(dir);
}
