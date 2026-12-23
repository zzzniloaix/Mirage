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

// Eight threads, each opening the MPD at `path` 100 times: through the lock
// (dashgate::open_input) or, `locked` false, by avformat_open_input() itself.
// Returns the opens made.
static int open_from_eight_threads(const std::string& path, bool locked)
{
    const int old_level = av_log_get_level();
    av_log_set_level(AV_LOG_QUIET);   // each open fails on the missing file, and says so
    std::atomic<int> opens{ 0 };
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 100; ++i) {
                AVFormatContext* ctx = nullptr;
                const int r = locked ? dashgate::open_input(&ctx, path.c_str(), nullptr, nullptr)
                                     : avformat_open_input(&ctx, path.c_str(), nullptr, nullptr);
                if (r >= 0) avformat_close_input(&ctx);
                opens.fetch_add(1);
            }
        });
    for (auto& t : threads) t.join();
    av_log_set_level(old_level);
    return opens.load();
}

TEST_CASE("dashgate::open_input — one MPD opened from eight threads at once", "[dash_gate]")
{
    if (!av_find_input_format("dash")) SKIP("this FFmpeg has no dash demuxer");
    // Without the lock this ends the process: the demuxer calls
    // xmlCleanupParser() after each parse, and two of those at once free
    // libxml2's state twice (DECISIONS.md D-142). The test below is that case.
    const std::string path = write_mpd("gate_race.mpd");
    CHECK(open_from_eight_threads(path, true) == 800);
    CHECK(dashgate::waiting() == 0);
}

// The same eight threads without the lock. Hidden: it is expected to end the
// process by a signal, so it is run alone and by its tag,
//     mirage_tests "[.dash_race]"
// and its result is the process's exit status, not a line of Catch2's
// (plan/engineer_tools_runs/dash-open-window-2026-12-23/race.sh runs both five
// times). A run that survives says only that the threads did not meet this time.
TEST_CASE("FFmpeg's dash demuxer — one MPD opened from eight threads at once, without the lock", "[.dash_race]")
{
    if (!av_find_input_format("dash")) SKIP("this FFmpeg has no dash demuxer");
    const std::string path = write_mpd("gate_race_unlocked.mpd");
    CHECK(open_from_eight_threads(path, false) == 800);
    WARN("the process survived 800 opens without the lock");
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
