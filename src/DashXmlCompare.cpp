#include "DashXmlCompare.h"

#include "DashJson.h"
#include "DashJsonModel.h"
#include "DashXmlTree.h"
#include "JsonText.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <utility>

namespace dashjson {

namespace {

using xmltree::Node;

// How two values of one type stand to each other.
enum class Same : std::uint8_t { Identical, Space, Boolean, Number, No };

// The stronger statement of two: a difference over any equality, and of the
// equalities the one that says more than white space.
Same worse(Same a, Same b)
{
    if (a == Same::No || b == Same::No) return Same::No;
    if (a == Same::Number || b == Same::Number) return Same::Number;
    if (a == Same::Boolean || b == Same::Boolean) return Same::Boolean;
    if (a == Same::Space || b == Same::Space) return Same::Space;
    return Same::Identical;
}

std::optional<bool> truth(std::string_view v)
{
    if (v == "true" || v == "1") return true;
    if (v == "false" || v == "0") return false;
    return std::nullopt;
}

std::optional<double> number_of(std::string_view v)
{
    const std::optional<std::string> text = schema::decimal_text(v);
    if (!text) return std::nullopt;
    double d = 0;
    const auto [end, ec] = std::from_chars(text->data(), text->data() + text->size(), d);
    if (ec != std::errc() || end != text->data() + text->size()) return std::nullopt;
    return d;
}

std::vector<std::string_view> items(std::string_view list)
{
    std::vector<std::string_view> out;
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
    std::size_t i = 0;
    while (i < list.size()) {
        while (i < list.size() && blank(list[i])) ++i;
        std::size_t end = i;
        while (end < list.size() && !blank(list[end])) ++end;
        if (end > i) out.push_back(list.substr(i, end - i));
        i = end;
    }
    return out;
}

// `a` and `b` as values of the simple type `type`.
Same same(std::string_view a, std::string_view b, int type)
{
    if (a == b) return Same::Identical;
    const schema::Simple& s = schema::simple(type);
    if (s.variety == schema::Variety::List) {
        const std::vector<std::string_view> x = items(a), y = items(b);
        if (x.size() != y.size()) return Same::No;
        Same all = Same::Space;   // the lists are written differently, and an item may not be
        for (std::size_t i = 0; i < x.size(); ++i) all = worse(all, same(x[i], y[i], schema::refs(s).front()));
        return all;
    }
    if (s.variety == schema::Variety::Union) {
        for (const int member : schema::refs(s))
            if (const Same m = same(a, b, member); m != Same::No) return m;
        return Same::No;
    }
    const std::string x = schema::spaced(a, s.space), y = schema::spaced(b, s.space);
    if (x == y) return Same::Space;
    switch (s.json) {
        case schema::Json::String: return Same::No;
        case schema::Json::Boolean: {
            const std::optional<bool> p = truth(x), q = truth(y);
            return p && q && *p == *q ? Same::Boolean : Same::No;
        }
        case schema::Json::Integer: {
            const std::optional<std::string> p = schema::integer_text(x), q = schema::integer_text(y);
            return p && q && *p == *q ? Same::Number : Same::No;
        }
        case schema::Json::Number: {
            const std::optional<double> p = number_of(x), q = number_of(y);
            if (!p || !q) {
                // INF, -INF and NaN: "+INF" is INF.
                const auto special = [](std::string_view v) { return v == "+INF" ? std::string_view("INF") : v; };
                return !p && !q && special(x) == special(y) ? Same::Number : Same::No;
            }
            // The value space of xs:float is single precision.
            if (s.builtin == "float") return static_cast<float>(*p) == static_cast<float>(*q) ? Same::Number : Same::No;
            return *p == *q ? Same::Number : Same::No;
        }
    }
    return Same::No;
}

// A value for a report: quoted, and cut where it is long.
std::string shown(std::string_view value)
{
    constexpr std::size_t kMost = 80;
    if (value.size() <= kMost) return json::quote(value);
    // Not inside a UTF-8 sequence.
    std::size_t cut = kMost;
    while (cut > 0 && (static_cast<unsigned char>(value[cut]) & 0xC0) == 0x80) --cut;
    return std::format("{}... ({} bytes)", json::quote(value.substr(0, cut)), value.size());
}

std::string qualified(std::string_view uri, std::string_view local)
{
    if (uri.empty() || uri == kDashNamespace) return std::string(local);
    return std::format("{{{}}}{}", uri, local);
}

using Name = std::pair<std::string_view, std::string_view>;   // namespace URI, local name
Name name_of(const Node& n) { return { n.uri, n.local }; }

std::string names(const std::vector<const Node*>& nodes)
{
    constexpr std::size_t kMost = 12;
    std::string out;
    for (std::size_t i = 0; i < nodes.size() && i < kMost; ++i) out += (i ? " " : "") + nodes[i]->name();
    if (nodes.size() > kMost) out += std::format(" ... ({} elements)", nodes.size());
    return out;
}

class Comparer {
public:
    explicit Comparer(XmlComparison& out) : out_(out) {}

    // `a` and `b`, the same element; `type`: its complex type, or -1;
    // `simple`: the simple type of a text-only element, or -1.
    void element(const Node& a, const Node& b, int type, int simple)
    {
        const schema::Complex* t = type >= 0 ? &schema::complex(type) : nullptr;
        attributes(a, b, t);
        text(a, b, t, simple);
        children(a, b, t);
    }

private:
    XmlComparison& out_;

    void differ(std::string_view kind, std::string where, std::string first, std::string second)
    {
        out_.differences.push_back({ std::string(kind), std::move(where), std::move(first), std::move(second) });
    }

    // Counts an equality that is not identity; false for a difference.
    bool equal(Same s)
    {
        switch (s) {
            case Same::Identical: return true;
            case Same::Space: ++out_.equal_space; return true;
            case Same::Boolean: ++out_.equal_boolean; return true;
            case Same::Number: ++out_.equal_number; return true;
            case Same::No: break;
        }
        return false;
    }

    static std::string attribute_path(const Node& n, const xmltree::Attribute& a)
    {
        return std::format("{}/@{}", n.path, a.prefix.empty() ? a.local : a.prefix + ":" + a.local);
    }

    // An attribute one side has alone.
    void alone(const Node& n, const xmltree::Attribute& a, bool in_first)
    {
        std::string_view kind = in_first ? "attribute-missing" : "attribute-added";
        if (a.uri == schema::kXsiNamespace) {
            kind = "xsi-attribute";
        } else if (a.uri == kXlinkNamespace && n.uri == kDashNamespace) {
            const std::string v = schema::spaced(a.value, schema::Space::Collapse);
            if ((a.local == "type" && v == "simple") || (a.local == "show" && v == "embed")) kind = "xlink-fixed-attribute";
        }
        differ(kind, attribute_path(n, a), in_first ? shown(a.value) : "absent", in_first ? "absent" : shown(a.value));
    }

    void attributes(const Node& a, const Node& b, const schema::Complex* t)
    {
        for (const xmltree::Attribute& x : a.attributes) {
            const xmltree::Attribute* y = b.attribute(x.uri, x.local);
            if (!y) {
                alone(a, x, true);
                continue;
            }
            const schema::Attribute* d = t ? schema::attribute(*t, x.uri, x.local) : nullptr;
            const Same s = d ? same(x.value, y->value, d->type) : (x.value == y->value ? Same::Identical : Same::No);
            if (!equal(s)) differ("attribute-value", attribute_path(a, x), shown(x.value), shown(y->value));
        }
        for (const xmltree::Attribute& y : b.attributes)
            if (!a.attribute(y.uri, y.local)) alone(a, y, false);
    }

    // Where the text of `n` stands among its child elements: 't' for a run
    // of text that is not white space alone, 'e' for an element.
    static std::string layout(const Node& n)
    {
        std::string out;
        for (const Node::Item& i : n.content) {
            if (i.element >= 0) out += 'e';
            else if (!xmltree::blank(i.text) && (out.empty() || out.back() != 't')) out += 't';
        }
        return out;
    }

    void text(const Node& a, const Node& b, const schema::Complex* t, int simple)
    {
        const std::string x = a.text(), y = b.text();
        const int type = t ? t->simple_content : simple;
        if (type >= 0) {
            if (!equal(same(x, y, type))) differ("text", a.path, shown(x), shown(y));
            return;
        }
        // No type for the text: white space alone is no text, any other is compared as written.
        if (xmltree::blank(x) && xmltree::blank(y)) return;
        if (x != y) {
            differ("text", a.path, shown(x), shown(y));
            return;
        }
        const std::string p = layout(a), q = layout(b);
        if (p != q) differ("text-position", a.path, p, q);
    }

    void children(const Node& a, const Node& b, const schema::Complex* t)
    {
        std::vector<std::pair<const Node*, const Node*>> pairs;
        const auto same_names = [&] {
            if (a.children.size() != b.children.size()) return false;
            for (std::size_t i = 0; i < a.children.size(); ++i)
                if (name_of(a.children[i]) != name_of(b.children[i])) return false;
            return true;
        };
        if (same_names()) {
            for (std::size_t i = 0; i < a.children.size(); ++i) pairs.emplace_back(&a.children[i], &b.children[i]);
        } else {
            // By name: the elements of one name pair up in their order.
            struct Group {
                Name name;
                std::vector<const Node*> first, second;
            };
            std::vector<Group> groups;
            const auto group = [&](const Node& n) -> Group& {
                for (Group& g : groups)
                    if (g.name == name_of(n)) return g;
                groups.push_back({ name_of(n), {}, {} });
                return groups.back();
            };
            for (const Node& c : a.children) group(c).first.push_back(&c);
            for (const Node& c : b.children) group(c).second.push_back(&c);
            bool counts = true;
            for (const Group& g : groups) {
                const std::string where = std::format("{}/{}", a.path, qualified(g.name.first, g.name.second));
                if (g.second.empty()) {
                    differ("element-missing", where, std::format("{}", g.first.size()), "absent");
                } else if (g.first.empty()) {
                    differ("element-added", where, "absent", std::format("{}", g.second.size()));
                } else if (g.first.size() != g.second.size()) {
                    differ("element-count", where, std::format("{}", g.first.size()), std::format("{}", g.second.size()));
                }
                counts = counts && g.first.size() == g.second.size();
                for (std::size_t i = 0; i < std::min(g.first.size(), g.second.size()); ++i)
                    pairs.emplace_back(g.first[i], g.second[i]);
            }
            if (counts) {
                std::vector<const Node*> x, y;
                for (const Node& c : a.children) x.push_back(&c);
                for (const Node& c : b.children) y.push_back(&c);
                differ("sibling-order", a.path, names(x), names(y));
            }
        }
        for (const auto& [x, y] : pairs) {
            int type = -1, simple = -1;
            if (t && x->uri == kDashNamespace)
                if (const schema::Particle* p = schema::element(*t, x->local)) {
                    type   = p->complex;
                    simple = p->simple;
                }
            element(*x, *y, type, simple);
        }
    }
};

} // namespace

XmlComparison compare_xml(std::string_view first, std::string_view second)
{
    XmlComparison out;
    const xmltree::Parsed a = xmltree::parse(first);
    if (!a.ok) {
        out.where = "the first document, " + a.where;
        out.why   = a.why;
        return out;
    }
    const xmltree::Parsed b = xmltree::parse(second);
    if (!b.ok) {
        out.where = "the second document, " + b.where;
        out.why   = b.why;
        return out;
    }
    out.ok = true;
    if (name_of(a.root) != name_of(b.root)) {
        out.differences.push_back({ "root", "/", qualified(a.root.uri, a.root.local), qualified(b.root.uri, b.root.local) });
        return out;
    }
    const bool mpd = a.root.uri == kDashNamespace && a.root.local == "MPD";
    Comparer(out).element(a.root, b.root, mpd ? schema::root() : -1, -1);
    return out;
}

} // namespace dashjson
