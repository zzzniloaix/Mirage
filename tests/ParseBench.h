#pragma once

// How mpd_parse_bench (tests/mpd_parse_bench.cpp) repeats a timed operation,
// and the statistics it reports of the repetitions (DECISIONS.md P-107,
// eval/json-mpd/README.md). Here, without a clock of its own, so that
// tests/test_parse_bench.cpp runs the rule on made-up durations.
//
// The rule, for one operation on one document:
// 1. Sizing. A batch is a number of repetitions timed together, with one
//    reading of the clock before and one after. It starts at one repetition
//    and is doubled until a batch takes at least Rule::batch_seconds (or has
//    Rule::max_batch repetitions), so that the clock's step is small against
//    what is timed. For an operation that takes longer than that, a batch is
//    one repetition.
// 2. Warm-up. Rule::warmup batches of that size are run and not counted. The
//    sizing's batches are not counted either.
// 3. Counting. Batches are run until at least Rule::min_batches are counted
//    and the counted batches took Rule::min_seconds together, and no more
//    than Rule::max_batches.
// What is reported: the size of a batch, the batches counted, the repetitions
// in them, and the minimum and the median, over the counted batches, of a
// batch's time divided by its repetitions. With a batch of more than one
// repetition these are statistics of means, not of single repetitions.

#include <algorithm>
#include <cstdint>
#include <vector>

namespace parsebench {

struct Rule {
    double        batch_seconds = 50e-6;      // the least a batch takes when it is sized
    std::uint64_t max_batch     = 1u << 20;   // the most repetitions in a batch
    int           warmup        = 3;          // batches run and not counted, after the sizing
    int           min_batches   = 30;         // the fewest batches counted (one, if this is lower)
    double        min_seconds   = 0.1;        // the least the counted batches take together
    int           max_batches   = 100000;     // the most batches counted
};

struct Timing {
    std::uint64_t batch       = 0;    // repetitions in a batch
    std::uint64_t batches     = 0;    // batches counted
    std::uint64_t repetitions = 0;    // batch * batches
    std::uint64_t uncounted   = 0;    // repetitions of the sizing and the warm-up
    double        min_ns      = 0.0;  // of the counted batches' nanoseconds per repetition
    double        median_ns   = 0.0;
};

// The middle value of `v`, the mean of the two middle ones where their number
// is even; 0 for none.
inline double median(std::vector<double> v)
{
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const std::size_t n = v.size();
    return n % 2 == 1 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.0;
}

// `batch_ns(k)` runs the operation k times and returns the nanoseconds the k
// repetitions took together.
template <class BatchNs>
Timing measure(const Rule& rule, BatchNs&& batch_ns)
{
    Timing t;
    const double floor_ns = rule.batch_seconds * 1e9;
    std::uint64_t k = 1;
    for (;;) {
        const std::uint64_t ns = batch_ns(k);
        t.uncounted += k;
        if (static_cast<double>(ns) >= floor_ns || k >= rule.max_batch) break;
        k *= 2;
    }
    for (int i = 0; i < rule.warmup; ++i) {
        batch_ns(k);
        t.uncounted += k;
    }
    const std::size_t least = static_cast<std::size_t>(std::max(1, rule.min_batches));
    const std::size_t most  = std::max(least, static_cast<std::size_t>(std::max(1, rule.max_batches)));
    const double      need  = rule.min_seconds * 1e9;
    std::vector<double> each;
    double total = 0.0;
    while (each.size() < most && (each.size() < least || total < need)) {
        const double ns = static_cast<double>(batch_ns(k));
        each.push_back(ns / static_cast<double>(k));
        total += ns;
    }
    t.batch       = k;
    t.batches     = each.size();
    t.repetitions = k * each.size();
    t.min_ns      = *std::min_element(each.begin(), each.end());
    t.median_ns   = median(std::move(each));
    return t;
}

} // namespace parsebench
