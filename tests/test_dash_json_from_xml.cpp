// An XML MPD written as a JSON MPD (dashjson::to_json, DECISIONS.md D-141,
// work package 2): each coercion, each cardinality, lists, text, the
// namespaces, what is refused and what is noted; the comparison of two XML
// trees by the types of the schema (src/DashXmlCompare.h); the round trips
// both ways;
// and mirage_mpdjson's to-json and its check at both levels
// (src/MpdJsonCli.h).
//
// Every XML and JSON text here was written for this file. None is the
// specification's, and no file of its repository is read.

#include <catch2/catch_test_macros.hpp>

#include "DashJson.h"
#include "DashJsonModel.h"
#include "DashXmlCompare.h"
#include "JsonRead.h"
#include "MpdJsonCli.h"
#include "TestTemp.h"

#include <pugixml.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace std::string_literals;
namespace fs = std::filesystem;

namespace {

bool contains(std::string_view s, std::string_view part) { return s.find(part) != std::string_view::npos; }

// An MPD element around `body`, with `attributes` after the namespace.
std::string mpd(std::string_view body, std::string_view attributes = "")
{
    return std::string(R"(<?xml version="1.0" encoding="UTF-8"?>
<MPD xmlns="urn:mpeg:dash:schema:mpd:2011" profiles="urn:mpeg:dash:profile:isoff-on-demand:2011" minBufferTime="PT2S")")
           + (attributes.empty() ? "" : " ") + std::string(attributes) + ">" + std::string(body) + "</MPD>\n";
}

// A descriptor in an AdaptationSet around `content`, the usual place of another namespace's content.
std::string protection(std::string_view content, std::string_view attributes = "")
{
    return std::string("<Period><AdaptationSet><ContentProtection schemeIdUri=\"urn:example:drm\"") + (attributes.empty() ? "" : " ")
           + std::string(attributes) + ">" + std::string(content) + "</ContentProtection></AdaptationSet></Period>";
}

std::string notes_of(const std::vector<dashjson::Note>& notes)
{
    std::string s;
    for (const auto& n : notes) s += n.path + ": " + n.what + "\n";
    return s;
}

// The JSON of `xml`, which must convert, as a document tree. Integers beyond
// 64 bits are strings of their digits there (json::BigIntegers::AsText).
struct Json {
    dashjson::ConvertedJson c;
    json::Value             doc;
    explicit Json(const std::string& xml) : c(dashjson::to_json(xml))
    {
        INFO(xml);
        INFO(dashjson::error_text(c));
        REQUIRE(c.ok);
        json::Error err;
        std::optional<json::Value> v = json::parse(c.json, err, json::kMaxDepth, json::BigIntegers::AsText);
        INFO(c.json);
        INFO(json::error_text(err));
        REQUIRE(v);
        doc = std::move(*v);
    }
    // The value at `path`: member names and array indices, separated by '/'.
    const json::Value& at(std::string_view path) const
    {
        const json::Value* v = &doc;
        while (!path.empty()) {
            const std::size_t slash = path.find('/');
            // "~1" stands for a '/' in a member name, as in a JSON Pointer.
            std::string step(path.substr(0, slash));
            for (std::size_t i; (i = step.find("~1")) != std::string::npos;) step.replace(i, 2, "/");
            path = slash == std::string_view::npos ? std::string_view() : path.substr(slash + 1);
            INFO("at " << step);
            if (const json::Value::Array* a = v->array()) {
                const std::size_t i = static_cast<std::size_t>(std::stoul(step));
                REQUIRE(i < a->size());
                v = &(*a)[i];
            } else {
                const json::Value* m = v->find(step);
                REQUIRE(m);
                v = m;
            }
        }
        return *v;
    }
    bool has(std::string_view path, std::string_view key) const { return at(path).find(key) != nullptr; }
    std::string str(std::string_view path) const
    {
        const std::string* s = at(path).string();
        REQUIRE(s);
        return *s;
    }
    std::int64_t integer(std::string_view path) const
    {
        const std::int64_t* i = at(path).integer();
        REQUIRE(i);
        return *i;
    }
    bool boolean(std::string_view path) const
    {
        const bool* b = at(path).boolean();
        REQUIRE(b);
        return *b;
    }
    std::size_t size(std::string_view path) const
    {
        const json::Value::Array* a = at(path).array();
        REQUIRE(a);
        return a->size();
    }
    // The member names of the object at `path`, in the text's order: "id start Period".
    std::string keys(std::string_view path) const
    {
        const json::Value::Object* o = at(path).object();
        REQUIRE(o);
        std::string s;
        for (const auto& m : *o) s += (s.empty() ? "" : " ") + m.first;
        return s;
    }
};

// What refusing `xml` says.
dashjson::ConvertedJson refused(const std::string& xml)
{
    const dashjson::ConvertedJson c = dashjson::to_json(xml);
    INFO(xml);
    INFO(c.json);
    REQUIRE_FALSE(c.ok);
    CHECK(c.json.empty());
    CHECK_FALSE(c.where.empty());
    CHECK_FALSE(c.why.empty());
    return c;
}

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

// Two JSON values with the members of an object in any order.
bool same_json(const json::Value& a, const json::Value& b)
{
    if (const json::Value::Object* x = a.object()) {
        const json::Value::Object* y = b.object();
        if (!y || x->size() != y->size()) return false;
        for (const auto& [key, value] : *x) {
            const json::Value* other = b.find(key);
            if (!other || !same_json(value, *other)) return false;
        }
        return true;
    }
    if (const json::Value::Array* x = a.array()) {
        const json::Value::Array* y = b.array();
        if (!y || x->size() != y->size()) return false;
        for (std::size_t i = 0; i < x->size(); ++i)
            if (!same_json((*x)[i], (*y)[i])) return false;
        return true;
    }
    return a == b;
}

json::Value parsed(const std::string& text)
{
    json::Error err;
    std::optional<json::Value> v = json::parse(text, err, json::kMaxDepth, json::BigIntegers::AsText);
    INFO(text);
    INFO(json::error_text(err));
    REQUIRE(v);
    return std::move(*v);
}

// The classes of the differences of `c`, in order: "xsi-attribute sibling-order".
std::string classes(const dashjson::XmlComparison& c)
{
    std::string s;
    for (const auto& d : c.differences) s += (s.empty() ? "" : " ") + d.kind;
    return s;
}

std::string difference_list(const dashjson::XmlComparison& c)
{
    std::string s;
    for (const auto& d : c.differences) s += d.kind + " " + d.where + ": " + d.first + " | " + d.second + "\n";
    return s;
}

dashjson::XmlComparison compared(const std::string& a, const std::string& b)
{
    dashjson::XmlComparison c = dashjson::compare_xml(a, b);
    INFO(a);
    INFO(b);
    INFO(c.where << ": " << c.why);
    REQUIRE(c.ok);
    return c;
}

// XML to JSON to XML: the comparison of what comes back with `xml`.
dashjson::XmlComparison round_trip(const std::string& xml)
{
    const dashjson::ConvertedJson j = dashjson::to_json(xml);
    INFO(xml);
    INFO(dashjson::error_text(j));
    REQUIRE(j.ok);
    const dashjson::Converted back = dashjson::to_xml(j.json, dashjson::schema_model());
    INFO(j.json);
    INFO(dashjson::error_text(back));
    REQUIRE(back.ok);
    // And once more: what came back converts to itself. (Its JSON is not
    // always the first one: the fixed XLink attributes are in it now.)
    const dashjson::ConvertedJson again = dashjson::to_json(back.xml);
    INFO(back.xml);
    INFO(dashjson::error_text(again));
    REQUIRE(again.ok);
    const dashjson::Converted twice = dashjson::to_xml(again.json, dashjson::schema_model());
    REQUIRE(twice.ok);
    CHECK(twice.xml == back.xml);
    const dashjson::XmlComparison c = compared(xml, back.xml);
    INFO(difference_list(c));
    CHECK(c.ok);
    return c;
}

void write_file(const fs::path& path, const std::string& text)
{
    std::ofstream f(path, std::ios::binary);
    f << text;
    REQUIRE(f.good());
}

std::string read_file(const fs::path& path)
{
    std::ifstream f(path, std::ios::binary);
    REQUIRE(f.good());
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

struct Ran {
    int         status = 0;
    std::string out, err;
};

Ran run(const std::vector<std::string>& args)
{
    Ran r;
    r.status = mpdjsoncli::run(args, r.out, r.err);
    return r;
}

// A small presentation that uses most of what the mapping has: a list, a
// boolean written as a digit, a double with a trailing zero, text-only and
// simple-content elements, an event with text, descriptors with content of
// two other namespaces, XLink without the fixed attributes, and the two
// attributes of the XML Schema Instance namespace that are not carried over.
const std::string kRich = R"(<?xml version="1.0" encoding="UTF-8"?>
<!-- written for tests/test_dash_json_schema.cpp -->
<MPD xmlns="urn:mpeg:dash:schema:mpd:2011" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
     xmlns:kx="urn:example:keys:2026" xmlns:xlink="http://www.w3.org/1999/xlink"
     xsi:schemaLocation="urn:mpeg:dash:schema:mpd:2011 DASH-MPD.xsd"
     profiles="urn:mpeg:dash:profile:isoff-live:2011" type="static"
     mediaPresentationDuration="PT8S" minBufferTime="PT2S">
  <ProgramInformation lang="en">
    <Title>Eight seconds</Title>
    <Source>tests</Source>
  </ProgramInformation>
  <BaseURL availabilityTimeOffset="7.500">
    https://media.example.test/a/
  </BaseURL>
  <ServiceDescription id="0">
    <Latency target="3500" max="6000" min="2000"/>
  </ServiceDescription>
  <Period id="p0" start="PT0S">
    <EventStream schemeIdUri="urn:example:events:2026" timescale="1000">
      <Event presentationTime="0" duration="1000" id="1">first</Event>
      <Event presentationTime="4000" id="2"><kx:Mark kind="cue" kx:level="2">at four</kx:Mark></Event>
    </EventStream>
    <AdaptationSet id="1" contentType="video" mimeType="video/mp4" segmentAlignment="1" startWithSAP="1" frameRate="25">
      <ContentProtection schemeIdUri="urn:mpeg:dash:mp4protection:2011" value="cenc" kx:default_KID="0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0"/>
      <ContentProtection schemeIdUri="urn:uuid:11111111-2222-3333-4444-555555555555">
        <kx:pssh>AAAAIHBzc2gAAAAA</kx:pssh>
        <kx:License server="https://keys.example.test/" kind="widevine"/>
        <box xmlns="urn:example:box:2026" version="1">QUJD</box>
      </ContentProtection>
      <Role schemeIdUri="urn:mpeg:dash:role:2011" value="main"/>
      <SegmentTemplate timescale="1000" duration="2000" startNumber="1" media="v/$RepresentationID$/$Number$.m4s" initialization="v/$RepresentationID$/init.mp4"/>
      <Representation id="v1" bandwidth="1200000" width="1280" height="720" codecs="avc1.64001f"/>
      <Representation id="v2" bandwidth="600000" width="640" height="360" codecs="avc1.64001e"/>
    </AdaptationSet>
    <AdaptationSet id="2" contentType="audio" mimeType="audio/mp4" lang="en" segmentAlignment="true" audioSamplingRate="48000">
      <AudioChannelConfiguration schemeIdUri="urn:mpeg:dash:23003:3:audio_channel_configuration:2011" value="2"/>
      <SegmentTemplate timescale="48000" media="a/$Time$.m4s" initialization="a/init.mp4">
        <SegmentTimeline>
          <S t="0" d="96000" r="3"/>
        </SegmentTimeline>
      </SegmentTemplate>
      <Representation id="a1" bandwidth="96000" codecs="mp4a.40.2"/>
    </AdaptationSet>
  </Period>
  <Period id="p1" xlink:href="https://media.example.test/p1.xml" xlink:actuate="onLoad"/>
  <UTCTiming schemeIdUri="urn:mpeg:dash:utc:http-iso:2014" value="https://time.example.test/now"/>
</MPD>
)";

} // namespace

// ── XML to JSON ──────────────────────────────────────────────────────────────

TEST_CASE("dashjson::to_json: values are coerced by the type of their attribute", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<Period id="7" start="PT0S" bitstreamSwitching="1">
        <AdaptationSet id="007" group="+3" segmentAlignment="true" subsegmentAlignment="0" bitstreamSwitching="false"
                       frameRate="30/1" maxPlayoutRate="7.500" maximumSAPPeriod="2" width="1920" par="16:9">
          <Representation id="42" bandwidth="5000000" qualityRanking="  3  "/>
          <SegmentBase eptDelta="-12" pdDelta="-0" availabilityTimeOffset="1E3"/>
        </AdaptationSet>
        <AdaptationSet><Resync dImax="0.1" dImin=".5"/></AdaptationSet>
    </Period>)", R"(type="dynamic" availabilityStartTime="2026-01-02T03:04:05Z" timeShiftBufferDepth=" PT30S ")"));
    // Strings: an enumeration, a date, a duration (its white space collapsed), and a
    // value that looks numeric and is a string by its type.
    CHECK(j.str("type") == "dynamic");
    CHECK(j.str("availabilityStartTime") == "2026-01-02T03:04:05Z");
    CHECK(j.str("timeShiftBufferDepth") == "PT30S");
    CHECK(j.str("Period/0/id") == "7");
    CHECK(j.str("Period/0/AdaptationSet/0/Representation/0/id") == "42");
    CHECK(j.str("Period/0/AdaptationSet/0/frameRate") == "30/1");
    CHECK(j.str("Period/0/AdaptationSet/0/par") == "16:9");
    // Integers, in the forms XML Schema allows.
    CHECK(j.integer("Period/0/AdaptationSet/0/id") == 7);
    CHECK(j.integer("Period/0/AdaptationSet/0/group") == 3);
    CHECK(j.integer("Period/0/AdaptationSet/0/width") == 1920);
    CHECK(j.integer("Period/0/AdaptationSet/0/Representation/0/bandwidth") == 5000000);
    CHECK(j.integer("Period/0/AdaptationSet/0/Representation/0/qualityRanking") == 3);
    CHECK(j.integer("Period/0/AdaptationSet/0/SegmentBase/eptDelta") == -12);
    CHECK(j.integer("Period/0/AdaptationSet/0/SegmentBase/pdDelta") == 0);
    CHECK(contains(j.c.json, "\"id\": 7,"));
    CHECK(contains(j.c.json, "\"pdDelta\": 0,"));
    // Booleans, "1" and "0" as well.
    CHECK(j.boolean("Period/0/bitstreamSwitching"));
    CHECK(j.boolean("Period/0/AdaptationSet/0/segmentAlignment"));
    CHECK_FALSE(j.boolean("Period/0/AdaptationSet/0/subsegmentAlignment"));
    CHECK_FALSE(j.boolean("Period/0/AdaptationSet/0/bitstreamSwitching"));
    // Numbers: the shortest text that reads back as the same double.
    CHECK(j.at("Period/0/AdaptationSet/0/maxPlayoutRate").number() == 7.5);
    CHECK(contains(j.c.json, "\"maxPlayoutRate\": 7.5,"));
    CHECK(j.at("Period/0/AdaptationSet/0/maximumSAPPeriod").number() == 2.0);
    CHECK(j.at("Period/0/AdaptationSet/0/SegmentBase/availabilityTimeOffset").number() == 1000.0);
    CHECK(j.at("Period/0/AdaptationSet/1/Resync/0/dImax").number() == 0.1);
    CHECK(contains(j.c.json, "\"dImax\": 0.1,"));
    CHECK(j.at("Period/0/AdaptationSet/1/Resync/0/dImin").number() == 0.5);
    CHECK(j.c.notes.empty());
}

TEST_CASE("dashjson::to_json: an integer of any length is written digit for digit", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<Period><EventStream schemeIdUri="urn:example:e" presentationTimeOffset="18446744073709551615">
        <Event presentationTime="9223372036854775807" duration="9223372036854775808" id="123456789012345678901234567890"/>
    </EventStream></Period>)"));
    // As JSON numbers, not strings.
    CHECK(contains(j.c.json, "\"presentationTimeOffset\": 18446744073709551615"));
    CHECK(contains(j.c.json, "\"presentationTime\": 9223372036854775807,"));
    CHECK(contains(j.c.json, "\"duration\": 9223372036854775808,"));
    CHECK(contains(j.c.json, "\"id\": 123456789012345678901234567890\n"));
    // The reader keeps what fits in 64 bits as an integer and the others as their digits.
    CHECK(j.integer("Period/0/EventStream/0/Event/0/presentationTime") == 9223372036854775807LL);
    CHECK(j.str("Period/0/EventStream/0/Event/0/duration") == "9223372036854775808");
    // And they come back as they were.
    const dashjson::Converted back = xml_of(j.c.json);
    const Xml x(back.xml);
    const pugi::xml_node stream = x.mpd.child("Period").child("EventStream");
    CHECK(stream.attribute("presentationTimeOffset").value() == "18446744073709551615"s);
    CHECK(stream.child("Event").attribute("duration").value() == "9223372036854775808"s);
    CHECK(stream.child("Event").attribute("id").value() == "123456789012345678901234567890"s);
}

TEST_CASE("dashjson::to_json: a value that is not of its type stays a string, with a note", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<BaseURL availabilityTimeOffset="INF">a/</BaseURL>
      <Period bitstreamSwitching="yes"><AdaptationSet id="1.5" maxPlayoutRate="fast" maximumSAPPeriod="-INF" width="">
        <SegmentBase availabilityTimeOffset="1e999" presentationDuration="12 "/>
        <Resync dImax="NaN"/>
      </AdaptationSet></Period>)"));
    CHECK(j.str("BaseURL/0/availabilityTimeOffset") == "INF");
    CHECK(j.str("Period/0/bitstreamSwitching") == "yes");
    CHECK(j.str("Period/0/AdaptationSet/0/id") == "1.5");
    CHECK(j.str("Period/0/AdaptationSet/0/maxPlayoutRate") == "fast");
    CHECK(j.str("Period/0/AdaptationSet/0/maximumSAPPeriod") == "-INF");
    CHECK(j.str("Period/0/AdaptationSet/0/width").empty());
    CHECK(j.str("Period/0/AdaptationSet/0/SegmentBase/availabilityTimeOffset") == "1e999");
    CHECK(j.str("Period/0/AdaptationSet/0/Resync/0/dImax") == "NaN");
    // White space around a number is not part of it.
    CHECK(j.integer("Period/0/AdaptationSet/0/SegmentBase/presentationDuration") == 12);
    const std::string notes = notes_of(j.c.notes);
    INFO(notes);
    CHECK(j.c.notes.size() == 8);
    CHECK(contains(notes, "/MPD/BaseURL[1]/@availabilityTimeOffset: INF has no JSON number: kept as a string\n"));
    CHECK(contains(notes, "/MPD/Period[1]/@bitstreamSwitching: \"yes\" is not a boolean (xs:boolean): kept as a string\n"));
    CHECK(contains(notes, "/MPD/Period[1]/AdaptationSet[1]/@id: \"1.5\" is not an integer (xs:unsignedInt): kept as a string\n"));
    CHECK(contains(notes, "@maxPlayoutRate: \"fast\" is not a number (xs:double)"));
    CHECK(contains(notes, "@availabilityTimeOffset: \"1e999\" is not a number a double can hold (xs:double)"));
    // They come back as they were written.
    const Xml x(xml_of(j.c.json).xml);
    CHECK(x.mpd.child("BaseURL").attribute("availabilityTimeOffset").value() == "INF"s);
    CHECK(x.mpd.child("Period").child("AdaptationSet").attribute("id").value() == "1.5"s);
}

TEST_CASE("dashjson::to_json: an element is an array where the schema lets more than one stand",
          "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<ServiceDescription id="0"/>
      <Period>
        <ServiceDescription id="1"/>
        <EventStream schemeIdUri="urn:example:e">
          <Event><ServiceDescription id="2"/></Event>
        </EventStream>
        <AdaptationSet>
          <ProducerReferenceTime id="5" wallClockTime="2026-01-01T00:00:00Z" presentationTime="0">
            <UTCTiming schemeIdUri="urn:example:clock"/>
          </ProducerReferenceTime>
          <SegmentTemplate><SegmentTimeline><S d="1"/></SegmentTimeline></SegmentTemplate>
          <Representation id="r" bandwidth="1"><SegmentBase><Initialization range="0-9"/></SegmentBase></Representation>
        </AdaptationSet>
      </Period>
      <UTCTiming schemeIdUri="urn:example:clock"/>)"));
    // One Period, one AdaptationSet, one Representation, one S: arrays of one.
    CHECK(j.size("Period") == 1);
    CHECK(j.size("Period/0/AdaptationSet") == 1);
    CHECK(j.size("Period/0/AdaptationSet/0/Representation") == 1);
    CHECK(j.size("Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S") == 1);
    // Singletons: the object itself.
    CHECK(j.at("Period/0/AdaptationSet/0/SegmentTemplate").object());
    CHECK(j.at("Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline").object());
    CHECK(j.str("Period/0/AdaptationSet/0/Representation/0/SegmentBase/Initialization/range") == "0-9");
    // ServiceDescription: an array in the MPD and in a Period, one object in an Event.
    CHECK(j.size("ServiceDescription") == 1);
    CHECK(j.size("Period/0/ServiceDescription") == 1);
    CHECK(j.integer("Period/0/EventStream/0/Event/0/ServiceDescription/id") == 2);
    // UTCTiming: an array in the MPD, one object in a ProducerReferenceTime.
    CHECK(j.size("UTCTiming") == 1);
    CHECK(j.str("Period/0/AdaptationSet/0/ProducerReferenceTime/0/UTCTiming/schemeIdUri") == "urn:example:clock");
    CHECK(j.c.notes.empty());
    // An empty element of a complex type is an empty object.
    const Json e(mpd("<Period><AdaptationSet><SegmentBase/></AdaptationSet><AdaptationSet></AdaptationSet></Period>"));
    CHECK(e.keys("Period/0/AdaptationSet/0/SegmentBase").empty());
    CHECK(e.keys("Period/0/AdaptationSet/1").empty());
}

TEST_CASE("dashjson::to_json: lists are arrays of their items", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<InitializationGroup id="1"> 3
        4  5 </InitializationGroup>
      <InitializationPresentation id="2"/>
      <Period><AdaptationSet audioSamplingRate="48000" segmentProfiles="cmfs  cmff" initializationSetRef="">
        <Representation id="r" bandwidth="1" dependencyId=" a b&#9;c " audioSamplingRate="44100 48000"/>
      </AdaptationSet><Subset contains="1 2"/></Period>)"));
    // One item is still an array; the items have the list's item type.
    CHECK(j.size("Period/0/AdaptationSet/0/audioSamplingRate") == 1);
    CHECK(j.integer("Period/0/AdaptationSet/0/audioSamplingRate/0") == 48000);
    CHECK(j.integer("Period/0/AdaptationSet/0/Representation/0/audioSamplingRate/1") == 48000);
    CHECK(j.size("Period/0/AdaptationSet/0/segmentProfiles") == 2);
    CHECK(j.str("Period/0/AdaptationSet/0/segmentProfiles/1") == "cmff");
    CHECK(j.size("Period/0/AdaptationSet/0/Representation/0/dependencyId") == 3);
    CHECK(j.str("Period/0/AdaptationSet/0/Representation/0/dependencyId/2") == "c");
    CHECK(j.size("Period/0/Subset/0/contains") == 2);
    // An empty list is an empty array.
    CHECK(j.size("Period/0/AdaptationSet/0/initializationSetRef") == 0);
    // The text of an element whose simple content is a list.
    CHECK(j.size("InitializationGroup/0/$value") == 3);
    CHECK(j.integer("InitializationGroup/0/$value/2") == 5);
    CHECK(j.size("InitializationPresentation/0/$value") == 0);
    // On one line, as the draft's examples have them.
    CHECK(contains(j.c.json, "\"audioSamplingRate\": [44100, 48000]"));
    CHECK(contains(j.c.json, "\"$value\": [3, 4, 5]"));
}

TEST_CASE("dashjson::to_json: text is \"$value\", a string, or absent, by the element's type", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<ProgramInformation><Title> Two  words </Title><Source/></ProgramInformation>
      <BaseURL>
        https://a.example.test/x/
      </BaseURL>
      <BaseURL serviceLocation="b"/>
      <Location>https://a.example.test/m.mpd</Location>
      <Period>
        <EventStream schemeIdUri="urn:example:e">
          <Event id="1">  payload &amp; more  </Event>
          <Event id="2">
          </Event>
          <Event id="3"/>
        </EventStream>
        <AdaptationSet><Label id="1" lang="en">Main</Label><Representation id="r" bandwidth="1"/></AdaptationSet>
      </Period>)"));
    // A text-only element is a string, as written: xs:string keeps its white space.
    CHECK(j.str("ProgramInformation/0/Title") == " Two  words ");
    CHECK(j.str("ProgramInformation/0/Source").empty());
    // Simple content: "$value", also without attributes and also when empty; an
    // xs:anyURI has its white space collapsed.
    CHECK(j.keys("BaseURL/0") == "$value");
    CHECK(j.str("BaseURL/0/$value") == "https://a.example.test/x/");
    CHECK(j.keys("BaseURL/1") == "$value serviceLocation");
    CHECK(j.str("BaseURL/1/$value").empty());
    CHECK(j.str("Location/0/$value") == "https://a.example.test/m.mpd");
    CHECK(j.str("Period/0/AdaptationSet/0/Label/0/$value") == "Main");
    CHECK(j.integer("Period/0/AdaptationSet/0/Label/0/id") == 1);
    // Mixed content: the text as written, and no "$value" for white space alone.
    CHECK(j.str("Period/0/EventStream/0/Event/0/$value") == "  payload & more  ");
    CHECK(j.keys("Period/0/EventStream/0/Event/1") == "id");
    CHECK(j.keys("Period/0/EventStream/0/Event/2") == "id");
    // No "$value" for the white space between the child elements of other types.
    CHECK_FALSE(j.has("Period/0", "$value"));
    CHECK_FALSE(j.has("", "$value"));
    CHECK(j.c.notes.empty());
}

TEST_CASE("dashjson::to_json: the members come in the order the draft recommends", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<Period duration="PT1S" e:flag="1" id="p">
        <e:After/><AdaptationSet/><BaseURL>b/</BaseURL></Period>)", R"(xmlns:e="urn:example:e" id="m")"));
    // "$ns", the attributes in the schema's order, the child elements in the schema's.
    CHECK(j.keys("") == "$ns id profiles minBufferTime Period");
    // Attributes, child elements, then the other namespaces' groups.
    CHECK(j.keys("Period/0") == "id duration BaseURL AdaptationSet e");
    CHECK(j.keys("Period/0/BaseURL/0") == "$value");
    // The compact layout is the same document without white space.
    const dashjson::ConvertedJson compact = dashjson::to_json(mpd("<Period id=\"p\"><AdaptationSet audioSamplingRate=\"1 2\"/></Period>"),
                                                              dashjson::JsonLayout::Compact);
    REQUIRE(compact.ok);
    CHECK(compact.json == "{\"profiles\":\"urn:mpeg:dash:profile:isoff-on-demand:2011\",\"minBufferTime\":\"PT2S\","
                          "\"Period\":[{\"id\":\"p\",\"AdaptationSet\":[{\"audioSamplingRate\":[1,2]}]}]}\n");
}

TEST_CASE("dashjson::to_json: namespaces are hoisted to \"$ns\", in its simple and its extended form",
          "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(protection(R"(<e:pssh>QUJD</e:pssh><e:pssh>REVG</e:pssh><e:Wrap><e:Inner n="1">t</e:Inner><e:Empty/></e:Wrap>)",
                                R"(xmlns:e="urn:example:e" a:kid="k1")")
                         + R"(<Period xmlns:late="urn:example:late" xlink:href="p.xml" xml:lang="en"/>)",
                     R"(xmlns:a="urn:example:a" xmlns:xlink="http://www.w3.org/1999/xlink" xmlns:unused="urn:example:unused"
                        xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:schemaLocation="urn:mpeg:dash:schema:mpd:2011 x.xsd")"));
    // Every declaration, at any depth, used or not; not the DASH namespace and not XSI.
    // A namespace with attributes lists them; XLink and xml need no list.
    CHECK(j.keys("$ns") == "urn:example:a http://www.w3.org/1999/xlink urn:example:unused urn:example:e urn:example:late "
                           "http://www.w3.org/XML/1998/namespace");
    CHECK(j.keys("$ns/urn:example:a") == "prefix attributes");
    CHECK(j.str("$ns/urn:example:a/prefix") == "a");
    CHECK(j.str("$ns/urn:example:a/attributes/0") == "kid");
    CHECK(j.str("$ns/http:~1~1www.w3.org~11999~1xlink") == "xlink");
    CHECK(j.str("$ns/urn:example:unused") == "unused");
    CHECK(j.str("$ns/urn:example:late") == "late");
    CHECK(j.str("$ns/http:~1~1www.w3.org~1XML~11998~1namespace") == "xml");
    // The attribute of an element of another namespace is in its namespace's list.
    CHECK(j.keys("$ns/urn:example:e") == "prefix attributes");
    CHECK(j.size("$ns/urn:example:e/attributes") == 1);
    CHECK(j.str("$ns/urn:example:e/attributes/0") == "n");
    // The XSI attributes are gone, without a note.
    CHECK_FALSE(j.has("", "xsi"));
    CHECK(j.c.notes.empty());
    // Under the prefix key: attributes and elements; an element once is its value,
    // more than once an array; text alone a string, an empty element an empty object.
    const std::string cp = "Period/0/AdaptationSet/0/ContentProtection/0";
    CHECK(j.keys(cp) == "schemeIdUri a e");
    CHECK(j.str(cp + "/a/kid") == "k1");
    CHECK(j.size(cp + "/e/pssh") == 2);
    CHECK(j.str(cp + "/e/pssh/1") == "REVG");
    CHECK(j.keys(cp + "/e/Wrap") == "Inner Empty");
    CHECK(j.keys(cp + "/e/Wrap/Inner") == "$value n");
    CHECK(j.str(cp + "/e/Wrap/Inner/n") == "1");
    CHECK(j.str(cp + "/e/Wrap/Inner/$value") == "t");
    CHECK(j.keys(cp + "/e/Wrap/Empty").empty());
    // XLink and xml:lang under their prefixes.
    CHECK(j.str("Period/1/xlink/href") == "p.xml");
    CHECK(j.str("Period/1/xml/lang") == "en");
}

TEST_CASE("dashjson::to_json: xmlns on an element of another namespace is defaultNs", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(protection(R"(<box xmlns="urn:example:box" version="1"><part>one</part><part>two</part></box>)")
                     + protection(R"(<box xmlns="urn:example:box">QUJD</box><box xmlns="urn:example:box"/>)")));
    CHECK(j.keys("$ns/urn:example:box") == "prefix attributes defaultNs");
    CHECK(j.str("$ns/urn:example:box/prefix") == "box");
    CHECK(j.boolean("$ns/urn:example:box/defaultNs"));
    // The value under the element's name is the element: an object, also for text alone.
    const std::string first = "Period/0/AdaptationSet/0/ContentProtection/0/box";
    CHECK(j.keys(first) == "version part");
    CHECK(j.str(first + "/version") == "1");
    CHECK(j.str(first + "/part/1") == "two");
    const std::string second = "Period/1/AdaptationSet/0/ContentProtection/0/box";
    CHECK(j.size(second) == 2);
    CHECK(j.str(second + "/0/$value") == "QUJD");
    CHECK(j.keys(second + "/1").empty());
    CHECK(round_trip(mpd(protection(R"(<box xmlns="urn:example:box" version="1"><part>one</part><part>two</part></box>)")))
              .differences.empty());
}

TEST_CASE("dashjson::to_json: attributes of elements of another namespace, and names that would be misread",
          "[dash_json][dash_json_to_json]")
{
    // An attribute without a prefix on an element of another namespace: a member of the
    // element's object, its name in the namespace's list; and it comes back without one.
    {
        const std::string xml = mpd(protection(R"(<e:Laurl licenseType="temporary" e:scope="all">https://k.example.test/</e:Laurl>)"),
                                    R"(xmlns:e="urn:example:e")");
        const Json j(xml);
        const std::string at = "Period/0/AdaptationSet/0/ContentProtection/0/e/Laurl";
        CHECK(j.keys(at) == "$value licenseType scope");
        CHECK(j.size("$ns/urn:example:e/attributes") == 2);
        // The one with its element's own prefix is noted: it comes back without the prefix.
        REQUIRE(j.c.notes.size() == 1);
        CHECK(j.c.notes[0].path == "/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/e:Laurl[1]/@e:scope");
        const Xml x(xml_of(j.c.json).xml);
        const pugi::xml_node laurl = x.mpd.child("Period").child("AdaptationSet").child("ContentProtection").child("e:Laurl");
        CHECK(laurl.attribute("licenseType").value() == "temporary"s);
        CHECK(laurl.attribute("scope").value() == "all"s);
        CHECK(laurl.child_value() == "https://k.example.test/"s);
    }
    // A text-only element whose name the namespace lists as an attribute is written as
    // an object, so that it is not read back as the attribute.
    {
        const std::string xml = mpd(protection(R"(<e:A foo="1"/><e:B><e:foo>text</e:foo></e:B><e:foo>top</e:foo>)", R"(e:bar="2")")
                                        + protection("<e:bar>element</e:bar>"),
                                    R"(xmlns:e="urn:example:e")");
        const Json j(xml);
        const std::string cp = "Period/0/AdaptationSet/0/ContentProtection/0/e";
        CHECK(j.str(cp + "/A/foo") == "1");
        CHECK(j.keys(cp + "/B/foo") == "$value");
        CHECK(j.str(cp + "/B/foo/$value") == "text");
        CHECK(j.str(cp + "/foo/$value") == "top");
        CHECK(j.str(cp + "/bar") == "2");
        CHECK(j.str("Period/1/AdaptationSet/0/ContentProtection/0/e/bar/$value") == "element");
        const dashjson::XmlComparison c = round_trip(xml);
        INFO(difference_list(c));
        CHECK(c.differences.empty());
    }
    // Content of a second namespace inside an element of another: a nested prefix key.
    {
        const std::string xml = mpd(protection(R"(<e:A f:flag="1"><f:B>t</f:B><e:C/></e:A>)"),
                                    R"(xmlns:e="urn:example:e" xmlns:f="urn:example:f")");
        const Json j(xml);
        const std::string a = "Period/0/AdaptationSet/0/ContentProtection/0/e/A";
        CHECK(j.keys(a) == "C f");
        CHECK(j.str(a + "/f/flag") == "1");
        CHECK(j.str(a + "/f/B") == "t");
        // "Element Order Between Namespaces": the namespaces' elements come back grouped.
        CHECK(classes(round_trip(xml)) == "sibling-order");
    }
    // Text with attributes or child elements is "$value"; white space alone is no text.
    {
        const Json j(mpd(protection("<e:A>  <e:B/>  </e:A><e:C k=\"1\"> x </e:C><e:D>   </e:D>"), R"(xmlns:e="urn:example:e")"));
        const std::string e = "Period/0/AdaptationSet/0/ContentProtection/0/e";
        CHECK(j.keys(e + "/A") == "B");
        CHECK(j.str(e + "/C/$value") == " x ");
        CHECK(j.keys(e + "/D").empty());
    }
}

TEST_CASE("dashjson::to_json: what the schema does not declare is written so that it comes back, with a note",
          "[dash_json][dash_json_to_json]")
{
    const std::string xml = mpd(R"(<Period label="x">
        <Vendor mode="a"><Deep>1</Deep><lower>text</lower></Vendor>
        <lower>text</lower>
        <Flag>yes</Flag><Flag>no</Flag>
        <AssetIdentifier schemeIdUri="urn:example:a"/><AssetIdentifier schemeIdUri="urn:example:b"/>
        stray
        <AdaptationSet/>
      </Period>
      <ProgramInformation><Title lang="en">T</Title></ProgramInformation>)");
    const Json j(xml);
    // An attribute the type does not declare: a string.
    CHECK(j.str("Period/0/label") == "x");
    // An element it does not declare: converted without a type; its text-only child with
    // an upper-case initial a string, with none an object, since a string there would be
    // read back as an attribute.
    CHECK(j.str("Period/0/Vendor/mode") == "a");
    CHECK(j.str("Period/0/Vendor/Deep") == "1");
    CHECK(j.str("Period/0/Vendor/lower/$value") == "text");
    CHECK(j.str("Period/0/lower/$value") == "text");
    CHECK(j.size("Period/0/Flag") == 2);
    CHECK(j.str("Period/0/Flag/1") == "no");
    // An element that stands twice where the schema allows one: an array.
    CHECK(j.size("Period/0/AssetIdentifier") == 2);
    // Text where the type has none.
    CHECK(contains(j.str("Period/0/$value"), "stray"));
    // A text-only element with an attribute: an object.
    CHECK(j.keys("ProgramInformation/0/Title") == "$value lang");
    const std::string notes = notes_of(j.c.notes);
    INFO(notes);
    CHECK(contains(notes, "/MPD/Period[1]/@label: not an attribute of PeriodType in the schema: kept as a string\n"));
    CHECK(contains(notes, "/MPD/Period[1]/Vendor[1]: not a child element of PeriodType in the schema: converted without a type\n"));
    CHECK(contains(notes, "/MPD/Period[1]/AssetIdentifier[2]: AssetIdentifier stands more than once where the schema allows one"));
    CHECK(contains(notes, "/MPD/Period[1]: text in an element whose type, PeriodType, has none: kept as \"$value\"\n"));
    CHECK(contains(notes, "/MPD/ProgramInformation[1]/Title[1]: Title is a text-only element in the schema"));
    // All of it comes back: only the order of the siblings and the place of the text differ.
    const dashjson::XmlComparison c = round_trip(xml);
    INFO(difference_list(c));
    CHECK(classes(c) == "sibling-order text-position sibling-order");
}

TEST_CASE("dashjson::to_json: what is not an XML MPD is refused, with the place and the reason",
          "[dash_json][dash_json_to_json]")
{
    // Not XML.
    dashjson::ConvertedJson r = refused("this is not XML");
    CHECK(contains(r.why, "not XML"));
    r = refused("");
    CHECK(contains(r.why, "not XML"));
    r = refused("<MPD xmlns=\"urn:mpeg:dash:schema:mpd:2011\">\n  <Period>\n</MPD>");
    CHECK(r.where.starts_with("line 3, column "));
    CHECK(contains(r.why, "not XML"));
    r = refused(mpd("") + "<More/>");
    CHECK(contains(r.why, "a second element"));
    // What pugixml lets through: an attribute twice, a prefix that is not declared.
    r = refused(mpd(R"(<Period id="a" id="b"/>)"));
    CHECK(r.where == "/MPD/Period[1]");
    CHECK(contains(r.why, "the attribute id twice"));
    r = refused(mpd("<Period><e:X/></Period>"));
    CHECK(r.where == "/MPD/Period[1]/e:X");
    CHECK(contains(r.why, "the namespace prefix e is not declared"));
    r = refused(mpd(R"(<Period e:x="1"/>)"));
    CHECK(contains(r.why, "the namespace prefix e is not declared"));
    // A document type declaration.
    r = refused("<!DOCTYPE MPD [<!ENTITY e \"x\">]>\n" + mpd(""));
    CHECK(contains(r.why, "a document type declaration"));
    // Bytes that are not UTF-8.
    r = refused(mpd("<Period id=\"\xC3\x28\"/>"));
    CHECK(contains(r.why, "not UTF-8"));
    // The root: MPD of the DASH namespace, and nothing else.
    r = refused(R"(<MPD profiles="p" minBufferTime="PT1S"/>)");
    CHECK(r.where == "/MPD");
    CHECK(contains(r.why, "in no namespace"));
    r = refused(R"(<Period xmlns="urn:mpeg:dash:schema:mpd:2011"/>)");
    CHECK(contains(r.why, "the root element is Period"));
    r = refused(R"(<MPD xmlns="urn:example:other"/>)");
    CHECK(contains(r.why, "of the namespace urn:example:other"));
    // A prefix for the DASH namespace is as good as the default.
    const Json j(R"(<d:MPD xmlns:d="urn:mpeg:dash:schema:mpd:2011" profiles="p" minBufferTime="PT1S"><d:Period id="1"/></d:MPD>)");
    CHECK(j.keys("") == "profiles minBufferTime Period");
    // Too deep to walk.
    std::string deep = "<Period>";
    for (int i = 0; i < 200; ++i) deep += "<X>";
    for (int i = 0; i < 200; ++i) deep += "</X>";
    r = refused(mpd(deep + "</Period>"));
    CHECK(contains(r.why, "nested more than"));
}

TEST_CASE("dashjson::to_json: the namespace patterns the draft rejects", "[dash_json][dash_json_to_json]")
{
    // Prefix rebinding: one prefix, two namespaces, at any depth.
    dashjson::ConvertedJson r = refused(mpd(R"(<Period xmlns:p="urn:example:b"/>)", R"(xmlns:p="urn:example:a")"));
    CHECK(r.where == "/MPD/Period[1]");
    CHECK(r.why == "the prefix p is bound to two namespaces, urn:example:a and urn:example:b");
    // URI aliasing: one namespace, two prefixes.
    r = refused(mpd(R"(<Period xmlns:q="urn:example:a"/>)", R"(xmlns:p="urn:example:a")"));
    CHECK(r.why == "the namespace urn:example:a has two prefixes, p and q");
    // A prefix that is a DASH property of the element it is used in: an attribute, an element.
    r = refused(mpd(R"(<Period id:x="1"/>)", R"(xmlns:id="urn:example:a")"));
    CHECK(r.where == "/MPD/Period[1]");
    CHECK(contains(r.why, "the namespace prefix id is also the name of a DASH property of this element (PeriodType)"));
    r = refused(mpd(R"(<Period><BaseURL:x/></Period>)", R"(xmlns:BaseURL="urn:example:a")"));
    CHECK(contains(r.why, "the namespace prefix BaseURL is also the name of a DASH property"));
    // ... and not where the element's type has no property of that name: an S has no id.
    {
        const std::string xml = mpd(R"(<Period id="p"><AdaptationSet><SegmentTemplate><SegmentTimeline><S d="1" id:x="1"/>
                                       </SegmentTimeline></SegmentTemplate></AdaptationSet></Period>)",
                                    R"(xmlns:id="urn:example:a")");
        const Json j(xml);
        CHECK(j.str("Period/0/id") == "p");
        CHECK(j.str("Period/0/AdaptationSet/0/SegmentTemplate/SegmentTimeline/S/0/id/x") == "1");
        CHECK(round_trip(xml).differences.empty());
    }
    // Two element names declaring one default namespace.
    r = refused(mpd(protection(R"(<one xmlns="urn:example:a"/><two xmlns="urn:example:a"/>)")));
    CHECK(contains(r.why, "declared as a default namespace on two element names, one and two"));
    // A default namespace's element named like a DASH element or attribute, of any type.
    r = refused(mpd(protection(R"(<Role xmlns="urn:example:a"/>)")));
    CHECK(contains(r.why, "the element Role declares a default namespace and is named like a DASH attribute or element"));
    r = refused(mpd(protection(R"(<bandwidth xmlns="urn:example:a"/>)")));
    CHECK(contains(r.why, "the element bandwidth declares a default namespace"));
    // ... or like a declared prefix, and a namespace both with a prefix and as a default.
    r = refused(mpd(protection(R"(<p xmlns="urn:example:b"/>)"), R"(xmlns:p="urn:example:a")"));
    CHECK(contains(r.why, "one key cannot be both"));
    r = refused(mpd(protection(R"(<box xmlns="urn:example:a"/>)"), R"(xmlns:p="urn:example:a")"));
    CHECK(contains(r.why, "used both with a prefix and as a default namespace"));
}

TEST_CASE("dashjson::to_json: what has no place in the JSON that converts back to it is refused",
          "[dash_json][dash_json_to_json]")
{
    const std::string_view e = R"(xmlns:e="urn:example:e" xmlns:f="urn:example:f")";
    // An element in no namespace.
    dashjson::ConvertedJson r = refused(mpd(protection(R"(<plain xmlns=""/>)")));
    CHECK(contains(r.why, "an element in no namespace"));
    // An element of the DASH namespace inside another namespace's.
    r = refused(mpd(protection("<e:Wrap><BaseURL>u</BaseURL></e:Wrap>"), e));
    CHECK(r.where == "/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/e:Wrap[1]/BaseURL[1]");
    CHECK(contains(r.why, "an element of the DASH namespace inside an element of another namespace"));
    // An attribute qualified with the DASH namespace.
    r = refused(R"(<d:MPD xmlns:d="urn:mpeg:dash:schema:mpd:2011" d:profiles="p" minBufferTime="PT1S"/>)");
    CHECK(contains(r.why, "an attribute qualified with the DASH namespace"));
    // One name as an attribute and as a child element.
    r = refused(mpd(protection("<e:id>2</e:id>", R"(e:id="1")"), e));
    CHECK(contains(r.why, "id is here both an attribute and a child element"));
    r = refused(mpd(protection(R"(<e:A x="1"><e:x/></e:A>)"), e));
    CHECK(contains(r.why, "x is here both an attribute and a child element"));
    r = refused(mpd(R"(<Period><id>x</id></Period>)"));
    CHECK(contains(r.why, "id is an attribute of PeriodType in the schema, and here a child element"));
    // A name of an element's own that is also the prefix of another namespace, where
    // the value would be read as that namespace's content.
    r = refused(mpd(protection("<e:A><e:f><e:x>1</e:x></e:f></e:A>"), e));
    CHECK(contains(r.why, "f is here the name of a child element and is also the prefix of the namespace urn:example:f"));
    // ... a string is not: it is the element's own.
    {
        const std::string xml = mpd(protection("<e:A><e:f>text</e:f></e:A>"), e);
        CHECK(Json(xml).str("Period/0/AdaptationSet/0/ContentProtection/0/e/A/f") == "text");
        CHECK(round_trip(xml).differences.empty());
    }
    // A name the schema does not declare that is a prefix, or an attribute with an
    // upper-case initial: without the schema it would be read back as something else.
    r = refused(mpd(R"(<Period e="1"/>)", e));
    CHECK(contains(r.why, "e is not in the schema and is also the prefix of the namespace urn:example:e"));
    r = refused(mpd(R"(<Period Label="1"/>)"));
    CHECK(contains(r.why, "the attribute Label is not in the schema and has an upper-case initial"));
    // xlink:type and xlink:show with another value than the fixed one.
    r = refused(mpd(R"(<Period xlink:href="p.xml" xlink:show="new"/>)", R"(xmlns:xlink="http://www.w3.org/1999/xlink")"));
    CHECK(r.where == "/MPD/Period[1]/@xlink:show");
    CHECK(r.why == "xlink:show is fixed to \"embed\"");
    // A character XML cannot hold on the way back.
    r = refused(mpd(R"(<Period id="a&#1;b"/>)"));
    CHECK(contains(r.why, "a character XML 1.0 cannot hold"));
}

TEST_CASE("dashjson::to_json: the XML Schema Instance namespace is stripped whole", "[dash_json][dash_json_to_json]")
{
    const Json j(mpd(R"(<Period xsi:type="PeriodType" id="p"><AdaptationSet xsi:nil="false"/></Period>)",
                     R"(xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:noNamespaceSchemaLocation="x.xsd")"));
    CHECK_FALSE(j.has("", "$ns"));
    CHECK(j.keys("Period/0") == "id AdaptationSet");
    CHECK(j.keys("Period/0/AdaptationSet/0").empty());
    // The two the text names go without a note, the others with one.
    REQUIRE(j.c.notes.size() == 2);
    CHECK(j.c.notes[0].path == "/MPD/Period[1]/@xsi:type");
    CHECK(contains(j.c.notes[0].what, "dropped"));
}

// ── The comparison of two XML trees ──────────────────────────────────────────

TEST_CASE("dashjson::compare_xml: two forms of one value of its type are equal, and counted",
          "[dash_json][dash_json_compare]")
{
    const std::string a = mpd(R"(<!-- one --><BaseURL availabilityTimeOffset="7.500">
          https://a.example.test/
        </BaseURL>
        <Period id="p" bitstreamSwitching="1" start="PT0S">
          <AdaptationSet id="007" segmentAlignment="0" audioSamplingRate="44100   48000" maxPlayoutRate="1E0">
            <Resync dImax="0.10" dImin="+INF"/>
          </AdaptationSet>
        </Period>)", R"(xmlns:e="urn:example:e" e:k="v" id="m")");
    const std::string b = R"(<m:MPD xmlns:m="urn:mpeg:dash:schema:mpd:2011" xmlns:f="urn:example:e" id="m" f:k="v" minBufferTime="PT2S"
          profiles="urn:mpeg:dash:profile:isoff-on-demand:2011"><m:BaseURL availabilityTimeOffset="7.5">https://a.example.test/</m:BaseURL
        ><m:Period start="PT0S" bitstreamSwitching="true" id="p"><m:AdaptationSet audioSamplingRate="44100 48000" id="7"
          maxPlayoutRate="1" segmentAlignment="false"><m:Resync dImin="INF" dImax="0.1"/></m:AdaptationSet></m:Period></m:MPD>)";
    const dashjson::XmlComparison c = compared(a, b);
    INFO(difference_list(c));
    CHECK(c.differences.empty());
    CHECK(c.equal_boolean == 2);     // bitstreamSwitching, segmentAlignment
    CHECK(c.equal_number == 5);      // availabilityTimeOffset, id, maxPlayoutRate, dImax, dImin
    CHECK(c.equal_space == 2);       // the BaseURL's text, the list
    // The same document: nothing to count.
    const dashjson::XmlComparison same = compared(a, a);
    CHECK(same.differences.empty());
    CHECK(same.equal_boolean + same.equal_number + same.equal_space == 0);
}

TEST_CASE("dashjson::compare_xml: values are compared by type only where the schema types them",
          "[dash_json][dash_json_compare]")
{
    // A string is not a number: Period@id "1" and "01", a frameRate "30" and "30/1".
    dashjson::XmlComparison c = compared(mpd(R"(<Period id="1"><AdaptationSet frameRate="30"/></Period>)"),
                                         mpd(R"(<Period id="01"><AdaptationSet frameRate="30/1"/></Period>)"));
    CHECK(classes(c) == "attribute-value attribute-value");
    CHECK(c.differences[0].where == "/MPD/Period[1]/@id");
    CHECK(c.differences[0].first == "\"1\"");
    CHECK(c.differences[0].second == "\"01\"");
    // Values of a type that differ; a list of another length; a value that is not of its type.
    c = compared(mpd(R"(<Period bitstreamSwitching="1"><AdaptationSet id="7" audioSamplingRate="1 2" maxPlayoutRate="1.5" width="x"/></Period>)"),
                 mpd(R"(<Period bitstreamSwitching="0"><AdaptationSet id="8" audioSamplingRate="1 2 3" maxPlayoutRate="1.25" width="y"/></Period>)"));
    CHECK(classes(c) == "attribute-value attribute-value attribute-value attribute-value attribute-value");
    // The content of another namespace has no type: "1" and "true" differ there, and so
    // does white space in its text.
    const std::string_view e = R"(xmlns:e="urn:example:e")";
    c = compared(mpd(protection("<e:A on=\"1\">text</e:A>", R"(e:flag="1")"), e),
                 mpd(protection("<e:A on=\"true\"> text </e:A>", R"(e:flag="true")"), e));
    CHECK(classes(c) == "attribute-value attribute-value text");
    CHECK(c.differences[0].where == "/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/@e:flag");
    CHECK(c.differences[1].where == "/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/e:A[1]/@on");
    // An xs:string keeps its white space: a Title's differs.
    c = compared(mpd("<ProgramInformation><Title>a b</Title></ProgramInformation>"),
                 mpd("<ProgramInformation><Title>a  b</Title></ProgramInformation>"));
    CHECK(classes(c) == "text");
    CHECK(c.differences[0].where == "/MPD/ProgramInformation[1]/Title[1]");
    // A value too long to print is cut.
    c = compared(mpd(protection("<e:Data>" + std::string(300, 'A') + "</e:Data>"), e),
                 mpd(protection("<e:Data>" + std::string(300, 'B') + "</e:Data>"), e));
    REQUIRE(c.differences.size() == 1);
    CHECK(contains(c.differences[0].first, "... (300 bytes)"));
    CHECK(c.differences[0].first.size() < 120);
}

TEST_CASE("dashjson::compare_xml: every other difference has its class and its place", "[dash_json][dash_json_compare]")
{
    const std::string_view ns = R"(xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:xlink="http://www.w3.org/1999/xlink")";
    // The attributes the mapping drops and adds.
    dashjson::XmlComparison c = compared(
        mpd(R"(<Period xlink:href="p.xml"/>)", std::string(ns) + R"( xsi:schemaLocation="urn:mpeg:dash:schema:mpd:2011 x.xsd")"),
        mpd(R"(<Period xlink:href="p.xml" xlink:type="simple" xlink:show="embed"/>)", ns));
    CHECK(classes(c) == "xsi-attribute xlink-fixed-attribute xlink-fixed-attribute");
    CHECK(c.differences[0].where == "/MPD/@xsi:schemaLocation");
    CHECK(c.differences[0].second == "absent");
    CHECK(c.differences[1].where == "/MPD/Period[1]/@xlink:type");
    CHECK(c.differences[1].first == "absent");
    CHECK(c.differences[1].second == "\"simple\"");
    // Another xlink:show is an attribute like any other, and so is an xlink:href.
    c = compared(mpd(R"(<Period/>)", ns), mpd(R"(<Period xlink:show="new" xlink:href="p.xml"/>)", ns));
    CHECK(classes(c) == "attribute-added attribute-added");
    // Attributes missing, added and changed.
    c = compared(mpd(R"(<Period id="a" start="PT0S"/>)"), mpd(R"(<Period id="b" duration="PT1S"/>)"));
    CHECK(classes(c) == "attribute-value attribute-missing attribute-added");
    CHECK(c.differences[1].where == "/MPD/Period[1]/@start");
    CHECK(c.differences[2].where == "/MPD/Period[1]/@duration");
    // Child elements missing, added, in another number; those both have are compared.
    c = compared(mpd(R"(<BaseURL>a/</BaseURL><Period id="1"/><Period id="2"/><Period id="3"/>)"),
                 mpd(R"(<Period id="1"/><Period id="x"/><Location>l</Location>)"));
    CHECK(classes(c) == "element-missing element-count element-added attribute-value");
    CHECK(c.differences[0].where == "/MPD/BaseURL");
    CHECK(c.differences[1].first == "3");
    CHECK(c.differences[1].second == "2");
    CHECK(c.differences[3].where == "/MPD/Period[2]/@id");
    // The same child elements in another order: one difference, and the elements of one
    // name still compared in their order.
    c = compared(mpd(R"(<BaseURL>a/</BaseURL><Period id="1"/><Period id="2"/>)"),
                 mpd(R"(<Period id="1"/><BaseURL>a/</BaseURL><Period id="2"/>)"));
    CHECK(classes(c) == "sibling-order");
    CHECK(c.differences[0].where == "/MPD");
    CHECK(c.differences[0].first == "BaseURL Period Period");
    CHECK(c.differences[0].second == "Period BaseURL Period");
    c = compared(mpd(R"(<Period id="1"/><Period id="2"/>)"), mpd(R"(<Period id="2"/><Period id="1"/>)"));
    CHECK(classes(c) == "attribute-value attribute-value");
    // Text, and where it stands among the child elements.
    const std::string_view e = R"(xmlns:e="urn:example:e")";
    const auto event = [&](std::string_view content) {
        return mpd("<Period><EventStream schemeIdUri=\"urn:example:ev\"><Event>" + std::string(content)
                       + "</Event></EventStream></Period>",
                   e);
    };
    c = compared(event("one"), event("two"));
    CHECK(classes(c) == "text");
    CHECK(c.differences[0].where == "/MPD/Period[1]/EventStream[1]/Event[1]");
    c = compared(event("<e:A/>tail"), event("tail<e:A/>"));
    CHECK(classes(c) == "text-position");
    CHECK(c.differences[0].first == "et");
    CHECK(c.differences[0].second == "te");
    // White space between child elements is no text.
    c = compared(event("<e:A/><e:B/>"), event("\n  <e:A/>\n  <e:B/>\n"));
    CHECK(c.differences.empty());
    // Elements of different namespaces are different elements.
    c = compared(mpd(protection("<e:A/>"), e), mpd(protection("<e:A/>"), R"(xmlns:e="urn:example:other")"));
    CHECK(classes(c) == "element-missing element-added");
    CHECK(c.differences[0].where == "/MPD/Period[1]/AdaptationSet[1]/ContentProtection[1]/{urn:example:e}A");
    // Another root: nothing below is compared.
    c = compared(mpd(""), "<Other/>");
    CHECK(classes(c) == "root");
    // What is not XML is not compared.
    const dashjson::XmlComparison bad = dashjson::compare_xml(mpd(""), "<MPD");
    CHECK_FALSE(bad.ok);
    CHECK(bad.where.starts_with("the second document, line 1"));
}

// ── Round trips ──────────────────────────────────────────────────────────────

TEST_CASE("dashjson: XML to JSON to XML gives the document back, in the schema's order", "[dash_json][dash_json_round_trip]")
{
    const dashjson::XmlComparison c = round_trip(kRich);
    INFO(difference_list(c));
    // What the mapping itself changes: the XSI attribute is gone, the fixed XLink
    // attributes are there, and of two attributes of one element of another namespace
    // the one with the prefix has lost it.
    CHECK(classes(c) == "xsi-attribute attribute-missing attribute-added xlink-fixed-attribute xlink-fixed-attribute");
    CHECK(c.differences[1].where == "/MPD/Period[1]/EventStream[1]/Event[2]/kx:Mark[1]/@kx:level");
    CHECK(c.differences[2].where == "/MPD/Period[1]/EventStream[1]/Event[2]/kx:Mark[1]/@level");
    // Written differently, the same by type: the boolean "1", the double "7.500", the
    // white space around the BaseURL's text.
    CHECK(c.equal_boolean == 1);
    CHECK(c.equal_number == 1);
    CHECK(c.equal_space == 1);

    // A document in another order than the schema's comes back in the schema's.
    const std::string shuffled = mpd(R"(<Period id="p">
        <AdaptationSet id="1"><Representation id="r" bandwidth="1"/><Role schemeIdUri="urn:example:role"/></AdaptationSet>
        <BaseURL>p/</BaseURL>
      </Period><ProgramInformation><Source>s</Source><Title>t</Title></ProgramInformation>)");
    const dashjson::XmlComparison o = round_trip(shuffled);
    INFO(difference_list(o));
    CHECK(classes(o) == "sibling-order sibling-order sibling-order sibling-order");
    const dashjson::ConvertedJson j = dashjson::to_json(shuffled);
    REQUIRE(j.ok);
    const Xml x(xml_of(j.json).xml);
    CHECK(child_names(x.mpd) == "ProgramInformation Period");
    CHECK(child_names(x.mpd.child("Period")) == "BaseURL AdaptationSet");
    CHECK(child_names(x.mpd.child("Period").child("AdaptationSet")) == "Role Representation");

    // Characters outside ASCII and the ones XML escapes come back as they were.
    // (U+00E9 and U+1D11E, as their UTF-8 bytes.)
    const std::string text = mpd("<ProgramInformation><Title>\xC3\xA9 &lt;&amp;&gt; \"q\" \xF0\x9D\x84\x9E</Title></ProgramInformation>"
                                 "<Period id=\"a&quot;b&#10;c\"/>");
    const Json t(text);
    CHECK(t.str("ProgramInformation/0/Title") == "\xC3\xA9 <&> \"q\" \xF0\x9D\x84\x9E");
    CHECK(t.str("Period/0/id") == "a\"b\nc");
    CHECK(round_trip(text).differences.empty());
}

TEST_CASE("dashjson: JSON to XML to JSON gives the document back", "[dash_json][dash_json_round_trip]")
{
    const std::string json = R"({
        "$ns": {
            "urn:example:keys:2026": {"prefix": "kx", "attributes": ["kind", "default_KID"]},
            "http://www.w3.org/1999/xlink": "xlink",
            "urn:example:box:2026": {"prefix": "box", "attributes": ["version"], "defaultNs": true}
        },
        "profiles": "urn:mpeg:dash:profile:isoff-live:2011",
        "type": "dynamic",
        "availabilityStartTime": "2026-01-02T03:04:05Z",
        "minBufferTime": "PT2S",
        "ProgramInformation": [{"lang": "en", "Title": "A title", "Copyright": ""}],
        "BaseURL": [{"$value": "https://media.example.test/a/", "availabilityTimeOffset": 7.5, "availabilityTimeComplete": false}],
        "InitializationGroup": [{"$value": [1, 2], "id": 4}],
        "Period": [
            {
                "id": "p0",
                "start": "PT0S",
                "EventStream": [{
                    "schemeIdUri": "urn:example:events:2026",
                    "timescale": 1000,
                    "presentationTimeOffset": 18446744073709551615,
                    "Event": [
                        {"$value": "first", "presentationTime": 0, "id": 1},
                        {"presentationTime": 4000, "id": 123456789012345678901234567890, "kx": {"Mark": {"$value": "at four", "kind": "cue"}}},
                        {"id": 3, "ServiceDescription": {"id": 9}}
                    ]
                }],
                "AdaptationSet": [{
                    "frameRate": "25",
                    "audioSamplingRate": [48000],
                    "mimeType": "video/mp4",
                    "segmentProfiles": ["cmfs", "cmff"],
                    "maxPlayoutRate": 1.5,
                    "id": 1,
                    "segmentAlignment": true,
                    "ContentProtection": [
                        {"schemeIdUri": "urn:mpeg:dash:mp4protection:2011", "value": "cenc", "kx": {"default_KID": "0f1e2d3c"}},
                        {"schemeIdUri": "urn:uuid:11111111-2222-3333-4444-555555555555",
                         "kx": {"pssh": ["QUJD", "REVG"], "License": {"kind": "widevine"}},
                         "box": {"$value": "QUJD", "version": "1"}}
                    ],
                    "SegmentTemplate": {"timescale": 1000, "media": "v/$Number$.m4s", "SegmentTimeline": {"S": [{"t": 0, "d": 2000, "r": -1}]}},
                    "Representation": [{"id": "v1", "bandwidth": 1200000, "dependencyId": ["a", "b"]}]
                }]
            },
            {"id": "p1", "xlink": {"href": "https://media.example.test/p1.json", "actuate": "onLoad", "type": "simple", "show": "embed"}}
        ],
        "UTCTiming": [{"schemeIdUri": "urn:mpeg:dash:utc:http-iso:2014", "value": "https://time.example.test/now"}]
    })";
    const dashjson::Converted x = xml_of(json);
    CHECK(x.notes.empty());
    const dashjson::ConvertedJson back = dashjson::to_json(x.xml);
    INFO(x.xml);
    INFO(dashjson::error_text(back));
    REQUIRE(back.ok);
    INFO(back.json);
    CHECK(notes_of(back.notes).empty());
    CHECK(same_json(parsed(json), parsed(back.json)));
    // And the XML of that JSON is the same XML.
    CHECK(xml_of(back.json).xml == x.xml);
}

// ── The program ──────────────────────────────────────────────────────────────

TEST_CASE("mirage_mpdjson to-json, and check at the level of the structure, on files", "[dash_json][mpdjson_cli]")
{
    const fs::path dir = testtemp::path("mpdjson_schema_cli");
    fs::create_directories(dir);
    const std::string xml = (dir / "rich.mpd").string();
    const std::string json = (dir / "rich.json").string();
    const std::string back = (dir / "back.mpd").string();
    write_file(xml, kRich);

    // to-json: to standard output, or to a file; the notes on standard error.
    Ran r = run({ "to-json", xml });
    INFO(r.err);
    CHECK(r.status == 0);
    CHECK(r.out == dashjson::to_json(kRich).json);
    CHECK(contains(r.err, "mirage_mpdjson: conversion note, /MPD/Period[1]/EventStream[1]/Event[2]/kx:Mark[1]/@kx:level: "));
    r = run({ "to-json", "-o", json, xml });
    CHECK(r.status == 0);
    CHECK(r.out.empty());
    CHECK(read_file(json) == dashjson::to_json(kRich).json);
    // What it cannot convert, or cannot read: exit status 2.
    r = run({ "to-json", json });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "is a JSON MPD already"));
    write_file(dir / "bad.mpd", mpd(R"(<Period xmlns:p="urn:example:b"/>)", R"(xmlns:p="urn:example:a")"));
    r = run({ "to-json", (dir / "bad.mpd").string() });
    CHECK(r.status == 2);
    CHECK(r.out.empty());
    CHECK(contains(r.err, "bad.mpd: /MPD/Period[1]: the prefix p is bound to two namespaces"));
    r = run({ "to-json", (dir / "none.mpd").string() });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "cannot fetch"));
    r = run({ "to-json" });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "to-json takes one XML MPD"));

    // to-xml writes it back in the schema's order, and says by which schema.
    r = run({ "to-xml", "-o", back, json });
    CHECK(r.status == 0);
    const std::string again = read_file(back);
    CHECK(contains(again, "ordered, by the MPD schema"));
    CHECK(contains(again, "draft v0.9-cr (commit 3ea53ad)"));
    CHECK(compared(kRich, again).differences.size() == 5);

    // check --compare structure: the classes, each difference with its place, exit status 1.
    r = run({ "check", "--compare", "structure", xml, json });
    INFO(r.out);
    INFO(r.err);
    CHECK(r.status == 1);
    CHECK(contains(r.out, "structure: 5 differences (xsi-attribute 1, attribute-missing 1, attribute-added 1, "
                          "xlink-fixed-attribute 2)\n"));
    CHECK(contains(r.out, "structure: equal by type, written differently: boolean 1, number 1, white space 1\n"));
    CHECK(contains(r.out, "STRUCT  xsi-attribute  /MPD/@xsi:schemaLocation: \"urn:mpeg:dash:schema:mpd:2011 DASH-MPD.xsd\" (XML), "
                          "absent (JSON)\n"));
    CHECK(contains(r.out, "STRUCT  xlink-fixed-attribute  /MPD/Period[2]/@xlink:show: absent (XML), \"embed\" (JSON)\n"));
    // The structure alone: nothing of the model.
    CHECK_FALSE(contains(r.out, "XML:  "));
    CHECK_FALSE(contains(r.out, "DIFF  "));
    // The model alone, as without the option: the boolean written "1" is the one field it keeps as text.
    r = run({ "check", xml, json });
    CHECK(r.status == 1);
    CHECK(contains(r.out, "1 difference\nDIFF  AdaptationSet[0] (Period 0, id \"1\"): segment_alignment: \"1\" (XML), \"true\" (JSON)\n"));
    CHECK_FALSE(contains(r.out, "structure"));
    const std::string model_only = r.out;
    r = run({ "check", "--compare", "model", xml, json });
    CHECK(r.out == model_only);
    // Both: the model's lines, then the structure's.
    r = run({ "check", "--compare", "both", xml, json });
    CHECK(r.status == 1);
    CHECK(r.out.starts_with(model_only));
    CHECK(contains(r.out.substr(model_only.size()), "structure: 5 differences"));

    // The same at both levels: exit status 0.
    const std::string plain = mpd(R"(<Period id="p"><EventStream schemeIdUri="urn:example:ev"><Event id="1">x</Event></EventStream>
        <AdaptationSet mimeType="video/mp4"><Representation id="r" bandwidth="1"><BaseURL>r.mp4</BaseURL>
        <SegmentBase indexRange="0-99"/></Representation></AdaptationSet></Period>)",
                                  R"(mediaPresentationDuration="PT4S")");
    write_file(dir / "plain.mpd", plain);
    write_file(dir / "plain.json", dashjson::to_json(plain).json);
    r = run({ "check", "--compare", "both", (dir / "plain.mpd").string(), (dir / "plain.json").string() });
    INFO(r.out);
    CHECK(r.status == 0);
    CHECK(contains(r.out, "0 differences: the two describe the same presentation\n"));
    CHECK(r.out.ends_with("structure: 0 differences: the same elements, attributes and text\n"));
    // A difference the model does not hold, an event's text: the structure names it.
    std::string other = dashjson::to_json(plain).json;
    const std::size_t at = other.find("\"$value\": \"x\"");
    REQUIRE(at != std::string::npos);
    other.replace(at, 13, "\"$value\": \"y\"");
    write_file(dir / "other.json", other);
    r = run({ "check", (dir / "plain.mpd").string(), (dir / "other.json").string() });
    CHECK(r.status == 0);
    r = run({ "check", "--compare", "structure", (dir / "plain.mpd").string(), (dir / "other.json").string() });
    CHECK(r.status == 1);
    CHECK(contains(r.out, "STRUCT  text  /MPD/Period[1]/EventStream[1]/Event[1]: \"x\" (XML), \"y\" (JSON)\n"));

    // An MPD is read whole, also one above the 8 MiB the other tools read of a manifest.
    {
        std::string timeline;
        while (timeline.size() < 9u * 1024 * 1024) timeline += "<S d=\"90000\" r=\"1\"/>\n";
        const std::string large = mpd("<Period><AdaptationSet><SegmentTemplate timescale=\"90000\"><SegmentTimeline>" + timeline
                                      + "</SegmentTimeline></SegmentTemplate></AdaptationSet></Period>");
        write_file(dir / "large.mpd", large);
        r = run({ "to-json", "-o", (dir / "large.json").string(), (dir / "large.mpd").string() });
        INFO(r.err);
        CHECK(r.status == 0);
        r = run({ "check", "--compare", "structure", (dir / "large.mpd").string(), (dir / "large.json").string() });
        INFO(r.err);
        CHECK(r.status == 0);
    }

    // An XML MPD that is not XML is not compared; a level that is none is usage.
    write_file(dir / "broken.mpd", "<MPD xmlns=\"urn:mpeg:dash:schema:mpd:2011\"><Period></MPD>");
    r = run({ "check", "--compare", "structure", (dir / "broken.mpd").string(), (dir / "plain.json").string() });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "the structure was not compared: the first document, line 1"));
    r = run({ "check", "--compare", "everything", xml, json });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "--compare takes model, structure or both, not everything"));
    r = run({ "check", "--compare" });
    CHECK(r.status == 2);
    r = run({ "to-json", "--compare", "both", xml });
    CHECK(r.status == 2);
    CHECK(contains(r.err, "unknown option --compare"));
}
