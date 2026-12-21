// mirage_mpdjson — the DASH-IF JSON representation of the MPD (DECISIONS.md
// D-141): "JSON Representation of DASH MPD", Community Review draft v0.9, tag
// v0.9-cr of Dash-Industry-Forum/dash-json-schema, and no other version.
//
//   mirage_mpdjson to-xml [-o FILE] <JSON MPD>
//   mirage_mpdjson check <XML MPD> <JSON MPD>
//
// to-xml writes a JSON MPD as an XML MPD (src/DashJson.h); check reads an
// XML MPD and a JSON MPD as mirage_dashcheck reads one and compares the two
// models field by field (src/MpdJsonCli.h). The manifests only. No window,
// GL or ImGui.
//
// Exit status:
//   0 — converted; or compared, and the two describe the same presentation
//   1 — compared, differences found
//   2 — not converted or not compared: usage, a file that cannot be fetched,
//       a JSON MPD that cannot be converted, an XML MPD that is not read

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
