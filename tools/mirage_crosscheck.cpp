// mirage_crosscheck — an HLS multivariant playlist against a DASH MPD of the same
// presentation: every rendition paired with a Representation, their lengths,
// the segments both list and the times each gives them, Period starts
// against discontinuities (src/CrossManifest.h). The manifests only: no
// segment is requested, but a SegmentBase Representation's Segment Index.
// An MPD that is a JSON MPD (the DASH-IF draft v0.9-cr, src/DashJson.h) is
// converted to XML in memory first, and the report says so.
//
//   mirage_crosscheck [--json FILE] [--quiet] <master.m3u8> <manifest.mpd>
//
// Exit status:
//   0 — compared, no error found
//   1 — compared, errors found
//   2 — not compared: usage, a manifest that cannot be fetched or parsed, live

#include "CrossManifest.h"
#include "DashJson.h"
#include "HlsConform.h"
#include "HlsConformProbe.h"
#include "NetworkLogger.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <format>
#include <fstream>
#include <set>
#include <stop_token>
#include <string>
#include <string_view>

extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/log.h>
}

namespace {

const char* kUsage =
    "usage: mirage_crosscheck [options] <HLS multivariant playlist> <DASH MPD>\n"
    "\n"
    "Compares the two manifests of one presentation, URL or path each. Every HLS\n"
    "rendition is paired with a Representation of the MPD: by the segment\n"
    "addresses the two share, else by kind, picture height or language. A pair\n"
    "should last the same; segments both list should be at the same time in\n"
    "both, and where they are not the report names the segments one manifest\n"
    "lists and the other lacks; Period starts are set against discontinuities.\n"
    "No media segment is requested. Live manifests are not compared. An MPD that\n"
    "is a JSON MPD (the DASH-IF draft v0.9-cr) is converted to XML in memory first.\n"
    "\n"
    "options:\n"
    "  --json FILE   write the report as JSON\n"
    "  --workers N   requests at a time (default 4)\n"
    "  --quiet       the findings only\n"
    "  --help\n"
    "\n"
    "exit status: 0 no error found, 1 errors found, 2 not compared\n";

} // namespace

int main(int argc, char** argv)
{
    std::string hls_url, dash_url, json_path;
    bool quiet = false;
    int workers = 4;
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        if (a == "--help" || a == "-h") {
            std::fputs(kUsage, stdout);
            return 0;
        } else if (a == "--json" && i + 1 < argc) {
            json_path = argv[++i];
        } else if (a == "--workers" && i + 1 < argc) {
            workers = std::atoi(argv[++i]);
            if (workers < 1 || workers > 16) {
                std::fprintf(stderr, "mirage_crosscheck: --workers takes 1 to 16\n");
                return 2;
            }
        } else if (a == "--quiet") {
            quiet = true;
        } else if (a.starts_with("-") && a.size() > 1) {
            std::fprintf(stderr, "mirage_crosscheck: unknown option %s\n%s", argv[i], kUsage);
            return 2;
        } else if (hls_url.empty()) {
            hls_url = a;
        } else if (dash_url.empty()) {
            dash_url = a;
        } else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    if (hls_url.empty() || dash_url.empty()) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    av_log_set_level(AV_LOG_ERROR);
    avformat_network_init();

    using conformprobe::Fetched;
    using conformprobe::fetch;
    std::stop_source stop;
    const std::stop_token st = stop.get_token();
    std::atomic<std::int64_t> received{ 0 };
    const auto max_text = static_cast<std::int64_t>(NetworkLogger::kMaxTextBody);

    // ── HLS ──────────────────────────────────────────────────────────────────
    const Fetched mf = fetch(hls_url, -1, -1, max_text, st, received);
    if (!mf.ok()) {
        std::fprintf(stderr, "mirage_crosscheck: cannot fetch the multivariant playlist: %s\n", mf.error.c_str());
        return 2;
    }
    const hls::MasterDecl master = hls::parse_master_decl(mf.body, mf.final_url.empty() ? hls_url : mf.final_url);
    if (!master.ok) {
        std::fprintf(stderr, "mirage_crosscheck: %s is not a multivariant playlist\n", hls_url.c_str());
        return 2;
    }
    std::vector<xman::HlsIn> in;
    {
        std::set<std::string> used;
        for (std::size_t i = 0; i < master.variants.size(); ++i) {
            const auto& v = master.variants[i];
            if (v.uri.empty() || !used.insert(v.uri).second) continue;
            xman::HlsIn r;
            r.label = v.height > 0 ? std::format("v{} {}p", i, v.height) : std::format("v{}", i);
            r.kind = hls::Track::Video;
            r.width = v.width;
            r.height = v.height;
            r.bandwidth = v.bandwidth;
            r.tl.problems.push_back(v.uri);   // the URI, until it is fetched below
            in.push_back(std::move(r));
        }
        for (const auto& md : master.media) {
            if ((md.type != "AUDIO" && md.type != "SUBTITLES") || md.uri.empty() || !used.insert(md.uri).second) continue;
            const bool audio = md.type == "AUDIO";
            xman::HlsIn r;
            r.label = std::format("{} {}/{}", audio ? "audio" : "subtitles", md.group_id, md.name.empty() ? md.language : md.name);
            r.kind = audio ? hls::Track::Audio : hls::Track::Text;
            r.lang = md.language;
            r.tl.problems.push_back(md.uri);
            in.push_back(std::move(r));
        }
    }
    std::vector<std::string> hls_errors(in.size());
    conformprobe::parallel_for(in.size(), workers, st, [&](std::size_t i) {
        const std::string uri = in[i].tl.problems.front();
        const Fetched f = fetch(uri, -1, -1, max_text, st, received);
        if (!f.ok()) {
            in[i].tl = {};
            hls_errors[i] = f.error;
            return;
        }
        in[i].tl = hls::parse_media_timeline(f.body, f.final_url.empty() ? uri : f.final_url);
        if (!in[i].tl.ok) hls_errors[i] = "not a media playlist";
    });
    // A variant without video (audio-only) is an audio rendition here.
    for (auto& r : in)
        if (r.kind == hls::Track::Video && r.height == 0 && r.width == 0) {
            bool audio_only = false;
            for (const auto& v : master.variants)
                if (v.has_codecs && !v.codecs.empty()) {
                    bool any_video = false;
                    for (const auto& c : v.codecs) any_video = any_video || hls::parse_codec(c).kind == hls::Track::Video;
                    if (!any_video && r.bandwidth == v.bandwidth) audio_only = true;
                }
            if (audio_only) r.kind = hls::Track::Audio;
        }

    // ── DASH ─────────────────────────────────────────────────────────────────
    const Fetched df = fetch(dash_url, -1, -1, max_text, st, received);
    if (!df.ok()) {
        std::fprintf(stderr, "mirage_crosscheck: cannot fetch the MPD: %s\n", df.error.c_str());
        return 2;
    }
    // A JSON MPD is read as the XML it converts to.
    std::string mpd_text = df.body;
    const dashjson::MpdInput mpd_input = dashjson::read_mpd_text(mpd_text);
    if (!mpd_input.ok()) {
        std::fprintf(stderr, "mirage_crosscheck: the JSON MPD (draft %s) cannot be converted: %s\n",
                     std::string(dashjson::kDraftTag).c_str(), mpd_input.error.c_str());
        return 2;
    }
    const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    dash::Mpd mpd = dash::parse_mpd(mpd_text, df.final_url.empty() ? dash_url : df.final_url, now);
    if (!mpd.ok) {
        std::fprintf(stderr, "mirage_crosscheck: %s is not an MPD\n", dash_url.c_str());
        return 2;
    }
    std::vector<std::size_t> indexed;
    for (std::size_t i = 0; i < mpd.reps.size(); ++i)
        if (mpd.reps[i].addressing == dash::Addressing::Base && !mpd.reps[i].index_uri.empty() && mpd.reps[i].segments.empty())
            indexed.push_back(i);
    conformprobe::parallel_for(indexed.size(), workers, st, [&](std::size_t k) {
        dash::Representation& r = mpd.reps[indexed[k]];
        const Fetched f = fetch(r.index_uri, r.index_range.offset, r.index_range.length, -1, st, received);
        if (!f.ok()) return;
        const dash::Sidx s = dash::parse_sidx(reinterpret_cast<const std::uint8_t*>(f.body.data()), f.body.size(),
                                              std::max<std::int64_t>(r.index_range.offset, 0));
        if (s.ok) dash::apply_sidx(r, s, mpd.periods[static_cast<std::size_t>(r.period)].start);
    });

    // ── The comparison ───────────────────────────────────────────────────────
    const xman::Report rep = xman::compare(in, mpd);
    std::printf("%s\n%s\n", hls_url.c_str(), dash_url.c_str());
    if (mpd_input.json) {
        // Said with --quiet too: what was compared is the XML the JSON converts to.
        std::printf("the MPD: %s\n", dashjson::input_line().c_str());
        if (!quiet)
            for (const auto& n : mpd_input.notes)
                std::printf("  conversion note, %s: %s\n", n.path.empty() ? "the root" : n.path.c_str(), n.what.c_str());
    }
    std::printf("%zu HLS playlists, %zu DASH tracks in %zu Period%s: %zu paired\n", in.size(), rep.tracks.size(), mpd.periods.size(),
                mpd.periods.size() == 1 ? "" : "s", rep.pairs.size());
    if (!quiet) {
        for (const auto& p : rep.pairs) {
            const auto& h = in[static_cast<std::size_t>(p.hls)];
            const auto& d = rep.tracks[static_cast<std::size_t>(p.dash)];
            std::printf("  %-5s %-24s %4zu seg %9.3f s  |  %-28s %4zu seg %9.3f s  (%s)\n", hls::severity_name(p.worst), h.label.c_str(),
                        h.tl.segments.size(), h.tl.total, d.label.c_str(), d.segments.size(), d.total(), p.how.c_str());
        }
        for (std::size_t i = 0; i < in.size(); ++i)
            if (!hls_errors[i].empty()) std::printf("  not read: %s (%s)\n", in[i].label.c_str(), hls_errors[i].c_str());
    }
    int notes = 0;
    for (const auto& f : rep.findings) notes += f.sev == hls::Severity::Info ? 1 : 0;
    std::printf("%d error%s, %d warning%s, %d note%s\n", rep.errors, rep.errors == 1 ? "" : "s", rep.warnings,
                rep.warnings == 1 ? "" : "s", notes, notes == 1 ? "" : "s");
    for (const auto& f : rep.findings) {
        const char* tag = f.sev == hls::Severity::Error ? "ERROR" : f.sev == hls::Severity::Warning ? "warn " : f.sev == hls::Severity::Ok ? "ok   " : "note ";
        std::printf("%s %s\n", tag, f.title.c_str());
        if (!f.detail.empty()) std::printf("      %s\n", f.detail.c_str());
    }
    if (!json_path.empty()) {
        std::ofstream out(json_path, std::ios::binary);
        out << dashjson::with_input(xman::report_json(in, rep, hls_url, dash_url), mpd_input);
        if (!out) {
            std::fprintf(stderr, "mirage_crosscheck: cannot write %s\n", json_path.c_str());
            return 2;
        }
    }
    if (!rep.compared) return 2;
    return rep.errors > 0 ? 1 : 0;
}
