#pragma once

// mirage_mpdjson (tools/mirage_mpdjson.cpp, DECISIONS.md D-141): its help,
// its four subcommands, and the comparison behind `check`, here so that the
// tests run them without the program.
//
//   to-xml   a JSON MPD written out as an XML MPD (src/DashJson.h), by the
//            table of the MPD schema (src/DashJsonModel.h): in its order;
//   to-json  an XML MPD written out as a JSON MPD (src/DashJson.h);
//   check    an XML MPD against a JSON MPD converted in memory, at one of two
//            levels or at both (--compare):
//            model      both read by dash::parse_mpd and the two models
//                       compared field by field (compare() below), the
//                       default;
//            structure  the two XML trees compared by the schema's types
//                       (src/DashXmlCompare.h), which reaches what the model
//                       does not hold;
//   patch    a JSON MPD patch applied to a JSON MPD (src/DashJsonPatch.h): the
//            patched JSON MPD written out, or the patch refused whole with
//            the operation, its selector and the reason.
//
// The manifests only: no segment and no Segment Index is requested. An MPD
// above 64 MiB is not read, and neither is a patch.

#include "DashMpd.h"

#include <string>
#include <vector>

namespace mpdjsoncli {

// The help: 80 columns wide at most, the exit statuses at its end.
std::string usage();

// One field of the model (src/DashMpd.h) that the two MPDs give differently.
struct Difference {
    std::string where;       // "Representation[2] (id \"v1\", Period 0, AdaptationSet 1): segments[3]: uri"
    std::string xml, json;   // each side's value, as text
};

// Every field in which `xml` and `json` differ: the MPD's own, each Period's,
// each AdaptationSet's, each Representation's with its descriptors, its
// addressing and every segment's address, byte range, number, times and
// length, and the problems parse_mpd lists. A NaN equals a NaN. Where the two
// have lists of different lengths, the lengths are one difference and the
// items both have are compared; of two segment lists of different lengths,
// only the first segment that differs is named, since every later one is
// shifted against its counterpart.
std::vector<Difference> compare(const dash::Mpd& xml, const dash::Mpd& json);

// The program without its name: `args` as given on the command line. What it
// prints is appended to `out` (standard output) and `err` (standard error).
// Returns the exit status: 0 converted, patched, or compared and the same; 1
// compared, differences found, or the patch refused; 2 not converted, not
// compared or not patched for another reason. With --compare both it is the
// worse of the two levels'.
int run(const std::vector<std::string>& args, std::string& out, std::string& err);

} // namespace mpdjsoncli
