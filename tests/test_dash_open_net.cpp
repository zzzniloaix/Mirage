#include <catch2/catch_test_macros.hpp>

#include "DashGate.h"
#include "Demuxer.h"
#include "NetworkLogger.h"
#include "OpenStall.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

extern "C" {
#include <libavformat/avformat.h>
}

// Not run unless asked for: it opens a URL from the network.
//
//   MIRAGE_OPEN_URL=<url> mirage_tests "[.net]"
//
// Opens the URL as the player's playback does (Demuxer::open, the network
// logger installed) and, ten times a second, asks the open watchdog's
// question twice: by the rule the player had up to D-142 (bytes and finished
// requests) and by OpenStall. Prints how long the open took, when each rule
// would first have given it up, the longest time OpenStall's readout stood
// still, and which demuxer opened the URL and whether as a live MPD. The open is not ended here, whatever the rules say.
TEST_CASE("the open watchdog's readout during a network open", "[.net]")
{
    const char* url = std::getenv("MIRAGE_OPEN_URL");
    if (!url || !*url) SKIP("MIRAGE_OPEN_URL is not set");

    using Clock = std::chrono::steady_clock;
    NetworkLogger log;
    log.install();

    Demuxer           demuxer;
    std::atomic<bool> done{ false };
    bool              ok = false;
    const auto        t0 = Clock::now();
    std::thread       opener([&] {
        ok = demuxer.open(url);
        done.store(true);
    });

    auto secs = [&](Clock::time_point t) { return std::chrono::duration<double>(t - t0).count(); };
    OpenStall               now_rule;   // OpenStall as it is
    NetworkLogger::Progress old_mark = log.progress();
    Clock::time_point       old_mark_at = t0, still_since = t0;
    NetworkLogger::Progress still_mark = old_mark;
    now_rule.start(old_mark, t0);
    double old_fired = -1.0, now_fired = -1.0, longest_still = 0.0;
    while (!done.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        log.poll();
        const NetworkLogger::Progress p   = log.progress();
        const auto                    now = Clock::now();
        // The rule before D-142.
        if (p.completed != old_mark.completed || p.bytes - old_mark.bytes >= OpenStall::kBytes) {
            old_mark    = p;
            old_mark_at = now;
        } else if (old_fired < 0 && now - old_mark_at >= OpenStall::kLimit) {
            old_fired = secs(now);
        }
        // OpenStall, and how long its readout stands still.
        if (p.completed != still_mark.completed || p.unmetered_answers != still_mark.unmetered_answers
            || p.bytes - still_mark.bytes >= OpenStall::kBytes) {
            still_mark  = p;
            still_since = now;
        }
        longest_still = std::max(longest_still, std::chrono::duration<double>(now - still_since).count());
        if (now_rule.stalled(p, false, now) && now_fired < 0) now_fired = secs(now);
        if (secs(now) > 600.0) demuxer.abort_io();   // an end, whatever happens
    }
    opener.join();
    const double                  took = secs(Clock::now());
    const AVFormatContext*        fmt  = demuxer.fmt_ctx();
    const std::string             demuxer_name = fmt && fmt->iformat && fmt->iformat->name ? fmt->iformat->name : "none";
    const bool                    live_mpd     = dashgate::is_live_mpd(fmt);
    const NetworkLogger::Progress p    = log.progress();
    log.uninstall();

    auto when = [](double t) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "at %.1f s", t);
        return t < 0 ? std::string("never") : std::string(buf);
    };
    std::printf("url: %s\n", url);
    std::printf("open: %s after %.1f s\n", ok ? "succeeded" : "failed", took);
    std::printf("demuxer: %s; taken as a live MPD, whose reads wait their turn: %s\n", demuxer_name.c_str(),
                live_mpd ? "yes" : "no");
    std::printf("progress at the end: %lld bytes counted, %llu requests finished, %llu unmetered answers\n",
                static_cast<long long>(p.bytes), static_cast<unsigned long long>(p.completed),
                static_cast<unsigned long long>(p.unmetered_answers));
    std::printf("rule before D-142 would have given up: %s\n", when(old_fired).c_str());
    std::printf("OpenStall would have given up: %s\n", when(now_fired).c_str());
    std::printf("longest standstill of OpenStall's readout: %.1f s (limit %lld s)\n", longest_still,
                static_cast<long long>(OpenStall::kLimit.count()));
    CHECK(ok);
}
