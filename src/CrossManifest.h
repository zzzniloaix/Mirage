#pragma once

// Do an HLS multivariant playlist and a DASH MPD of one presentation describe the
// same media? Each is a description of the media; neither is the media. The
// checks, playlist against MPD, with no segment read:
//  * every HLS rendition is paired with a DASH track (a Representation,
//    followed through the Periods): by the segment addresses the two share
//    (CMAF: one set of segments, two manifests), else by kind, picture height
//    or language, and order of bit rate;
//  * a pair should last the same;
//  * a pair that shares segments should put each of them at the same time:
//    where the distance between the two changes, one manifest lists
//    segments the other does not, and the report names them;
//  * a pair that shares none: how many segment boundaries coincide (a note:
//    two packagings may cut differently);
//  * the MPD's Period starts against the playlist's discontinuities.
// Live manifests are not compared yet. Pure functions, no FFmpeg —
// unit-tested in tests/test_cross_manifest.cpp.

#include "DashMpd.h"
#include "HlsAlign.h"

#include <cstdint>
#include <string>
#include <vector>

namespace xman {

using hls::kNaN;
using hls::Severity;
using hls::Track;

struct HlsIn {
    std::string        label;            // "v0 1080p", "audio aud/English"
    Track              kind = Track::Unknown;
    int                width = 0, height = 0;
    std::int64_t       bandwidth = -1;
    std::string        lang;
    hls::MediaTimeline tl;
};

// One Representation through the Periods of an MPD.
struct DashTrack {
    struct Seg {
        std::string    uri;
        hls::ByteRange range;
        double         start = 0.0;      // MPD time
        double         seconds = 0.0;
        int            period = 0;
    };
    std::string      label;              // "video 1080p (id 3)", "audio en (id a1)"
    Track            kind = Track::Unknown;
    int              width = 0, height = 0;
    std::int64_t     bandwidth = -1;
    std::string      lang;
    std::vector<Seg> segments;
    double           total() const;      // Σ seconds
};
std::vector<DashTrack> dash_tracks(const dash::Mpd& m);

struct Pair {
    int         hls = -1, dash = -1;     // indices into the input and into Report::tracks
    std::string how;                     // "shares 83 segment addresses", "same height", …
    int         shared = 0;              // segment addresses in both
    int         only_hls = 0, only_dash = 0;   // of a pair that shares: listed by one alone
    Severity    worst = Severity::Ok;
};

struct Finding {
    Severity    sev = Severity::Info;
    std::string title, detail;
    int         hls = -1, dash = -1;     // the rendition and the track it is about; -1 = none
    double      time = kNaN;             // playlist time
};

struct Report {
    std::vector<DashTrack> tracks;
    std::vector<Pair>      pairs;
    std::vector<int>       hls_alone, dash_alone;   // without a counterpart
    std::vector<Finding>   findings;     // most severe first
    int errors = 0, warnings = 0;
    bool compared = false;               // false: live, or nothing to pair
};

// Durations within kSame of each other are the same (audio priming, a
// frame); beyond kOff a viewer of one format gets something the other does not.
inline constexpr double kSame = 0.100;
inline constexpr double kOff  = 0.500;

Report compare(const std::vector<HlsIn>& in, const dash::Mpd& m);

// The report as JSON. `hls_source`, `dash_source`: the URLs as given.
std::string report_json(const std::vector<HlsIn>& in, const Report& r, const std::string& hls_source,
                        const std::string& dash_source);

} // namespace xman
