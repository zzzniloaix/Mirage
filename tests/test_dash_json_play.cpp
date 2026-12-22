// A JSON MPD in the player's open path (docs/JSON_MPD.md, "The player"),
// without a window and without the network:
// - dashjson::for_playback (src/DashJsonPlay.h) on texts written here: the
//   BaseURLs made absolute, the schema's order, what is refused;
// - ffopen::manifest_input (src/FfOpen.h): which demuxer and which protocols;
// - and against a DASH presentation made here, by FFmpeg's dash muxer, and
//   served by the test's own server on 127.0.0.1: the MPD converted to JSON
//   by dashjson::to_json opens through Demuxer::open, ManifestParser and
//   ffopen::open_input as its XML form does, with the same streams, the same
//   duration and the same first packets.
// Every text and every media file is made by the test.

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "DashJson.h"
#include "DashJsonPlay.h"
#include "Demuxer.h"
#include "FfOpen.h"
#include "HttpFileServer.h"
#include "ManifestParser.h"
#include "TestEncode.h"
#include "TestTemp.h"

#include <pugixml.hpp>

#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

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

// ── Media ────────────────────────────────────────────────────────────────────

// A DASH presentation of two video Representations in one AdaptationSet,
// each in a directory of its own that its BaseURL names: "a/" 64x64 and
// "b/" 96x64, 2 s at 24 fps in segments of 0.5 s. FFmpeg's dash muxer
// writes each alone; the MPD of the first gets the second's Representation.
// False: no H.264 encoder.
bool make_presentation(const fs::path& dir)
{
    if (!avcodec_find_encoder_by_name("libx264")) return false;
    fs::create_directories(dir / "a");
    fs::create_directories(dir / "b");
    auto encode = [&](const char* sub, int width, const char* init, const char* media) {
        REQUIRE(testencode::encode(dir / sub / "one.mpd",
                                   { .format = "dash",
                                     .width = width,
                                     .codec_opts = { { "x264-params", "scenecut=0" }, { "b", "200k" } },
                                     .mux_opts = { { "seg_duration", "0.5" }, { "use_template", "1" },
                                                   { "use_timeline", "0" }, { "init_seg_name", init },
                                                   { "media_seg_name", media } } }));
        return testencode::slurp(dir / sub / "one.mpd");
    };
    std::string mpd = encode("a", 64, "init-a.m4s", "seg-a-$Number%05d$.m4s");
    const std::string second = encode("b", 96, "init-b.m4s", "seg-b-$Number%05d$.m4s");

    auto representation = [](const std::string& text) {
        const auto from = text.find("<Representation");
        const auto to   = text.find("</Representation>");
        REQUIRE(from != std::string::npos);
        REQUIRE(to != std::string::npos);
        return std::pair{ from, to + std::string_view("</Representation>").size() };
    };
    auto with_base = [](std::string rep, const char* base) {
        const auto open_end = rep.find('>');
        REQUIRE(open_end != std::string::npos);
        rep.insert(open_end + 1, std::format("<BaseURL>{}</BaseURL>", base));
        return rep;
    };
    const auto [b0, b1] = representation(second);
    std::string rep_b = with_base(second.substr(b0, b1 - b0), "b/");
    const auto id = rep_b.find("id=\"0\"");
    REQUIRE(id != std::string::npos);
    rep_b.replace(id, 6, "id=\"1\"");
    const auto [a0, a1] = representation(mpd);
    const std::string rep_a = with_base(mpd.substr(a0, a1 - a0), "a/");
    mpd.replace(a0, a1 - a0, rep_a + "\n" + rep_b);
    std::ofstream(dir / "manifest.mpd", std::ios::binary) << mpd;
    return true;
}

struct Stream {
    int type = 0, codec = 0, width = 0, height = 0, tb_num = 0, tb_den = 0;
    bool operator==(const Stream&) const = default;
};
struct Packet {
    int stream = 0, size = 0, flags = 0;
    std::int64_t pts = 0, dts = 0;
    bool operator==(const Packet&) const = default;
};
struct Opened {
    std::string         format;
    std::int64_t        duration = 0;
    std::vector<Stream> streams;
    std::vector<Packet> packets;
};

// What an opened context is, and its first `n` packets.
Opened describe(AVFormatContext* fc, int n)
{
    Opened o;
    o.format   = fc->iformat->name;
    o.duration = fc->duration;
    for (unsigned i = 0; i < fc->nb_streams; ++i) {
        const AVStream* s = fc->streams[i];
        o.streams.push_back({ static_cast<int>(s->codecpar->codec_type), static_cast<int>(s->codecpar->codec_id),
                              s->codecpar->width, s->codecpar->height, s->time_base.num, s->time_base.den });
    }
    AVPacket* pkt = av_packet_alloc();
    while (static_cast<int>(o.packets.size()) < n && av_read_frame(fc, pkt) >= 0) {
        o.packets.push_back({ pkt->stream_index, pkt->size, pkt->flags, pkt->pts, pkt->dts });
        av_packet_unref(pkt);
    }
    av_packet_free(&pkt);
    return o;
}

// As MediaSession::open_media asks: what to open in place of an input FFmpeg
// did not recognise.
Demuxer::Unrecognised json_mpd_of(ManifestParser& mp, const std::string& url, int* asked = nullptr)
{
    return [&mp, url, asked]() -> std::string {
        if (asked) ++*asked;
        return mp.parse_json_mpd(url) ? mp.mpd_xml() : std::string();
    };
}

std::string to_json_text(const fs::path& xml_mpd)
{
    const dashjson::ConvertedJson j = dashjson::to_json(testencode::slurp(xml_mpd));
    INFO(dashjson::error_text(j));
    REQUIRE(j.ok);
    return j.json;
}

constexpr int kPackets = 24;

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
    CHECK(ffopen::is_mpd_text(p.xml));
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

// ── manifest_input ───────────────────────────────────────────────────────────

TEST_CASE("manifest_input: an HLS playlist as before, an XML MPD with the dash demuxer and its origin's protocols",
          "[dash_json_play]")
{
    const std::string playlist = "#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1\nhttps://h.example/v.m3u8\n";
    const ffopen::ManifestInput hls = ffopen::manifest_input(playlist, "https://h.example/master.m3u8");
    CHECK(std::string_view(hls.format) == "hls");
    CHECK(hls.url == ffopen::hls_data_url(playlist));
    CHECK(hls.protocol_whitelist.empty());

    const std::string xml = "\xEF\xBB\xBF\n <?xml version=\"1.0\"?><MPD/>";
    CHECK(ffopen::is_mpd_text(xml));
    CHECK_FALSE(ffopen::is_mpd_text(playlist));
    CHECK_FALSE(ffopen::is_mpd_text(""));
    const ffopen::ManifestInput net = ffopen::manifest_input(xml, "https://h.example/m.json");
    CHECK(std::string_view(net.format) == "dash");
    CHECK(net.url.starts_with("data:application/dash+xml;base64,"));
    // The network's protocols and not "file"; a local path's the other way.
    CHECK(net.protocol_whitelist == "http,https,tls,rtp,tcp,udp,crypto,httpproxy,data");
    const ffopen::ManifestInput local = ffopen::manifest_input(xml, "/data/m.json");
    CHECK(std::string_view(local.format) == "dash");
    CHECK(local.protocol_whitelist == "file,crypto,data");
}

// ── Against a presentation served on 127.0.0.1 ───────────────────────────────

TEST_CASE("A JSON MPD opens as its XML form does: streams, duration, first packets", "[dash_json_play][open]")
{
    const fs::path dir = testtemp::path("dash_json_play");
    if (!make_presentation(dir)) SKIP("no H.264 encoder (libx264)");
    const std::string json = to_json_text(dir / "manifest.mpd");
    REQUIRE(dashjson::looks_like_json(json));
    std::ofstream(dir / "manifest.json", std::ios::binary) << json;   // a name that says nothing
    std::ofstream(dir / "json.mpd", std::ios::binary) << json;        // a name FFmpeg and the player read as DASH
    HttpFileServer server(dir);
    REQUIRE(server.ok());

    // The XML form, as FFmpeg's DASH demuxer opens it from its address.
    Opened xml;
    {
        Demuxer d;
        int asked = 0;
        REQUIRE(d.open(server.url("manifest.mpd"), {}, [&] { ++asked; return std::string(); }));
        CHECK(asked == 0);                      // an input FFmpeg opens is never asked about
        CHECK_FALSE(d.opened_given_text());
        xml = describe(d.fmt_ctx(), kPackets);
    }
    REQUIRE(xml.format == "dash");
    REQUIRE(xml.streams.size() == 2);
    CHECK(xml.streams[0].width == 64);
    CHECK(xml.streams[1].width == 96);
    CHECK(xml.duration == 2 * AV_TIME_BASE);
    REQUIRE(xml.packets.size() == kPackets);

    SECTION("FFmpeg does not open the JSON form itself") {
        Demuxer d;
        CHECK_FALSE(d.open(server.url("manifest.json")));
        Demuxer e;
        CHECK_FALSE(e.open(server.url("json.mpd")));
    }

    SECTION("by a name that says nothing") {
        const std::string url = server.url("manifest.json");
        ManifestParser mp;
        Demuxer d;
        int asked = 0;
        REQUIRE(d.open(url, {}, json_mpd_of(mp, url, &asked)));
        CHECK(asked == 1);
        CHECK(d.opened_given_text());
        CHECK_FALSE(d.opened_master_copy());
        CHECK(mp.json_mpd());
        CHECK(mp.json_mpd_error().empty());
        CHECK(mp.text() == json);               // as fetched
        CHECK(mp.final_url() == url);
        // Each Representation's BaseURL against the MPD's own directory.
        CHECK(bases(mp.mpd_xml(), "MPD") == std::vector<std::string>{ server.url("") });
        CHECK(bases(mp.mpd_xml(), "MPD/Period/AdaptationSet/Representation") ==
              std::vector<std::string>{ server.url("a/") });
        const Opened got = describe(d.fmt_ctx(), kPackets);
        CHECK(got.format == "dash");
        CHECK(got.duration == xml.duration);
        CHECK(got.streams == xml.streams);
        CHECK(got.packets == xml.packets);
        CHECK(d.video_stream_index() == 1);     // the larger picture, as for the XML form
        // FFmpeg's own request, the player's, and no third.
        CHECK(server.requests("manifest.json") == 2);
    }

    SECTION("by a name that reads as DASH: ManifestParser::parse converts it") {
        const std::string url = server.url("json.mpd");
        ManifestParser from_xml, mp;
        REQUIRE(from_xml.parse(server.url("manifest.mpd")));
        CHECK_FALSE(from_xml.json_mpd());
        CHECK(from_xml.mpd_xml().empty());
        REQUIRE(mp.parse(url));
        CHECK(mp.json_mpd());
        CHECK(mp.text() == json);
        REQUIRE(mp.variants().size() == from_xml.variants().size());
        REQUIRE(mp.variants().size() == 2);
        for (std::size_t i = 0; i < 2; ++i) {
            CHECK(mp.variants()[i].bandwidth == from_xml.variants()[i].bandwidth);
            CHECK(mp.variants()[i].width == from_xml.variants()[i].width);
            CHECK(mp.variants()[i].height == from_xml.variants()[i].height);
            CHECK(mp.variants()[i].codecs == from_xml.variants()[i].codecs);
            CHECK(mp.variants()[i].url == from_xml.variants()[i].url);
        }
        Demuxer d;
        REQUIRE(d.open(url, {}, [&] { return mp.mpd_xml(); }));
        CHECK(d.opened_given_text());
        const Opened got = describe(d.fmt_ctx(), kPackets);
        CHECK(got.duration == xml.duration);
        CHECK(got.streams == xml.streams);
        CHECK(got.packets == xml.packets);
    }

    SECTION("whoever opens the media again: ffopen::open_input with the converted text") {
        const std::string url = server.url("manifest.json");
        ManifestParser mp;
        REQUIRE(mp.parse_json_mpd(url));
        std::stop_source stop;
        const std::stop_token token = stop.get_token();
        AVFormatContext* fc = nullptr;
        REQUIRE(ffopen::open_input(&fc, url, token, NetInitiator::Thumbnails, mp.mpd_xml()) == 0);
        REQUIRE(fc);
        REQUIRE(avformat_find_stream_info(fc, nullptr) >= 0);
        const Opened got = describe(fc, kPackets);
        avformat_close_input(&fc);
        CHECK(got.format == "dash");
        CHECK(got.duration == xml.duration);
        CHECK(got.streams == xml.streams);
        // Without the text the same call fails, as the JSON form does in FFmpeg.
        CHECK(ffopen::open_input(&fc, url, token, NetInitiator::Thumbnails) < 0);
        CHECK(fc == nullptr);
    }

    SECTION("from a local path") {
        ManifestParser mp;
        Demuxer d;
        const std::string path = (dir / "manifest.json").string();
        REQUIRE(d.open(path, {}, json_mpd_of(mp, path)));
        CHECK(d.opened_given_text());
        CHECK(bases(mp.mpd_xml(), "MPD") == std::vector<std::string>{ "file:" + dir.string() + "/" });
        const Opened got = describe(d.fmt_ctx(), kPackets);
        CHECK(got.duration == xml.duration);
        CHECK(got.streams == xml.streams);
        CHECK(got.packets == xml.packets);
    }
}

TEST_CASE("A JSON MPD that is not played, and inputs that are no JSON MPD", "[dash_json_play][open]")
{
    const fs::path dir = testtemp::path("dash_json_refused");
    if (!make_presentation(dir)) SKIP("no H.264 encoder (libx264)");
    const std::string xml_mpd = testencode::slurp(dir / "manifest.mpd");
    HttpFileServer server(dir);
    REQUIRE(server.ok());
    auto write_json = [&](const char* name, std::string mpd) {
        const dashjson::ConvertedJson j = dashjson::to_json(mpd);
        INFO(dashjson::error_text(j));
        REQUIRE(j.ok);
        std::ofstream(dir / name, std::ios::binary) << j.json;
    };
    auto replaced = [&](std::string_view what, std::string_view with) {
        std::string s = xml_mpd;
        const auto at = s.find(what);
        REQUIRE(at != std::string::npos);
        s.replace(at, what.size(), with);
        return s;
    };

    SECTION("a dynamic JSON MPD is refused, with the reason") {
        write_json("live.json", replaced("type=\"static\"", "type=\"dynamic\""));
        const std::string url = server.url("live.json");
        ManifestParser mp;
        Demuxer d;
        CHECK_FALSE(d.open(url, {}, json_mpd_of(mp, url)));
        CHECK_FALSE(d.opened_given_text());
        CHECK(mp.json_mpd());
        CHECK(mp.mpd_xml().empty());
        CHECK_THAT(mp.json_mpd_error(), ContainsSubstring("dynamic"));
    }

    SECTION("a JSON MPD from the network cannot name local files") {
        // The same presentation, its MPD's BaseURL a file: address of the
        // directory the server serves: readable, and not allowed.
        write_json("local.json", replaced("<Period", std::format("<BaseURL>file:{}/</BaseURL>\n<Period", dir.string())));
        const std::string url = server.url("local.json");
        ManifestParser mp;
        Demuxer d;
        CHECK_FALSE(d.open(url, {}, json_mpd_of(mp, url)));
        CHECK(mp.json_mpd());
        CHECK(bases(mp.mpd_xml(), "MPD") == std::vector<std::string>{ "file:" + dir.string() + "/" });
        // The same text read from a local path is played.
        ManifestParser local;
        Demuxer e;
        const std::string path = (dir / "local.json").string();
        CHECK(e.open(path, {}, json_mpd_of(local, path)));
    }

    SECTION("text that is not JSON: read at its beginning, said nothing of, and the open fails as before") {
        // (Under a name FFmpeg takes by its extension, ".txt" or ".dat", it
        // would be opened as that format and never asked about.)
        std::ofstream(dir / "notes.json", std::ios::binary) << "  not a manifest\n" << std::string(200000, 'x');
        const std::string url = server.url("notes.json");
        ManifestParser mp;
        Demuxer d;
        int asked = 0;
        CHECK_FALSE(d.open(url, {}, json_mpd_of(mp, url, &asked)));
        CHECK(asked == 1);
        CHECK_FALSE(mp.json_mpd());
        CHECK(mp.text().empty());
        CHECK(mp.json_mpd_error().empty());
    }

    SECTION("a media file: never asked about") {
        if (!testencode::encode(dir / "clip.mp4", { .format = "mp4" })) SKIP("no H.264 encoder (libx264)");
        ManifestParser mp;
        Demuxer d;
        int asked = 0;
        const std::string url = server.url("clip.mp4");
        REQUIRE(d.open(url, {}, json_mpd_of(mp, url, &asked)));
        CHECK(asked == 0);
        CHECK_FALSE(d.opened_given_text());
        CHECK(server.requests("clip.mp4") >= 1);
    }
}

TEST_CASE("A JSON MPD of more than a mebibyte opens through the data: URL", "[dash_json_play][open]")
{
    const fs::path dir = testtemp::path("dash_json_large");
    if (!make_presentation(dir)) SKIP("no H.264 encoder (libx264)");
    // The presentation with an EventStream of 30000 Events, which FFmpeg
    // passes over and the conversion carries.
    std::string mpd = testencode::slurp(dir / "manifest.mpd");
    std::string events = "<EventStream schemeIdUri=\"urn:example:test:2026\" timescale=\"1000\">\n";
    for (int i = 0; i < 30000; ++i)
        events += std::format("<Event presentationTime=\"{}\" duration=\"1\" id=\"{}\">event {}</Event>\n", i, i, i);
    events += "</EventStream>\n";
    const auto at = mpd.find("<AdaptationSet");
    REQUIRE(at != std::string::npos);
    mpd.insert(at, events);
    const dashjson::ConvertedJson j = dashjson::to_json(mpd);
    INFO(dashjson::error_text(j));
    REQUIRE(j.ok);
    std::ofstream(dir / "large.json", std::ios::binary) << j.json;
    HttpFileServer server(dir);
    REQUIRE(server.ok());

    const std::string url = server.url("large.json");
    ManifestParser mp;
    Demuxer d;
    REQUIRE(d.open(url, {}, json_mpd_of(mp, url)));
    CHECK(mp.text().size() > 1024 * 1024);
    CHECK(mp.mpd_xml().size() > 1024 * 1024);
    CHECK(mp.tags().size() == 30000);
    const Opened got = describe(d.fmt_ctx(), kPackets);
    CHECK(got.streams.size() == 2);
    CHECK(got.duration == 2 * AV_TIME_BASE);
    CHECK(got.packets.size() == kPackets);
}
