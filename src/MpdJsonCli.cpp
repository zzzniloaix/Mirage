#include "MpdJsonCli.h"

#include "DashJson.h"
#include "DashJsonModel.h"
#include "DashJsonPatch.h"
#include "DashXmlCompare.h"
#include "HlsConformProbe.h"
#include "JsonText.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <stop_token>
#include <string_view>

namespace mpdjsoncli {

namespace {

// ── The comparison ───────────────────────────────────────────────────────────

class Comparison {
public:
    explicit Comparison(std::vector<Difference>& out) : out_(out) {}

    void text(const std::string& where, const std::string& a, const std::string& b)
    {
        if (a != b) out_.push_back({ where, json::quote(a), json::quote(b) });
    }
    template <class T>
    void whole(const std::string& where, T a, T b)
    {
        if (a != b) out_.push_back({ where, std::format("{}", a), std::format("{}", b) });
    }
    void flag(const std::string& where, bool a, bool b)
    {
        if (a != b) out_.push_back({ where, a ? "true" : "false", b ? "true" : "false" });
    }
    void real(const std::string& where, double a, double b)
    {
        if (a == b || (std::isnan(a) && std::isnan(b))) return;
        out_.push_back({ where, std::format("{}", a), std::format("{}", b) });
    }
    void range(const std::string& where, const dash::ByteRange& a, const dash::ByteRange& b)
    {
        if (a.offset == b.offset && a.length == b.length) return;
        const auto show = [](const dash::ByteRange& r) {
            return r.whole() ? std::string("none") : std::format("{} bytes from {}", r.length, r.offset);
        };
        out_.push_back({ where, show(a), show(b) });
    }
    // The lengths of two lists; returns how many items both have.
    std::size_t count(const std::string& where, std::size_t a, std::size_t b)
    {
        whole(where, a, b);
        return std::min(a, b);
    }
    void texts(const std::string& where, const std::vector<std::string>& a, const std::vector<std::string>& b)
    {
        const std::size_t n = count(where, a.size(), b.size());
        for (std::size_t i = 0; i < n; ++i) text(std::format("{}[{}]", where, i), a[i], b[i]);
    }
    void descriptors(const std::string& where, const std::vector<dash::Descriptor>& a, const std::vector<dash::Descriptor>& b)
    {
        const std::size_t n = count(where, a.size(), b.size());
        for (std::size_t i = 0; i < n; ++i) {
            text(std::format("{}[{}]: scheme", where, i), a[i].scheme, b[i].scheme);
            text(std::format("{}[{}]: value", where, i), a[i].value, b[i].value);
        }
    }
    void segment(const std::string& where, const dash::SegmentRef& a, const dash::SegmentRef& b)
    {
        text(where + ": uri", a.uri, b.uri);
        range(where + ": range", a.range, b.range);
        whole(where + ": number", a.number, b.number);
        whole(where + ": time", a.time, b.time);
        whole(where + ": duration", a.duration, b.duration);
        real(where + ": start", a.start, b.start);
        real(where + ": seconds", a.seconds, b.seconds);
        whole(where + ": sap_type", a.sap_type, b.sap_type);
    }
    void segments(const std::string& where, const std::vector<dash::SegmentRef>& a, const std::vector<dash::SegmentRef>& b)
    {
        const std::size_t n = std::min(a.size(), b.size());
        if (a.size() == b.size()) {
            for (std::size_t i = 0; i < n; ++i) segment(std::format("{}[{}]", where, i), a[i], b[i]);
            return;
        }
        whole(where, a.size(), b.size());
        // The first one that differs: those after it are one off.
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t before = out_.size();
            segment(std::format("{}[{}]", where, i), a[i], b[i]);
            if (out_.size() != before) return;
        }
    }

private:
    std::vector<Difference>& out_;
};

std::string joined(const std::vector<int>& v)
{
    std::string s;
    for (const int i : v) s += std::format("{}{}", s.empty() ? "" : ",", i);
    return s;
}

// ── The program ──────────────────────────────────────────────────────────────

// The most this program reads of one MPD. A text cut short is not converted:
// its end would be taken for an error of the MPD's.
constexpr std::int64_t kMaxMpdBytes = 64 * 1024 * 1024;

// The text at `url` (HTTP(S) or a local path), whole.
bool fetch_text(const std::string& url, std::string& text, std::string& final_url, std::string& err)
{
    std::stop_source stop;
    std::atomic<std::int64_t> received{ 0 };
    conformprobe::Fetched f = conformprobe::fetch(url, -1, -1, kMaxMpdBytes, stop.get_token(), received);
    if (!f.ok()) {
        err += std::format("mirage_mpdjson: cannot fetch {}: {}\n", url, f.error);
        return false;
    }
    if (f.total > kMaxMpdBytes || static_cast<std::int64_t>(f.body.size()) >= kMaxMpdBytes) {
        err += std::format("mirage_mpdjson: {} is larger than {} MiB: not read\n", url, kMaxMpdBytes / (1024 * 1024));
        return false;
    }
    text = std::move(f.body);
    final_url = f.final_url.empty() ? url : f.final_url;
    return true;
}

// The conversion's notes, a line each after `lead`.
void print_notes(const std::vector<dashjson::Note>& notes, std::string_view lead, std::string& to)
{
    for (const auto& n : notes) to += std::format("{}conversion note, {}: {}\n", lead, n.path.empty() ? "the root" : n.path, n.what);
}

std::string problems_of(const dash::Mpd& m)
{
    std::string why;
    for (const auto& p : m.problems) why += (why.empty() ? "" : "; ") + p;
    return why.empty() ? "not an MPD" : why;
}

std::string summary(const dash::Mpd& m)
{
    std::size_t segments = 0;
    for (const auto& r : m.reps) segments += r.segments.size();
    const auto plural = [](std::size_t n, std::string_view what) { return std::format("{} {}{}", n, what, n == 1 ? "" : "s"); };
    return std::format("{} MPD, {}, {}, {}, {}", m.dynamic ? "dynamic" : "static", plural(m.periods.size(), "Period"),
                       plural(m.sets.size(), "AdaptationSet"), plural(m.reps.size(), "Representation"),
                       plural(segments, "segment"));
}

// `text` to standard output, or to the file `out_path`.
int write_out(const std::string& text, const std::string& out_path, std::string& out, std::string& err)
{
    if (out_path.empty()) {
        out += text;
        return 0;
    }
    std::ofstream f(out_path, std::ios::binary);
    f << text;
    f.close();
    if (!f) {
        err += std::format("mirage_mpdjson: cannot write {}\n", out_path);
        return 2;
    }
    return 0;
}

int to_xml(const std::string& url, const std::string& out_path, std::string& out, std::string& err)
{
    std::string text, final_url;
    if (!fetch_text(url, text, final_url, err)) return 2;
    if (!dashjson::looks_like_json(text)) {
        err += std::format("mirage_mpdjson: {} is not a JSON MPD: its text does not start with '{{'\n", url);
        return 2;
    }
    dashjson::Converted c = dashjson::to_xml(text, dashjson::schema_model());
    if (!c.ok) {
        err += std::format("mirage_mpdjson: {}: {}\n", url, dashjson::error_text(c));
        return 2;
    }
    print_notes(c.notes, "mirage_mpdjson: ", err);
    // The draft and what the order of the elements is, after the XML declaration.
    const std::string comment = std::format(
        "<!-- Converted by mirage_mpdjson from a JSON MPD: DASH-IF JSON Representation of DASH MPD, draft {} "
        "(commit {}). Attributes and child elements are told apart, and child elements ordered, by the MPD schema "
        "of that tag; what the schema does not declare follows, in the order of the JSON text. -->\n",
        dashjson::kDraftTag, dashjson::kDraftCommit);
    c.xml.insert(c.xml.find('\n') + 1, comment);
    return write_out(c.xml, out_path, out, err);
}

int to_json(const std::string& url, const std::string& out_path, std::string& out, std::string& err)
{
    std::string text, final_url;
    if (!fetch_text(url, text, final_url, err)) return 2;
    if (dashjson::looks_like_json(text)) {
        err += std::format("mirage_mpdjson: {} is a JSON MPD already: to-json takes an XML MPD\n", url);
        return 2;
    }
    const dashjson::ConvertedJson c = dashjson::to_json(text);
    if (!c.ok) {
        err += std::format("mirage_mpdjson: {}: {}\n", url, dashjson::error_text(c));
        return 2;
    }
    print_notes(c.notes, "mirage_mpdjson: ", err);
    return write_out(c.json, out_path, out, err);
}

// The structural level of check: the XML MPD against the XML the JSON MPD
// converts to, as trees (src/DashXmlCompare.h). Returns the exit status.
int structure(const std::string& xml_text, const std::string& converted, std::string& out, std::string& err)
{
    const dashjson::XmlComparison c = dashjson::compare_xml(xml_text, converted);
    if (!c.ok) {
        err += std::format("mirage_mpdjson: the structure was not compared: {}: {}\n", c.where, c.why);
        return 2;
    }
    if (c.differences.empty()) {
        out += "structure: 0 differences: the same elements, attributes and text\n";
    } else {
        // The classes in the order they first appear, each with its count.
        std::vector<std::pair<std::string, int>> classes;
        for (const auto& d : c.differences) {
            auto it = std::find_if(classes.begin(), classes.end(), [&](const auto& k) { return k.first == d.kind; });
            if (it == classes.end()) classes.emplace_back(d.kind, 1);
            else ++it->second;
        }
        std::string by_class;
        for (const auto& [kind, n] : classes) by_class += std::format("{}{} {}", by_class.empty() ? "" : ", ", kind, n);
        out += std::format("structure: {} difference{} ({})\n", c.differences.size(), c.differences.size() == 1 ? "" : "s",
                           by_class);
    }
    if (c.equal_boolean + c.equal_number + c.equal_space > 0)
        out += std::format("structure: equal by type, written differently: boolean {}, number {}, white space {}\n",
                           c.equal_boolean, c.equal_number, c.equal_space);
    for (const auto& d : c.differences)
        out += std::format("STRUCT  {}  {}: {} (XML), {} (JSON)\n", d.kind, d.where, d.first, d.second);
    return c.differences.empty() ? 0 : 1;
}

int check(const std::string& xml_url, const std::string& json_url, bool model, bool tree, std::string& out, std::string& err)
{
    std::string xml_text, json_text, xml_final, json_final;
    if (!fetch_text(xml_url, xml_text, xml_final, err) || !fetch_text(json_url, json_text, json_final, err)) return 2;
    if (dashjson::looks_like_json(xml_text)) {
        err += std::format("mirage_mpdjson: {} is a JSON MPD: check takes the XML MPD first, then the JSON MPD\n", xml_url);
        return 2;
    }
    if (!dashjson::looks_like_json(json_text)) {
        err += std::format("mirage_mpdjson: {} is not a JSON MPD: its text does not start with '{{'\n", json_url);
        return 2;
    }
    dashjson::Converted c = dashjson::to_xml(json_text, dashjson::schema_model());
    if (!c.ok) {
        err += std::format("mirage_mpdjson: {}: {}\n", json_url, dashjson::error_text(c));
        return 2;
    }
    // The worse of the levels' statuses: 2 not compared, 1 differences, 0 the same.
    int status = 0;
    if (!model) {
        out += std::format("{}\n{}\n", xml_url, json_url);
        out += std::format("the second is {}\n", dashjson::input_line());
        print_notes(c.notes, "  ", out);
        return structure(xml_text, c.xml, out, err);
    }
    // Both against the XML MPD's address and at one clock, so that the
    // addresses and a dynamic MPD's segments differ only if the MPDs do.
    const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
    const dash::Mpd a = dash::parse_mpd(xml_text, xml_final, now);
    if (!a.ok) {
        err += std::format("mirage_mpdjson: {} is not read as an MPD: {}\n", xml_url, problems_of(a));
        if (!tree) return 2;
        status = 2;
        out += std::format("{}\n{}\n", xml_url, json_url);
        out += std::format("the second is {}\n", dashjson::input_line());
        print_notes(c.notes, "  ", out);
    } else {
        const dash::Mpd b = dash::parse_mpd(c.xml, xml_final, now);
        const std::vector<Difference> diffs = compare(a, b);

        out += std::format("{}\n{}\n", xml_url, json_url);
        out += std::format("the second is {}\n", dashjson::input_line());
        print_notes(c.notes, "  ", out);
        out += std::format("XML:  {}\nJSON: {}\n", summary(a), b.ok ? summary(b) : "not read as an MPD: " + problems_of(b));
        if (diffs.empty()) {
            out += "0 differences: the two describe the same presentation\n";
        } else {
            out += std::format("{} difference{}\n", diffs.size(), diffs.size() == 1 ? "" : "s");
            for (const auto& d : diffs) out += std::format("DIFF  {}: {} (XML), {} (JSON)\n", d.where, d.xml, d.json);
            status = 1;
        }
    }
    if (tree) status = std::max(status, structure(xml_text, c.xml, out, err));
    return status;
}

// A JSON MPD patch applied to a JSON MPD (src/DashJsonPatch.h). Returns the
// exit status: 0 patched, 1 the patch refused, 2 one of the two is not what
// the subcommand takes.
int patch(const std::string& mpd_url, const std::string& patch_url, const std::string& out_path, std::string& out, std::string& err)
{
    std::string mpd_text, patch_text, final_url;
    if (!fetch_text(mpd_url, mpd_text, final_url, err) || !fetch_text(patch_url, patch_text, final_url, err)) return 2;
    if (!dashjson::looks_like_json(mpd_text)) {
        err += std::format("mirage_mpdjson: {} is not a JSON MPD: its text does not start with '{{'\n", mpd_url);
        return 2;
    }
    const dashjson::Patched p = dashjson::apply_patch(mpd_text, patch_text);
    for (const auto& n : p.notes)
        err += std::format("mirage_mpdjson: patch note{}: {}\n", n.path.empty() ? std::string() : ", " + n.path, n.what);
    if (!p.ok) {
        using dashjson::PatchRefusal;
        const bool of_mpd = p.refusal == PatchRefusal::MpdText || p.refusal == PatchRefusal::MpdDocument;
        // The reason's one word, for a script that counts refusals by their kind.
        err += std::format("mirage_mpdjson: {}: {} [{}]\n", of_mpd ? mpd_url : patch_url, dashjson::error_text(p),
                           dashjson::refusal_name(p.refusal));
        if (of_mpd || p.refusal == PatchRefusal::PatchText || p.refusal == PatchRefusal::PatchDocument) return 2;
        err += "mirage_mpdjson: the patch is refused whole: no operation is applied, and nothing is written\n";
        return 1;
    }
    return write_out(p.json, out_path, out, err);
}

} // namespace

std::string usage()
{
    return std::format(
        "usage: mirage_mpdjson to-xml [-o FILE] <JSON MPD>\n"
        "       mirage_mpdjson to-json [-o FILE] <XML MPD>\n"
        "       mirage_mpdjson check [--compare LEVEL] <XML MPD> <JSON MPD>\n"
        "       mirage_mpdjson patch [-o FILE] <JSON MPD> <JSON MPD patch>\n"
        "\n"
        "The JSON representation of an MPEG-DASH MPD, as the DASH-IF document \"JSON\n"
        "Representation of DASH MPD\" maps it: the Community Review draft v0.9, tag\n"
        "{} (commit {}) of Dash-Industry-Forum/dash-json-schema, and no other\n"
        "version. URL or path each. Types, arrays and the order of elements are\n"
        "those of the MPD schema of that tag.\n"
        "\n"
        "to-xml   writes the JSON MPD as an XML MPD, to standard output or to FILE.\n"
        "         Child elements come out in the order of the MPD schema; what the\n"
        "         schema does not declare follows, in the order of the JSON text.\n"
        "to-json  writes the XML MPD as a JSON MPD, to standard output or to FILE:\n"
        "         values by their type in the schema, an array where the schema\n"
        "         allows more than one element, the namespaces in \"$ns\".\n"
        "         What either conversion dropped or chose is noted on standard\n"
        "         error; what it cannot convert is refused, with the place.\n"
        "check    converts the JSON MPD in memory and compares it with the XML MPD,\n"
        "         at the level --compare names. Each difference is printed with\n"
        "         its place. The manifests only: no segment or Segment Index is\n"
        "         requested.\n"
        "patch    applies the JSON MPD patch to the JSON MPD and writes the patched\n"
        "         JSON MPD, to standard output or to FILE: the profile of the\n"
        "         draft's part \"MPD Patch Documents\". Selectors start at /MPD and\n"
        "         go by child steps, with one predicate a step ([n] from 1,\n"
        "         [@attribute='value'], [.='value']) and a last @attribute step;\n"
        "         the operations are add, replace and remove, applied in order on\n"
        "         the JSON itself. A patch outside the profile, or with an\n"
        "         operation that does not apply, is refused whole: the operation\n"
        "         (counted from 1), its selector and the reason are printed, and\n"
        "         nothing is written. The patched MPD must still convert as to-xml\n"
        "         converts; it is not validated against a schema.\n"
        "\n"
        "options:\n"
        "  -o FILE           to-xml, to-json, patch: write to FILE\n"
        "  --compare LEVEL   check: model (the default), structure or both\n"
        "      model      both read as mirage_dashcheck reads an MPD, and what they\n"
        "                 describe compared: the MPD's attributes, every Period,\n"
        "                 AdaptationSet and Representation, every segment's\n"
        "                 address, byte range, number, times and length (DIFF\n"
        "                 lines). Addresses are resolved against the XML MPD's, and\n"
        "                 a dynamic MPD's segments are listed at one clock.\n"
        "      structure  the two XML trees compared, also where the model above\n"
        "                 does not reach: events, descriptors' content, elements\n"
        "                 and attributes of other namespaces (STRUCT lines, each\n"
        "                 with its class). Equal: two forms of one value of its\n"
        "                 type (1 and true, 7.500 and 7.5, the white space of a\n"
        "                 list), the order of attributes, prefixes, comments.\n"
        "  --help\n"
        "\n"
        "exit status: 0 converted, patched, or compared and the same; 1 compared,\n"
        "differences found, or the patch refused; 2 not converted, not compared or\n"
        "not patched for another reason (usage, a file that cannot be fetched, an\n"
        "MPD that cannot be converted, an XML MPD that is not read, a patch that is\n"
        "not JSON or is no patch document)\n",
        dashjson::kDraftTag, dashjson::kDraftCommit);
}

std::vector<Difference> compare(const dash::Mpd& a, const dash::Mpd& b)
{
    std::vector<Difference> out;
    Comparison c(out);
    c.flag("MPD: ok", a.ok, b.ok);
    c.flag("MPD: dynamic", a.dynamic, b.dynamic);
    c.text("MPD: profiles", a.profiles, b.profiles);
    c.real("MPD: min_buffer_time", a.min_buffer_time, b.min_buffer_time);
    c.real("MPD: duration", a.duration, b.duration);
    c.real("MPD: max_segment_duration", a.max_segment_duration, b.max_segment_duration);
    c.real("MPD: availability_start", a.availability_start, b.availability_start);
    c.real("MPD: time_shift_buffer", a.time_shift_buffer, b.time_shift_buffer);
    c.real("MPD: now", a.now, b.now);
    c.texts("MPD: problems", a.problems, b.problems);

    const std::size_t periods = c.count("MPD: Periods", a.periods.size(), b.periods.size());
    for (std::size_t i = 0; i < periods; ++i) {
        const dash::Period& x = a.periods[i];
        const dash::Period& y = b.periods[i];
        const std::string at = std::format("Period[{}] (id {})", i, json::quote(x.id));
        c.text(at + ": id", x.id, y.id);
        c.real(at + ": start", x.start, y.start);
        c.real(at + ": duration", x.duration, y.duration);
    }

    const std::size_t sets = c.count("MPD: AdaptationSets", a.sets.size(), b.sets.size());
    for (std::size_t i = 0; i < sets; ++i) {
        const dash::AdaptationSet& x = a.sets[i];
        const dash::AdaptationSet& y = b.sets[i];
        const std::string at = std::format("AdaptationSet[{}] (Period {}, id {})", i, x.period, json::quote(x.id));
        c.whole(at + ": period", x.period, y.period);
        c.text(at + ": id", x.id, y.id);
        c.text(at + ": content_type", x.content_type, y.content_type);
        c.text(at + ": mime_type", x.mime_type, y.mime_type);
        c.text(at + ": lang", x.lang, y.lang);
        c.text(at + ": segment_alignment", x.segment_alignment, y.segment_alignment);
        c.text(at + ": subsegment_alignment", x.subsegment_alignment, y.subsegment_alignment);
        if (x.reps != y.reps) out.push_back({ at + ": reps", joined(x.reps), joined(y.reps) });
    }

    const std::size_t reps = c.count("MPD: Representations", a.reps.size(), b.reps.size());
    for (std::size_t i = 0; i < reps; ++i) {
        const dash::Representation& x = a.reps[i];
        const dash::Representation& y = b.reps[i];
        const std::string at = std::format("Representation[{}] (id {}, Period {}, AdaptationSet {})", i, json::quote(x.id),
                                           x.period, x.set);
        c.whole(at + ": period", x.period, y.period);
        c.whole(at + ": set", x.set, y.set);
        c.text(at + ": id", x.id, y.id);
        c.whole(at + ": bandwidth", x.bandwidth, y.bandwidth);
        c.text(at + ": mime_type", x.mime_type, y.mime_type);
        c.text(at + ": codecs", x.codecs, y.codecs);
        c.text(at + ": kind", hls::track_name(x.kind), hls::track_name(y.kind));
        c.whole(at + ": width", x.width, y.width);
        c.whole(at + ": height", x.height, y.height);
        c.text(at + ": frame_rate_text", x.frame_rate_text, y.frame_rate_text);
        c.real(at + ": frame_rate", x.frame_rate, y.frame_rate);
        c.whole(at + ": sar_num", x.sar_num, y.sar_num);
        c.whole(at + ": sar_den", x.sar_den, y.sar_den);
        c.whole(at + ": sampling_rate", x.sampling_rate, y.sampling_rate);
        c.whole(at + ": start_with_sap", x.start_with_sap, y.start_with_sap);
        c.whole(at + ": subsegment_sap", x.subsegment_sap, y.subsegment_sap);
        c.descriptors(at + ": essential", x.essential, y.essential);
        c.descriptors(at + ": supplemental", x.supplemental, y.supplemental);
        c.descriptors(at + ": channels", x.channels, y.channels);
        c.descriptors(at + ": protection", x.protection, y.protection);
        c.text(at + ": lang", x.lang, y.lang);
        c.text(at + ": addressing", dash::addressing_name(x.addressing), dash::addressing_name(y.addressing));
        c.whole(at + ": timescale", x.timescale, y.timescale);
        c.whole(at + ": pto", x.pto, y.pto);
        c.whole(at + ": duration", x.duration, y.duration);
        c.text(at + ": init_uri", x.init_uri, y.init_uri);
        c.range(at + ": init_range", x.init_range, y.init_range);
        c.text(at + ": index_uri", x.index_uri, y.index_uri);
        c.range(at + ": index_range", x.index_range, y.index_range);
        c.segments(at + ": segments", x.segments, y.segments);
        c.texts(at + ": problems", x.problems, y.problems);
    }
    return out;
}

int run(const std::vector<std::string>& args, std::string& out, std::string& err)
{
    for (const auto& a : args)
        if (a == "--help" || a == "-h") {
            out += usage();
            return 0;
        }
    if (args.empty()) {
        err += usage();
        return 2;
    }
    const std::string& command = args[0];
    if (command != "to-xml" && command != "to-json" && command != "check" && command != "patch") {
        err += std::format("mirage_mpdjson: unknown subcommand {}\n{}", command, usage());
        return 2;
    }
    std::vector<std::string> inputs;
    std::string out_path, level = "model";
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-o" && command != "check") {
            if (i + 1 >= args.size()) {
                err += "mirage_mpdjson: -o takes a file name\n";
                return 2;
            }
            out_path = args[++i];
        } else if (a == "--compare" && command == "check") {
            if (i + 1 >= args.size()) {
                err += "mirage_mpdjson: --compare takes model, structure or both\n";
                return 2;
            }
            level = args[++i];
            if (level != "model" && level != "structure" && level != "both") {
                err += std::format("mirage_mpdjson: --compare takes model, structure or both, not {}\n", level);
                return 2;
            }
        } else if (a.starts_with("-") && a.size() > 1) {
            err += std::format("mirage_mpdjson: unknown option {}\n{}", a, usage());
            return 2;
        } else {
            inputs.push_back(a);
        }
    }
    if (command == "to-xml") {
        if (inputs.size() != 1) {
            err += "mirage_mpdjson: to-xml takes one JSON MPD\n";
            return 2;
        }
        return to_xml(inputs[0], out_path, out, err);
    }
    if (command == "to-json") {
        if (inputs.size() != 1) {
            err += "mirage_mpdjson: to-json takes one XML MPD\n";
            return 2;
        }
        return to_json(inputs[0], out_path, out, err);
    }
    if (command == "patch") {
        if (inputs.size() != 2) {
            err += "mirage_mpdjson: patch takes a JSON MPD and a JSON MPD patch\n";
            return 2;
        }
        return patch(inputs[0], inputs[1], out_path, out, err);
    }
    if (inputs.size() != 2) {
        err += "mirage_mpdjson: check takes an XML MPD and a JSON MPD\n";
        return 2;
    }
    return check(inputs[0], inputs[1], level != "structure", level != "model", out, err);
}

} // namespace mpdjsoncli
