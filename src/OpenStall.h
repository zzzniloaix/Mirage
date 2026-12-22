#pragma once

// The player's open watchdog: is a network open still getting anywhere?
//
// An open is given up when, for kLimit, no request finished, under kBytes
// arrived, no request the logger cannot count the bytes of was answered by
// a URL that had not answered before (NetworkLogger::Progress), and the open
// was not waiting its turn to parse an MPD (DashGate.h). A server that
// stalls mid-response otherwise kept an open going for minutes: FFmpeg
// reconnects and waits for the rest, round after round, then the next
// playlist stalls the same way. A slow open that moves goes on.
//
// What it cannot see: one request of the dash demuxer that takes longer
// than kLimit to read what the demuxer wants of it. Its bytes are not
// counted, and no other URL answers meanwhile, so that open is given up
// though it moves.

#include "NetworkLogger.h"

#include <chrono>
#include <cstdint>

struct OpenStall {
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds kLimit{ 20 };
    static constexpr std::int64_t         kBytes = 64 * 1024;

    NetworkLogger::Progress mark;
    Clock::time_point       mark_at;

    void start(const NetworkLogger::Progress& p, Clock::time_point now)
    {
        mark    = p;
        mark_at = now;
    }

    // Call as often as wanted; true once nothing moved for kLimit.
    // `waiting_turn`: the open is waiting for another one to finish.
    bool stalled(const NetworkLogger::Progress& p, bool waiting_turn, Clock::time_point now)
    {
        if (waiting_turn || p.completed != mark.completed || p.unmetered_answers != mark.unmetered_answers
            || p.bytes - mark.bytes >= kBytes) {
            start(p, now);
            return false;
        }
        return now - mark_at >= kLimit;
    }
};
