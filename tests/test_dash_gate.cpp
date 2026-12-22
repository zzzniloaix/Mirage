#include <catch2/catch_test_macros.hpp>

#include "DashGate.h"
#include "TestTemp.h"

#include <atomic>
#include <chrono>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

extern "C" {
#include <libavformat/avformat.h>
}

// ── may_be_mpd() ──────────────────────────────────────────────────────────────

TEST_CASE("dashgate::may_be_mpd — what can reach the dash demuxer", "[dash_gate]")
{
    // An MPD by its name, and names that say nothing.
    CHECK(dashgate::may_be_mpd("https://cdn.example.com/v/stream.mpd", nullptr));
    CHECK(dashgate::may_be_mpd("https://cdn.example.com/v/STREAM.MPD?token=a.mp4", nullptr));
    CHECK(dashgate::may_be_mpd("https://cdn.example.com/v/manifest(format=mpd-time-csf)", nullptr));
    CHECK(dashgate::may_be_mpd("https://cdn.example.com/v/manifest", nullptr));
    CHECK(dashgate::may_be_mpd("https://cdn.example.com/v/stream.xml", nullptr));
    CHECK(dashgate::may_be_mpd("/tmp/a.b/stream", nullptr));
    CHECK(dashgate::may_be_mpd("stream.", nullptr));
    CHECK(dashgate::may_be_mpd("stream.averylongextension", nullptr));

    // Another format by its name.
    CHECK_FALSE(dashgate::may_be_mpd("https://cdn.example.com/v/index.m3u8", nullptr));
    CHECK_FALSE(dashgate::may_be_mpd("https://cdn.example.com/v/index.M3U8?x=1#t=3", nullptr));
    CHECK_FALSE(dashgate::may_be_mpd("/movies/film.mp4", nullptr));
    CHECK_FALSE(dashgate::may_be_mpd("/movies/film.mkv", nullptr));
    CHECK_FALSE(dashgate::may_be_mpd("/subs/film.vtt", nullptr));
    CHECK_FALSE(dashgate::may_be_mpd("data:application/vnd.apple.mpegurl;base64,I0VYVE0zVQo=", nullptr));
    CHECK_FALSE(dashgate::may_be_mpd(nullptr, nullptr));

    // A forced format decides, whatever the name.
    if (const AVInputFormat* hls = av_find_input_format("hls"))
        CHECK_FALSE(dashgate::may_be_mpd("https://cdn.example.com/v/stream.mpd", hls));
    if (const AVInputFormat* dash = av_find_input_format("dash"))
        CHECK(dashgate::may_be_mpd("https://cdn.example.com/v/index.m3u8", dash));
}

// ── The lock ──────────────────────────────────────────────────────────────────

namespace {

// A static MPD the dash demuxer parses and then fails on: its one
// Representation's file does not exist. The parse, and the
// xmlCleanupParser() after it, have run by then.
std::string write_mpd(const char* name)
{
    const std::string path = (testtemp::dir() / name).string();
    std::ofstream(path) << R"(<?xml version="1.0" encoding="UTF-8"?>
<MPD xmlns="urn:mpeg:dash:schema:mpd:2011" type="static" mediaPresentationDuration="PT4S"
     minBufferTime="PT2S" profiles="urn:mpeg:dash:profile:isoff-on-demand:2011">
  <Period>
    <AdaptationSet mimeType="video/mp4" codecs="avc1.64001e">
      <Representation id="v" bandwidth="100000" width="320" height="180">
        <BaseURL>missing.mp4</BaseURL>
        <SegmentBase indexRange="0-100"/>
      </Representation>
    </AdaptationSet>
  </Period>
</MPD>
)";
    return path;
}

int interrupt_when_set(void* opaque)
{
    return static_cast<std::atomic<bool>*>(opaque)->load() ? 1 : 0;
}

} // namespace

TEST_CASE("dashgate::open_input — one MPD opened from eight threads at once", "[dash_gate]")
{
    if (!av_find_input_format("dash")) SKIP("this FFmpeg has no dash demuxer");
    // Without the lock this ends the process: the demuxer calls
    // xmlCleanupParser() after each parse, and two of those at once free
    // libxml2's state twice (DECISIONS.md D-142).
    const std::string path = write_mpd("gate_race.mpd");
    const int old_level = av_log_get_level();
    av_log_set_level(AV_LOG_QUIET);   // each open fails on the missing file, and says so
    std::atomic<int> opens{ 0 };
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 100; ++i) {
                AVFormatContext* ctx = nullptr;
                if (dashgate::open_input(&ctx, path.c_str(), nullptr, nullptr) >= 0) avformat_close_input(&ctx);
                opens.fetch_add(1);
            }
        });
    for (auto& t : threads) t.join();
    av_log_set_level(old_level);
    CHECK(opens.load() == 800);
    CHECK(dashgate::waiting() == 0);
}

TEST_CASE("dashgate::open_input — a wait for the lock given up by the interrupt callback", "[dash_gate]")
{
    const std::string path = write_mpd("gate_wait.mpd");
    std::atomic<bool> stop{ false };
    int ret = 0;
    AVFormatContext* ctx = avformat_alloc_context();
    REQUIRE(ctx);
    ctx->interrupt_callback.callback = interrupt_when_set;
    ctx->interrupt_callback.opaque   = &stop;
    {
        dashgate::Turn mine;
        REQUIRE(mine.held());
        std::thread opener([&] { ret = dashgate::open_input(&ctx, path.c_str(), nullptr, nullptr); });
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (dashgate::waiting() == 0 && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(dashgate::waiting() == 1);
        stop.store(true);
        opener.join();
    }
    CHECK(ret == AVERROR_EXIT);
    CHECK(ctx == nullptr);   // freed, as a failed avformat_open_input() frees it
    CHECK(dashgate::waiting() == 0);
}

TEST_CASE("dashgate — an input that cannot be an MPD does not wait for the lock", "[dash_gate]")
{
    dashgate::Turn mine;
    REQUIRE(mine.held());
    AVFormatContext* ctx = nullptr;
    // No such file: the open fails at once, without the lock this thread holds.
    const std::string path = (testtemp::dir() / "no_such_file.mp4").string();
    const int old_level = av_log_get_level();
    av_log_set_level(AV_LOG_QUIET);
    CHECK(dashgate::open_input(&ctx, path.c_str(), nullptr, nullptr) < 0);
    av_log_set_level(old_level);
    CHECK(ctx == nullptr);
    CHECK_FALSE(dashgate::is_live_mpd(nullptr));
}
