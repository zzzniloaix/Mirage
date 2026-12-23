#include "DashXmlTree.h"

#include "DashJson.h"
#include "DashXmlText.h"

#include <pugixml.hpp>

#include <algorithm>
#include <format>
#include <map>
#include <utility>

namespace dashjson::xmltree {

namespace {

constexpr std::string_view kXmlNamespace   = "http://www.w3.org/XML/1998/namespace";
constexpr std::string_view kXmlnsNamespace = "http://www.w3.org/2000/xmlns/";
constexpr int kMaxDepth = 128;

// Is `s` valid UTF-8: no stray or missing continuation byte, no overlong
// form, no surrogate, nothing above U+10FFFF?
bool utf8(std::string_view s)
{
    const auto byte = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
    for (std::size_t i = 0; i < s.size();) {
        const unsigned char c = byte(i);
        if (c < 0x80) {
            ++i;
            continue;
        }
        std::size_t   n  = 0;
        unsigned char lo = 0x80, hi = 0xbf;
        if (c >= 0xc2 && c <= 0xdf) n = 2;
        else if (c == 0xe0) { n = 3; lo = 0xa0; }
        else if (c >= 0xe1 && c <= 0xec) n = 3;
        else if (c == 0xed) { n = 3; hi = 0x9f; }
        else if (c >= 0xee && c <= 0xef) n = 3;
        else if (c == 0xf0) { n = 4; lo = 0x90; }
        else if (c >= 0xf1 && c <= 0xf3) n = 4;
        else if (c == 0xf4) { n = 4; hi = 0x8f; }
        else return false;
        if (i + n > s.size()) return false;
        if (byte(i + 1) < lo || byte(i + 1) > hi) return false;
        for (std::size_t k = 2; k < n; ++k)
            if (byte(i + k) < 0x80 || byte(i + k) > 0xbf) return false;
        i += n;
    }
    return true;
}

// "line 3, column 14" of the byte at `offset`.
std::string line_column(std::string_view text, std::size_t offset)
{
    offset = std::min(offset, text.size());
    std::size_t line = 1, start = 0;
    for (std::size_t i = 0; i < offset; ++i)
        if (text[i] == '\n') {
            ++line;
            start = i + 1;
        }
    return std::format("line {}, column {}", line, offset - start + 1);
}

// The namespace declarations in scope, innermost last.
using Scope = std::vector<Declaration>;

const std::string* bound(const Scope& scope, std::string_view prefix)
{
    for (auto it = scope.rbegin(); it != scope.rend(); ++it)
        if (it->prefix == prefix) return &it->uri;
    return nullptr;
}

class Builder {
public:
    explicit Builder(Parsed& out) : out_(out) {}

    bool element(pugi::xml_node x, Node& n, const std::string& parent_path, Scope& scope,
                 std::map<std::pair<std::string, std::string>, int>& siblings, int depth = 0)
    {
        const std::size_t outer = scope.size();
        const std::string_view written = x.name();
        // This descends by recursion: the limit bounds its stack, as json::kMaxDepth does the JSON reader's.
        if (depth >= kMaxDepth)
            return fail(parent_path, std::format("elements nested more than {} deep", kMaxDepth));
        // The declarations first: they are in scope for the element's own name.
        for (const pugi::xml_attribute a : x.attributes()) {
            const std::string_view name = a.name();
            if (name != "xmlns" && !name.starts_with("xmlns:")) continue;
            Declaration d;
            d.prefix = name == "xmlns" ? std::string() : std::string(name.substr(6));
            d.uri    = a.value();
            const std::string at = std::format("{}/{}", parent_path, written);
            if (name != "xmlns" && !detail::xml_name(d.prefix))
                return fail(at, std::format("{} declares no namespace prefix: not an XML name", name));
            if (d.prefix == "xmlns" || d.uri == kXmlnsNamespace)
                return fail(at, "the prefix xmlns cannot be declared or bound");
            if ((d.prefix == "xml") != (d.uri == kXmlNamespace))
                return fail(at, std::format("the prefix xml and the namespace {} belong to each other alone", kXmlNamespace));
            if (!d.prefix.empty() && d.uri.empty())
                return fail(at, std::format("xmlns:{}=\"\": a prefix cannot be undeclared in XML 1.0", d.prefix));
            if (!utf8(d.uri)) return fail(at, "a namespace URI that is not UTF-8");
            for (const Declaration& have : n.declarations)
                if (have.prefix == d.prefix) return fail(at, std::format("{} twice on one element", name));
            n.declarations.push_back(d);
            scope.push_back(std::move(d));
        }
        if (!name(written, parent_path, scope, true, n.uri, n.local, n.prefix)) return false;
        // Where the element is: its position among its siblings of one name.
        const int position = ++siblings[{ n.uri, n.local }];
        n.path = std::format("{}/{}[{}]", parent_path, n.uri == kDashNamespace ? n.local : n.name(), position);
        if (parent_path.empty()) n.path = "/" + (n.uri == kDashNamespace ? n.local : n.name());

        for (const pugi::xml_attribute a : x.attributes()) {
            const std::string_view aname = a.name();
            if (aname == "xmlns" || aname.starts_with("xmlns:")) continue;
            Attribute made;
            if (!name(aname, n.path + "/@", scope, false, made.uri, made.local, made.prefix)) return false;
            made.value = a.value();
            if (!utf8(made.value)) return fail(std::format("{}/@{}", n.path, aname), "a value that is not UTF-8");
            for (const Attribute& have : n.attributes)
                if ((have.uri == made.uri && have.local == made.local) || (have.prefix == made.prefix && have.local == made.local))
                    return fail(n.path, std::format("the attribute {} twice on one element", aname));
            n.attributes.push_back(std::move(made));
        }

        std::map<std::pair<std::string, std::string>, int> below;
        std::size_t elements = 0;
        for (const pugi::xml_node c : x.children())
            if (c.type() == pugi::node_element) ++elements;
        n.children.reserve(elements);
        for (const pugi::xml_node c : x.children()) {
            if (c.type() == pugi::node_element) {
                n.children.emplace_back();
                if (!element(c, n.children.back(), n.path, scope, below, depth + 1)) return false;
                n.content.push_back({ {}, static_cast<int>(n.children.size()) - 1 });
            } else if (c.type() == pugi::node_pcdata || c.type() == pugi::node_cdata) {
                const std::string_view t = c.value();
                if (!utf8(t)) return fail(n.path, "text that is not UTF-8");
                // A comment or a CDATA section splits a run of text in two: joined again.
                if (!n.content.empty() && n.content.back().element < 0) n.content.back().text += t;
                else n.content.push_back({ std::string(t), -1 });
            }
        }
        scope.resize(outer);
        return true;
    }

private:
    Parsed& out_;

    bool fail(std::string where, std::string why)
    {
        out_.where = std::move(where);
        out_.why   = std::move(why);
        return false;
    }

    // `written` ("p:name" or "name") taken apart and its namespace found.
    bool name(std::string_view written, const std::string& at, const Scope& scope, bool element, std::string& uri,
              std::string& local, std::string& prefix)
    {
        const std::string where = element ? std::format("{}/{}", at, written) : std::format("{}{}", at, written);
        if (!utf8(written)) return fail(at, "a name that is not UTF-8");
        const std::size_t colon = written.find(':');
        const std::string_view p = colon == std::string_view::npos ? std::string_view() : written.substr(0, colon);
        const std::string_view l = colon == std::string_view::npos ? written : written.substr(colon + 1);
        if (!detail::xml_name(l) || (colon != std::string_view::npos && !detail::xml_name(p)))
            return fail(where, std::format("{} is not an XML name", written));
        local  = l;
        prefix = p;
        if (p.empty()) {
            // The default namespace is for elements; an attribute without a prefix is in none.
            const std::string* d = element ? bound(scope, "") : nullptr;
            uri = d ? *d : std::string();
            return true;
        }
        if (p == "xml") {
            uri = kXmlNamespace;
            return true;
        }
        const std::string* d = bound(scope, p);
        if (!d) return fail(where, std::format("the namespace prefix {} is not declared", p));
        uri = *d;
        return true;
    }
};

} // namespace

bool blank(std::string_view text)
{
    return std::all_of(text.begin(), text.end(), [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; });
}

std::string Node::text() const
{
    std::string all;
    for (const Item& i : content)
        if (i.element < 0) all += i.text;
    return all;
}

const Attribute* Node::attribute(std::string_view uri_, std::string_view local_) const
{
    for (const Attribute& a : attributes)
        if (a.local == local_ && a.uri == uri_) return &a;
    return nullptr;
}

Parsed parse(std::string_view xml)
{
    Parsed out;
    pugi::xml_document doc;
    // White space kept as text; a document type declaration kept, to be refused.
    const unsigned flags = pugi::parse_default | pugi::parse_ws_pcdata | pugi::parse_doctype;
    const pugi::xml_parse_result res = doc.load_buffer(xml.data(), xml.size(), flags);
    if (!res) {
        out.where = line_column(xml, static_cast<std::size_t>(res.offset));
        out.why   = std::format("not XML: {}", res.description());
        return out;
    }
    pugi::xml_node root;
    for (const pugi::xml_node c : doc.children()) {
        if (c.type() == pugi::node_doctype) {
            out.where = "the document";
            out.why   = "a document type declaration: no DTD is read, so an entity it declares would not be expanded";
            return out;
        }
        if (c.type() == pugi::node_element) {
            if (root) {
                out.where = "the document";
                out.why   = std::format("not XML: a second element, {}, beside the root element {}", c.name(), root.name());
                return out;
            }
            root = c;
        } else if ((c.type() == pugi::node_pcdata || c.type() == pugi::node_cdata) && !blank(c.value())) {
            out.where = "the document";
            out.why   = "not XML: text outside the root element";
            return out;
        }
    }
    if (!root) {
        out.where = "the document";
        out.why   = "not XML: no element";
        return out;
    }
    Scope scope;
    std::map<std::pair<std::string, std::string>, int> siblings;
    out.ok = Builder(out).element(root, out.root, std::string(), scope, siblings);
    if (!out.ok) out.root = Node();
    return out;
}

} // namespace dashjson::xmltree
