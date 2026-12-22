#pragma once

// One lock for every call that can make FFmpeg's dash demuxer parse an MPD.
//
// The dash demuxer parses the MPD with libxml2 and calls xmlCleanupParser()
// each time it has done so (libavformat/dashdec.c, parse_manifest(), FFmpeg
// 8.1.1). xmlCleanupParser() frees libxml2's process-wide state, and
// libxml2's documentation says to call it only when the process has finished
// using the library. Two threads that parse an MPD at once therefore free
// that state twice, or one frees it while the other parses: the player,
// which opens a DASH input for playback, for the thumbnails and for the
// scrub preview, ended on abort() or on a corrupt lock in xmlCleanupParser
// (DECISIONS.md D-142).
//
// The demuxer parses an MPD
//   * in avformat_open_input(), once, and
//   * for a live MPD (type="dynamic") again while it reads: in
//     av_read_frame(), and so in avformat_find_stream_info().
// Seeking never parses one: a seek on a live MPD is refused, and a static
// MPD is parsed once. So the calls below hold the lock for the open of any
// input that may be an MPD, and for reads of a context that is a live MPD;
// every other call goes straight to FFmpeg.
//
// A caller waits for the lock in steps and gives up when the context's
// interrupt callback says so; the call then returns AVERROR_EXIT.
//
// What this does not cover: libxml2 used by anything else in the process
// while an MPD is parsed (Mirage itself parses XML with pugixml), and an MPD
// under a name with one of the extensions may_be_mpd() takes as another
// format.

struct AVDictionary;
struct AVFormatContext;
struct AVInputFormat;
struct AVPacket;

namespace dashgate {

// False when the dash demuxer cannot be the one that opens `url`: a format
// other than dash is forced, the URL is a data: URL, or its path ends in an
// extension of a playlist, media, subtitle or picture format (.m3u8, .mp4,
// .ts, .vtt, ...). True for .mpd, for no extension and for any other one.
bool may_be_mpd(const char* url, const AVInputFormat* fmt);

// avformat_open_input(), under the lock when may_be_mpd(). An open given up
// while waiting frees *ctx and nulls it, as a failed avformat_open_input()
// does. A context opened as a live MPD is remembered for the two calls below.
int open_input(AVFormatContext** ctx, const char* url, const AVInputFormat* fmt, AVDictionary** opts);

// avformat_find_stream_info() and av_read_frame(), under the lock when `ctx`
// was opened by open_input() as a live MPD.
int find_stream_info(AVFormatContext* ctx, AVDictionary** opts);
int read_frame(AVFormatContext* ctx, AVPacket* pkt);

// The lock itself, held from construction to destruction unless the wait
// was given up (held()): `ctx`'s interrupt callback ends the wait, and with
// no context the wait has no end but the lock. The calls above take it
// themselves; it is not taken twice on one thread.
class Turn {
public:
    explicit Turn(const AVFormatContext* ctx = nullptr);
    ~Turn();
    Turn(const Turn&)            = delete;
    Turn& operator=(const Turn&) = delete;
    bool held() const { return held_; }

private:
    bool held_ = false;
};

// True when open_input() opened `ctx` as a live MPD.
bool is_live_mpd(const AVFormatContext* ctx);

// How many threads are waiting for the lock now (the player's open watchdog
// does not count that wait as a server that sends nothing).
int waiting();

} // namespace dashgate
