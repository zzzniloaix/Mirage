#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Tag kinds surfaced from HLS and DASH manifests.
enum class ManifestTagKind {
    Discontinuity,           // #EXT-X-DISCONTINUITY
    DiscontinuitySequence,   // #EXT-X-DISCONTINUITY-SEQUENCE:N
    Map,                     // #EXT-X-MAP  (init segment change)
    ProgramDateTime,         // #EXT-X-PROGRAM-DATE-TIME
    CueOut,                  // #EXT-X-CUE-OUT  (ad break start)
    CueIn,                   // #EXT-X-CUE-IN   (ad break end)
    Period,                  // DASH Period boundary
    Event,                   // DASH EventStream/Event
    Unknown,                 // any unrecognised #EXT-X-* tag
};

struct ManifestTag {
    double          pts      = 0.0;               // stream time in seconds
    int             disc_seq = 0;                 // HLS discontinuity sequence number
    ManifestTagKind kind     = ManifestTagKind::Unknown;
    std::string     raw;                          // full original tag line / XML element name
    std::string     value;                        // parsed value / attributes string
};

// One rendition from an HLS EXT-X-STREAM-INF or DASH Representation element.
struct VariantStream {
    std::string url;            // fully-resolved playback URL
    int64_t     bandwidth = 0;  // bits/sec
    int         width     = 0;
    int         height    = 0;
    std::string codecs;
    int64_t     avg_bandwidth = 0;   // HLS AVERAGE-BANDWIDTH, 0 = absent
    double      frame_rate    = 0.0; // HLS FRAME-RATE / DASH frameRate, 0 = absent
    std::string audio_group;         // HLS AUDIO="..." group id
    std::string subtitle_group;      // HLS SUBTITLES="..." group id
};

// One HLS EXT-X-MEDIA alternative rendition (audio / subtitles / CC).
struct MediaRendition {
    std::string type;        // "AUDIO" | "SUBTITLES" | "CLOSED-CAPTIONS" | "VIDEO"
    std::string group_id;
    std::string name;
    std::string language;
    std::string channels;    // AUDIO only, e.g. "2", "6"
    std::string url;         // fully-resolved playlist URL; empty for in-band (CC)
    bool        is_default = false;
};

// Fetches and parses HLS (.m3u8) or DASH (.mpd) manifests.
//
// Call is_manifest() first to check if the URL looks like a manifest.
// Then call parse(); on success, tags() returns all extracted events.
class ManifestParser {
public:
    ManifestParser() = default;

    // Returns true if the URL looks like an HLS or DASH manifest.
    static bool is_manifest(const std::string& url);
    // A manifest URL that parse() reads as DASH (.mpd).
    static bool is_dash(const std::string& url);

    // Fetch and parse the manifest at the given URL or local path.
    // Returns true on success. Relative URIs resolve against the URL the
    // manifest was finally served from (after HTTP redirects), as FFmpeg's
    // demuxers do. A network fetch times out, and gives up as soon as
    // `*abort` (if given) becomes true — it may run beside an open that
    // gets cancelled.
    [[nodiscard]] bool parse(const std::string& url, const std::atomic<bool>* abort = nullptr);

    // What parse() fetched: the manifest text, the URL it was served from
    // (after redirects), and whether that HTTP response set cookies (FFmpeg
    // sends them with every later request of a context that fetched it).
    const std::string& text()        const { return text_; }
    const std::string& final_url()   const { return final_url_; }
    bool               set_cookies() const { return set_cookies_; }

    const std::vector<ManifestTag>&    tags()     const { return tags_; }
    const std::vector<VariantStream>&  variants() const { return variants_; }
    const std::vector<MediaRendition>& renditions() const { return renditions_; }

    // Returns the discontinuity sequence number active at the given pts.
    int disc_seq_at(double pts) const;

    // Fetch the text at `url` (HTTP(S) or a local path) the way parse()
    // does: with timeouts, giving up once `*abort` turns true, failing on a
    // body cut short. Logged as a manifest request.
    [[nodiscard]] static bool fetch(const std::string& url, std::string& out,
                                    const std::atomic<bool>* abort = nullptr);

    // ── A JSON MPD (src/DashJsonPlay.h; docs/JSON_MPD.md, "The player") ──────
    // The draft of the JSON representation defines no media type and no file
    // extension, so a JSON MPD is told by its content (dashjson::
    // looks_like_json). parse() of a URL it reads as DASH converts such a
    // text and reads the XML it converts to; text() stays the JSON as it was
    // fetched.
    //
    // parse_json_mpd(): the same for an input of any name, for the player to
    // ask about an input FFmpeg did not recognise. It reads the beginning of
    // `url` (an http(s) address or a local path; nothing else is read) and
    // goes on only if that is how a JSON text begins, up to
    // kMaxJsonMpdBytes; for any other input it returns false and logs
    // nothing. True: a JSON MPD, converted and read.
    static constexpr std::int64_t kMaxJsonMpdBytes = 64 * 1024 * 1024;   // as mirage_mpdjson reads one
    [[nodiscard]] bool parse_json_mpd(const std::string& url, const std::atomic<bool>* abort = nullptr);
    // text() was taken for a JSON MPD.
    bool json_mpd() const { return json_mpd_; }
    // The XML MPD it converts to, as FFmpeg's DASH demuxer is given it
    // (ffopen::manifest_input); empty when it is not played.
    const std::string& mpd_xml() const { return mpd_xml_; }
    // Why it is not played (dashjson::Playable::error); empty when it is.
    const std::string& json_mpd_error() const { return json_mpd_error_; }
    // How many notes the conversion made (what it dropped or chose).
    std::size_t json_mpd_notes() const { return json_mpd_notes_; }

    // Parse from already-fetched text — public so unit tests can drive them directly
    // without needing a network or filesystem.
    [[nodiscard]] bool parse_hls_text(const std::string& text,
                                      const std::string& base_url = {});
    [[nodiscard]] bool parse_dash_text(const std::string& text,
                                       const std::string& base_url = {});

private:
    [[nodiscard]] bool parse_hls(const std::string& url, const std::atomic<bool>* abort);
    [[nodiscard]] bool parse_dash(const std::string& url, const std::atomic<bool>* abort);

    // Fetch raw text content via FFmpeg avio. Returns true on success;
    // `final_url` is where it came from (the redirect target, if any),
    // `cookies` whether the response set any.
    // `json_only`: stop, quietly, once the text does not begin as JSON
    // does, and refuse one above kMaxJsonMpdBytes (parse_json_mpd).
    static bool fetch_text(const std::string& url, std::string& out, std::string& final_url,
                           bool& cookies, const std::atomic<bool>* abort, bool json_only = false);
    // text_, a JSON MPD served from final_url_: converted and read.
    [[nodiscard]] bool read_json_mpd(const std::string& url);

    // Resolve a possibly-relative variant URL against a base manifest URL.
    static std::string resolve_url(const std::string& base_url,
                                   const std::string& variant_url);

    std::string                text_;
    std::string                final_url_;
    bool                       set_cookies_ = false;
    bool                       json_mpd_ = false;
    std::string                mpd_xml_;
    std::string                json_mpd_error_;
    std::size_t                json_mpd_notes_ = 0;
    std::vector<ManifestTag>   tags_;
    std::vector<VariantStream> variants_;
    std::vector<MediaRendition> renditions_;
};
