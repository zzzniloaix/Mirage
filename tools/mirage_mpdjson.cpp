// mirage_mpdjson — the DASH-IF JSON representation of the MPD (DECISIONS.md
// D-141): "JSON Representation of DASH MPD", Community Review draft v0.9, tag
// v0.9-cr of Dash-Industry-Forum/dash-json-schema, and no other version.
//
//   mirage_mpdjson to-xml [-o FILE] <JSON MPD>
//   mirage_mpdjson to-json [-o FILE] <XML MPD>
//   mirage_mpdjson check [--compare model|structure|both] <XML MPD> <JSON MPD>
//   mirage_mpdjson patch [-o FILE] <JSON MPD> <JSON MPD patch>
//
// to-xml writes a JSON MPD as an XML MPD and to-json an XML MPD as a JSON
// MPD (src/DashJson.h), both by the table generated from the MPD schema of
// that tag (src/DashJsonModel.h); check converts the JSON MPD in memory and
// compares it with the XML MPD, as mirage_dashcheck reads the two (the
// model, field by field) or as XML trees by the schema's types (the
// structure), or both (src/MpdJsonCli.h); patch applies a JSON MPD patch to
// a JSON MPD, by the draft's MPD Patch profile, on the JSON itself
// (src/DashJsonPatch.h). The manifests only. No window, GL or ImGui.
//
// Exit status:
//   0 — converted; patched; or compared, and the two describe the same
//       presentation
//   1 — compared, differences found; or the patch refused, and nothing written
//   2 — not converted, not compared or not patched for another reason: usage,
//       a file that cannot be fetched, an MPD that cannot be converted, an XML
//       MPD that is not read, a patch that is not JSON or no patch document

#include "MpdJsonCli.h"

#include <cstdio>
#include <string>
#include <vector>

extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/log.h>
}

int main(int argc, char** argv)
{
    av_log_set_level(AV_LOG_ERROR);
    avformat_network_init();
    const std::vector<std::string> args(argv + 1, argv + argc);
    std::string out, err;
    const int status = mpdjsoncli::run(args, out, err);
    std::fwrite(out.data(), 1, out.size(), stdout);
    std::fwrite(err.data(), 1, err.size(), stderr);
    return status;
}
