#pragma once

#include "VMAFPool.h"

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <optional>
#include <vector>
#include <mutex>
#include <thread>
#include <stop_token>
#include <atomic>

struct VariantStream;

// The swscale algorithms the distorted frames can be scaled to the
// reference's size with (work order section 1.3). Bicubic is what the
// analyzer uses unless told otherwise (DECISIONS.md D-024), the scaler
// FFmpeg's scale filter uses when it is given no flags=.
enum class VMAFScaler { Bilinear, Bicubic, Lanczos };

// The name of `s` as FFmpeg's scale filter takes it in flags=, e.g. "bicubic".
constexpr std::string_view vmaf_scaler_name(VMAFScaler s)
{
    switch (s) {
    case VMAFScaler::Bilinear: return "bilinear";
    case VMAFScaler::Bicubic:  return "bicubic";
    case VMAFScaler::Lanczos:  return "lanczos";
    }
    return "";
}

// The scaler vmaf_scaler_name() calls `name`, if there is one.
constexpr std::optional<VMAFScaler> vmaf_scaler_named(std::string_view name)
{
    for (VMAFScaler s : { VMAFScaler::Bilinear, VMAFScaler::Bicubic, VMAFScaler::Lanczos })
        if (vmaf_scaler_name(s) == name) return s;
    return std::nullopt;
}

// The libvmaf model the pairs are scored with (work order section 1.1): one
// of the linked libvmaf's built-in models, by version, or a model file.
// vmaf_v0.6.1 is what the analyzer uses unless told otherwise (DECISIONS.md
// D-025), as FFmpeg's libvmaf filter does.
struct VMAFModelChoice {
    std::string version = "vmaf_v0.6.1";   // built-in model; used when `path` is empty
    std::string path;                      // a libvmaf model file (JSON) instead
};

// The scoring settings an analysis used. Every result records them so that
// a report can state what produced its scores.
struct VMAFSettings {
    std::string model;            // the built-in model's version, or the model file's path as given
    std::string model_source;     // "built-in" or "file"
    std::string model_sha256;     // SHA-256 of the model file, lowercase hex; empty for a built-in model
    std::string scaler;           // swscale algorithm that scales the distorted frames to the reference size
    std::string pix_fmt;          // format both inputs are converted to before scoring
    int         bit_depth   = 0;  // bits per sample handed to libvmaf
    int         n_threads   = 0;  // libvmaf worker threads
    int         n_subsample = 0;  // libvmaf scores every n-th frame

    bool operator==(const VMAFSettings&) const = default;
};

// One input of a scored pair as the analyzer's decoder saw it. The stream
// fields are the decoder's right after opening, under FFmpeg's names
// (av_get_pix_fmt_name, av_color_space_name, ...; "unknown" when unnamed).
struct VMAFInputInfo {
    int         width  = 0;
    int         height = 0;
    std::string pix_fmt;
    std::string color_space;
    std::string color_range;
    std::string color_primaries;
    std::string color_trc;
    int         time_base_num = 0;   // stream time base the frame timestamps are in
    int         time_base_den = 0;
    bool        ended = false;       // decoding reached the end of the input
    // FFmpeg error that ended it, or the file its hls demuxer went on without
    // (src/VMAFSegments.h, DECISIONS.md D-055); empty = clean end or not ended
    std::string end_error;
};

// How one input's frames' color was converted before scoring, as FFmpeg's
// filter graph converts it (DECISIONS.md D-016, D-022, src/VMAFColor.h): the
// frames' matrix and range tags, the tags they were converted to, and whether
// that changed the matrix or the range of the pixels. One entry per distinct
// conversion, in the order the pairs first used it. Tags under FFmpeg's names.
struct VMAFColorConversion {
    std::string from_space;
    std::string from_range;
    std::string to_space;
    std::string to_range;
    bool        matrix_changed = false;
    bool        range_changed  = false;
    unsigned    first_index    = 0;   // first frame pair converted this way
    unsigned    pairs          = 0;   // frame pairs converted this way
};

// A frame that failed to pair by timestamp (DECISIONS.md D-028).
struct VMAFAlignmentFailure {
    std::string input;    // "reference" | "distorted"
    int64_t     index = 0;   // the frame's position in its input, from 0
    double      pts   = std::numeric_limits<double>::quiet_NaN();   // seconds; NaN without one
    std::string reason;   // vmafalign::reason_name(): "unmatched_reference", "extra_distorted",
                          // "duplicate_distorted", "no_timestamp", "after_discontinuity"
};

// One discontinuity sequence of an input (DECISIONS.md D-046), where it
// starts and how many frames it has (D-057): an input that lacks frames at
// the start of a sequence starts it later than the other input's of the same
// rank.
struct VMAFSequence {
    int64_t first_index = 0;   // its first frame's position in its input, from 0
    double  first_pts   = std::numeric_limits<double>::quiet_NaN();   // seconds; NaN without one
    int64_t frames      = 0;   // its frames the analysis read
};

// One libvmaf context of a pair: the pairs it scored, from first_index on.
// A new one starts after each gap in the reference's frames (D-028) and at
// each discontinuity sequence but the first (D-046).
struct VMAFContextRun {
    unsigned first_index = 0;
    unsigned pairs       = 0;

    bool operator==(const VMAFContextRun&) const = default;
};

// How the analysis paired the two inputs' frames by timestamp, as
// src/VMAFAlign.h says it does; the counts are of the frames it decided on
// before it stopped.
struct VMAFAlignment {
    std::string rule             = "reference-timeline";   // D-028's rule A
    // "input-start": each input's times from its own start, as `ffmpeg`
    // without -copyts measures them. "common": both inputs' timestamps as
    // they are, from timestamp zero, so that frames of equal timestamps pair
    // (VMAFTimeOrigin, D-133 (a)).
    std::string timestamp_origin = "input-start";
    std::string grid;             // "reference", or "distorted" when that frame rate is lower
    double      tolerance = std::numeric_limits<double>::quiet_NaN();   // seconds
    // Each input's frame rate ("30000/1001"; "0/1" when unknown), the PTS
    // in seconds its times are measured from (NaN: not known), and where
    // that came from: "container" (its start time), "video-stream" (the
    // video stream's start, in a format whose timestamps may be
    // discontinuous), "first-frame", or "zero" (a common origin); empty
    // when not known.
    std::string ref_frame_rate, dis_frame_rate;
    double      ref_start = std::numeric_limits<double>::quiet_NaN();
    double      dis_start = std::numeric_limits<double>::quiet_NaN();
    std::string ref_start_from, dis_start_from;
    // Each input's discontinuity sequences, in its order (D-057).
    std::vector<VMAFSequence> ref_sequences, dis_sequences;
    int64_t     paired              = 0;
    int64_t     unmatched_reference = 0;
    int64_t     extra_distorted     = 0;
    int64_t     duplicate_distorted = 0;
    int64_t     no_timestamp        = 0;
    int64_t     after_discontinuity = 0;
    int64_t     off_grid_reference  = 0;   // skipped by the coarser grid; not failures
    int64_t     off_grid_distorted  = 0;
    int64_t     discontinuities     = 0;
    int64_t     failed              = 0;
    double      failure_rate = std::numeric_limits<double>::quiet_NaN();   // failed / (paired + failed)
    double      threshold    = 0.0;        // vmafalign::kFailureThreshold
    bool        exceeded     = false;      // failure_rate > threshold
    double      discontinuity_jump = 0.0;  // seconds: a forward jump beyond it is a discontinuity
                                           // (vmafalign::kForwardJump), as is any backward step
    std::vector<VMAFAlignmentFailure> failures;
    std::vector<VMAFContextRun>       contexts;
    std::string warning;   // when exceeded; also in VMAFResult::warnings, and in the player's VMAF panel
};

// Settings, limits and extra recording for one pair. Default-constructed it
// is what start() and start_manifest() use.
// What the two inputs' times are measured from when their frames are paired
// by timestamp (D-133 (a)).
enum class VMAFTimeOrigin {
    // Each input from its own start, the start `ffmpeg` shifts it to zero by
    // without -copyts when its video stream alone is enabled: the
    // container's start time, and for a format whose timestamps may be
    // discontinuous (MPEG-TS, HLS) the video stream's (correct_input_start_times(),
    // fftools/ffmpeg_opt.c of FFmpeg 8.1.1). For two files that need not
    // share a clock: an explicit pair, a mezzanine.
    InputStart,
    // Both inputs' timestamps as they are, so that frames of equal
    // timestamps pair. For the rungs of one ladder, whose matching content
    // has matching timestamps (RFC 8216 section 6.2.4).
    Common,
};

struct VMAFOptions {
    unsigned        max_frames = 0;       // stop after this many frame pairs; 0 = until both inputs end
    bool            record_pts = false;   // fill VMAFResult::ref_pts, dis_pts, ref_index, dis_index
    VMAFTimeOrigin  origin     = VMAFTimeOrigin::InputStart;   // what the inputs' times are measured from
    VMAFScaler      scaler     = VMAFScaler::Bicubic;    // scales the distorted frames (D-024)
    VMAFModelChoice model;
    // Counted up by one for each frame pair scored, for a caller that watches
    // the analysis from another thread (vmafladder's memory limit); null = none.
    std::atomic<std::uint64_t>* scored = nullptr;
};

// One FFmpeg library and the version it reports at run time,
// "major.minor.micro".
struct VMAFLibraryVersion {
    std::string name;      // "libavutil"
    std::string version;   // "60.26.101"

    bool operator==(const VMAFLibraryVersion&) const = default;
};

// The FFmpeg libraries behind the analyzer's scores, with their run-time
// versions (avutil_version() and the like), in this order: libavutil,
// libavcodec, libavformat, libswscale, libavfilter. libavformat and
// libavcodec decode the inputs, libswscale converts the frames, and
// src/VMAFColor.h follows libavfilter's negotiation; its rules are those of
// FFmpeg 8.1.1 (DECISIONS.md D-021).
std::vector<VMAFLibraryVersion> vmaf_ffmpeg_libraries();

// The settings an analysis with `opts` scores with, as VMAFResult::settings
// records them, but for a model file's SHA-256, which only the analysis
// reads: empty here.
VMAFSettings vmaf_settings(const VMAFOptions& opts);

// Per-variant (or single-file) VMAF result.
struct VMAFResult {
    std::string  ref_url;
    std::string  dis_url;
    std::string  label;          // human-readable: "720p  2.0 Mbps" or "Analysis"
    int          width     = 0;
    int          height    = 0;
    int64_t      bandwidth = 0;  // bits/sec from manifest; 0 for single-file mode
    // pooled.mean, .min and .p5 once scored, for the player's VMAF panel and
    // write_json; -1 until then.
    double       vmaf_mean = -1.0;
    double       vmaf_min  = -1.0;
    double       vmaf_p5   = -1.0;   // 5th-percentile score
    VMAFPooled   pooled;             // every pooled value (DECISIONS.md D-027); NaN until scored
    std::vector<double> per_frame;   // per-frame scores; empty until done
    bool         done  = false;
    std::string  error;              // non-empty on failure

    VMAFSettings  settings;
    VMAFInputInfo ref_info;
    VMAFInputInfo dis_info;
    std::string   score_error;       // first libvmaf call that failed while scoring; empty = none
    std::vector<VMAFColorConversion> dis_conversions;
    // The reference's, when its frames aren't yuv420p and FFmpeg's graph
    // converts them too (vmafcolor::converts_reference); empty for a yuv420p
    // reference, which is used as it is.
    std::vector<VMAFColorConversion> ref_conversions;
    // What can make these scores differ from those of FFmpeg's section 5
    // graph although the analysis succeeded, each said once: frames in a
    // pixel format whose conversion isn't checked against FFmpeg's
    // (vmafcolor::verified), and a failure rate of the pairing above its
    // threshold (alignment.warning). Empty = nothing known.
    std::vector<std::string> warnings;
    VMAFAlignment alignment;
    // With VMAFOptions::record_pts: the best-effort PTS (seconds) of the
    // reference and distorted frame scored at each index of per_frame
    // (NaN = the frame had no timestamp), and their positions in their
    // inputs, from 0.
    std::vector<double>  ref_pts;
    std::vector<double>  dis_pts;
    std::vector<int64_t> ref_index;
    std::vector<int64_t> dis_index;
};

// Offline VMAF analyzer.
//
// Runs decode + libvmaf scoring in a background jthread. The two inputs'
// frames are paired by timestamp (src/VMAFAlign.h, DECISIONS.md D-028).
// For single-file mode: start(ref, dis)
// For manifest mode:    start_manifest(variants) — highest-bandwidth is reference.
// Headless (no thread): analyze(ref, dis, opts)
//
// Thread-safe: results() may be called at any time from any thread.
// JSON report is written via write_json() only when all pairs are done.
class VMAFAnalyzer {
public:
    VMAFAnalyzer()  = default;
    ~VMAFAnalyzer() { cancel(); }

    VMAFAnalyzer(const VMAFAnalyzer&)            = delete;
    VMAFAnalyzer& operator=(const VMAFAnalyzer&) = delete;

    // Start analysis of one ref+dis pair.
    void start(std::string ref_url, std::string dis_url, int64_t bandwidth_hint = 0);

    // Start analysis of HLS manifest variants vs the highest-bandwidth one.
    void start_manifest(const std::vector<VariantStream>& variants);

    // Score one pair on the calling thread and return its result: the same
    // decoding and scoring as start(), plus what `opts` asks for. A stop
    // requested on `st` ends it as cancel() ends an analysis.
    static VMAFResult analyze(std::string ref_url, std::string dis_url,
                              const VMAFOptions& opts = {}, std::stop_token st = {});

    // Request cancellation and block until the worker exits.
    void cancel();

    bool  running()  const { return running_.load(); }
    float progress() const { return progress_.load(); }

    // Thread-safe snapshot of all results accumulated so far.
    std::vector<VMAFResult> results() const;

    // Write a JSON report to path.  Returns true on success.
    // Only call after all results are done (running() == false).
    bool write_json(const std::string& path) const;

private:
    std::jthread            worker_;
    std::atomic<bool>       running_{ false };
    std::atomic<float>      progress_{ 0.0f };
    mutable std::mutex      mtx_;
    std::vector<VMAFResult> results_;

    // Decode and score one pair; updates result in-place.
    // progress_total is updated from base to base+span during the analysis.
    static void analyze_pair(VMAFResult& result, std::stop_token st,
                             std::atomic<float>& progress_total,
                             float base, float span, const VMAFOptions& opts);
};
