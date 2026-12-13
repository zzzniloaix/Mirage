// An HLS playlist against a DASH MPD (src/CrossManifest.h), on manifests
// written here: one set of segments listed by both, the same with a hole in
// the playlist, two packagings of different lengths.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "CrossManifest.h"

#include <format>
#include <string>

using Catch::Approx;
using namespace xman;

namespace {

// `n` segments of 4 s named <stem>_<number>.m4s, numbers from 1, without those in `drop`.
std::string playlist(const std::string& stem, int n, std::initializer_list<int> drop = {})
{
    std::string t = "#EXTM3U\n#EXT-X-VERSION:7\n#EXT-X-TARGETDURATION:4\n#EXT-X-PLAYLIST-TYPE:VOD\n"
                    "#EXT-X-MAP:URI=\"" + stem + "_init.mp4\"\n";
    for (int i = 1; i <= n; ++i) {
        bool skip = false;
        for (const int d : drop) skip = skip || d == i;
        if (!skip) t += std::format("#EXTINF:4.000,\n{}_{}.m4s\n", stem, i);
    }
    return t + "#EXT-X-ENDLIST\n";
}

std::string mpd(int video_segments, int audio_segments, const std::string& vstem = "v", const std::string& astem = "a")
{
    return std::format(R"(<?xml version="1.0"?>
<MPD xmlns="urn:mpeg:dash:schema:mpd:2011" type="static" mediaPresentationDuration="PT{}S" minBufferTime="PT2S">
 <Period start="PT0S">
  <AdaptationSet contentType="video" mimeType="video/mp4" segmentAlignment="true">
   <Representation id="v1" bandwidth="2000000" codecs="avc1.64001f" width="1280" height="720">
    <SegmentTemplate timescale="1000" initialization="{}_init.mp4" media="{}_$Number$.m4s" startNumber="1">
     <SegmentTimeline><S t="0" d="4000" r="{}"/></SegmentTimeline>
    </SegmentTemplate>
   </Representation>
  </AdaptationSet>
  <AdaptationSet contentType="audio" mimeType="audio/mp4" lang="en" segmentAlignment="true">
   <Representation id="a1" bandwidth="128000" codecs="mp4a.40.2" audioSamplingRate="48000">
    <SegmentTemplate timescale="1000" initialization="{}_init.mp4" media="{}_$Number$.m4s" startNumber="1">
     <SegmentTimeline><S t="0" d="4000" r="{}"/></SegmentTimeline>
    </SegmentTemplate>
   </Representation>
  </AdaptationSet>
 </Period>
</MPD>
)", video_segments * 4, vstem, vstem, video_segments - 1, astem, astem, audio_segments - 1);
}

const std::string kBase = "http://example.test/p/";

std::vector<HlsIn> hls_side(const std::string& video, const std::string& audio)
{
    std::vector<HlsIn> in(2);
    in[0].label = "v0 720p";
    in[0].kind = Track::Video;
    in[0].height = 720;
    in[0].bandwidth = 2200000;
    in[0].tl = hls::parse_media_timeline(video, kBase + "v.m3u8");
    in[1].label = "audio aud/English";
    in[1].kind = Track::Audio;
    in[1].lang = "en";
    in[1].tl = hls::parse_media_timeline(audio, kBase + "a.m3u8");
    return in;
}

} // namespace

TEST_CASE("cross manifest — one set of segments, two manifests that agree", "[cross_manifest]")
{
    const auto in = hls_side(playlist("v", 10), playlist("a", 10));
    const Report r = compare(in, dash::parse_mpd(mpd(10, 10), kBase + "m.mpd"));
    REQUIRE(r.compared);
    REQUIRE(r.pairs.size() == 2);
    CHECK(r.pairs[0].shared == 10);
    CHECK(r.pairs[1].shared == 10);
    CHECK(r.errors == 0);
    CHECK(r.warnings == 0);
    REQUIRE(!r.findings.empty());
    CHECK(r.findings.front().sev == Severity::Ok);
}

TEST_CASE("cross manifest — the audio playlist lacks three segments the MPD lists", "[cross_manifest]")
{
    const auto in = hls_side(playlist("v", 10), playlist("a", 10, { 5, 6, 7 }));
    const Report r = compare(in, dash::parse_mpd(mpd(10, 10), kBase + "m.mpd"));
    REQUIRE(r.compared);
    REQUIRE(r.pairs.size() == 2);
    CHECK(r.pairs[0].worst == Severity::Ok);
    CHECK(r.pairs[1].worst == Severity::Error);
    CHECK(r.pairs[1].shared == 7);
    CHECK(r.pairs[1].only_dash == 3);
    CHECK(r.pairs[1].only_hls == 0);
    CHECK(r.errors == 2);   // 12 s shorter; the same segments 12 s apart from a_8.m4s on
    bool named = false;
    for (const auto& f : r.findings)
        if (f.sev == Severity::Error && f.title.find("a_8.m4s") != std::string::npos) {
            named = true;
            CHECK(f.time == Approx(16.0));
            CHECK(f.detail.find("3 segments") != std::string::npos);
            CHECK(f.detail.find("hole") != std::string::npos);
        }
    CHECK(named);
}

TEST_CASE("cross manifest — two packagings paired by kind, one shorter", "[cross_manifest]")
{
    // The playlists name other files than the MPD: nothing shared.
    const auto in = hls_side(playlist("hv", 10), playlist("ha", 9));
    const Report r = compare(in, dash::parse_mpd(mpd(10, 10), kBase + "m.mpd"));
    REQUIRE(r.compared);
    REQUIRE(r.pairs.size() == 2);
    CHECK(r.pairs[0].shared == 0);
    CHECK(r.pairs[0].how == "same picture height");
    CHECK(r.pairs[1].how == "same language");
    CHECK(r.pairs[0].worst == Severity::Ok);
    CHECK(r.pairs[1].worst == Severity::Warning);   // 4 s shorter, of a pair that shares no segment
    CHECK(r.errors == 0);
    CHECK(r.warnings == 1);
}

TEST_CASE("cross manifest — live is not compared", "[cross_manifest]")
{
    std::string live = playlist("v", 10);
    live.erase(live.find("#EXT-X-PLAYLIST-TYPE:VOD\n"), 25);
    live.erase(live.find("#EXT-X-ENDLIST\n"));
    const auto in = hls_side(live, playlist("a", 10));
    const Report r = compare(in, dash::parse_mpd(mpd(10, 10), kBase + "m.mpd"));
    CHECK(!r.compared);
    CHECK(r.errors == 0);
}
