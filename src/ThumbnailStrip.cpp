#include "ThumbnailStrip.h"
#include "DashGate.h"
#include "Logger.h"
#include "UiFormat.h"
#include "UiTheme.h"
#include "ThumbPlan.h"
#include "FfOpen.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string_view>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}

// ── Shaders ───────────────────────────────────────────────────────────────────

// Background backing quad (gl_VertexID trick, NDC uniforms, no VBO).
static const char* kBgVert = R"glsl(
#version 410 core
uniform vec4 u_bg_rect;
void main() {
    float x = (gl_VertexID & 1) != 0 ? u_bg_rect.y : u_bg_rect.x;
    float y = (gl_VertexID & 2) != 0 ? u_bg_rect.w : u_bg_rect.z;
    gl_Position = vec4(x, y, 0.0, 1.0);
}
)glsl";

static const char* kBgFrag = R"glsl(
#version 410 core
uniform vec4 u_bg_color;
out vec4 frag_color;
void main() { frag_color = u_bg_color; }
)glsl";

// Thumbnail textured quad (gl_VertexID, NDC uniforms).
// v is flipped so row 0 of the uploaded RGB data maps to the top of the quad.
static const char* kThVert = R"glsl(
#version 410 core
uniform vec4 u_th_rect;  // xmin, xmax, ymin, ymax (NDC)
out vec2 v_uv;
void main() {
    float x = (gl_VertexID & 1) != 0 ? u_th_rect.y : u_th_rect.x;
    float y = (gl_VertexID & 2) != 0 ? u_th_rect.w : u_th_rect.z;
    float u = (gl_VertexID & 1) != 0 ? 1.0 : 0.0;
    float v = (gl_VertexID & 2) != 0 ? 0.0 : 1.0;  // flip v: row 0 = top
    v_uv = vec2(u, v);
    gl_Position = vec4(x, y, 0.0, 1.0);
}
)glsl";

static const char* kThFrag = R"glsl(
#version 410 core
in vec2 v_uv;
uniform sampler2D u_th_tex;
uniform float     u_th_highlight;  // 1.0 = nearest cursor, 0.0 = dimmed
out vec4 frag_color;
void main() {
    vec4 c = texture(u_th_tex, v_uv);
    c.rgb *= mix(0.55, 1.0, u_th_highlight);
    frag_color = c;
}
)glsl";

// ── Helpers ───────────────────────────────────────────────────────────────────

static GLuint compile_shader(GLenum type, const char* src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512]; glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        logger::error("ThumbnailStrip shader: {}", log);
        glDeleteShader(s); return 0;
    }
    return s;
}

static GLuint link_program(GLuint vert, GLuint frag)
{
    GLuint p = glCreateProgram();
    glAttachShader(p, vert); glAttachShader(p, frag);
    glLinkProgram(p);
    glDeleteShader(vert); glDeleteShader(frag);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512]; glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        logger::error("ThumbnailStrip program: {}", log);
        glDeleteProgram(p); return 0;
    }
    return p;
}

// ── ThumbnailStrip ────────────────────────────────────────────────────────────

ThumbnailStrip::~ThumbnailStrip()
{
    // Stop the background thread first (it may be pushing to pending_).
    decode_thread_ = {};

    for (auto& t : thumbs_)
        if (t.tex) glDeleteTextures(1, &t.tex);

    if (bg_program_)    glDeleteProgram(bg_program_);
    if (thumb_program_) glDeleteProgram(thumb_program_);
    if (bg_vao_)        glDeleteVertexArrays(1, &bg_vao_);
    if (thumb_vao_)     glDeleteVertexArrays(1, &thumb_vao_);
}

bool ThumbnailStrip::init(const std::string& url,
                           int video_stream_idx,
                           AVRational time_base,
                           double duration,
                           const VariantSource& variant,
                           const std::string& master)
{
    duration_        = duration;
    sample_stride_s_.store(thumbs::sample_stride(duration, kMaxThumbs));

    if (!compile_shaders()) { done_.store(true); return false; }

    glGenVertexArrays(1, &bg_vao_);
    glGenVertexArrays(1, &thumb_vao_);

    decode_thread_ = std::jthread([this, url, video_stream_idx, time_base, variant, master]
                                  (std::stop_token st) {
        decode_loop(st, url, video_stream_idx, time_base, variant, master);
    });

    return true;
}

bool ThumbnailStrip::init_empty(double duration)
{
    duration_ = duration;
    sample_stride_s_.store(thumbs::sample_stride(duration, kMaxThumbs));
    done_.store(true);
    if (!compile_shaders()) return false;
    glGenVertexArrays(1, &bg_vao_);
    glGenVertexArrays(1, &thumb_vao_);
    return true;
}

void ThumbnailStrip::upload_pending()
{
    // Take up to kUploadPerFrame decoded thumbnails; the rest wait a frame.
    std::vector<Decoded> batch;
    {
        std::lock_guard lock(pending_mtx_);
        while (!pending_.empty() && static_cast<int>(batch.size()) < kUploadPerFrame) {
            batch.push_back(std::move(pending_.front()));
            pending_.pop();
        }
    }
    if (batch.empty()) return;

    // RGB24 rows are 3*w bytes — not 4-aligned for most widths.
    GLint prev_align = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_align);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    for (Decoded& d : batch) {
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, d.w, d.h, 0,
                     GL_RGB, GL_UNSIGNED_BYTE, d.rgb.data());

        // Insert sorted by pts.
        Thumb t{ d.pts, tex, d.w, d.h };
        auto it = std::lower_bound(thumbs_.begin(), thumbs_.end(), t,
                                   [](const Thumb& a, const Thumb& b) {
                                       return a.pts < b.pts;
                                   });
        thumb_pts_.insert(thumb_pts_.begin() + (it - thumbs_.begin()), t.pts);
        thumbs_.insert(it, t);
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, prev_align);
}

bool ThumbnailStrip::all_uploaded() const
{
    if (!done_.load()) return false;
    std::lock_guard lock(pending_mtx_);
    return pending_.empty();
}

std::optional<ThumbnailStrip::ThumbRef>
ThumbnailStrip::nearest_at_or_before(double t, double max_gap) const
{
    const int i = ui::index_at_or_before(thumb_pts_, t, max_gap);
    if (i < 0) return std::nullopt;
    const Thumb& th = thumbs_[static_cast<std::size_t>(i)];
    return ThumbRef{ th.tex, th.w, th.h, th.pts };
}

double ThumbnailStrip::preview_max_gap() const
{
    return std::max(10.0, 3.0 * sample_stride_s_.load());
}

std::vector<double> ThumbnailStrip::keyframes_copy() const
{
    std::lock_guard lock(kf_pts_mtx_);
    return kf_pts_;
}

void ThumbnailStrip::draw(double scrub_pos, double start, double duration, int fb_w, int fb_h,
                           float bottom_off)
{
    if (thumbs_.empty() || duration <= 0.0 || fb_w <= 0 || fb_h <= 0) return;

    glViewport(0, 0, fb_w, fb_h);

    // ── Backing panel ─────────────────────────────────────────────────────────
    // Sits just above whatever UI is below (ImGui control bar, timeline, waveform).
    const float gap_px   = 2.0f;
    const float ymin_px  = bottom_off + gap_px;
    const float ymax_px  = ymin_px + static_cast<float>(kStripPx);

    auto px2x = [&](float px) { return px / static_cast<float>(fb_w) * 2.0f - 1.0f; };
    auto px2y = [&](float py) { return py / static_cast<float>(fb_h) * 2.0f - 1.0f; };

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(bg_program_);
    glUniform4f(u_bg_rect_,  -1.0f, 1.0f, px2y(ymin_px), px2y(ymax_px));
    glUniform4f(u_bg_color_,  0.0f, 0.0f, 0.0f, 0.65f);
    glBindVertexArray(bg_vao_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    glDisable(GL_BLEND);

    // ── Thumbnails ────────────────────────────────────────────────────────────
    // Find the thumb nearest the scrub cursor for highlighting.
    // Track by pts (not index) so that inserting new thumbnails mid-decode
    // doesn't cause the highlight to jump when indices shift.
    double nearest_pts = thumbs_[0].pts;
    double best_dist   = std::abs(thumbs_[0].pts - scrub_pos);
    for (int i = 1; i < static_cast<int>(thumbs_.size()); ++i) {
        double d = std::abs(thumbs_[i].pts - scrub_pos);
        if (d < best_dist) { best_dist = d; nearest_pts = thumbs_[i].pts; }
    }

    // Draw highlighted thumb last so it renders on top (with an accent frame).
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < static_cast<int>(thumbs_.size()); ++i) {
            bool highlight = (std::abs(thumbs_[i].pts - nearest_pts) < 1e-6);
            if (pass == 0 && highlight) continue;  // highlighted drawn in pass 1
            if (pass == 1 && !highlight) continue;

            float cx_px = static_cast<float>(ui::position(thumbs_[i].pts, start) / duration)
                          * static_cast<float>(fb_w);
            draw_thumb(thumbs_[i], cx_px, highlight, fb_w, fb_h, bottom_off);
        }
    }
}

void ThumbnailStrip::draw_thumb(const Thumb& t, float cx_px, bool highlight,
                                 int fb_w, int fb_h, float bottom_off)
{
    const float gap_px  = 2.0f;
    const float ymin_px = bottom_off + gap_px;
    const float ymax_px = ymin_px + static_cast<float>(kStripPx);

    // Decoded at kDecodeH; drawn scaled to the strip height, aspect kept.
    const float draw_w = (t.h > 0) ? static_cast<float>(t.w) * static_cast<float>(kStripPx)
                                     / static_cast<float>(t.h)
                                   : static_cast<float>(kStripPx);
    const float half_w = draw_w * 0.5f;
    auto px2x = [&](float px) { return px / static_cast<float>(fb_w) * 2.0f - 1.0f; };
    auto px2y = [&](float py) { return py / static_cast<float>(fb_h) * 2.0f - 1.0f; };

    if (highlight) {
        // 2 px accent frame behind the current keyframe's thumbnail.
        constexpr float b = 2.0f;
        constexpr ImU32 a = ui::theme::kAccent;
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(bg_program_);
        glUniform4f(u_bg_rect_, px2x(cx_px - half_w - b), px2x(cx_px + half_w + b),
                                px2y(ymin_px - b),        px2y(ymax_px + b));
        glUniform4f(u_bg_color_, static_cast<float>((a >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f,
                                 static_cast<float>((a >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f,
                                 static_cast<float>((a >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, 1.0f);
        glBindVertexArray(bg_vao_);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisable(GL_BLEND);
    }

    glUseProgram(thumb_program_);
    glUniform4f(u_th_rect_,
                px2x(cx_px - half_w), px2x(cx_px + half_w),
                px2y(ymin_px),        px2y(ymax_px));
    glUniform1f(u_th_highlight_, highlight ? 1.0f : 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glUniform1i(u_th_tex_, 0);
    glBindVertexArray(thumb_vao_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

// ── Background decode thread ──────────────────────────────────────────────────

int ThumbnailStrip::pick_hls_source(const AVFormatContext* fc, int video_stream_idx)
{
    if (!fc || !fc->iformat || !fc->iformat->name || std::string_view(fc->iformat->name) != "hls")
        return video_stream_idx;
    std::vector<thumbs::VideoCandidate> cands;
    for (unsigned i = 0; i < fc->nb_streams; ++i) {
        const AVStream* s = fc->streams[i];
        if (s->codecpar->codec_type != AVMEDIA_TYPE_VIDEO) continue;
        int64_t br = s->codecpar->bit_rate;
        if (const AVDictionaryEntry* e = av_dict_get(s->metadata, "variant_bitrate", nullptr, 0))
            br = std::strtoll(e->value, nullptr, 10);
        cands.push_back({ static_cast<int>(i), static_cast<int>(s->codecpar->codec_id),
                          s->codecpar->height, br });
    }
    return thumbs::pick_thumb_stream(cands, video_stream_idx, kDecodeH);
}

void ThumbnailStrip::decode_loop(std::stop_token st, std::string url,
                                  int video_stream_idx, AVRational time_base,
                                  VariantSource variant, std::string master)
{
    // Flag completion on every exit path so ready() never stays false forever.
    struct DoneFlag { std::atomic<bool>& f; ~DoneFlag() { f.store(true); } } done_flag{ done_ };

    // Open our own AVFormatContext — completely independent of the playback
    // pipeline. Network inputs time out, and stop_requested() aborts any
    // blocking I/O so the destructor's join never hangs on a dead URL.
    using Clock = std::chrono::steady_clock;
    const auto t_open = Clock::now();
    AVFormatContext* fmt_ctx = nullptr;
    int  src_idx = -1;
    bool direct  = false;   // sampling variant.input's playlist on its own
    // HLS has no index, so thumbnails come from seek sampling, and every
    // sample downloads a segment: they are taken from the cheapest variant of
    // the same codec instead of the (typically top-bitrate) playing one —
    // same timeline, a fraction of the bytes. Its media playlist is opened
    // directly when known: the multivariant playlist would fetch every variant first.
    if (!variant.input.url.empty()) {
        direct = ffopen::open_variant(&fmt_ctx, &src_idx, variant.input, st, NetInitiator::Thumbnails) == 0;
        if (st.stop_requested()) { if (fmt_ctx) avformat_close_input(&fmt_ctx); return; }
    }
    if (!direct) {
        if (ffopen::open_input(&fmt_ctx, url, st, NetInitiator::Thumbnails, master) < 0) {
            if (!st.stop_requested())
                logger::error("ThumbnailStrip: failed to open '{}'", url);
            return;
        }
        if (video_stream_idx < 0 || video_stream_idx >= static_cast<int>(fmt_ctx->nb_streams)) {
            avformat_close_input(&fmt_ctx);
            return;
        }
        // Stream indices match the playback Demuxer's (same URL or master
        // copy, same demuxer).
        src_idx = pick_hls_source(fmt_ctx, video_stream_idx);

        // Only that one video stream is needed. Discard the rest before probing
        // so HLS doesn't fetch every variant's segments.
        for (unsigned i = 0; i < fmt_ctx->nb_streams; ++i)
            fmt_ctx->streams[i]->discard = static_cast<int>(i) == src_idx ? AVDISCARD_DEFAULT
                                                                            : AVDISCARD_ALL;
        const auto t_probe = Clock::now();
        if (dashgate::find_stream_info(fmt_ctx, nullptr) < 0) {
            avformat_close_input(&fmt_ctx);
            return;
        }
        logger::info("ThumbnailStrip: open {:.0f} ms, probe {:.0f} ms (t={:.3f})",
                     std::chrono::duration<double, std::milli>(t_probe - t_open).count(),
                     std::chrono::duration<double, std::milli>(Clock::now() - t_probe).count(),
                     logger::uptime());
    }

    AVStream* stream = fmt_ctx->streams[src_idx];
    // Another variant has its own time_base (e.g. 1/30000 vs 1/60000).
    const double tb  = av_q2d((!direct && src_idx == video_stream_idx) ? time_base : stream->time_base);
    // Keyframe stepping seeks the playing stream, so only publish keyframes
    // that are the playing stream's own (variants may place them differently).
    const bool publish_kf = direct ? variant.playing : src_idx == video_stream_idx;
    if (direct)
        logger::info("ThumbnailStrip: sampling variant playlist {} ({}p{}), open + probe {:.0f} ms (t={:.3f})",
                     variant.input.url, stream->codecpar->height, variant.playing ? ", the playing one" : "",
                     std::chrono::duration<double, std::milli>(Clock::now() - t_open).count(), logger::uptime());
    else if (src_idx != video_stream_idx)
        logger::info("ThumbnailStrip: sampling HLS variant stream {} ({}p) instead of {}",
                     src_idx, stream->codecpar->height, video_stream_idx);

    // Collect keyframe timestamps from the container index.
    // AVStream::index_entries was made opaque in FFmpeg 5; use the accessor API.
    std::vector<int64_t> keyframe_ts;
    auto read_index = [&] {
        keyframe_ts.clear();
        const int n_entries = avformat_index_get_entries_count(stream);
        for (int i = 0; i < n_entries; ++i) {
            const AVIndexEntry* e = avformat_index_get_entry(stream, i);
            if (e && (e->flags & AVINDEX_KEYFRAME))
                keyframe_ts.push_back(e->timestamp);
        }
    };
    read_index();

    // Matroska reads its Cues lazily, on the first seek: right after
    // find_stream_info the index holds only the first keyframe. One seek to
    // the start loads the full index (no packets are read).
    const int64_t start_ts = (stream->start_time != AV_NOPTS_VALUE) ? stream->start_time : 0;
    if (thumbs::index_too_sparse(keyframe_ts.size(), duration_)) {
        avformat_seek_file(fmt_ctx, src_idx, INT64_MIN, start_ts, start_ts, 0);
        read_index();
    }

    // Still no usable index (HLS, MPEG-TS, ...): seek to evenly spaced times
    // instead and use whatever keyframe each seek lands on. Network inputs
    // fetch a whole segment per sample, so they get fewer, wider samples.
    const bool seek_sampling = thumbs::index_too_sparse(keyframe_ts.size(), duration_);
    std::vector<int64_t>     targets;      // seek targets, stream time_base
    std::vector<std::size_t> sampled_ki;   // index mode: keyframe_ts index per target
    if (seek_sampling) {
        const bool net = ffopen::is_network_url(url);
        const std::vector<double> times = net
            ? thumbs::sample_times(duration_, kMaxNetSamples, kNetSampleSpacing)
            : thumbs::sample_times(duration_, kMaxThumbs, 1.0);
        if (times.empty()) {
            logger::warn("ThumbnailStrip: no keyframe index for stream {} and unknown duration",
                         src_idx);
            avformat_close_input(&fmt_ctx);
            return;
        }
        // Times are positions on the seek bar (UiFormat.h), taken to PTS from
        // this input's start as the bar takes them from the playing one's
        // (HLS from TS/fMP4 often starts at ~10 s), never before the first
        // frame.
        constexpr double kNone = std::numeric_limits<double>::quiet_NaN();
        const double t0 = ui::timeline_start(
            stream->start_time != AV_NOPTS_VALUE ? stream->start_time * av_q2d(stream->time_base) : kNone,
            fmt_ctx->start_time != AV_NOPTS_VALUE ? static_cast<double>(fmt_ctx->start_time) / AV_TIME_BASE : kNone,
            duration_);
        for (double t : times)
            targets.push_back(std::max(start_ts, static_cast<int64_t>(std::llround(ui::pts_at(t, t0) / tb))));
        sample_stride_s_.store(duration_ / static_cast<double>(times.size()));
        logger::info("ThumbnailStrip: {} keyframes in index for stream {} — seek-sampling {} points (stride {:.2f} s)",
                     keyframe_ts.size(), src_idx, times.size(), sample_stride_s_.load());
    } else {
        // Publish all keyframe PTS immediately — before any decode — so main
        // thread can use next/prev_keyframe_pts() as soon as the user presses a key.
        std::vector<double> kf_secs;
        kf_secs.reserve(keyframe_ts.size());
        for (int64_t ts : keyframe_ts)
            kf_secs.push_back(static_cast<double>(ts) * tb);
        {
            std::lock_guard lock(kf_pts_mtx_);
            if (publish_kf) kf_pts_ = kf_secs;
        }
        // Thumbnails only for a sampled subset (keyframe nav keeps the full list).
        sampled_ki = thumbs::sample_keyframes(kf_secs, sample_stride_s_.load(), kMaxThumbs);
        for (std::size_t ki : sampled_ki)
            targets.push_back(keyframe_ts[ki]);
        logger::info("ThumbnailStrip: {} keyframes found, decoding {} thumbnails (stride {:.2f} s, {} px tall)",
                     keyframe_ts.size(), targets.size(), sample_stride_s_.load(), kDecodeH);
    }
    // Decoded coarse-to-fine so previews cover the whole timeline early.
    const std::vector<std::size_t> order = thumbs::coarse_to_fine(targets.size(), kCoarseStep);
    sampled_count_.store(static_cast<int>(targets.size()));

    // Open decoder.
    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    AVCodecContext* codec_ctx = avcodec_alloc_context3(codec);
    avcodec_parameters_to_context(codec_ctx, stream->codecpar);
    // Use fewer threads to avoid starving the playback decoder.
    codec_ctx->thread_count = 2;
    if (avcodec_open2(codec_ctx, codec, nullptr) < 0) {
        avcodec_free_context(&codec_ctx);
        avformat_close_input(&fmt_ctx);
        return;
    }

    AVPacket* pkt   = av_packet_alloc();
    AVFrame*  frame = av_frame_alloc();
    SwsContext* sws = nullptr;
    size_t    n_decoded = 0;
    bool      kf_offset_applied = false;
    std::vector<int64_t> seen_pts;   // seek-sampling: keyframes already thumbnailed (sorted)

    for (std::size_t oi = 0; oi < order.size(); ++oi) {
        const int64_t target_ts = targets[order[oi]];
        if (st.stop_requested()) break;

        // Seek to (the keyframe at or before) this target.
        avformat_seek_file(fmt_ctx, src_idx,
                           INT64_MIN, target_ts, target_ts, 0);
        avcodec_flush_buffers(codec_ctx);

        // Decode until we get the first frame at or after the target.
        bool got = false;
        while (!got && !st.stop_requested()) {
            int ret = dashgate::read_frame(fmt_ctx, pkt);
            if (ret < 0) break;

            if (pkt->stream_index == src_idx) {
                avcodec_send_packet(codec_ctx, pkt);
                if (avcodec_receive_frame(codec_ctx, frame) == 0) {
                    got = true;
                }
            }
            av_packet_unref(pkt);
        }

        if (!got) continue;

        const int64_t frame_ts = (frame->pts != AV_NOPTS_VALUE) ? frame->pts
                                                                : frame->best_effort_timestamp;
        const bool is_key = (frame->flags & AV_FRAME_FLAG_KEY) && frame_ts != AV_NOPTS_VALUE;

        if (seek_sampling) {
            // Neighbouring targets inside one GOP land on the same keyframe.
            if (frame_ts != AV_NOPTS_VALUE) {
                auto it = std::lower_bound(seen_pts.begin(), seen_pts.end(), frame_ts);
                if (it != seen_pts.end() && *it == frame_ts) { av_frame_unref(frame); continue; }
                seen_pts.insert(it, frame_ts);
            }
            // The first frame after a keyframe seek is that keyframe: publish
            // its real PTS for keyframe stepping (kept sorted for next/prev).
            if (is_key && publish_kf) {
                const double real = static_cast<double>(frame_ts) * tb;
                std::lock_guard lock(kf_pts_mtx_);
                kf_pts_.insert(std::upper_bound(kf_pts_.begin(), kf_pts_.end(), real), real);
            }
        } else if (is_key && publish_kf) {
            // Index timestamps are DTS in some containers (mp4/mov). With
            // B-frames a keyframe's PTS is later than its DTS, and seeking
            // BACKWARD to the DTS lands on the previous keyframe — so
            // keyframe-step loops. Replace the published entry with the
            // decoded keyframe's real PTS; the first decode also shifts every
            // other entry by the same offset (decode order is coarse-to-fine,
            // and keyframes skipped by sampling are never decoded, so they
            // keep the offset-corrected value).
            const std::size_t ki = sampled_ki[order[oi]];
            const double real = static_cast<double>(frame_ts) * tb;
            std::lock_guard lock(kf_pts_mtx_);
            if (!kf_offset_applied) {
                const double offset = real - kf_pts_[ki];
                if (offset != 0.0)
                    for (size_t j = 0; j < kf_pts_.size(); ++j)
                        if (j != ki) kf_pts_[j] += offset;
                kf_offset_applied = true;
            }
            kf_pts_[ki] = real;
        }

        // Output size: kDecodeH tall (capped at the source height), width from
        // the display aspect (sample aspect ratio applied), both even.
        const AVRational sar = av_guess_sample_aspect_ratio(fmt_ctx, stream, frame);
        const double par = (sar.num > 0 && sar.den > 0) ? av_q2d(sar) : 1.0;
        const double dar = (frame->height > 0)
            ? static_cast<double>(frame->width) * par / static_cast<double>(frame->height)
            : 16.0 / 9.0;
        const int out_h = std::max(2, std::min(kDecodeH, frame->height) & ~1);
        const int out_w = std::max(2, static_cast<int>(std::lround(out_h * dar)) & ~1);

        // Cached: rebuilt only if the source size/format changes mid-stream.
        sws = sws_getCachedContext(sws, frame->width, frame->height,
                                   static_cast<AVPixelFormat>(frame->format),
                                   out_w, out_h, AV_PIX_FMT_RGB24,
                                   SWS_BILINEAR, nullptr, nullptr, nullptr);
        if (!sws) { av_frame_unref(frame); continue; }

        // Scale to thumbnail size.
        Decoded d;
        d.pts = static_cast<double>(frame_ts != AV_NOPTS_VALUE ? frame_ts : target_ts) * tb;
        d.w   = out_w;
        d.h   = out_h;
        d.rgb.resize(static_cast<size_t>(out_w) * static_cast<size_t>(out_h) * 3);

        uint8_t* dst_data[1]    = { d.rgb.data() };
        int      dst_stride[1]  = { out_w * 3 };
        sws_scale(sws, frame->data, frame->linesize, 0, frame->height,
                  dst_data, dst_stride);

        av_frame_unref(frame);

        {
            std::lock_guard lock(pending_mtx_);
            pending_.push(std::move(d));
        }
        ++n_decoded;
        if (oi + 1 == std::min<std::size_t>(order.size(), (targets.size() + kCoarseStep - 1) / kCoarseStep))
            logger::info("ThumbnailStrip: coarse pass done ({} thumbnails)", n_decoded);
    }

    sws_freeContext(sws);
    av_frame_free(&frame);
    av_packet_free(&pkt);
    avcodec_free_context(&codec_ctx);
    avformat_close_input(&fmt_ctx);

    // thumbs_ belongs to the main thread (upload_pending); count locally.
    logger::info("ThumbnailStrip: decode complete ({} thumbnails)", n_decoded);
}

// ── Keyframe navigation ───────────────────────────────────────────────────────

double ThumbnailStrip::next_keyframe_pts(double current_pts) const
{
    std::lock_guard lock(kf_pts_mtx_);
    if (kf_pts_.empty()) return -1.0;
    // First keyframe strictly after current_pts (1 ms tolerance for fp rounding).
    auto it = std::upper_bound(kf_pts_.begin(), kf_pts_.end(), current_pts + 0.001);
    return (it != kf_pts_.end()) ? *it : -1.0;
}

double ThumbnailStrip::prev_keyframe_pts(double current_pts) const
{
    std::lock_guard lock(kf_pts_mtx_);
    if (kf_pts_.empty()) return -1.0;
    // Last keyframe strictly before current_pts (1 ms tolerance).
    auto it = std::lower_bound(kf_pts_.begin(), kf_pts_.end(), current_pts - 0.001);
    if (it == kf_pts_.begin()) return -1.0;
    return *std::prev(it);
}

// ── Shader compilation ────────────────────────────────────────────────────────

bool ThumbnailStrip::compile_shaders()
{
    // Background program
    GLuint bv = compile_shader(GL_VERTEX_SHADER,   kBgVert);
    GLuint bf = compile_shader(GL_FRAGMENT_SHADER, kBgFrag);
    if (!bv || !bf) { glDeleteShader(bv); glDeleteShader(bf); return false; }
    bg_program_ = link_program(bv, bf);
    if (!bg_program_) return false;
    u_bg_rect_  = glGetUniformLocation(bg_program_, "u_bg_rect");
    u_bg_color_ = glGetUniformLocation(bg_program_, "u_bg_color");

    // Thumbnail program
    GLuint tv = compile_shader(GL_VERTEX_SHADER,   kThVert);
    GLuint tf = compile_shader(GL_FRAGMENT_SHADER, kThFrag);
    if (!tv || !tf) { glDeleteShader(tv); glDeleteShader(tf); return false; }
    thumb_program_ = link_program(tv, tf);
    if (!thumb_program_) return false;
    u_th_rect_      = glGetUniformLocation(thumb_program_, "u_th_rect");
    u_th_tex_       = glGetUniformLocation(thumb_program_, "u_th_tex");
    u_th_highlight_ = glGetUniformLocation(thumb_program_, "u_th_highlight");

    return true;
}
