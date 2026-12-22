#include <catch2/catch_test_macros.hpp>

#include "NetworkLogger.h"
#include "OpenStall.h"

#include <chrono>

using namespace std::chrono_literals;

namespace {
NetworkLogger::Progress progress(std::int64_t bytes, std::uint64_t completed, std::uint64_t answers)
{
    NetworkLogger::Progress p;
    p.bytes             = bytes;
    p.completed         = completed;
    p.unmetered_answers = answers;
    return p;
}
} // namespace

TEST_CASE("OpenStall — nothing moves: stalled at the limit, not before", "[open_stall]")
{
    const OpenStall::Clock::time_point t0{};
    OpenStall s;
    s.start(progress(1000, 3, 0), t0);
    CHECK_FALSE(s.stalled(progress(1000, 3, 0), false, t0 + 19s));
    CHECK(s.stalled(progress(1000, 3, 0), false, t0 + 20s));
    // Under kBytes in all is not movement.
    CHECK(s.stalled(progress(1000 + OpenStall::kBytes - 1, 3, 0), false, t0 + 25s));
}

TEST_CASE("OpenStall — bytes, a finished request or an unmetered answer restart the limit", "[open_stall]")
{
    const OpenStall::Clock::time_point t0{};
    OpenStall s;
    s.start(progress(0, 0, 0), t0);
    CHECK_FALSE(s.stalled(progress(OpenStall::kBytes, 0, 0), false, t0 + 15s));
    CHECK_FALSE(s.stalled(progress(OpenStall::kBytes, 0, 0), false, t0 + 34s));
    CHECK_FALSE(s.stalled(progress(OpenStall::kBytes, 1, 0), false, t0 + 36s));
    CHECK_FALSE(s.stalled(progress(OpenStall::kBytes, 1, 0), false, t0 + 55s));
    CHECK(s.stalled(progress(OpenStall::kBytes, 1, 0), false, t0 + 56s));
}

TEST_CASE("OpenStall — an open of many Representations: one new URL answers every few seconds", "[open_stall]")
{
    // What the dash demuxer's open of 24 SegmentBase Representations looks
    // like to the logger: no bytes counted and no request finished, a new
    // URL answering now and then. It went on for 34 to 39 s where it was
    // timed (plan/engineer_tools_runs/dash-playback-2026-12-22).
    const OpenStall::Clock::time_point t0{};
    OpenStall s;
    s.start(progress(11431, 1, 0), t0);
    for (int i = 1; i <= 24; ++i)
        CHECK_FALSE(s.stalled(progress(11431, 1, static_cast<std::uint64_t>(i)), false, t0 + i * 3s));
    CHECK_FALSE(s.stalled(progress(11431, 1, 24), false, t0 + 72s + 19s));
    CHECK(s.stalled(progress(11431, 1, 24), false, t0 + 72s + 20s));
}

TEST_CASE("OpenStall — waiting for another open's turn is not a stall", "[open_stall]")
{
    const OpenStall::Clock::time_point t0{};
    OpenStall s;
    s.start(progress(0, 0, 0), t0);
    CHECK_FALSE(s.stalled(progress(0, 0, 0), true, t0 + 60s));
    CHECK_FALSE(s.stalled(progress(0, 0, 0), false, t0 + 79s));
    CHECK(s.stalled(progress(0, 0, 0), false, t0 + 80s));
}
