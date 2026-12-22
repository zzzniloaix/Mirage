#pragma once

// A JSON MPD as the player opens it (DECISIONS.md D-141, the order of work:
// "static JSON MPDs in the player"; docs/JSON_MPD.md, "The player").
//
// FFmpeg's DASH demuxer reads XML and nothing else, so the player gives it
// the XML a JSON MPD converts to (to_xml() with schema_model(): the demuxer
// reads a Period's and an AdaptationSet's child elements in the order they
// stand, and the draft leaves the order of a JSON object's members free).
// That XML does not come from the MPD's own address any more: it is handed
// over as text (ffopen::manifest_input, a data: URL), and whatever FFmpeg
// would have resolved against the address the MPD was served from has to be
// absolute before. for_playback() does that for the one thing the demuxer
// resolves, BaseURL:
//
// - every BaseURL of the MPD is made absolute against the address the JSON
//   MPD was served from, and where the MPD has none, one is inserted that
//   names that address's directory;
// - every BaseURL of a Period, an AdaptationSet and a Representation is made
//   absolute against the first BaseURL of the level above (RFC 3986, 5.2,
//   hls::resolve_uri), as ISO/IEC 23009-1 has it. FFmpeg's demuxer prefixes a
//   relative one only where the outermost is an http(s) address, so for a
//   JSON MPD read from a local path they must be absolute as well.
//
// A local path becomes a "file:" address of the absolute path.
//
// What is refused, each with its reason for the user:
// - text that does not convert (error_text() of the conversion);
// - an MPD whose @type is "dynamic": the demuxer fetches a live MPD again
//   from the address it opened, which here is the converted text and never
//   changes;
// - an MPD without a Period, which no demuxer plays.
//
// What this cannot do: an address the MPD gives outside a BaseURL and
// relative to itself (an xlink:href, a Location) is left as it is; FFmpeg
// reads neither.
//
// No FFmpeg. Unit-tested in tests/test_dash_json_play.cpp.

#include "DashJson.h"

#include <string>
#include <string_view>
#include <vector>

namespace dashjson {

struct Playable {
    bool        ok = false;
    std::string xml;              // ok: the XML MPD for FFmpeg's DASH demuxer, every BaseURL absolute
    std::string error;            // not ok: why this JSON MPD is not played
    std::vector<Note> notes;      // the conversion's
    bool        dynamic       = false;   // refused because @type is "dynamic"
    bool        base_inserted = false;   // the MPD had no BaseURL: one was inserted
    int         bases_resolved = 0;      // BaseURL elements whose text was relative and is absolute now
};

// The JSON MPD `json_text`, served from `mpd_url` (an http(s) address after
// redirects, or a local path), as the player hands it to FFmpeg.
Playable for_playback(std::string_view json_text, const std::string& mpd_url);

// `mpd_url` as the base the MPD's own BaseURLs resolve against: an address
// with a scheme as it is, a local path as "file:" and its absolute form.
std::string playback_base(const std::string& mpd_url);

} // namespace dashjson
