// mpd_parse_bench — the sizes and the parse times of the XML and the JSON
// form of the same MPDs (DECISIONS.md D-141, its order of work; P-107). Not a
// tool of Mirage's: the harness of eval/json-mpd/run_parse.py, which gives it
// the list of documents, reads its table and writes the record
// (eval/json-mpd/README.md). Built like the tests, beside them.
//
//   mpd_parse_bench --root DIR --list FILE [--texts DIR] [--no-timing]
//                   [--now SECONDS] [--batch-seconds S] [--warmup N]
//                   [--min-batches N] [--min-seconds S]
//   mpd_parse_bench --describe
//
// --list names the XML MPDs, a path relative to --root a line. For each, in
// one process and one thread:
//
// Sizes, in bytes: the XML as it is read; the JSON as dashjson::to_json
// writes it, indented and compact (src/DashJson.h). With --texts the two JSON
// texts are written to DIR as <line number>.json and <line number>.compact.json,
// for the script to compress; nothing is compressed here, since the build
// links no zlib.
//
// Times, each operation repeated by the rule of tests/ParseBench.h and read
// from std::chrono::steady_clock:
//   xml_tree               pugixml reads the XML text into its tree
//                          (xml_document::load_buffer, the default options, as
//                          dash::parse_mpd calls it);
//   json_tree              json::parse reads the compact JSON text into its
//                          tree (src/JsonRead.h, as dashjson::to_xml calls it);
//   xml_model              dash::parse_mpd on the XML text (src/DashMpd.h);
//   json_model_convention  dashjson::to_xml on the compact JSON text with the
//                          naming convention, then dash::parse_mpd on what it
//                          wrote: how mirage_dashcheck and mirage_crosscheck
//                          read a JSON MPD;
//   json_model_table       the same with the table of the MPD schema
//                          (dashjson::schema_model()): how mirage_mpdjson
//                          check reads one;
//   xml_to_json            dashjson::to_json on the XML text, compact.
// What is timed is the making of the result. The results of a batch are kept
// until the clock is read again and destroyed before the next batch, outside
// the timed region; what an operation makes and drops on its way (the pugixml
// document inside dash::parse_mpd, the JSON tree and the XML text inside the
// two json_model operations) is destroyed inside it. Nothing is subtracted
// for the two readings of the clock.
//
// Checked for every document, outside the timed regions: both conversions
// succeed; the pugixml document has a root element and the JSON tree is a
// non-empty object; and the model dash::parse_mpd reads from the JSON MPD,
// each way, is compared with the one it reads from the XML MPD
// (mpdjsoncli::compare). The table has how many fields differ and how many of
// them are segment_alignment or subsegment_alignment; the script decides what
// that may be.
//
// The table is written to standard output, a row a document, tab-separated.
// Exit status 0; 2 for a command line or a file that cannot be used; 1 for a
// document that fails a check.

#include "DashJson.h"
#include "DashJsonModel.h"
#include "DashMpd.h"
#include "JsonRead.h"
#include "MpdJsonCli.h"
#include "ParseBench.h"

#include <pugixml.hpp>

#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef __APPLE__
#include <pthread/qos.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

std::uint64_t ns_between(Clock::time_point a, Clock::time_point b)
{
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count());
}

// One operation by the rule: `op()` makes the result; the results of a batch
// are destroyed when the clock has been read, before the next batch starts.
template <class Op>
parsebench::Timing time_op(const parsebench::Rule& rule, Op&& op)
{
    std::vector<std::invoke_result_t<Op&>> keep;
    return parsebench::measure(rule, [&](std::uint64_t k) {
        keep.clear();
        keep.reserve(static_cast<std::size_t>(k));
        const Clock::time_point t0 = Clock::now();
        for (std::uint64_t i = 0; i < k; ++i) keep.push_back(op());
        const Clock::time_point t1 = Clock::now();
        return ns_between(t0, t1);
    });
}

bool read_file(const std::string& path, std::string& out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !f.bad();
}

bool write_file(const std::string& path, const std::string& text)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
    f.close();
    return !f.fail();
}

template <class T>
bool number(std::string_view s, T& out)
{
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc() && end == s.data() + s.size();
}

// The smallest step between two readings of the clock, in nanoseconds, over
// a hundred thousand pairs of readings.
std::uint64_t clock_step_ns()
{
    std::uint64_t step = 0;
    for (int i = 0; i < 100000; ++i) {
        const Clock::time_point a = Clock::now();
        Clock::time_point b = Clock::now();
        while (b == a) b = Clock::now();
        const std::uint64_t d = ns_between(a, b);
        if (step == 0 || d < step) step = d;
    }
    return step;
}

int describe()
{
    const parsebench::Rule rule;
    std::string out;
    out += std::format("pugixml: PUGIXML_VERSION {}\n", PUGIXML_VERSION);
    out += std::format("clock: std::chrono::steady_clock, period {}/{} s, is_steady {}\n", Clock::period::num,
                       Clock::period::den, Clock::is_steady ? "true" : "false");
    out += std::format("clock: the smallest step between two readings, of 100000 pairs: {} ns\n", clock_step_ns());
#ifdef __VERSION__
    out += std::format("compiled by: {}\n", __VERSION__);
#endif
#ifdef __OPTIMIZE__
    out += "compiled with optimisation: yes (__OPTIMIZE__)\n";
#else
    out += "compiled with optimisation: no (__OPTIMIZE__ is not defined)\n";
#endif
#ifdef NDEBUG
    out += "assertions: off (NDEBUG)\n";
#else
    out += "assertions: on (NDEBUG is not defined)\n";
#endif
    out += std::format("the rule's defaults: --batch-seconds {} --warmup {} --min-batches {} --min-seconds {}; at most {} "
                       "repetitions in a batch and {} batches\n",
                       rule.batch_seconds, rule.warmup, rule.min_batches, rule.min_seconds, rule.max_batch,
                       rule.max_batches);
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}

constexpr char kUsage[] =
    "usage: mpd_parse_bench --root DIR --list FILE [--texts DIR] [--no-timing]\n"
    "                       [--now SECONDS] [--batch-seconds S] [--warmup N]\n"
    "                       [--min-batches N] [--min-seconds S]\n"
    "       mpd_parse_bench --describe\n"
    "The harness of eval/json-mpd/run_parse.py (eval/json-mpd/README.md).\n";

struct ModelCheck {
    std::size_t differences = 0;
    std::size_t alignment   = 0;   // those of segment_alignment or subsegment_alignment
};

ModelCheck check_model(const dash::Mpd& xml, const dash::Mpd& json)
{
    ModelCheck c;
    for (const mpdjsoncli::Difference& d : mpdjsoncli::compare(xml, json)) {
        ++c.differences;
        if (d.where.ends_with(": segment_alignment") || d.where.ends_with(": subsegment_alignment")) ++c.alignment;
    }
    return c;
}

const char* const kOperations[] = { "xml_tree", "json_tree", "xml_model", "json_model_convention", "json_model_table",
                                    "xml_to_json" };

} // namespace

int main(int argc, char** argv)
{
    std::string root, list, texts;
    bool timing = true;
    double now = std::nan("");
    parsebench::Rule rule;
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "--describe") return describe();
        if (a == "--no-timing") timing = false;
        else if (a == "--root" && more) root = argv[++i];
        else if (a == "--list" && more) list = argv[++i];
        else if (a == "--texts" && more) texts = argv[++i];
        else if (a == "--now" && more && number(argv[i + 1], now)) ++i;
        else if (a == "--batch-seconds" && more && number(argv[i + 1], rule.batch_seconds)) ++i;
        else if (a == "--warmup" && more && number(argv[i + 1], rule.warmup)) ++i;
        else if (a == "--min-batches" && more && number(argv[i + 1], rule.min_batches)) ++i;
        else if (a == "--min-seconds" && more && number(argv[i + 1], rule.min_seconds)) ++i;
        else {
            std::fputs(kUsage, stderr);
            return 2;
        }
    }
    if (root.empty() || list.empty() || rule.warmup < 0 || rule.min_batches < 1 || !(rule.batch_seconds >= 0.0) ||
        !(rule.min_seconds >= 0.0)) {
        std::fputs(kUsage, stderr);
        return 2;
    }

    // Every document is read before the first operation is timed.
    std::vector<std::string> names, documents;
    {
        std::string all;
        if (!read_file(list, all)) {
            std::fprintf(stderr, "mpd_parse_bench: %s cannot be read\n", list.c_str());
            return 2;
        }
        std::size_t at = 0;
        while (at < all.size()) {
            std::size_t end = all.find('\n', at);
            if (end == std::string::npos) end = all.size();
            if (end > at) names.emplace_back(all, at, end - at);
            at = end + 1;
        }
        for (const std::string& name : names) {
            documents.emplace_back();
            if (!read_file(root + "/" + name, documents.back())) {
                std::fprintf(stderr, "mpd_parse_bench: %s under %s cannot be read\n", name.c_str(), root.c_str());
                return 2;
            }
        }
    }

    if (timing) {
#ifdef __APPLE__
        // The scheduler is asked to treat the thread as the one a user waits for.
        // No core is chosen: this program has no say in that.
        const int status = pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
        std::fprintf(stderr, "mpd_parse_bench: quality-of-service class user-interactive asked for the thread, status %d\n",
                     status);
#else
        std::fprintf(stderr, "mpd_parse_bench: no scheduling class asked for the thread\n");
#endif
        std::fprintf(stderr,
                     "mpd_parse_bench: the rule: a batch of at least %g s, %d batches of warm-up, at least %d batches "
                     "and %g s counted\n",
                     rule.batch_seconds, rule.warmup, rule.min_batches, rule.min_seconds);
    }

    std::string header = "vector\txml_bytes\tjson_indented_bytes\tjson_compact_bytes\tmodel_read"
                         "\tmodel_convention_differences\tmodel_convention_alignment"
                         "\tmodel_table_differences\tmodel_table_alignment";
    if (timing)
        for (const char* op : kOperations)
            header += std::format("\t{0}_min_ns\t{0}_median_ns\t{0}_batch\t{0}_batches\t{0}_repetitions", op);
    header += "\n";
    std::fwrite(header.data(), 1, header.size(), stdout);

    const dashjson::Model& convention = dashjson::naming_convention();
    const dashjson::Model& table      = dashjson::schema_model();

    for (std::size_t n = 0; n < names.size(); ++n) {
        const std::string& name = names[n];
        const std::string& xml  = documents[n];
        const std::string  base = "https://vectors.invalid/" + name;
        const auto fail = [&](const std::string& what) {
            std::fprintf(stderr, "mpd_parse_bench: %s: %s\n", name.c_str(), what.c_str());
            return 1;
        };

        const dashjson::ConvertedJson indented = dashjson::to_json(xml, dashjson::JsonLayout::Indented);
        const dashjson::ConvertedJson compact  = dashjson::to_json(xml, dashjson::JsonLayout::Compact);
        if (!indented.ok) return fail("to_json, indented: " + dashjson::error_text(indented));
        if (!compact.ok) return fail("to_json, compact: " + dashjson::error_text(compact));
        const std::string& json = compact.json;
        if (!texts.empty()) {
            const std::string stem = std::format("{}/{:06}", texts, n + 1);
            if (!write_file(stem + ".json", indented.json) || !write_file(stem + ".compact.json", json)) {
                std::fprintf(stderr, "mpd_parse_bench: %s.json cannot be written\n", stem.c_str());
                return 2;
            }
        }

        // The operations, as they are timed below.
        const auto xml_tree = [&] {
            auto doc = std::make_unique<pugi::xml_document>();
            doc->load_buffer(xml.data(), xml.size());
            return doc;
        };
        const auto json_tree = [&] {
            json::Error err;
            return json::parse(json, err, json::kMaxDepth, json::BigIntegers::AsText);
        };
        const auto xml_model = [&] { return dash::parse_mpd(xml, base, now); };
        const auto json_model_convention = [&] {
            const dashjson::Converted c = dashjson::to_xml(json, convention);
            return dash::parse_mpd(c.xml, base, now);
        };
        const auto json_model_table = [&] {
            const dashjson::Converted c = dashjson::to_xml(json, table);
            return dash::parse_mpd(c.xml, base, now);
        };
        const auto xml_to_json = [&] { return dashjson::to_json(xml, dashjson::JsonLayout::Compact); };

        // The checks, outside the timed regions.
        {
            const auto doc = xml_tree();
            if (!doc->document_element()) return fail("pugixml read no root element");
            const auto tree = json_tree();
            if (!tree || !tree->object() || tree->object()->empty()) return fail("the JSON tree is not a non-empty object");
        }
        const dashjson::Converted by_convention = dashjson::to_xml(json, convention);
        const dashjson::Converted by_table      = dashjson::to_xml(json, table);
        if (!by_convention.ok) return fail("to_xml, the naming convention: " + dashjson::error_text(by_convention));
        if (!by_table.ok) return fail("to_xml, the table: " + dashjson::error_text(by_table));
        const dash::Mpd  model = xml_model();
        const ModelCheck mc    = check_model(model, dash::parse_mpd(by_convention.xml, base, now));
        const ModelCheck mt    = check_model(model, dash::parse_mpd(by_table.xml, base, now));

        std::string row = std::format("{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}", name, xml.size(), indented.json.size(),
                                      json.size(), model.ok ? "yes" : "no", mc.differences, mc.alignment,
                                      mt.differences, mt.alignment);
        if (timing) {
            // One after the other, in the order of kOperations.
            std::vector<parsebench::Timing> timings;
            timings.push_back(time_op(rule, xml_tree));
            timings.push_back(time_op(rule, json_tree));
            timings.push_back(time_op(rule, xml_model));
            timings.push_back(time_op(rule, json_model_convention));
            timings.push_back(time_op(rule, json_model_table));
            timings.push_back(time_op(rule, xml_to_json));
            for (const parsebench::Timing& t : timings)
                row += std::format("\t{:.1f}\t{:.1f}\t{}\t{}\t{}", t.min_ns, t.median_ns, t.batch, t.batches, t.repetitions);
        }
        row += "\n";
        std::fwrite(row.data(), 1, row.size(), stdout);
        std::fflush(stdout);
    }
    return 0;
}
