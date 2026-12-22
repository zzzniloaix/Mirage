// A JSON MPD as the player hands it to FFmpeg (src/DashJsonPlay.h;
// docs/JSON_MPD.md, "The player"): dashjson::for_playback on texts written
// here: the BaseURLs made absolute, the schema's order, what is refused.

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "DashJsonPlay.h"

#include <pugixml.hpp>

#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using Catch::Matchers::ContainsSubstring;

namespace {

// ── Texts ────────────────────────────────────────────────────────────────────

// The text of the first element named `name` under each of `path`'s steps,
// "MPD/Period/AdaptationSet/Representation" → that Representation's BaseURL.
std::vector<std::string> bases(const std::string& xml, std::string_view path)
{
    pugi::xml_document doc;
    REQUIRE(doc.load_buffer(xml.data(), xml.size()));
    pugi::xml_node n = doc;
    while (!path.empty()) {
        const auto slash = path.find('/');
        const std::string step(path.substr(0, slash));
        n = n.child(step.c_str());
        path = slash == std::string_view::npos ? std::string_view() : path.substr(slash + 1);
    }
    std::vector<std::string> out;
    for (pugi::xml_node b : n.children("BaseURL")) out.emplace_back(b.child_value());
    return out;
}

std::vector<std::string> child_names(const std::string& xml, std::string_view path)
{
    pugi::xml_document doc;
    REQUIRE(doc.load_buffer(xml.data(), xml.size()));
    pugi::xml_node n = doc;
    while (!path.empty()) {
        const auto slash = path.find('/');
        const std::string step(path.substr(0, slash));
        n = n.child(step.c_str());
        path = slash == std::string_view::npos ? std::string_view() : path.substr(slash + 1);
    }
    std::vector<std::string> out;
    for (pugi::xml_node c : n.children()) out.emplace_back(c.name());
    return out;
}

const char* const kStaticHead =
    R"("profiles": "urn:mpeg:dash:profile:isoff-live:2011", "type": "static", )"
    R"("mediaPresentationDuration": "PT4S", "minBufferTime": "PT1S")";

std::string one_representation(std::string_view rep_extra = "")
{
    return std::format(
        R"({{"id": "v", "bandwidth": 1000{}, "SegmentTemplate": {{"media": "s$Number$.m4s", "initialization": "i.m4s", "duration": 2}}}})",
        rep_extra);
}

} // namespace

// ── for_playback: texts ──────────────────────────────────────────────────────

TEST_CASE("for_playback: an MPD without a BaseURL gets one that names its own directory", "[dash_json_play]")
{
    const std::string json = std::format(
        R"({{{}, "ProgramInformation": [{{}}], "Period": [{{"AdaptationSet": [{{"Representation": [{}]}}]}}]}})",
        kStaticHead, one_representation());
    const dashjson::Playable p = dashjson::for_playback(json, "https://media.example/vod/title/manifest.json?token=1#t=2");
    INFO(p.error);
    REQUIRE(p.ok);
    CHECK(p.base_inserted);
    CHECK(p.bases_resolved == 0);
    CHECK_FALSE(p.dynamic);
    CHECK(bases(p.xml, "MPD") == std::vector<std::string>{ "https://media.example/vod/title/" });
    // In the schema's place: after ProgramInformation, before the Period.
    CHECK(child_names(p.xml, "MPD") == std::vector<std::string>{ "ProgramInformation", "BaseURL", "Period" });
}

TEST_CASE("for_playback: BaseURLs are made absolute level by level", "[dash_json_play]")
{
    const std::string json = std::format(
        R"({{{}, "BaseURL": [{{"$value": "media/"}}, {{"$value": "https://cdn2.example/alt/"}}],)"
        R"( "Period": [{{"BaseURL": [{{"$value": "p1/"}}],)"
        R"( "AdaptationSet": [{{"BaseURL": [{{"$value": "../shared/"}}],)"
        R"( "Representation": [{}, {}, {}, {}]}}]}}]}})",
        kStaticHead, one_representation(R"(, "BaseURL": [{"$value": "v1/"}])"),
        one_representation(R"(, "BaseURL": [{"$value": "/root/v2/"}])"),
        one_representation(R"(, "BaseURL": [{"$value": "//other.example/v3/"}])"),
        one_representation(R"(, "BaseURL": [{"$value": "http://abs.example/v4/"}])"));
    const dashjson::Playable p = dashjson::for_playback(json, "https://media.example/vod/manifest.json");
    INFO(p.error);
    REQUIRE(p.ok);
    CHECK_FALSE(p.base_inserted);
    // The MPD's against its own address; the second, already absolute, as it was.
    CHECK(bases(p.xml, "MPD") ==
          std::vector<std::string>{ "https://media.example/vod/media/", "https://cdn2.example/alt/" });
    // Each level against the first BaseURL of the level above.
    CHECK(bases(p.xml, "MPD/Period") == std::vector<std::string>{ "https://media.example/vod/media/p1/" });
    CHECK(bases(p.xml, "MPD/Period/AdaptationSet") ==
          std::vector<std::string>{ "https://media.example/vod/media/shared/" });
    pugi::xml_document doc;
    REQUIRE(doc.load_buffer(p.xml.data(), p.xml.size()));
    std::vector<std::string> reps;
    for (pugi::xml_node r : doc.child("MPD").child("Period").child("AdaptationSet").children("Representation"))
        reps.emplace_back(r.child("BaseURL").child_value());
    CHECK(reps == std::vector<std::string>{ "https://media.example/vod/media/shared/v1/",
                                            "https://media.example/root/v2/", "https://other.example/v3/",
                                            "http://abs.example/v4/" });
    CHECK(p.bases_resolved == 6);   // all but the two that were absolute
}

TEST_CASE("for_playback: a local path gives file: addresses, taken as the file system has them", "[dash_json_play]")
{
    const std::string json = std::format(
        R"({{{}, "Period": [{{"BaseURL": [{{"$value": "../media/"}}],)"
        R"( "AdaptationSet": [{{"Representation": [{}, {}]}}]}}]}})",
        kStaticHead, one_representation(R"(, "BaseURL": [{"$value": "v1/"}])"),
        one_representation(R"(, "BaseURL": [{"$value": "/abs/v2/"}])"));
    // '?' and '#' are characters of a path, not a query and a fragment.
    const dashjson::Playable p = dashjson::for_playback(json, "/data/what?/take#2/manifest.json");
    INFO(p.error);
    REQUIRE(p.ok);
    CHECK(dashjson::playback_base("/data/what?/take#2/manifest.json") == "file:/data/what?/take#2/manifest.json");
    CHECK(bases(p.xml, "MPD") == std::vector<std::string>{ "file:/data/what?/take#2/" });
    // "dir/../media" stays: the directory may be a symbolic link.
    CHECK(bases(p.xml, "MPD/Period") == std::vector<std::string>{ "file:/data/what?/take#2/../media/" });
    pugi::xml_document doc;
    REQUIRE(doc.load_buffer(p.xml.data(), p.xml.size()));
    std::vector<std::string> reps;
    for (pugi::xml_node r : doc.child("MPD").child("Period").child("AdaptationSet").children("Representation"))
        reps.emplace_back(r.child("BaseURL").child_value());
    CHECK(reps == std::vector<std::string>{ "file:/data/what?/take#2/../media/v1/", "file:/abs/v2/" });

    // A relative path is made absolute against the working directory.
    const std::string rel = dashjson::playback_base("some/manifest.json");
    CHECK(rel == "file:" + (fs::current_path() / "some/manifest.json").lexically_normal().string());
    CHECK(dashjson::playback_base("file:///x/manifest.json") == "file:///x/manifest.json");
}

TEST_CASE("for_playback: child elements come out in the MPD schema's order", "[dash_json_play]")
{
    // FFmpeg's demuxer reads a Period's and an AdaptationSet's child elements
    // in the order they stand: a BaseURL or a SegmentTemplate after the
    // elements it applies to would not be applied. The JSON text has them last.
    const std::string json = std::format(
        R"({{"Period": [{{"AdaptationSet": [{{"Representation": [{{"id": "v", "bandwidth": 1000}}],)"
        R"( "SegmentTemplate": {{"media": "s$Number$.m4s", "initialization": "i.m4s", "duration": 2}},)"
        R"( "BaseURL": [{{"$value": "set/"}}]}}], "BaseURL": [{{"$value": "period/"}}]}}],)"
        R"( "BaseURL": [{{"$value": "top/"}}], {}}})",
        kStaticHead);
    const dashjson::Playable p = dashjson::for_playback(json, "http://h.example/m.json");
    INFO(p.error);
    REQUIRE(p.ok);
    CHECK(child_names(p.xml, "MPD") == std::vector<std::string>{ "BaseURL", "Period" });
    CHECK(child_names(p.xml, "MPD/Period") == std::vector<std::string>{ "BaseURL", "AdaptationSet" });
    CHECK(child_names(p.xml, "MPD/Period/AdaptationSet") ==
          std::vector<std::string>{ "BaseURL", "SegmentTemplate", "Representation" });
    CHECK(bases(p.xml, "MPD/Period/AdaptationSet") == std::vector<std::string>{ "http://h.example/top/period/set/" });
}

TEST_CASE("for_playback: what is refused", "[dash_json_play]")
{
    const std::string period = std::format(R"("Period": [{{"AdaptationSet": [{{"Representation": [{}]}}]}}])",
                                           one_representation());
    SECTION("a dynamic MPD") {
        for (const char* type : { "dynamic", "Dynamic", " dynamic " }) {
            const std::string json = std::format(
                R"({{"profiles": "urn:mpeg:dash:profile:isoff-live:2011", "type": "{}", "minBufferTime": "PT1S",)"
                R"( "availabilityStartTime": "2026-01-01T00:00:00Z", "minimumUpdatePeriod": "PT2S", {}}})",
                type, period);
            const dashjson::Playable p = dashjson::for_playback(json, "http://h.example/live.json");
            CHECK_FALSE(p.ok);
            CHECK(p.dynamic);
            CHECK(p.xml.empty());
            CHECK_THAT(p.error, ContainsSubstring("dynamic"));
            CHECK_THAT(p.error, ContainsSubstring("only a static one is played"));
        }
    }
    SECTION("an MPD without a Period: any other JSON object") {
        const dashjson::Playable p = dashjson::for_playback(R"({"captions": [{"content": "x"}]})", "http://h.example/c.json");
        CHECK_FALSE(p.ok);
        CHECK_FALSE(p.dynamic);
        CHECK_THAT(p.error, ContainsSubstring("no Period"));
    }
    SECTION("text that is not JSON") {
        const dashjson::Playable p = dashjson::for_playback("{\n  \"type\": \"static\",\n", "http://h.example/c.json");
        CHECK_FALSE(p.ok);
        CHECK_THAT(p.error, ContainsSubstring("does not convert"));
        CHECK_THAT(p.error, ContainsSubstring("line 3"));
    }
    SECTION("what the conversion refuses") {
        const std::string json = std::format(R"({{{}, "Period": [{{"start": null}}]}})", kStaticHead);
        const dashjson::Playable p = dashjson::for_playback(json, "http://h.example/c.json");
        CHECK_FALSE(p.ok);
        CHECK_THAT(p.error, ContainsSubstring("/Period/0/start"));
    }
    SECTION("a static MPD is not refused for the word in another place") {
        const std::string json = std::format(R"({{{}, "id": "dynamic", {}}})", kStaticHead, period);
        const dashjson::Playable p = dashjson::for_playback(json, "http://h.example/c.json");
        INFO(p.error);
        CHECK(p.ok);
    }
}
