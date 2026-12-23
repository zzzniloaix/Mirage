#include "DashJsonPlay.h"

#include "DashJsonModel.h"
#include "HlsAlign.h"     // hls::resolve_uri

#include <pugixml.hpp>

#include <cctype>
#include <filesystem>
#include <format>
#include <system_error>

namespace dashjson {

namespace {

std::string_view trim(std::string_view s)
{
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))  s.remove_suffix(1);
    return s;
}

bool equal_ignoring_case(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

// scheme = ALPHA *( ALPHA / DIGIT / "+" / "-" / "." ) ":", before any '/'.
bool has_scheme(std::string_view s)
{
    const auto colon = s.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon > s.find('/')) return false;
    if (!std::isalpha(static_cast<unsigned char>(s[0]))) return false;
    for (std::size_t i = 1; i < colon; ++i) {
        const char c = s[i];
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '-' && c != '.') return false;
    }
    return true;
}

// `ref` against `base`. An http(s) base: RFC 3986, 5.2. A "file:" base: as a
// path of the file system, which FFmpeg's file protocol takes as written
// (no percent-decoding, '?' and '#' ordinary characters) and in which
// "dir/../x" need not be "x" (a symbolic link), so nothing is simplified.
std::string resolve(const std::string& base, const std::string& ref)
{
    if (!base.starts_with("file:")) return hls::resolve_uri(base, ref);
    if (has_scheme(ref)) return ref;
    if (ref.starts_with('/')) return "file:" + ref;
    return base.substr(0, base.rfind('/') + 1) + ref;
}

// The directory `base` is in, with its last '/'.
std::string directory_of(const std::string& base)
{
    return base.starts_with("file:") ? base.substr(0, base.rfind('/') + 1) : hls::resolve_uri(base, "./");
}

// The BaseURLs of `node`, each made absolute against `parent`; returns the
// base the level below resolves against: the node's first, else `parent`.
std::string absolute_bases(pugi::xml_node node, const std::string& parent, Playable& out)
{
    std::string first;
    for (pugi::xml_node b : node.children("BaseURL")) {
        const std::string text(trim(b.child_value()));
        if (text.empty()) continue;   // names nothing: left as it is, and FFmpeg passes over it
        const std::string abs = resolve(parent, text);
        if (abs != text) {
            b.text().set(abs.c_str());
            ++out.bases_resolved;
        }
        if (first.empty()) first = abs;
    }
    return first.empty() ? parent : first;
}

struct StringWriter : pugi::xml_writer {
    std::string text;
    void write(const void* data, std::size_t size) override { text.append(static_cast<const char*>(data), size); }
};

} // namespace

std::string playback_base(const std::string& mpd_url)
{
    if (has_scheme(mpd_url)) return mpd_url;
    std::error_code ec;
    const std::filesystem::path abs = std::filesystem::absolute(mpd_url, ec);
    return "file:" + (ec ? mpd_url : abs.lexically_normal().string());
}

Playable for_playback(std::string_view json_text, const std::string& mpd_url)
{
    Playable out;
    Converted c = to_xml(json_text, schema_model());
    out.notes = std::move(c.notes);
    if (!c.ok) {
        out.error = "it does not convert to an XML MPD: " + error_text(c);
        return out;
    }

    // Comments are dropped; the text of every element stays as written.
    pugi::xml_document doc;
    const pugi::xml_parse_result parsed =
        doc.load_buffer(c.xml.data(), c.xml.size(), pugi::parse_default | pugi::parse_ws_pcdata, pugi::encoding_utf8);
    pugi::xml_node mpd = doc.document_element();
    if (!parsed || std::string_view(mpd.name()) != "MPD") {
        out.error = std::format("the XML it converts to is not read back: {}", parsed ? "no MPD element" : parsed.description());
        return out;
    }
    if (equal_ignoring_case(trim(mpd.attribute("type").value()), "dynamic")) {
        out.dynamic = true;
        out.error = "its type is \"dynamic\" (live; only a static one is played)";
        return out;
    }
    if (!mpd.child("Period")) {
        out.error = "it has no Period";
        return out;
    }

    const std::string origin = playback_base(mpd_url);
    bool named = false;
    for (pugi::xml_node b : mpd.children("BaseURL"))
        if (!trim(b.child_value()).empty()) named = true;
    if (!named) {
        // The directory of the MPD's own address, which FFmpeg would have
        // taken from the address it opened. In the MPD schema's place: after
        // ProgramInformation, before everything else.
        pugi::xml_node after;
        for (pugi::xml_node n : mpd.children("ProgramInformation")) after = n;
        pugi::xml_node b = after ? mpd.insert_child_after("BaseURL", after) : mpd.prepend_child("BaseURL");
        b.text().set(directory_of(origin).c_str());
        out.base_inserted = true;
    }
    const std::string mpd_base = absolute_bases(mpd, origin, out);
    for (pugi::xml_node period : mpd.children("Period")) {
        const std::string period_base = absolute_bases(period, mpd_base, out);
        for (pugi::xml_node set : period.children("AdaptationSet")) {
            const std::string set_base = absolute_bases(set, period_base, out);
            for (pugi::xml_node rep : set.children("Representation")) (void)absolute_bases(rep, set_base, out);
        }
    }

    StringWriter w;
    doc.save(w, "", pugi::format_raw, pugi::encoding_utf8);
    out.xml = std::move(w.text);
    out.ok  = true;
    return out;
}

} // namespace dashjson
