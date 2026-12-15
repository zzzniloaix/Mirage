#include "CrossManifest.h"

#include "JsonText.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <set>
#include <tuple>
#include <utility>

namespace xman {
namespace {

std::string address(const std::string& uri, const hls::ByteRange& r)
{
    return std::format("{}@{}", uri, r.offset < 0 ? 0 : r.offset);
}

std::string lower_primary(std::string s)   // "en-US" → "en"
{
    if (const auto p = s.find_first_of("-_"); p != std::string::npos) s.resize(p);
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string base_name(const std::string& uri)
{
    std::string s = uri.substr(0, uri.find_first_of("?#"));
    if (const auto p = s.rfind('/'); p != std::string::npos) s.erase(0, p + 1);
    return s;
}

std::string plural(std::size_t n, const char* word)
{
    return std::format("{} {}{}", n, word, n == 1 ? "" : "s");
}

} // namespace

double DashTrack::total() const
{
    double t = 0.0;
    for (const auto& s : segments) t += s.seconds;
    return t;
}

std::vector<DashTrack> dash_tracks(const dash::Mpd& m)
{
    // A Representation's place in its Period: its kind, picture height or
    // language, and its rank by @bandwidth among those. The same place in the
    // next Period continues the track, whatever the @id there.
    using Key = std::tuple<int, int, std::string, int>;
    std::map<Key, std::size_t> slot;
    std::vector<DashTrack> out;
    for (std::size_t p = 0; p < m.periods.size(); ++p) {
        std::map<std::tuple<int, int, std::string>, std::vector<const dash::Representation*>> groups;
        for (const auto& r : m.reps)
            if (r.period == static_cast<int>(p) && (r.kind == Track::Video || r.kind == Track::Audio || r.kind == Track::Text))
                groups[{ static_cast<int>(r.kind), r.kind == Track::Video ? r.height : 0, lower_primary(r.lang) }].push_back(&r);
        for (auto& [g, reps] : groups) {
            std::stable_sort(reps.begin(), reps.end(), [](const auto* a, const auto* b) { return a->bandwidth > b->bandwidth; });
            for (std::size_t k = 0; k < reps.size(); ++k) {
                const dash::Representation& r = *reps[k];
                const Key key{ std::get<0>(g), std::get<1>(g), std::get<2>(g), static_cast<int>(k) };
                auto it = slot.find(key);
                if (it == slot.end()) {
                    it = slot.emplace(key, out.size()).first;
                    DashTrack t;
                    t.kind = r.kind;
                    t.width = r.width;
                    t.height = r.height;
                    t.bandwidth = r.bandwidth;
                    t.lang = r.lang;
                    const std::string what = r.kind == Track::Video
                                                 ? (r.height > 0 ? std::format("video {}p", r.height) : std::string("video"))
                                                 : std::format("{}{}", hls::track_name(r.kind), r.lang.empty() ? "" : " " + r.lang);
                    t.label = r.id.empty() ? what : std::format("{} (id {})", what, r.id);
                    out.push_back(std::move(t));
                }
                for (const auto& s : r.segments)
                    out[it->second].segments.push_back({ s.uri, s.range, s.start, s.seconds, static_cast<int>(p) });
            }
        }
    }
    for (auto& t : out)
        std::stable_sort(t.segments.begin(), t.segments.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
    return out;
}

Report compare(const std::vector<HlsIn>& in, const dash::Mpd& m)
{
    Report rep;
    rep.tracks = dash_tracks(m);
    const auto add = [&](Severity sev, std::string title, std::string detail, int h = -1, int d = -1, double t = kNaN) {
        rep.findings.push_back({ sev, std::move(title), std::move(detail), h, d, t });
    };

    bool live = m.dynamic;
    for (const auto& r : in) live = live || (r.tl.ok && r.tl.live());
    if (live) {
        add(Severity::Info, "Live manifests are not compared",
            "A live playlist and a dynamic MPD each list a window that moves; placing the two on one clock is not done here yet.");
        return rep;
    }

    // ── Pairs ────────────────────────────────────────────────────────────────
    std::vector<bool> hls_used(in.size(), false), dash_used(rep.tracks.size(), false);
    {
        std::map<std::string, std::vector<int>> by_address;   // → tracks that list it
        for (std::size_t t = 0; t < rep.tracks.size(); ++t)
            for (const auto& s : rep.tracks[t].segments) {
                auto& v = by_address[address(s.uri, s.range)];
                if (v.empty() || v.back() != static_cast<int>(t)) v.push_back(static_cast<int>(t));
            }
        for (std::size_t h = 0; h < in.size(); ++h) {
            if (!in[h].tl.ok) continue;
            std::map<int, int> hits;
            for (const auto& s : in[h].tl.segments)
                if (const auto it = by_address.find(address(s.uri, s.range)); it != by_address.end())
                    for (const int t : it->second) ++hits[t];
            int best = -1, n = 0;
            for (const auto& [t, c] : hits)
                if (c > n && !dash_used[static_cast<std::size_t>(t)]) { best = t; n = c; }
            if (best < 0) continue;
            hls_used[h] = dash_used[static_cast<std::size_t>(best)] = true;
            rep.pairs.push_back({ static_cast<int>(h), best, std::format("shares {} segment address{}", n, n == 1 ? "" : "es"), n });
        }
        // The rest: by kind, then picture height or language, in order of bit rate.
        for (const Track kind : { Track::Video, Track::Audio, Track::Text }) {
            std::vector<int> hs, ds;
            for (std::size_t h = 0; h < in.size(); ++h)
                if (!hls_used[h] && in[h].tl.ok && in[h].kind == kind) hs.push_back(static_cast<int>(h));
            // A track whose segments the MPD does not list here (a WebM file addressed by
            // its Cues, an index that was not fetched) has nothing to compare: not paired.
            for (std::size_t t = 0; t < rep.tracks.size(); ++t)
                if (!dash_used[t] && rep.tracks[t].kind == kind && !rep.tracks[t].segments.empty()) ds.push_back(static_cast<int>(t));
            std::stable_sort(hs.begin(), hs.end(), [&](int a, int b) { return in[static_cast<std::size_t>(a)].bandwidth > in[static_cast<std::size_t>(b)].bandwidth; });
            std::stable_sort(ds.begin(), ds.end(), [&](int a, int b) { return rep.tracks[static_cast<std::size_t>(a)].bandwidth > rep.tracks[static_cast<std::size_t>(b)].bandwidth; });
            for (const int h : hs) {
                const HlsIn& r = in[static_cast<std::size_t>(h)];
                int pick = -1;
                std::string how;
                for (const int t : ds) {
                    if (dash_used[static_cast<std::size_t>(t)]) continue;
                    const DashTrack& d = rep.tracks[static_cast<std::size_t>(t)];
                    if (kind == Track::Video) {
                        if (r.height > 0 && d.height > 0 && r.height != d.height) continue;
                        how = r.height > 0 && d.height > 0 ? "same picture height" : "video, by order of bit rate";
                    } else {
                        const std::string a = lower_primary(r.lang), b = lower_primary(d.lang);
                        if (!a.empty() && !b.empty() && a != b) continue;
                        how = !a.empty() && !b.empty() ? "same language" : std::format("{}, by order", hls::track_name(kind));
                    }
                    pick = t;
                    break;
                }
                if (pick < 0) continue;
                hls_used[static_cast<std::size_t>(h)] = dash_used[static_cast<std::size_t>(pick)] = true;
                rep.pairs.push_back({ h, pick, how, 0 });
            }
        }
    }
    for (std::size_t h = 0; h < in.size(); ++h)
        if (!hls_used[h]) rep.hls_alone.push_back(static_cast<int>(h));
    for (std::size_t t = 0; t < rep.tracks.size(); ++t)
        if (!dash_used[t]) rep.dash_alone.push_back(static_cast<int>(t));
    std::stable_sort(rep.pairs.begin(), rep.pairs.end(), [](const Pair& a, const Pair& b) { return a.hls < b.hls; });
    rep.compared = !rep.pairs.empty();
    if (!rep.compared) {
        add(Severity::Warning, "No HLS rendition could be paired with a Representation of the MPD",
            "They share no segment address, and no kind, picture height or language in common.");
    }

    // ── Each pair ────────────────────────────────────────────────────────────
    for (Pair& pr : rep.pairs) {
        const HlsIn& h = in[static_cast<std::size_t>(pr.hls)];
        const DashTrack& d = rep.tracks[static_cast<std::size_t>(pr.dash)];
        const auto note = [&](Severity sev, std::string title, std::string detail, double t = kNaN) {
            add(sev, std::move(title), std::move(detail), pr.hls, pr.dash, t);
            if (sev < pr.worst) pr.worst = sev;
        };
        if (d.segments.empty()) {
            note(Severity::Warning, std::format("{}: the MPD lists no segment for {}", h.label, d.label),
                 "Its addressing could not be resolved, so the two are not compared.");
            continue;
        }
        const double d0 = d.segments.front().start;

        // The same length.
        const double ht = h.tl.total, dt = d.total(), diff = ht - dt;
        // An error only where the two list the same segments: a pair made by
        // kind may be two encodings (another codec frames its audio otherwise),
        // and one made by order alone may not be a pair at all.
        if (std::fabs(diff) > kSame) {
            const bool by_order = pr.shared == 0 && pr.how.find("by order") != std::string::npos;
            const Severity sev = by_order ? Severity::Info
                                 : pr.shared > 0 && std::fabs(diff) > kOff ? Severity::Error : Severity::Warning;
            note(sev,
                 std::format("{} is {} {} in the playlist than in the MPD", h.label, hls::format_seconds(std::fabs(diff)),
                             diff < 0 ? "shorter" : "longer"),
                 std::format("The playlist lists {} that last {}; the MPD lists {} for {} that last {}.{}",
                             plural(h.tl.segments.size(), "segment"), hls::format_clock(ht), plural(d.segments.size(), "segment"),
                             d.label, hls::format_clock(dt),
                             pr.shared > 0 ? std::format(" One format's viewers get {} of this rendition that the other's do not.",
                                                         hls::format_seconds(std::fabs(diff)))
                                           : std::format(" The two were paired by this alone: {}; they may be two encodings.", pr.how)));
        }

        if (pr.shared > 0) {
            // Shared segments at the same times.
            std::map<std::string, int> dash_at;
            for (std::size_t j = 0; j < d.segments.size(); ++j) dash_at.emplace(address(d.segments[j].uri, d.segments[j].range), static_cast<int>(j));
            std::set<int> dash_seen;
            int prev_i = -1, prev_j = -1, steps = 0;
            double base = kNaN;
            for (std::size_t i = 0; i < h.tl.segments.size(); ++i) {
                const hls::Segment& s = h.tl.segments[i];
                const auto it = dash_at.find(address(s.uri, s.range));
                if (it == dash_at.end()) {
                    ++pr.only_hls;
                    continue;
                }
                const int j = it->second;
                dash_seen.insert(j);
                const double delta = s.start - (d.segments[static_cast<std::size_t>(j)].start - d0);
                if (std::isnan(base)) base = delta;
                if (std::fabs(delta - base) > kSame) {
                    if (++steps <= 5) {
                        // What lies between this shared segment and the one before, in each.
                        int miss_dash = 0, miss_hls = 0;
                        double from = kNaN, to = kNaN;
                        for (int k = prev_j + 1; k < j; ++k) {
                            ++miss_dash;   // the MPD lists it, the playlist does not
                            const auto& ds = d.segments[static_cast<std::size_t>(k)];
                            if (std::isnan(from)) from = ds.start - d0;
                            to = ds.start - d0 + ds.seconds;
                        }
                        for (int k = prev_i + 1; k < static_cast<int>(i); ++k) ++miss_hls;
                        std::string between;
                        if (miss_dash > 0 && miss_hls == 0)
                            between = std::format(" Between it and the shared segment before, the MPD lists {} ({} to {}) that the "
                                                  "playlist does not: the playlist has a hole there, with no tag that says so.",
                                                  plural(static_cast<std::size_t>(miss_dash), "segment"), hls::format_clock(from), hls::format_clock(to));
                        else if (miss_hls > 0 && miss_dash == 0)
                            between = std::format(" Between it and the shared segment before, the playlist lists {} that the MPD "
                                                  "does not.", plural(static_cast<std::size_t>(miss_hls), "segment"));
                        else if (miss_hls > 0 && miss_dash > 0)
                            between = std::format(" Between it and the shared segment before, the playlist lists {} and the MPD {} "
                                                  "that the other does not.", plural(static_cast<std::size_t>(miss_hls), "segment"),
                                                  plural(static_cast<std::size_t>(miss_dash), "segment"));
                        note(Severity::Error,
                             std::format("{}: from {} on, the playlist and the MPD put the same segments {} apart", h.label,
                                         base_name(s.uri), hls::format_seconds(std::fabs(delta - base))),
                             std::format("{} is at {} in the playlist and at {} in the MPD ({}).{}", base_name(s.uri),
                                         hls::format_clock(s.start), hls::format_clock(d.segments[static_cast<std::size_t>(j)].start - d0),
                                         d.label, between),
                             s.start);
                    }
                    base = delta;
                }
                prev_i = static_cast<int>(i);
                prev_j = j;
            }
            pr.only_dash = static_cast<int>(d.segments.size()) - static_cast<int>(dash_seen.size());
            if (steps > 5)
                note(Severity::Error, std::format("{}: {} more places where the two put the same segments apart", h.label, steps - 5), "");
            if (steps == 0 && (pr.only_dash > 0 || pr.only_hls > 0))
                note(Severity::Error,
                     std::format("{}: the playlist and the MPD do not list the same segments", h.label),
                     std::format("{} in the playlist alone, {} in the MPD alone ({}), at the start or the end: the shared ones are at "
                                 "the same times.", plural(static_cast<std::size_t>(pr.only_hls), "segment"),
                                 plural(static_cast<std::size_t>(pr.only_dash), "segment"), d.label));
        } else {
            // Two packagings: do they cut at the same times?
            std::vector<double> db;
            for (const auto& s : d.segments) db.push_back(s.start - d0);
            std::size_t same = 0;
            for (const auto& s : h.tl.segments) {
                const auto it = std::lower_bound(db.begin(), db.end(), s.start - kSame);
                same += it != db.end() && std::fabs(*it - s.start) <= kSame ? 1 : 0;
            }
            if (same != h.tl.segments.size())
                note(Severity::Info, std::format("{} and {} are cut at different times", h.label, d.label),
                     std::format("{} of the playlist's {} start where one of the MPD's {} does.", same,
                                 plural(h.tl.segments.size(), "segment"), plural(d.segments.size(), "segment")));
        }
    }

    // ── Periods against discontinuities ──────────────────────────────────────
    for (const Pair& pr : rep.pairs) {
        const HlsIn& h = in[static_cast<std::size_t>(pr.hls)];
        const DashTrack& d = rep.tracks[static_cast<std::size_t>(pr.dash)];
        if (h.kind != Track::Video || d.segments.empty()) continue;
        std::vector<double> disc, per;
        for (const auto& s : h.tl.segments)
            if (s.discontinuity && s.start > 0.0) disc.push_back(s.start);
        for (std::size_t j = 1; j < d.segments.size(); ++j)
            if (d.segments[j].period != d.segments[j - 1].period) per.push_back(d.segments[j].start - d.segments.front().start);
        if (disc.size() != per.size()) {
            add(Severity::Info, std::format("The playlist has {} discontinuit{}, the MPD {}", disc.size(), disc.size() == 1 ? "y" : "ies",
                                            plural(per.size() + 1, "Period")),
                "A Period boundary and a discontinuity both say that the timeline restarts; a packager may mark a splice in one "
                "format and run the timestamps on in the other.", pr.hls, pr.dash);
        } else {
            for (std::size_t k = 0; k < disc.size(); ++k) {
                const double dd = disc[k] - per[k];
                if (std::fabs(dd) <= kSame) continue;
                add(std::fabs(dd) > kOff ? Severity::Error : Severity::Warning,
                    std::format("Period {} starts {} {} than the playlist's discontinuity {}", k + 2, hls::format_seconds(std::fabs(dd)),
                                dd > 0 ? "earlier" : "later", k + 1),
                    std::format("At {} in the MPD, at {} in {}.", hls::format_clock(per[k]), hls::format_clock(disc[k]), h.label),
                    pr.hls, pr.dash, disc[k]);
            }
        }
        break;   // the first video pair speaks for the presentation
    }

    for (const int h : rep.hls_alone)
        if (in[static_cast<std::size_t>(h)].tl.ok)
            add(Severity::Info, std::format("{} has no counterpart in the MPD", in[static_cast<std::size_t>(h)].label), "", h, -1);
    for (const int t : rep.dash_alone) {
        const DashTrack& d = rep.tracks[static_cast<std::size_t>(t)];
        if (d.segments.empty())
            add(Severity::Info, std::format("{}: the MPD's addressing of its segments is not read here", d.label),
                "It is paired with no rendition.", -1, t);
        else
            add(Severity::Info, std::format("{} has no counterpart in the multivariant playlist", d.label), "", -1, t);
    }

    std::stable_sort(rep.findings.begin(), rep.findings.end(), [](const Finding& a, const Finding& b) { return a.sev < b.sev; });
    for (const auto& f : rep.findings) {
        rep.errors += f.sev == Severity::Error ? 1 : 0;
        rep.warnings += f.sev == Severity::Warning ? 1 : 0;
    }
    if (rep.compared && rep.errors == 0 && rep.warnings == 0) {
        int shared = 0;
        for (const auto& p : rep.pairs) shared += p.shared > 0 ? 1 : 0;
        rep.findings.push_back({ Severity::Ok, std::format("{} agree with the MPD", plural(rep.pairs.size(), "rendition")),
                                 shared > 0 ? std::format("Same lengths; {} of the pairs share their segments, each at the same time in both.", shared)
                                            : std::string("Same lengths."), -1, -1, kNaN });
    }
    return rep;
}

std::string report_json(const std::vector<HlsIn>& in, const Report& r, const std::string& hls_source,
                        const std::string& dash_source)
{
    const auto num = [](double v) { return std::isnan(v) ? std::string("null") : json::number(v); };
    const auto hl = [&](int i) { return i >= 0 ? json::quote(in[static_cast<std::size_t>(i)].label) : std::string("null"); };
    const auto dl = [&](int i) { return i >= 0 ? json::quote(r.tracks[static_cast<std::size_t>(i)].label) : std::string("null"); };
    std::string o = std::format("{{\n  \"hls\": {},\n  \"dash\": {},\n  \"compared\": {}, \"errors\": {}, \"warnings\": {},\n  \"pairs\": [",
                                json::quote(hls_source), json::quote(dash_source), r.compared ? "true" : "false", r.errors, r.warnings);
    for (std::size_t i = 0; i < r.pairs.size(); ++i) {
        const Pair& p = r.pairs[i];
        const HlsIn& h = in[static_cast<std::size_t>(p.hls)];
        const DashTrack& d = r.tracks[static_cast<std::size_t>(p.dash)];
        o += std::format("{}\n    {{\"hls\": {}, \"dash\": {}, \"paired_by\": {}, \"worst\": {}, \"hls_segments\": {}, \"dash_segments\": {}, "
                         "\"hls_duration\": {}, \"dash_duration\": {}, \"shared\": {}, \"only_hls\": {}, \"only_dash\": {}}}",
                         i ? "," : "", json::quote(h.label), json::quote(d.label), json::quote(p.how), json::quote(hls::severity_name(p.worst)),
                         h.tl.segments.size(), d.segments.size(), num(h.tl.total), num(d.total()), p.shared, p.only_hls, p.only_dash);
    }
    o += "\n  ],\n  \"hls_alone\": [";
    for (std::size_t i = 0; i < r.hls_alone.size(); ++i) o += (i ? ", " : "") + hl(r.hls_alone[i]);
    o += "],\n  \"dash_alone\": [";
    for (std::size_t i = 0; i < r.dash_alone.size(); ++i) o += (i ? ", " : "") + dl(r.dash_alone[i]);
    o += "],\n  \"findings\": [";
    for (std::size_t i = 0; i < r.findings.size(); ++i) {
        const Finding& f = r.findings[i];
        o += std::format("{}\n    {{\"severity\": {}, \"title\": {}, \"detail\": {}, \"hls\": {}, \"dash\": {}, \"time\": {}}}", i ? "," : "",
                         json::quote(hls::severity_name(f.sev)), json::quote(f.title), json::quote(f.detail), hl(f.hls), dl(f.dash), num(f.time));
    }
    o += "\n  ]\n}\n";
    return o;
}

} // namespace xman
