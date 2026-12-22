#include "DashGate.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string_view>
#include <unordered_map>

extern "C" {
#include <libavformat/avformat.h>
}

namespace dashgate {
namespace {

std::timed_mutex g_gate;
std::atomic<int> g_waiting{ 0 };

// Contexts opened as a live MPD: the context and the demuxer's private data
// it had then. Nothing tells this file that a context was closed, so an
// entry can outlive its context; one whose address is used again is taken
// for the old one only if the private data's address is the same too, and
// the cost then is a lock taken for a read that did not need it.
std::mutex                                           g_live_mtx;
std::unordered_map<const AVFormatContext*, const void*> g_live;
std::atomic<int>                                     g_live_count{ 0 };

bool is_dash(const AVFormatContext* ctx)
{
    return ctx && ctx->iformat && ctx->iformat->name && std::strcmp(ctx->iformat->name, "dash") == 0;
}

void remember_live(const AVFormatContext* ctx)
{
    std::lock_guard lk(g_live_mtx);
    g_live[ctx] = ctx->priv_data;
    g_live_count.store(static_cast<int>(g_live.size()), std::memory_order_relaxed);
}

void forget(const AVFormatContext* ctx)
{
    if (g_live_count.load(std::memory_order_relaxed) == 0) return;
    std::lock_guard lk(g_live_mtx);
    g_live.erase(ctx);
    g_live_count.store(static_cast<int>(g_live.size()), std::memory_order_relaxed);
}

} // namespace

Turn::Turn(const AVFormatContext* ctx)
{
    if (g_gate.try_lock()) {
        held_ = true;
        return;
    }
    g_waiting.fetch_add(1, std::memory_order_relaxed);
    const AVIOInterruptCB cb = ctx ? ctx->interrupt_callback : AVIOInterruptCB{ nullptr, nullptr };
    while (!(held_ = g_gate.try_lock_for(std::chrono::milliseconds(20))))
        if (cb.callback && cb.callback(cb.opaque)) break;
    g_waiting.fetch_sub(1, std::memory_order_relaxed);
}

Turn::~Turn()
{
    if (held_) g_gate.unlock();
}

bool may_be_mpd(const char* url, const AVInputFormat* fmt)
{
    if (fmt) return fmt->name && std::strcmp(fmt->name, "dash") == 0;
    if (!url) return false;   // custom I/O with no name: the callers of this file force a format
    std::string_view u(url);
    if (u.starts_with("data:")) return false;
    u = u.substr(0, u.find_first_of("?#"));
    const auto slash = u.find_last_of('/');
    const std::string_view name = slash == std::string_view::npos ? u : u.substr(slash + 1);
    const auto dot = name.find_last_of('.');
    if (dot == std::string_view::npos || dot + 1 == name.size()) return true;
    char ext[8] = {};
    const std::string_view e = name.substr(dot + 1);
    if (e.size() >= sizeof ext) return true;
    std::transform(e.begin(), e.end(), ext, [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    static constexpr const char* kNotMpd[] = {
        "m3u8", "m3u",
        "mp4",  "m4v", "m4a", "m4s", "mov", "mkv", "webm", "ts", "m2ts", "mts", "avi", "flv", "mxf",
        "mpg",  "mpeg", "y4m", "yuv", "ivf", "obu", "264", "265", "h264", "h265", "hevc", "av1",
        "mp3",  "aac", "ac3", "eac3", "ec3", "wav", "flac", "ogg", "opus",
        "vtt",  "srt", "ass", "ssa",
        "png",  "jpg", "jpeg", "gif", "bmp",
    };
    for (const char* k : kNotMpd)
        if (std::strcmp(ext, k) == 0) return false;
    return true;
}

int open_input(AVFormatContext** ctx, const char* url, const AVInputFormat* fmt, AVDictionary** opts)
{
    if (!may_be_mpd(url, fmt)) return avformat_open_input(ctx, url, fmt, opts);
    Turn hold(ctx ? *ctx : nullptr);
    if (!hold.held()) {
        if (ctx && *ctx) {
            avformat_free_context(*ctx);
            *ctx = nullptr;
        }
        return AVERROR_EXIT;
    }
    if (ctx && *ctx) forget(*ctx);   // an address used again
    const int ret = avformat_open_input(ctx, url, fmt, opts);
    // The demuxer gives a static MPD its duration in read_header and leaves a
    // live one's unset; avformat_find_stream_info() may estimate one later,
    // so this is asked here, before it.
    if (ret >= 0 && is_dash(*ctx) && (*ctx)->duration == AV_NOPTS_VALUE) remember_live(*ctx);
    return ret;
}

bool is_live_mpd(const AVFormatContext* ctx)
{
    if (!ctx || g_live_count.load(std::memory_order_relaxed) == 0) return false;
    {
        std::lock_guard lk(g_live_mtx);
        const auto it = g_live.find(ctx);
        if (it == g_live.end() || it->second != ctx->priv_data) return false;
    }
    return is_dash(ctx);
}

int find_stream_info(AVFormatContext* ctx, AVDictionary** opts)
{
    if (!is_live_mpd(ctx)) return avformat_find_stream_info(ctx, opts);
    Turn hold(ctx);
    if (!hold.held()) return AVERROR_EXIT;
    return avformat_find_stream_info(ctx, opts);
}

int read_frame(AVFormatContext* ctx, AVPacket* pkt)
{
    if (!is_live_mpd(ctx)) return av_read_frame(ctx, pkt);
    Turn hold(ctx);
    if (!hold.held()) return AVERROR_EXIT;
    return av_read_frame(ctx, pkt);
}

int waiting()
{
    return g_waiting.load(std::memory_order_relaxed);
}

} // namespace dashgate
