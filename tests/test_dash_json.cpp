// The JSON MPD (src/DashJson.h, DECISIONS.md D-141): each rule of the JSON to
// XML mapping on small texts written here, each thing refused with its place,
// the notes, the detection, and the place where a table of the schema plugs
// in. No text here is the specification's.

#include <catch2/catch_test_macros.hpp>

#include "DashJson.h"

#include <pugixml.hpp>

#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace std::string_literals;

namespace {

// The XML of `json`, which must convert.
dashjson::Converted converted(const std::string& json)
{
    dashjson::Converted c = dashjson::to_xml(json);
    INFO(json);
    INFO(dashjson::error_text(c));
    REQUIRE(c.ok);
    return c;
}

// What refusing `json` says.
dashjson::Converted refused(const std::string& json)
{
    const dashjson::Converted c = dashjson::to_xml(json);
    INFO(json);
    REQUIRE_FALSE(c.ok);
    CHECK(c.xml.empty());
    CHECK_FALSE(c.why.empty());
    return c;
}

bool contains(std::string_view s, std::string_view part) { return s.find(part) != std::string_view::npos; }

// The MPD element of `xml`, which must be well-formed.
struct Xml {
    pugi::xml_document doc;
    pugi::xml_node     mpd;
    explicit Xml(const std::string& xml)
    {
        const pugi::xml_parse_result res = doc.load_buffer(xml.data(), xml.size());
        INFO(xml);
        INFO(res.description());
        REQUIRE(res);
        mpd = doc.child("MPD");
        REQUIRE(mpd);
    }
};

// The names of the child elements of `n`, in order: "BaseURL Period Period".
std::string child_names(pugi::xml_node n)
{
    std::string s;
    for (const pugi::xml_node c : n.children())
        if (c.type() == pugi::node_element) s += (s.empty() ? "" : " ") + std::string(c.name());
    return s;
}

std::string note_list(const dashjson::Converted& c)
{
    std::string s;
    for (const auto& n : c.notes) s += n.path + ": " + n.what + "\n";
    return s;
}

const dashjson::Note* note_at(const dashjson::Converted& c, std::string_view path)
{
    for (const auto& n : c.notes)
        if (n.path == path) return &n;
    return nullptr;
}

// One presentation as an XML MPD and as a JSON MPD: two Periods; a video
// AdaptationSet with a SegmentTimeline and Common Encryption, an audio one
// with a SegmentList, and a SegmentBase Representation in the second Period.
const std::string kXmlMpd = R"(<?xml version="1.0" encoding="UTF-8"?>
<MPD xmlns="urn:mpeg:dash:schema:mpd:2011" xmlns:cenc="urn:mpeg:cenc:2013" type="static"
     profiles="urn:mpeg:dash:profile:isoff-live:2011" minBufferTime="PT2S" mediaPresentationDuration="PT20S">
  <BaseURL>media/</BaseURL>
  <Period id="p0" duration="PT12S">
    <AdaptationSet id="1" contentType="video" mimeType="video/mp4" segmentAlignment="true" startWithSAP="1" lang="en">
      <ContentProtection schemeIdUri="urn:mpeg:dash:mp4protection:2011" value="cenc"
                         cenc:default_KID="11111111-2222-3333-4444-555555555555"/>
      <SegmentTemplate timescale="1000" presentationTimeOffset="0" media="$RepresentationID$/$Time$.m4s"
                       initialization="$RepresentationID$/init.mp4">
        <SegmentTimeline>
          <S t="0" d="4000" r="2"/>
        </SegmentTimeline>
      </SegmentTemplate>
      <Representation id="v1" bandwidth="800000" codecs="avc1.64001f" width="1280" height="720"
                      frameRate="30000/1001" sar="1:1"/>
      <Representation id="v2" bandwidth="400000" codecs="avc1.64001e" width="640" height="360"
                      frameRate="30000/1001"/>
    </AdaptationSet>
    <AdaptationSet id="2" contentType="audio" mimeType="audio/mp4" lang="en">
      <AudioChannelConfiguration schemeIdUri="urn:mpeg:dash:23003:3:audio_channel_configuration:2011" value="2"/>
      <Representation id="a1" bandwidth="96000" codecs="mp4a.40.2" audioSamplingRate="48000">
        <SegmentList timescale="48000" duration="192000">
          <Initialization sourceURL="a1/init.mp4"/>
          <SegmentURL media="a1/1.m4s"/>
          <SegmentURL media="a1/2.m4s" mediaRange="0-999"/>
          <SegmentURL media="a1/3.m4s"/>
        </SegmentList>
      </Representation>
    </AdaptationSet>
  </Period>
  <Period id="p1" start="PT12S">
    <AdaptationSet contentType="video" mimeType="video/mp4">
      <Representation id="v3" bandwidth="500000" codecs="avc1.64001e" width="640" height="360">
        <BaseURL>p1/v3.mp4</BaseURL>
        <SegmentBase indexRange="800-1199">
          <Initialization range="0-799"/>
        </SegmentBase>
      </Representation>
    </AdaptationSet>
  </Period>
</MPD>
)";

const std::string kJsonMpd = R"({
  "$ns": {"urn:mpeg:cenc:2013": {"prefix": "cenc", "attributes": ["default_KID"]}},
  "type": "static",
  "profiles": "urn:mpeg:dash:profile:isoff-live:2011",
  "minBufferTime": "PT2S",
  "mediaPresentationDuration": "PT20S",
  "BaseURL": [{"$value": "media/"}],
  "Period": [
    {
      "id": "p0",
      "duration": "PT12S",
      "AdaptationSet": [
        {
          "id": 1, "contentType": "video", "mimeType": "video/mp4", "segmentAlignment": true, "startWithSAP": 1,
          "lang": "en",
          "ContentProtection": [
            {"schemeIdUri": "urn:mpeg:dash:mp4protection:2011", "value": "cenc",
             "cenc": {"default_KID": "11111111-2222-3333-4444-555555555555"}}
          ],
          "SegmentTemplate": {
            "timescale": 1000, "presentationTimeOffset": 0, "media": "$RepresentationID$/$Time$.m4s",
            "initialization": "$RepresentationID$/init.mp4",
            "SegmentTimeline": {"S": [{"t": 0, "d": 4000, "r": 2}]}
          },
          "Representation": [
            {"id": "v1", "bandwidth": 800000, "codecs": "avc1.64001f", "width": 1280, "height": 720,
             "frameRate": "30000/1001", "sar": "1:1"},
            {"id": "v2", "bandwidth": 400000, "codecs": "avc1.64001e", "width": 640, "height": 360,
             "frameRate": "30000/1001"}
          ]
        },
        {
          "id": 2, "contentType": "audio", "mimeType": "audio/mp4", "lang": "en",
          "AudioChannelConfiguration": [
            {"schemeIdUri": "urn:mpeg:dash:23003:3:audio_channel_configuration:2011", "value": "2"}
          ],
          "Representation": [
            {"id": "a1", "bandwidth": 96000, "codecs": "mp4a.40.2", "audioSamplingRate": [48000],
             "SegmentList": {
               "timescale": 48000, "duration": 192000,
               "Initialization": {"sourceURL": "a1/init.mp4"},
               "SegmentURL": [{"media": "a1/1.m4s"}, {"media": "a1/2.m4s", "mediaRange": "0-999"},
                              {"media": "a1/3.m4s"}]
             }}
          ]
        }
      ]
    },
    {
      "id": "p1",
      "start": "PT12S",
      "AdaptationSet": [
        {
          "contentType": "video", "mimeType": "video/mp4",
          "Representation": [
            {"id": "v3", "bandwidth": 500000, "codecs": "avc1.64001e", "width": 640, "height": 360,
             "BaseURL": [{"$value": "p1/v3.mp4"}],
             "SegmentBase": {"indexRange": "800-1199", "Initialization": {"range": "0-799"}}}
          ]
        }
      ]
    }
  ]
}
)";

// A table as a later package generates one from the XSD, three types long:
// MPD (0) with @Odd as an attribute, though its initial is upper-case, with
// the elements Period (type 1), then the elements of other namespaces, then
// tail (type 2), an element though its initial is lower-case; and Period,
// whose xlink:show the schema does not declare.
class ToyTable final : public dashjson::Model {
public:
    Type root() const override { return 0; }
    Property property(Type parent, std::string_view name, bool primitive) const override
    {
        if (parent == 0 && name == "Odd") return { Kind::Attribute, true, kNoType, 0 };
        if (parent == 0 && name == "Period") return { Kind::Element, true, 1, 10 };
        if (parent == 0 && name == "tail") return { Kind::Element, true, 2, 30 };
        return dashjson::naming_convention().property(parent, name, primitive);
    }
    bool dash_name(Type parent, std::string_view name) const override
    {
        return parent == 0 && (name == "Odd" || name == "Period" || name == "tail");
    }
    int  extension_order(Type parent) const override { return parent == 0 ? 20 : 0; }
    bool xlink_fixed(Type element, std::string_view local) const override { return element != 1 || local == "type"; }
};

} // namespace

TEST_CASE("dashjson::looks_like_json: the first byte that is not white space is '{'", "[dash_json]")
{
    CHECK(dashjson::looks_like_json("{}"));
    CHECK(dashjson::looks_like_json("{\"type\": \"static\"}"));
    CHECK(dashjson::looks_like_json(" \t\r\n{"));
    CHECK(dashjson::looks_like_json("\xEF\xBB\xBF{"));       // a byte order mark first
    CHECK(dashjson::looks_like_json("\xEF\xBB\xBF\n {"));
    CHECK(dashjson::looks_like_json(kJsonMpd));

    CHECK_FALSE(dashjson::looks_like_json(kXmlMpd));
    CHECK_FALSE(dashjson::looks_like_json("<MPD/>"));
    CHECK_FALSE(dashjson::looks_like_json("\n  <?xml version=\"1.0\"?><MPD/>"));
    CHECK_FALSE(dashjson::looks_like_json("\xEF\xBB\xBF<MPD/>"));
    CHECK_FALSE(dashjson::looks_like_json(""));
    CHECK_FALSE(dashjson::looks_like_json("   \n"));
    CHECK_FALSE(dashjson::looks_like_json("[{}]"));          // JSON, but no JSON MPD
    CHECK_FALSE(dashjson::looks_like_json("#EXTM3U\n"));
    CHECK_FALSE(dashjson::looks_like_json("x{"));
}

TEST_CASE("dashjson::to_xml: properties become attributes and child elements", "[dash_json]")
{
    const dashjson::Converted c = converted(R"({
        "type": "static", "minBufferTime": "PT2S",
        "Period": [
            {"id": "p0", "AdaptationSet": [{"id": 7, "segmentAlignment": true, "bitstreamSwitching": false,
                                            "Representation": [{"id": "v1", "bandwidth": 5000000}]}]},
            {"id": "p1"}
        ],
        "SegmentBase": {"indexRange": "0-999", "Initialization": {"range": "0-999"}}
    })");
    CHECK(c.xml.starts_with("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<MPD xmlns=\"urn:mpeg:dash:schema:mpd:2011\""));
    CHECK(c.notes.empty());
    const Xml x(c.xml);
    // The root object is the MPD element, in the DASH namespace.
    CHECK(x.mpd.attribute("xmlns").value() == "urn:mpeg:dash:schema:mpd:2011"s);
    CHECK(x.mpd.attribute("type").value() == "static"s);
    CHECK(x.mpd.attribute("minBufferTime").value() == "PT2S"s);
    // An array is one element per item, in the array's order; an object is one element.
    CHECK(child_names(x.mpd) == "Period Period SegmentBase");
    const pugi::xml_node p0 = x.mpd.child("Period");
    CHECK(p0.attribute("id").value() == "p0"s);
    CHECK(p0.next_sibling("Period").attribute("id").value() == "p1"s);
    CHECK_FALSE(p0.next_sibling("Period").first_child());
    const pugi::xml_node set = p0.child("AdaptationSet");
    // Numbers and booleans as XML writes them.
    CHECK(set.attribute("id").value() == "7"s);
    CHECK(set.attribute("segmentAlignment").value() == "true"s);
    CHECK(set.attribute("bitstreamSwitching").value() == "false"s);
    CHECK(set.child("Representation").attribute("bandwidth").value() == "5000000"s);
    const pugi::xml_node base = x.mpd.child("SegmentBase");
    CHECK(base.attribute("indexRange").value() == "0-999"s);
    CHECK(base.child("Initialization").attribute("range").value() == "0-999"s);

    // The child elements are in the order of the JSON text, whatever the
    // schema's: this package's output is not ordered as the XSD wants.
    const Xml y(converted(R"({"Period": [{}], "BaseURL": [{"$value": "a/"}], "ProgramInformation": [{}]})").xml);
    CHECK(child_names(y.mpd) == "Period BaseURL ProgramInformation");

    // The empty object is the empty MPD.
    CHECK(converted("{}").xml == "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<MPD xmlns=\"urn:mpeg:dash:schema:mpd:2011\"/>\n");
}

TEST_CASE("dashjson::to_xml: \"$value\" is the element's text, a string under an element's name a text-only element",
          "[dash_json]")
{
    const dashjson::Converted c = converted(R"({
        "BaseURL": [{"$value": "https://example.com/a/", "serviceLocation": "east"}, {"$value": "b/"}],
        "ProgramInformation": [{"lang": "en", "Title": "A title", "Source": "A source", "Copyright": "Nobody"}],
        "Period": [{"EventStream": [{"schemeIdUri": "urn:example:events", "Event": [
            {"id": 3, "$value": "payload", "Signal": {"kind": "x"}},
            {"id": 4, "$value": ""}
        ]}]}]
    })");
    CHECK(c.notes.empty());   // Title, Source and Copyright are the schema's text-only elements
    const Xml x(c.xml);
    const pugi::xml_node b0 = x.mpd.child("BaseURL");
    CHECK(b0.child_value() == "https://example.com/a/"s);
    CHECK(b0.attribute("serviceLocation").value() == "east"s);
    CHECK(b0.next_sibling("BaseURL").child_value() == "b/"s);
    const pugi::xml_node info = x.mpd.child("ProgramInformation");
    CHECK(info.attribute("lang").value() == "en"s);
    CHECK(child_names(info) == "Title Source Copyright");
    CHECK(info.child("Title").child_value() == "A title"s);
    CHECK(info.child("Copyright").child_value() == "Nobody"s);
    // Mixed content: the text first, then the child elements, with no white space added to it.
    CHECK(contains(c.xml, "<Event id=\"3\">payload<Signal kind=\"x\"/></Event>"));
    CHECK(contains(c.xml, "<Event id=\"4\"/>"));   // an empty "$value" is no text

    // A number or a boolean as text; an array of them a list.
    const Xml y(converted(R"({"A": [{"$value": 12}, {"$value": true}, {"$value": [1, 2, 3]}]})").xml);
    pugi::xml_node a = y.mpd.child("A");
    CHECK(a.child_value() == "12"s);
    a = a.next_sibling("A");
    CHECK(a.child_value() == "true"s);
    CHECK(a.next_sibling("A").child_value() == "1 2 3"s);

    // A primitive under an upper-case name the convention does not know: a
    // text-only element, with a note. An array of them: one element each.
    const dashjson::Converted d = converted(R"({"Label": "main", "Tag": ["a", 2, false]})");
    const Xml z(d.xml);
    CHECK(child_names(z.mpd) == "Label Tag Tag Tag");
    CHECK(z.mpd.child("Label").child_value() == "main"s);
    CHECK(z.mpd.child("Tag").next_sibling("Tag").child_value() == "2"s);
    INFO(note_list(d));
    REQUIRE(d.notes.size() == 2);
    CHECK(d.notes[0].path == "/Label");
    CHECK(contains(d.notes[0].what, "text-only child element"));
    CHECK(d.notes[1].path == "/Tag");
}

TEST_CASE("dashjson::to_xml: an array of primitives under an attribute's name is a list", "[dash_json]")
{
    const Xml x(converted(R"({"Period": [{"AdaptationSet": [{
        "audioSamplingRate": [44100, 48000], "contentType": ["audio"], "empty": [],
        "Representation": [{"id": "a", "dependencyId": ["b", "c d"], "flags": [true, false, 1.5]}]
    }]}]})").xml);
    const pugi::xml_node set = x.mpd.child("Period").child("AdaptationSet");
    CHECK(set.attribute("audioSamplingRate").value() == "44100 48000"s);
    CHECK(set.attribute("contentType").value() == "audio"s);
    REQUIRE(set.attribute("empty"));
    CHECK(set.attribute("empty").value() == ""s);
    const pugi::xml_node rep = set.child("Representation");
    CHECK(rep.attribute("dependencyId").value() == "b c d"s);
    CHECK(rep.attribute("flags").value() == "true false 1.5"s);
}

TEST_CASE("dashjson::to_xml: numbers keep their digits", "[dash_json]")
{
    const Xml x(converted(R"({"S": [
        {"t": 9223372036854775807, "d": -9223372036854775808},
        {"t": 9223372036854775808},
        {"t": 18446744073709551615},
        {"t": 9007199254740993},
        {"t": 123456789012345678901234567890, "list": [18446744073709551615, 18446744073709551614]},
        {"a": 5.0, "b": 0.5, "c": 7.500, "d": 1e3, "e": -0, "f": 0.1, "g": 2.5e-3, "h": 1e21}
    ]})").xml);
    std::vector<pugi::xml_node> s;
    for (const pugi::xml_node n : x.mpd.children("S")) s.push_back(n);
    REQUIRE(s.size() == 6);
    CHECK(s[0].attribute("t").value() == "9223372036854775807"s);
    CHECK(s[0].attribute("d").value() == "-9223372036854775808"s);
    // Beyond 64 bits with a sign, where a double has 53: the digits as written.
    CHECK(s[1].attribute("t").value() == "9223372036854775808"s);
    CHECK(s[2].attribute("t").value() == "18446744073709551615"s);   // the largest xs:unsignedLong
    CHECK(s[3].attribute("t").value() == "9007199254740993"s);       // 2^53 + 1
    CHECK(s[4].attribute("t").value() == "123456789012345678901234567890"s);
    CHECK(s[4].attribute("list").value() == "18446744073709551615 18446744073709551614"s);
    // A fraction or an exponent: the shortest text that reads back as the same double.
    CHECK(s[5].attribute("a").value() == "5"s);
    CHECK(s[5].attribute("b").value() == "0.5"s);
    CHECK(s[5].attribute("c").value() == "7.5"s);
    CHECK(s[5].attribute("d").value() == "1000"s);
    CHECK(s[5].attribute("e").value() == "-0"s);
    CHECK(s[5].attribute("f").value() == "0.1"s);
    CHECK(s[5].attribute("g").value() == "0.0025"s);
    CHECK(s[5].attribute("h").value() == "1e+21"s);
}

TEST_CASE("dashjson::to_xml: strings are escaped, and come back as they were", "[dash_json]")
{
    const std::string json = R"({"a": "x & y < z > \"q\" 'r'", "b": "tab\there\nline\rreturn", "c": " lead and trail ",
                                 "u": "\u00e9\u20ac\ud83d\ude00",
                                 "T": [{"$value": "1 < 2 && 3 > 2 \"quoted\"\nsecond line\r"}]})";
    const dashjson::Converted c = converted(json);
    CHECK(contains(c.xml, "a=\"x &amp; y &lt; z &gt; &quot;q&quot; 'r'\""));
    CHECK(contains(c.xml, "b=\"tab&#9;here&#10;line&#13;return\""));
    const Xml x(c.xml);
    CHECK(x.mpd.attribute("a").value() == "x & y < z > \"q\" 'r'"s);
    CHECK(x.mpd.attribute("b").value() == "tab\there\nline\rreturn"s);
    CHECK(x.mpd.attribute("c").value() == " lead and trail "s);
    CHECK(x.mpd.attribute("u").value() == "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80"s);
    CHECK(x.mpd.child("T").child_value() == "1 < 2 && 3 > 2 \"quoted\"\nsecond line\r"s);
}

TEST_CASE("dashjson::to_xml: \"$ns\" in its simple form, and elements under a prefix key", "[dash_json]")
{
    const dashjson::Converted c = converted(R"({
        "$ns": {"urn:example:ext:2026": "ext", "urn:example:unused": "un"},
        "Period": [{"ext": {
            "Marker": {},
            "Name": "text only",
            "Count": 3,
            "Item": [{"n": "first"}, "second", {"Inner": {"Deep": "x"}}],
            "Group": {"Member": [{}, {}], "$value": "t"}
        }}]
    })");
    CHECK(c.notes.empty());
    const Xml x(c.xml);
    // Every declaration on the root, used or not.
    CHECK(x.mpd.attribute("xmlns:ext").value() == "urn:example:ext:2026"s);
    CHECK(x.mpd.attribute("xmlns:un").value() == "urn:example:unused"s);
    const pugi::xml_node p = x.mpd.child("Period");
    CHECK(child_names(p) == "ext:Marker ext:Name ext:Count ext:Item ext:Item ext:Item ext:Group");
    CHECK_FALSE(p.first_attribute());   // no "attributes" list: nothing is an attribute
    CHECK(p.child("ext:Name").child_value() == "text only"s);
    CHECK(p.child("ext:Count").child_value() == "3"s);
    // Inside, a primitive is a text-only child element, and children keep the namespace.
    const pugi::xml_node item = p.child("ext:Item");
    CHECK(item.child("ext:n").child_value() == "first"s);
    CHECK(item.next_sibling("ext:Item").child_value() == "second"s);
    CHECK(item.next_sibling("ext:Item").next_sibling("ext:Item").child("ext:Inner").child("ext:Deep").child_value() == "x"s);
    CHECK(contains(c.xml, "<ext:Group>t<ext:Member/><ext:Member/></ext:Group>"));
}

TEST_CASE("dashjson::to_xml: \"$ns\" in its extended form, attributes and elements of a namespace", "[dash_json]")
{
    const dashjson::Converted c = converted(R"({
        "$ns": {
            "urn:mpeg:cenc:2013": {"prefix": "cenc", "attributes": ["default_KID"]},
            "urn:example:lic": {"prefix": "lic", "attributes": ["licenseType", "ttl"]},
            "urn:example:two": "two",
            "http://www.w3.org/XML/1998/namespace": {"prefix": "xml", "attributes": ["lang"]},
            "http://www.w3.org/2001/XMLSchema-instance": "xsi"
        },
        "xsi": {"schemaLocation": "urn:mpeg:dash:schema:mpd:2011 DASH-MPD.xsd"},
        "Period": [{"AdaptationSet": [{"ContentProtection": [
            {"schemeIdUri": "urn:mpeg:dash:mp4protection:2011", "value": "cenc",
             "cenc": {"default_KID": "11111111-2222-3333-4444-555555555555"}},
            {"schemeIdUri": "urn:uuid:edef8ba9-79d6-4ace-a3c8-27dcd51d21ed",
             "cenc": {"pssh": "AAAA", "default_KID": ["k1", "k2"]},
             "lic": {"Laurl": {"licenseType": "EME-1.0", "ttl": 30, "$value": "https://example.com/license",
                               "xml": {"lang": "en"}, "two": {"flag": "1", "Extra": {}},
                               "Hint": "plain"}}}
        ]}]}]
    })");
    CHECK(c.notes.empty());
    const Xml x(c.xml);
    CHECK(x.mpd.attribute("xmlns:cenc").value() == "urn:mpeg:cenc:2013"s);
    CHECK_FALSE(x.mpd.attribute("xmlns:xml"));   // the xml prefix is never declared
    // XSI is a namespace of attributes: no list is needed.
    CHECK(x.mpd.attribute("xsi:schemaLocation").value() == "urn:mpeg:dash:schema:mpd:2011 DASH-MPD.xsd"s);
    const pugi::xml_node set = x.mpd.child("Period").child("AdaptationSet");
    const pugi::xml_node cp0 = set.child("ContentProtection");
    // A listed name with a primitive value on an element of the DASH namespace: a qualified attribute.
    CHECK(cp0.attribute("cenc:default_KID").value() == "11111111-2222-3333-4444-555555555555"s);
    CHECK_FALSE(cp0.first_child());
    const pugi::xml_node cp1 = cp0.next_sibling("ContentProtection");
    // A name that is not listed: a text-only child element. A listed name
    // with an array: child elements, since an array is always elements.
    CHECK(child_names(cp1) == "cenc:pssh cenc:default_KID cenc:default_KID lic:Laurl");
    CHECK(cp1.child("cenc:pssh").child_value() == "AAAA"s);
    CHECK_FALSE(cp1.attribute("cenc:default_KID"));
    // On an element of another namespace a listed name is its attribute,
    // written without a prefix; the text is "$value"; a further namespace's
    // content is under its own prefix key.
    const pugi::xml_node laurl = cp1.child("lic:Laurl");
    CHECK(laurl.attribute("licenseType").value() == "EME-1.0"s);
    CHECK(laurl.attribute("ttl").value() == "30"s);
    CHECK_FALSE(laurl.attribute("lic:licenseType"));
    CHECK(laurl.attribute("xml:lang").value() == "en"s);
    CHECK(laurl.child_value() == "https://example.com/license"s);
    CHECK(child_names(laurl) == "two:flag two:Extra lic:Hint");
    CHECK(laurl.child("two:flag").child_value() == "1"s);
    CHECK(laurl.child("lic:Hint").child_value() == "plain"s);
}

TEST_CASE("dashjson::to_xml: defaultNs declares the namespace on the element itself", "[dash_json]")
{
    const dashjson::Converted c = converted(R"({
        "$ns": {"urn:microsoft:playready": {"prefix": "pro", "defaultNs": true},
                "urn:example:w": {"prefix": "Widget", "defaultNs": true, "attributes": ["size"]},
                "urn:example:off": {"prefix": "off", "defaultNs": false}},
        "Period": [{"AdaptationSet": [{"ContentProtection": [
            {"schemeIdUri": "urn:uuid:9a04f079-9840-4286-ab92-e65be0885f95", "pro": {"$value": "base64"}},
            {"schemeIdUri": "urn:example", "pro": "short",
             "Widget": [{"size": "2", "Part": {"Leaf": "v"}}, {}]}
        ]}]}]
    })");
    const Xml x(c.xml);
    // No xmlns:pro on the root: the declaration is the element's own.
    CHECK_FALSE(x.mpd.attribute("xmlns:pro"));
    CHECK_FALSE(x.mpd.attribute("xmlns:Widget"));
    CHECK(x.mpd.attribute("xmlns:off").value() == "urn:example:off"s);   // false: an ordinary prefix
    CHECK(contains(c.xml, "<pro xmlns=\"urn:microsoft:playready\">base64</pro>"));
    CHECK(contains(c.xml, "<pro xmlns=\"urn:microsoft:playready\">short</pro>"));
    const pugi::xml_node cp1 = x.mpd.child("Period").child("AdaptationSet").child("ContentProtection").next_sibling();
    CHECK(child_names(cp1) == "pro Widget Widget");
    const pugi::xml_node w = cp1.child("Widget");
    CHECK(w.attribute("xmlns").value() == "urn:example:w"s);
    CHECK(w.attribute("size").value() == "2"s);
    // Its children are in the default namespace it declares: no prefix, no declaration of their own.
    CHECK(child_names(w) == "Part");
    CHECK_FALSE(w.child("Part").first_attribute());
    CHECK(w.child("Part").child("Leaf").child_value() == "v"s);
}

TEST_CASE("dashjson::to_xml: XLink attributes, and the two the schema fixes", "[dash_json]")
{
    // An href alone: xlink:type and xlink:show are added, with a note.
    const dashjson::Converted c = converted(R"({
        "$ns": {"http://www.w3.org/1999/xlink": "xlink"},
        "Period": [
            {"id": "a", "xlink": {"href": "https://example.com/p.json", "actuate": "onLoad"}},
            {"id": "b", "xlink": {"href": "urn:mpeg:dash:resolve-to-zero:2013", "type": "simple", "show": "embed"}},
            {"id": "c", "xlink": {"actuate": "onRequest"}},
            {"id": "d"}
        ]
    })");
    const Xml x(c.xml);
    CHECK(x.mpd.attribute("xmlns:xlink").value() == "http://www.w3.org/1999/xlink"s);
    std::vector<pugi::xml_node> p;
    for (const pugi::xml_node n : x.mpd.children("Period")) p.push_back(n);
    REQUIRE(p.size() == 4);
    // Every primitive under the XLink prefix is an attribute, without an "attributes" list.
    CHECK(p[0].attribute("xlink:href").value() == "https://example.com/p.json"s);
    CHECK(p[0].attribute("xlink:actuate").value() == "onLoad"s);
    CHECK(p[0].attribute("xlink:type").value() == "simple"s);
    CHECK(p[0].attribute("xlink:show").value() == "embed"s);
    CHECK_FALSE(p[0].first_child());
    // Given with their fixed values: written once, no note.
    CHECK(p[1].attribute("xlink:type").value() == "simple"s);
    CHECK(p[1].attribute("xlink:show").value() == "embed"s);
    CHECK(std::distance(p[1].attributes_begin(), p[1].attributes_end()) == 4);
    // Without an href nothing is added.
    CHECK_FALSE(p[2].attribute("xlink:type"));
    CHECK(p[2].attribute("xlink:actuate").value() == "onRequest"s);
    CHECK_FALSE(p[3].attribute("xlink:type"));
    INFO(note_list(c));
    REQUIRE(c.notes.size() == 1);
    CHECK(c.notes[0].path == "/Period/0/xlink");
    CHECK(c.notes[0].what == "xlink:type=\"simple\" and xlink:show=\"embed\" added: fixed in the MPD schema");

    // The group's key is the prefix "$ns" gives the XLink namespace, whatever it is.
    const Xml y(converted(R"({"$ns": {"http://www.w3.org/1999/xlink": "xl"},
                              "Period": [{"xl": {"href": "p.json", "show": "embed"}}]})").xml);
    const pugi::xml_node q = y.mpd.child("Period");
    CHECK(q.attribute("xl:href").value() == "p.json"s);
    CHECK(q.attribute("xl:type").value() == "simple"s);
    CHECK(q.attribute("xl:show").value() == "embed"s);

    // A value other than the fixed one is refused, where it is.
    dashjson::Converted r = refused(R"({"$ns": {"http://www.w3.org/1999/xlink": "xlink"},
                                        "Period": [{}, {"xlink": {"href": "p.json", "show": "new"}}]})");
    CHECK(r.where == "/Period/1/xlink/show");
    CHECK(r.why == "xlink:show is fixed to \"embed\"");
    r = refused(R"({"$ns": {"http://www.w3.org/1999/xlink": "xlink"}, "Period": [{"xlink": {"type": "extended"}}]})");
    CHECK(r.where == "/Period/0/xlink/type");
    // An "xlink" property without the XLink namespace in "$ns".
    r = refused(R"({"Period": [{"xlink": {"href": "p.json"}}]})");
    CHECK(r.where == "/Period/0/xlink");
    CHECK(contains(r.why, "without the XLink namespace declared"));
    CHECK(dashjson::error_text(r) == "/Period/0/xlink: " + r.why);
}

TEST_CASE("dashjson::to_xml: what is not a JSON MPD is refused, with the place and the reason", "[dash_json]")
{
    // Not JSON: the line and the column, from the reader.
    dashjson::Converted r = refused("{\n  \"type\": \"static\",\n  \"Period\": [}\n");
    CHECK(r.where == "line 3, column 14");
    CHECK(r.why.starts_with("not JSON: "));
    CHECK(dashjson::error_text(r).starts_with("line 3, column 14: not JSON: "));
    r = refused(kXmlMpd);
    CHECK(r.where == "line 1, column 1");
    r = refused("");
    CHECK(r.why.starts_with("not JSON: "));
    // A key given twice is not JSON to the reader: so is a namespace URI given two prefixes.
    r = refused(R"({"$ns": {"urn:a": "p1", "urn:a": "p2"}})");
    CHECK(r.why.starts_with("not JSON: "));

    // The root is one object.
    for (const std::string& text : { "[]"s, "\"MPD\""s, "12"s, "null"s, "true"s }) {
        r = refused(text);
        CHECK(r.where.empty());
        CHECK(contains(r.why, "a JSON MPD is one object"));
        CHECK(dashjson::error_text(r).starts_with("the root: "));
    }

    // null, anywhere.
    for (const auto& [text, where] : std::vector<std::pair<std::string, std::string>>{
             { R"({"type": null})", "/type" },
             { R"({"Period": [{"id": "a"}, null]})", "/Period/1" },
             { R"({"Period": [{"start": null}]})", "/Period/0/start" },
             { R"({"a": [1, null]})", "/a/1" },
             { R"({"$ns": {"urn:x": "x"}, "x": {"a": null}})", "/x/a" },
             { R"({"$ns": {"urn:x": "x"}, "x": {"A": {"b": null}}})", "/x/A/b" },
             { R"({"$ns": {"urn:x": "x"}, "x": {"A": [null]}})", "/x/A/0" },
             { R"({"$ns": {"urn:x": {"prefix": "x", "defaultNs": true}}, "x": null})", "/x" },
             { R"({"$value": null})", "/$value" } }) {
        r = refused(text);
        INFO(text);
        CHECK(r.where == where);
    }
    CHECK(refused(R"({"type": null})").why == "null has no counterpart in the mapping");

    // An array in an array.
    r = refused(R"({"Period": [[{"id": "a"}]]})");
    CHECK(r.where == "/Period/0");
    CHECK(r.why == "an array in an array has no counterpart in the mapping");
    CHECK(refused(R"({"$ns": {"urn:x": "x"}, "x": {"A": [[1]]}})").where == "/x/A/0");

    // "$value" is text.
    r = refused(R"({"BaseURL": [{"$value": {"a": 1}}]})");
    CHECK(r.where == "/BaseURL/0/$value");
    CHECK(contains(r.why, "the element's text"));
    CHECK(refused(R"({"BaseURL": [{"$value": [1, {}]}]})").where == "/BaseURL/0/$value");

    // Names that cannot be XML names, and xmlns, which would be a declaration.
    for (const auto& [text, where] : std::vector<std::pair<std::string, std::string>>{
             { R"({"two words": "x"})", "/two words" },
             { R"({"Period": [{"1st": "x"}]})", "/Period/0/1st" },
             { R"({"a:b": "x"})", "/a:b" },
             { R"({"": "x"})", "/" },
             { R"({"$other": "x"})", "/$other" },
             { R"({"a/b": {}})", "/a~1b" },                  // the path is a JSON Pointer
             { R"({"Period": [{"xmlns": "urn:x"}]})", "/Period/0/xmlns" },
             { R"({"$ns": {"urn:x": "x"}, "x": {"$value": "t"}})", "/x/$value" },
             { R"({"$ns": {"urn:x": "x"}, "x": {"A": {"b c": 1}}})", "/x/A/b c" } }) {
        r = refused(text);
        INFO(text);
        CHECK(r.where == where);
    }
    CHECK(contains(refused(R"({"two words": "x"})").why, "cannot be the name of an XML attribute or element"));
    CHECK(contains(refused(R"({"xmlns": "urn:x"})").why, "namespaces are declared in the root's \"$ns\""));

    // A character XML 1.0 cannot hold.
    r = refused(R"({"Period": [{"id": "a\u0001b"}]})");
    CHECK(r.where == "/Period/0/id");
    CHECK(contains(r.why, "XML 1.0 cannot hold"));
    CHECK(refused(R"({"T": [{"$value": "\u0000"}]})").where == "/T/0/$value");
    CHECK(refused(R"({"a": ["ok", "\uffff"]})").where == "/a/1");
    CHECK(converted(R"({"a": "\ufffd"})").ok);   // U+FFFD is a character
}

TEST_CASE("dashjson::to_xml: a \"$ns\" that is no registry, and the namespace patterns refused", "[dash_json]")
{
    const auto why = [](const std::string& text, const std::string& where) {
        const dashjson::Converted r = refused(text);
        INFO(text);
        CHECK(r.where == where);
        return r.why;
    };
    // Its form.
    CHECK(contains(why(R"({"$ns": ["urn:x"]})", "/$ns"), "an object of namespace URIs"));
    CHECK(contains(why(R"({"$ns": {"urn:x": 7}})", "/$ns/urn:x"), "a prefix, or an object with one"));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"attributes": ["a"]}}})", "/$ns/urn:x"), "without \"prefix\""));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"prefix": 1}}})", "/$ns/urn:x/prefix"), "\"prefix\" is a string"));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"prefix": "x", "attributes": "a"}}})", "/$ns/urn:x/attributes"),
                   "an array of local names"));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"prefix": "x", "attributes": ["a", 2]}}})", "/$ns/urn:x/attributes/1"),
                   "a local name is a string"));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"prefix": "x", "attributes": ["a b"]}}})", "/$ns/urn:x/attributes/0"),
                   "cannot be the name"));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"prefix": "x", "defaultNs": "yes"}}})", "/$ns/urn:x/defaultNs"),
                   "true or false"));
    CHECK(contains(why(R"({"$ns": {"": "x"}})", "/$ns/"), "an empty namespace URI"));
    // A URI with a slash: the path is a JSON Pointer.
    CHECK(contains(why(R"({"$ns": {"http://example.com/ns": ""}})", "/$ns/http:~1~1example.com~1ns"),
                   "cannot be a namespace prefix"));
    CHECK(contains(why(R"({"$ns": {"urn:x": "a b"}})", "/$ns/urn:x"), "cannot be a namespace prefix"));
    CHECK(contains(why(R"({"$ns": {"urn:x": "a:b"}})", "/$ns/urn:x"), "cannot be a namespace prefix"));

    // Prefix rebinding: one prefix, two namespaces, in either form.
    CHECK(why(R"({"$ns": {"urn:ns:A": "ext", "urn:ns:B": "ext"}})", "/$ns/urn:ns:B")
          == "the prefix ext is bound to two namespaces, urn:ns:A and urn:ns:B");
    CHECK(contains(why(R"({"$ns": {"urn:ns:A": "ext", "urn:ns:B": {"prefix": "ext", "defaultNs": true}}})", "/$ns/urn:ns:B"),
                   "bound to two namespaces"));
    // A prefix that is a reserved property name.
    CHECK(why(R"({"$ns": {"urn:x": "$value"}})", "/$ns/urn:x") == "the prefix $value is a reserved property name");
    CHECK(why(R"({"$ns": {"urn:x": {"prefix": "$ns"}}})", "/$ns/urn:x") == "the prefix $ns is a reserved property name");
    // Prefixes XML keeps for itself.
    CHECK(why(R"({"$ns": {"urn:x": "xmlns"}})", "/$ns/urn:x") == "xmlns cannot be a namespace prefix");
    CHECK(contains(why(R"({"$ns": {"urn:x": "xml"}})", "/$ns/urn:x"), "belong to each other alone"));
    CHECK(contains(why(R"({"$ns": {"http://www.w3.org/XML/1998/namespace": "x"}})",
                       "/$ns/http:~1~1www.w3.org~1XML~11998~1namespace"),
                   "belong to each other alone"));
    // The DASH namespace is not declared.
    CHECK(contains(why(R"({"$ns": {"urn:mpeg:dash:schema:mpd:2011": "dash"}})", "/$ns/urn:mpeg:dash:schema:mpd:2011"),
                   "the implicit default"));

    // A prefix that names a DASH property. Without a table of the schema it
    // shows where the value under the key is not an object of that
    // namespace's content: an attribute's value, or an array of elements.
    CHECK(contains(why(R"({"$ns": {"urn:x": "type"}, "type": "static"})", "/type"),
                   "a prefix must not be the name of a DASH property"));
    CHECK(contains(why(R"({"$ns": {"urn:x": "Period"}, "Period": [{"id": "p0"}]})", "/Period"),
                   "a prefix must not be the name of a DASH property"));
    CHECK(contains(why(R"({"$ns": {"urn:x": {"prefix": "id", "attributes": ["a"]}},
                           "Period": [{"id": "p0"}]})", "/Period/0/id"),
                   "not a string"));
    // With a table every such prefix is refused, the element's own type deciding.
    const ToyTable table;
    dashjson::Converted r = dashjson::to_xml(R"({"$ns": {"urn:x": "tail"}, "tail": {"a": 1}})", table);
    REQUIRE_FALSE(r.ok);
    CHECK(r.where == "/tail");
    CHECK(r.why == "the namespace prefix tail is also the name of a DASH property of this element");
    r = dashjson::to_xml(R"({"$ns": {"urn:x": "tail"}, "Period": [{"tail": {"a": 1}}]})", table);
    INFO(dashjson::error_text(r));
    CHECK(r.ok);   // not a property of a Period in that table
}

TEST_CASE("dashjson::to_xml: notes say what was dropped or chosen", "[dash_json]")
{
    const dashjson::Converted c = converted(R"({
        "$ns": {"urn:x": {"prefix": "x", "comment": "mine", "attributes": []}},
        "Period": [{"$ns": {"urn:y": "y"}, "id": "p0", "lower": {"a": 1}, "list": [{"b": 2}],
                    "x": {"E": {"$ns": {}, "F": "g"}}}],
        "Upper": 7
    })");
    INFO(note_list(c));
    REQUIRE(c.notes.size() == 6);
    // In the text's order, the registry first.
    CHECK(c.notes[0].path == "/$ns/urn:x/comment");
    CHECK(contains(c.notes[0].what, "not a member of a \"$ns\" entry"));
    CHECK(c.notes[1].path == "/Period/0/$ns");
    CHECK(c.notes[1].what == "a \"$ns\" below the root is ignored: the registry is the root's alone");
    CHECK(c.notes[2].path == "/Period/0/lower");
    CHECK(contains(c.notes[2].what, "taken as a child element, though its name has no upper-case initial"));
    CHECK(c.notes[3].path == "/Period/0/list");
    CHECK(c.notes[4].path == "/Period/0/x/E/$ns");
    CHECK(c.notes[5].path == "/Upper");
    CHECK(note_at(c, "/Period/0/id") == nullptr);
    const Xml x(c.xml);
    // The nested registry declared nothing, and is not content.
    CHECK_FALSE(x.mpd.attribute("xmlns:y"));
    const pugi::xml_node p = x.mpd.child("Period");
    CHECK(child_names(p) == "lower list x:E");
    CHECK(child_names(p.child("x:E")) == "x:F");
    CHECK(x.mpd.child("Upper").child_value() == "7"s);
}

TEST_CASE("dashjson::to_xml: a table of the schema plugs in as the Model", "[dash_json]")
{
    const ToyTable table;
    const dashjson::Converted c = dashjson::to_xml(R"({
        "$ns": {"urn:x": "x", "http://www.w3.org/1999/xlink": "xlink"},
        "tail": {"Odd": "element here"},
        "x": {"B": {}, "A": {}},
        "Odd": "attribute",
        "Period": [{"id": "p0", "xlink": {"href": "p.json"}}, {"id": "p1"}],
        "Other": {"xlink": {"href": "o.json"}}
    })", table);
    INFO(dashjson::error_text(c));
    REQUIRE(c.ok);
    const Xml x(c.xml);
    // The table's kinds: an attribute with an upper-case initial, an element with a lower-case one.
    CHECK(x.mpd.attribute("Odd").value() == "attribute"s);
    // The table's order: Period (10), the other namespaces (20), tail (30);
    // what it does not know (0) first; equal ones as the JSON text has them.
    CHECK(child_names(x.mpd) == "Other Period Period x:B x:A tail");
    // The type goes down with the element: under tail, Odd is no attribute.
    CHECK(x.mpd.child("tail").child("Odd").child_value() == "element here"s);
    // Only the fixed attributes the table gives the type.
    const pugi::xml_node p = x.mpd.child("Period");
    CHECK(p.attribute("xlink:type").value() == "simple"s);
    CHECK_FALSE(p.attribute("xlink:show"));
    CHECK(x.mpd.child("Other").attribute("xlink:show").value() == "embed"s);
    // Known to the table: no note for tail; one for each XLink addition, one for Odd under tail.
    INFO(note_list(c));
    CHECK(note_at(c, "/tail") == nullptr);
    REQUIRE(note_at(c, "/Period/0/xlink"));
    CHECK(note_at(c, "/Period/0/xlink")->what == "xlink:type=\"simple\" added: fixed in the MPD schema");
    CHECK(note_at(c, "/tail/Odd"));
    // An attribute of the table cannot hold an object.
    const dashjson::Converted r = dashjson::to_xml(R"({"Odd": {"a": 1}})", table);
    REQUIRE_FALSE(r.ok);
    CHECK(r.where == "/Odd");
    CHECK(contains(r.why, "is an attribute of this element"));
}
