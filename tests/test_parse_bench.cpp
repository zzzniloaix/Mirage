// The repetition rule of mpd_parse_bench and its statistics
// (tests/ParseBench.h; DECISIONS.md P-107), on made-up durations: no clock is
// read here and no time is asserted.

#include <catch2/catch_test_macros.hpp>

#include "ParseBench.h"

#include <cstdint>
#include <vector>

namespace {

// An operation that takes `ns` every time: what each batch was asked for.
struct Steady {
    std::uint64_t ns;
    std::vector<std::uint64_t> asked;
    std::uint64_t operator()(std::uint64_t k)
    {
        asked.push_back(k);
        return k * ns;
    }
};

} // namespace

TEST_CASE("parsebench::median: the middle value, or the mean of the two middle ones", "[parsebench]")
{
    CHECK(parsebench::median({}) == 0.0);
    CHECK(parsebench::median({ 7.0 }) == 7.0);
    CHECK(parsebench::median({ 9.0, 1.0, 5.0 }) == 5.0);
    CHECK(parsebench::median({ 4.0, 1.0, 3.0, 2.0 }) == 2.5);
    CHECK(parsebench::median({ 2.0, 2.0, 100.0, 2.0 }) == 2.0);
}

TEST_CASE("parsebench::measure: a batch is doubled until it takes the least a batch may", "[parsebench]")
{
    parsebench::Rule rule;
    rule.batch_seconds = 50e-6;
    rule.warmup        = 3;
    rule.min_batches   = 30;
    rule.min_seconds   = 0.0;
    Steady op{ 1000, {} };   // 1 microsecond a repetition
    const parsebench::Timing t = parsebench::measure(rule, op);

    // 1, 2, 4, ... 64 repetitions take 1 to 64 microseconds: 64 is the first of at least 50.
    CHECK(t.batch == 64);
    CHECK(t.batches == 30);
    CHECK(t.repetitions == 64 * 30);
    CHECK(t.uncounted == 127 + 3 * 64);   // the sizing's 1 + 2 + ... + 64, and three batches of warm-up
    CHECK(t.min_ns == 1000.0);
    CHECK(t.median_ns == 1000.0);
    REQUIRE(op.asked.size() == 7 + 3 + 30);
    CHECK(op.asked.front() == 1);
    CHECK(op.asked[6] == 64);
    CHECK(op.asked.back() == 64);
}

TEST_CASE("parsebench::measure: an operation longer than a batch's least time is a batch of one", "[parsebench]")
{
    parsebench::Rule rule;
    rule.batch_seconds = 50e-6;
    rule.warmup        = 2;
    rule.min_batches   = 5;
    rule.min_seconds   = 0.0;
    Steady op{ 3'000'000, {} };   // 3 ms
    const parsebench::Timing t = parsebench::measure(rule, op);
    CHECK(t.batch == 1);
    CHECK(t.batches == 5);
    CHECK(t.repetitions == 5);
    CHECK(t.uncounted == 1 + 2);
    CHECK(t.min_ns == 3'000'000.0);
}

TEST_CASE("parsebench::measure: batches are counted until both the number and the time are reached", "[parsebench]")
{
    parsebench::Rule rule;
    rule.batch_seconds = 50e-6;
    rule.warmup        = 0;
    rule.min_batches   = 4;
    rule.min_seconds   = 0.1;
    {
        Steady op{ 10'000'000, {} };   // 10 ms: ten batches make 0.1 s, more than the four asked for
        const parsebench::Timing t = parsebench::measure(rule, op);
        CHECK(t.batch == 1);
        CHECK(t.batches == 10);
    }
    {
        Steady op{ 60'000'000, {} };   // 60 ms: two batches make 0.1 s, and four are still counted
        const parsebench::Timing t = parsebench::measure(rule, op);
        CHECK(t.batches == 4);
    }
    {
        rule.min_batches = 0;          // one batch is counted at the least
        rule.min_seconds = 0.0;
        Steady op{ 60'000'000, {} };
        const parsebench::Timing t = parsebench::measure(rule, op);
        CHECK(t.batches == 1);
    }
}

TEST_CASE("parsebench::measure: the limits end the sizing and the counting", "[parsebench]")
{
    parsebench::Rule rule;
    rule.batch_seconds = 1.0;
    rule.max_batch     = 8;
    rule.warmup        = 1;
    rule.min_batches   = 2;
    rule.min_seconds   = 1.0;
    rule.max_batches   = 6;
    Steady op{ 0, {} };   // a clock that never moves
    const parsebench::Timing t = parsebench::measure(rule, op);
    CHECK(t.batch == 8);
    CHECK(t.batches == 6);
    CHECK(t.repetitions == 48);
    CHECK(t.uncounted == 15 + 8);
    CHECK(t.min_ns == 0.0);
}

TEST_CASE("parsebench::measure: the minimum and the median are of the counted batches only", "[parsebench]")
{
    parsebench::Rule rule;
    rule.batch_seconds = 0.0;   // the first batch, of one repetition, is the size
    rule.warmup        = 2;
    rule.min_batches   = 5;
    rule.min_seconds   = 0.0;
    // The sizing's batch and the two of warm-up are slow and not counted; of the five counted, one is disturbed.
    const std::vector<std::uint64_t> made_up = { 900, 800, 700, 110, 100, 500, 120, 105 };
    std::size_t next = 0;
    const parsebench::Timing t = parsebench::measure(rule, [&](std::uint64_t k) { return k * made_up.at(next++); });
    CHECK(next == made_up.size());
    CHECK(t.batch == 1);
    CHECK(t.batches == 5);
    CHECK(t.uncounted == 3);
    CHECK(t.min_ns == 100.0);
    CHECK(t.median_ns == 110.0);
}

TEST_CASE("parsebench::measure: with more than one repetition in a batch the statistics are of the batches' means",
          "[parsebench]")
{
    parsebench::Rule rule;
    rule.batch_seconds = 1e-6;
    rule.warmup        = 0;
    rule.min_batches   = 3;
    rule.min_seconds   = 0.0;
    // Sizing: 1 repetition in 400 ns, 2 in 800 ns, 4 in 1600 ns, the first of at least 1000 ns. Then three batches of 4.
    const std::vector<std::uint64_t> made_up = { 400, 800, 1600, 1600, 2000, 1800 };
    std::size_t next = 0;
    const parsebench::Timing t = parsebench::measure(rule, [&](std::uint64_t) { return made_up.at(next++); });
    CHECK(t.batch == 4);
    CHECK(t.batches == 3);
    CHECK(t.repetitions == 12);
    CHECK(t.min_ns == 400.0);
    CHECK(t.median_ns == 450.0);
}
