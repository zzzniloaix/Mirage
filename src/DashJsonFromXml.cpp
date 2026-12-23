// dashjson::to_json (src/DashJson.h): an XML MPD written as a JSON MPD, by
// the text of the draft at tag v0.9-cr and the table of src/DashJsonModel.h.
// Where the text does not decide, docs/JSON_MPD.md lists the reading; the
// rule here is one: what is written converts back, by to_xml() with
// schema_model(), to the content it was written from, and what cannot be
// written so is refused.

#include "DashJson.h"

#include "DashJsonModel.h"
#include "DashXmlText.h"
#include "DashXmlTree.h"
#include "JsonText.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <utility>

namespace dashjson {

namespace {

using schema::kXmlNamespace;
using schema::kXsiNamespace;
using xmltree::Node;

bool upper_initial(std::string_view name) { return !name.empty() && name.front() >= 'A' && name.front() <= 'Z'; }

// ── The JSON being written ───────────────────────────────────────────────────

// A value of the JSON MPD: a scalar as its JSON text (a number as its
// digits, so that none is lost), an object, or an array.
struct J {
    enum class Kind : std::uint8_t { Scalar, Object, Array };
    Kind        kind = Kind::Object;
    std::string scalar;
    bool        string = false;   // the scalar is a string
    std::vector<std::pair<std::string, J>> members;
    std::vector<J> items;

    static J text(std::string_view s)
    {
        J j;
        j.kind   = Kind::Scalar;
        j.scalar = json::quote(s);
        j.string = true;
        return j;
    }
    static J literal(std::string s)
    {
        J j;
        j.kind   = Kind::Scalar;
        j.scalar = std::move(s);
        return j;
    }
    static J array()
    {
        J j;
        j.kind = Kind::Array;
        return j;
    }
    bool is_scalar() const { return kind == Kind::Scalar; }
    J*   find(std::string_view key)
    {
        for (auto& m : members)
            if (m.first == key) return &m.second;
        return nullptr;
    }
};

void write(std::string& out, const J& j, JsonLayout layout, int depth)
{
    const bool indent = layout == JsonLayout::Indented;
    const auto line = [&](int d) {
        if (!indent) return;
        out += '\n';
        out.append(static_cast<std::size_t>(d) * 2, ' ');
    };
    switch (j.kind) {
        case J::Kind::Scalar: out += j.scalar; break;
        case J::Kind::Object:
            if (j.members.empty()) {
                out += "{}";
                break;
            }
            out += '{';
            for (std::size_t i = 0; i < j.members.size(); ++i) {
                if (i) out += ',';
                line(depth + 1);
                out += json::quote(j.members[i].first);
                out += indent ? ": " : ":";
                write(out, j.members[i].second, layout, depth + 1);
            }
            line(depth);
            out += '}';
            break;
        case J::Kind::Array: {
            if (j.items.empty()) {
                out += "[]";
                break;
            }
            const bool flat = std::all_of(j.items.begin(), j.items.end(), [](const J& x) { return x.is_scalar(); });
            out += '[';
            for (std::size_t i = 0; i < j.items.size(); ++i) {
                if (i) out += flat && indent ? ", " : ",";
                if (!flat) line(depth + 1);
                write(out, j.items[i], layout, depth + 1);
            }
            if (!flat) line(depth);
            out += ']';
            break;
        }
    }
}

// ── The conversion ───────────────────────────────────────────────────────────

// A namespace of the document: an entry of the root's "$ns".
struct Space {
    std::string uri, prefix;
    std::vector<std::string> attributes;
    bool default_ns     = false;   // stands as xmlns="…" on the element named `prefix`
    bool attribute_only = false;   // XLink, xml: to_xml takes every primitive value for an attribute

    bool lists(std::string_view name) const { return std::find(attributes.begin(), attributes.end(), name) != attributes.end(); }
};

class Writer {
public:
    explicit Writer(ConvertedJson& out) : out_(out) {}

    // The JSON MPD of `root`; refused() says whether it is one.
    J run(const Node& root)
    {
        if (root.uri != kDashNamespace || root.local != "MPD") {
            refuse(root.path, std::format("the root element is {}{}, not MPD of the DASH namespace {}", root.name(),
                                          root.uri.empty() ? std::string(" in no namespace") : " of the namespace " + root.uri,
                                          kDashNamespace));
            return J();
        }
        collect(root, nullptr);
        if (refused_) return J();
        J body = typed(root, schema::root());
        J mpd;
        if (!spaces_.empty()) {
            J registry;
            for (const Space& s : spaces_) {
                if (!s.default_ns && s.attributes.empty()) {
                    registry.members.emplace_back(s.uri, J::text(s.prefix));
                    continue;
                }
                J entry;
                entry.members.emplace_back("prefix", J::text(s.prefix));
                if (!s.attributes.empty()) {
                    J names = J::array();
                    for (const std::string& a : s.attributes) names.items.push_back(J::text(a));
                    entry.members.emplace_back("attributes", std::move(names));
                }
                if (s.default_ns) entry.members.emplace_back("defaultNs", J::literal("true"));
                registry.members.emplace_back(s.uri, std::move(entry));
            }
            mpd.members.emplace_back("$ns", std::move(registry));
        }
        for (auto& m : body.members) mpd.members.push_back(std::move(m));
        return mpd;
    }

    bool refused() const { return refused_; }

private:
    ConvertedJson&     out_;
    std::vector<Space> spaces_;
    bool               refused_ = false;

    // The first refusal is the one reported. The walk goes on to its end
    // without one more step down (every function that descends returns at
    // once when refused_), and what it has written is dropped.
    void refuse(std::string where, std::string why)
    {
        if (refused_) return;
        refused_   = true;
        out_.where = std::move(where);
        out_.why   = std::move(why);
    }
    void note(std::string where, std::string what) { out_.notes.push_back({ std::move(where), std::move(what) }); }

    Space* by_uri(std::string_view uri)
    {
        for (Space& s : spaces_)
            if (s.uri == uri) return &s;
        return nullptr;
    }
    const Space* by_prefix(std::string_view prefix) const
    {
        for (const Space& s : spaces_)
            if (s.prefix == prefix) return &s;
        return nullptr;
    }
    // The entry of `uri`; nullptr, refused, when it has none.
    Space* space_of(std::string_view uri, const std::string& where)
    {
        Space* s = by_uri(uri);
        if (!s) refuse(where, std::format("the namespace {} has no entry: not declared with a prefix", uri));
        return s;
    }

    // ── The namespaces: every declaration, at any depth, hoisted to one registry ──

    void declare(const std::string& prefix, const std::string& uri, bool default_form, const std::string& where)
    {
        if (Space* have = by_uri(uri)) {
            if (have->prefix == prefix && have->default_ns == default_form) return;
            if (have->default_ns && default_form)
                return refuse(where, std::format("the namespace {} is declared as a default namespace on two element names, {} "
                                                 "and {}: \"$ns\" holds one entry for a namespace",
                                                 uri, have->prefix, prefix));
            if (have->default_ns != default_form)
                return refuse(where, std::format("the namespace {} is used both with a prefix and as a default namespace "
                                                 "(xmlns=\"…\"): \"$ns\" holds one entry for a namespace",
                                                 uri));
            return refuse(where, std::format("the namespace {} has two prefixes, {} and {}", uri, have->prefix, prefix));
        }
        if (const Space* other = by_prefix(prefix)) {
            if (default_form || other->default_ns)
                return refuse(where, std::format("{} is the name of an element that declares the default namespace {} and also "
                                                 "stands for the namespace {}: one key cannot be both",
                                                 prefix, default_form ? uri : other->uri, default_form ? other->uri : uri));
            return refuse(where, std::format("the prefix {} is bound to two namespaces, {} and {}", prefix, other->uri, uri));
        }
        if (default_form && schema::any_name(prefix))
            return refuse(where, std::format("the element {} declares a default namespace and is named like a DASH attribute or "
                                             "element: its name is its key in the JSON",
                                             prefix));
        if (!detail::xml_chars(uri)) return refuse(where, "a namespace URI with a character XML 1.0 cannot hold");
        Space s;
        s.uri            = uri;
        s.prefix         = prefix;
        s.default_ns     = default_form;
        s.attribute_only = uri == kXlinkNamespace || uri == kXmlNamespace;
        spaces_.push_back(std::move(s));
    }

    void lists(std::string_view uri, const std::string& name, const std::string& where)
    {
        Space* s = space_of(uri, where);
        if (s && !s->attribute_only && !s->lists(name)) s->attributes.push_back(name);
    }

    void collect(const Node& n, const Node* parent)
    {
        if (refused_) return;
        for (const xmltree::Declaration& d : n.declarations) {
            // Not carried over: the DASH namespace, XML Schema Instance, and xml, which is never declared.
            if (d.prefix.empty() || d.prefix == "xml" || d.uri == kDashNamespace || d.uri == kXsiNamespace) continue;
            declare(d.prefix, d.uri, false, n.path);
        }
        if (n.uri.empty()) return refuse(n.path, "an element in no namespace: it has no key in the JSON");
        if (n.prefix.empty() && n.uri != kDashNamespace) {
            // xmlns="…" on an element of another namespace: its name stands for a prefix.
            if (!parent || parent->uri != n.uri || !parent->prefix.empty()) declare(n.local, n.uri, true, n.path);
        }
        const bool dash = n.uri == kDashNamespace;
        for (const xmltree::Attribute& a : n.attributes) {
            const std::string at = std::format("{}/@{}", n.path, a.prefix.empty() ? a.local : a.prefix + ":" + a.local);
            if (a.uri == kXsiNamespace) continue;
            if (a.uri == kDashNamespace)
                return refuse(at, "an attribute qualified with the DASH namespace: the JSON has a key for the attribute "
                                  "without a prefix only");
            if (a.uri == kXmlNamespace && !by_uri(kXmlNamespace)) declare("xml", std::string(kXmlNamespace), false, at);
            if (a.uri.empty()) {
                if (!dash) lists(n.uri, a.local, at);   // an attribute of an element of another namespace
            } else {
                lists(a.uri, a.local, at);
            }
        }
        for (const Node& c : n.children) collect(c, &n);
    }

    // ── Values by their type ─────────────────────────────────────────────────

    // `raw` as a value of the simple type `type`. `failed` is set when it is
    // not one; `quiet` keeps the notes back (a union trying its members).
    J coerce(std::string_view raw, int type, const std::string& where, bool& failed, bool quiet = false)
    {
        const schema::Simple& s = schema::simple(type);
        if (s.variety == schema::Variety::List) {
            J list = J::array();
            const int item = schema::refs(s).front();
            std::size_t i = 0;
            const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
            while (i < raw.size()) {
                while (i < raw.size() && blank(raw[i])) ++i;
                std::size_t end = i;
                while (end < raw.size() && !blank(raw[end])) ++end;
                if (end > i) list.items.push_back(coerce(raw.substr(i, end - i), item, where, failed, quiet));
                i = end;
            }
            return list;
        }
        if (s.variety == schema::Variety::Union) {
            for (const int member : schema::refs(s)) {
                bool no = false;
                J v = coerce(raw, member, where, no, true);
                if (!no) return v;
            }
            failed = true;
            if (!quiet) note(where, std::format("{} is of no member type of {}: kept as a string", json::quote(raw), s.name));
            return J::text(schema::spaced(raw, schema::Space::Collapse));
        }
        const std::string v = schema::spaced(raw, s.space);
        const auto kept = [&](std::string_view what) {
            failed = true;
            if (!quiet) note(where, std::format("{} is not {} (xs:{}): kept as a string", json::quote(v), what, s.builtin));
            return J::text(v);
        };
        switch (s.json) {
            case schema::Json::String: break;
            case schema::Json::Integer: {
                if (std::optional<std::string> n = schema::integer_text(v)) return J::literal(std::move(*n));
                return kept("an integer");
            }
            case schema::Json::Boolean:
                if (v == "true" || v == "1") return J::literal("true");
                if (v == "false" || v == "0") return J::literal("false");
                return kept("a boolean");
            case schema::Json::Number: {
                if (v == "INF" || v == "+INF" || v == "-INF" || v == "NaN") {
                    failed = true;
                    if (!quiet) note(where, std::format("{} has no JSON number: kept as a string", v));
                    return J::text(v);
                }
                const std::optional<std::string> literal = schema::decimal_text(v);
                if (!literal) return kept("a number");
                double d = 0;
                const auto [end, ec] = std::from_chars(literal->data(), literal->data() + literal->size(), d);
                if (ec != std::errc() || end != literal->data() + literal->size() || !std::isfinite(d))
                    return kept("a number a double can hold");
                return J::literal(json::number(d));
            }
        }
        if (!detail::xml_chars(v)) refuse(where, "a character XML 1.0 cannot hold");
        return J::text(v);
    }

    // `value` as a JSON string; refused when XML could not hold it on the way back.
    J str(std::string_view value, const std::string& where)
    {
        if (!detail::xml_chars(value)) refuse(where, "a character XML 1.0 cannot hold");
        return J::text(value);
    }

    // ── One object of the JSON, and what each of its keys stands for ─────────

    struct Object {
        enum class Key : std::uint8_t { Attribute, Element, Group };
        J obj;
        std::vector<Key> keys;   // one per member of obj

        const Key* kind(std::string_view key) const
        {
            for (std::size_t i = 0; i < obj.members.size(); ++i)
                if (obj.members[i].first == key) return &keys[i];
            return nullptr;
        }
        J& put(std::string key, J value, Key k)
        {
            obj.members.emplace_back(std::move(key), std::move(value));
            keys.push_back(k);
            return obj.members.back().second;
        }
    };

    // One more element under `key`: alone it is the value, with others an
    // array ("Object and array values are always child elements"; the text
    // gives no cardinality for a name without a schema).
    void add_element(Object& o, const std::string& key, J value, const std::string& where)
    {
        if (const Object::Key* k = o.kind(key)) {
            if (*k != Object::Key::Element)
                return refuse(where, std::format("{} is here both an attribute and a child element: one key cannot be both", key));
            J& have = *o.obj.find(key);
            // An array made here, not an element that is itself an array: elements never are.
            if (have.kind != J::Kind::Array) {
                J first = std::move(have);
                have    = J::array();
                have.items.push_back(std::move(first));
            }
            have.items.push_back(std::move(value));
            return;
        }
        o.put(key, std::move(value), Object::Key::Element);
    }

    void add_attribute(Object& o, const std::string& key, J value, const std::string& where)
    {
        if (o.kind(key))
            return refuse(where, std::format("{} is here both an attribute and a child element: one key cannot be both", key));
        o.put(key, std::move(value), Object::Key::Attribute);
    }

    // The group of `s` in `o`: the object under its prefix key.
    Object& group(std::vector<std::pair<std::string, Object>>& groups, const Space& s)
    {
        for (auto& g : groups)
            if (g.first == s.prefix) return g.second;
        groups.emplace_back(s.prefix, Object());
        return groups.back().second;
    }

    // What the other namespaces put on one element: a group per prefix, and
    // the elements that declare their namespace as a default, under their name.
    struct Extensions {
        std::vector<std::pair<std::string, Object>> groups;
        Object defaults;
    };

    // An attribute of another namespace than its element's.
    void ext_attribute(Extensions& ext, const xmltree::Attribute& a, const std::string& where)
    {
        const Space* s = space_of(a.uri, where);
        if (!s) return;
        if (s->default_ns)
            return refuse(where, std::format("an attribute of the namespace {}, which is declared as a default namespace only", a.uri));
        add_attribute(group(ext.groups, *s), a.local, str(a.value, where), where);
    }

    // A child element of another namespace than its parent's.
    void ext_child(Extensions& ext, const Node& c)
    {
        if (c.uri == kDashNamespace)
            return refuse(c.path, "an element of the DASH namespace inside an element of another namespace: the JSON keeps "
                                  "such content under its namespace's prefix, and the DASH namespace has none");
        const Space* s = space_of(c.uri, c.path);
        if (!s) return;
        if (s->default_ns) {
            if (s->prefix != c.local)
                return refuse(c.path, std::format("the namespace {} is declared as a default namespace on two element names, {} "
                                                  "and {}",
                                                  c.uri, s->prefix, c.local));
            add_element(ext.defaults, s->prefix, ext_value(c, *s, true), c.path);
            return;
        }
        add_named(group(ext.groups, *s), *s, c);
    }

    // The element `c` of the namespace `s` under its local name in `o`.
    void add_named(Object& o, const Space& s, const Node& c)
    {
        J value = ext_value(c, s, false);
        // A string under a name the namespace lists as an attribute would be
        // read back as that attribute: the element is written as an object
        // with its text, which is always a child element.
        if (value.is_scalar() && (s.attribute_only || s.lists(c.local))) {
            J wrapped;
            wrapped.members.emplace_back("$value", std::move(value));
            value = std::move(wrapped);
        }
        add_element(o, c.local, std::move(value), c.path);
    }

    // The element `n` of the namespace `s`: a string when it is text alone,
    // else an object of its attributes, its child elements and its text.
    J ext_value(const Node& n, const Space& s, bool object)
    {
        if (refused_) return J();
        Object     o;
        Extensions ext;
        for (const xmltree::Attribute& a : n.attributes) {
            const std::string at = std::format("{}/@{}", n.path, a.prefix.empty() ? a.local : a.prefix + ":" + a.local);
            if (a.uri == kXsiNamespace) {
                note(at, "dropped: the XML Schema Instance namespace is not carried over");
            } else if (a.uri.empty() || a.uri == n.uri) {
                add_attribute(o, a.local, str(a.value, at), at);
                if (!a.uri.empty())
                    note(at, "an attribute with the prefix of its own element's namespace: it comes back without the prefix");
            } else {
                ext_attribute(ext, a, at);
            }
        }
        for (const Node& c : n.children) {
            if (c.uri == n.uri) add_named(o, s, c);
            else ext_child(ext, c);
        }
        // A key that is the prefix of another namespace is read back as that
        // namespace's content unless its value is a string.
        for (std::size_t i = 0; i < o.obj.members.size(); ++i) {
            const auto& [key, value] = o.obj.members[i];
            const Space* other = by_prefix(key);
            if (other && other != &s && !value.is_scalar())
                refuse(n.path, std::format("{} is here the name of {} and is also the prefix of the namespace {}: the key would "
                                           "be read as the prefix",
                                           key, o.keys[i] == Object::Key::Attribute ? "an attribute" : "a child element",
                                           other->uri));
        }
        merge(o, ext, n.path);
        const std::string text = n.text();
        if (o.obj.members.empty()) {
            if (xmltree::blank(text)) return J();
            if (!object) return str(text, n.path);
        }
        if (!xmltree::blank(text)) {
            if (!n.children.empty())
                note(n.path, "text among child elements: it comes back as one text before them");
            o.obj.members.insert(o.obj.members.begin(), { "$value", str(text, n.path) });
        }
        return std::move(o.obj);
    }

    // The groups of `ext` appended to `o`, each under its key.
    void merge(Object& o, Extensions& ext, const std::string& where)
    {
        for (auto& [prefix, g] : ext.groups) {
            if (o.kind(prefix))
                refuse(where, std::format("{} is here both a name of the element's own and the prefix of another namespace", prefix));
            o.put(prefix, std::move(g.obj), Object::Key::Group);
        }
        for (std::size_t i = 0; i < ext.defaults.obj.members.size(); ++i) {
            auto& [name, value] = ext.defaults.obj.members[i];
            if (o.kind(name))
                refuse(where, std::format("{} is here both a name of the element's own and an element that declares a default namespace",
                                          name));
            o.put(name, std::move(value), Object::Key::Group);
        }
    }

    // ── Content of the DASH namespace ────────────────────────────────────────

    // A name of the DASH namespace the schema does not give this element.
    void check_unknown(const std::string& name, bool attribute, const std::string& where)
    {
        if (const Space* s = by_prefix(name))
            refuse(where, std::format("{} is not in the schema and is also {} of the namespace {}: the key would be read as that",
                                      name, s->default_ns ? "the element name" : "the prefix", s->uri));
        if (attribute && upper_initial(name))
            refuse(where, std::format("the attribute {} is not in the schema and has an upper-case initial: without the schema a "
                                      "string under such a name is read back as a child element",
                                      name));
    }

    // xlink:type and xlink:show on an element of the DASH namespace.
    void check_xlink(const xmltree::Attribute& a, const std::string& where)
    {
        if (a.uri != kXlinkNamespace) return;
        const std::string_view fixed = a.local == "type" ? "simple" : a.local == "show" ? "embed" : "";
        if (!fixed.empty() && schema::spaced(a.value, schema::Space::Collapse) != fixed)
            refuse(where, std::format("xlink:{} is fixed to \"{}\"", a.local, fixed));
    }

    // An element of the DASH namespace the schema has no type for: its
    // attributes strings, its child elements by the same rule.
    J generic(const Node& n)
    {
        if (refused_) return J();
        Object     o;
        Extensions ext;
        for (const xmltree::Attribute& a : n.attributes) {
            const std::string at = std::format("{}/@{}", n.path, a.prefix.empty() ? a.local : a.prefix + ":" + a.local);
            if (a.uri == kXsiNamespace) {
                note(at, "dropped: the XML Schema Instance namespace is not carried over");
            } else if (a.uri.empty()) {
                check_unknown(a.local, true, at);
                add_attribute(o, a.local, str(a.value, at), at);
            } else {
                check_xlink(a, at);
                ext_attribute(ext, a, at);
            }
        }
        for (const Node& c : n.children) {
            if (c.uri != kDashNamespace) {
                ext_child(ext, c);
                continue;
            }
            check_unknown(c.local, false, c.path);
            add_element(o, c.local, unnamed(c), c.path);
        }
        merge(o, ext, n.path);
        const std::string text = n.text();
        if (o.obj.members.empty()) return xmltree::blank(text) ? J() : str(text, n.path);
        if (!xmltree::blank(text)) {
            if (!n.children.empty()) note(n.path, "text among child elements: it comes back as one text before them");
            o.obj.members.insert(o.obj.members.begin(), { "$value", str(text, n.path) });
        }
        return std::move(o.obj);
    }

    // generic(), as a value that reads back as a child element: without the
    // schema a string under a name with no upper-case initial is an
    // attribute, so there the text goes into an object.
    J unnamed(const Node& c)
    {
        J value = generic(c);
        if (value.is_scalar() && !upper_initial(c.local)) {
            J wrapped;
            wrapped.members.emplace_back("$value", std::move(value));
            return wrapped;
        }
        return value;
    }

    // An element of the complex type `type`.
    J typed(const Node& n, int type)
    {
        if (refused_) return J();
        const schema::Complex& t = schema::complex(type);
        const std::span<const schema::Attribute> declared  = schema::attributes(t);
        const std::span<const schema::Particle>  particles = schema::particles(t);

        std::vector<std::optional<J>> known(declared.size());
        Object     unknown_attributes;
        Extensions ext;
        for (const xmltree::Attribute& a : n.attributes) {
            const std::string at = std::format("{}/@{}", n.path, a.prefix.empty() ? a.local : a.prefix + ":" + a.local);
            if (a.uri == kXsiNamespace) {
                // "xsi:schemaLocation and xsi:noNamespaceSchemaLocation" are named; the namespace is stripped whole.
                if (a.local != "schemaLocation" && a.local != "noNamespaceSchemaLocation")
                    note(at, "dropped: the XML Schema Instance namespace is not carried over");
                continue;
            }
            if (!a.uri.empty()) {
                check_xlink(a, at);
                ext_attribute(ext, a, at);
                continue;
            }
            const schema::Attribute* d = schema::attribute(t, "", a.local);
            if (d) {
                bool failed = false;
                known[static_cast<std::size_t>(d - declared.data())] = coerce(a.value, d->type, at, failed);
                continue;
            }
            if (schema::element(t, a.local))
                refuse(at, std::format("{} is a child element of {} in the schema, and here an attribute: one key cannot be both",
                                       a.local, t.name));
            check_unknown(a.local, true, at);
            note(at, std::format("not an attribute of {} in the schema: kept as a string", t.name));
            add_attribute(unknown_attributes, a.local, str(a.value, at), at);
        }

        std::vector<std::optional<J>> elements(particles.size());
        std::vector<bool> spilled(particles.size(), false);   // a singleton that stood again: an array now
        Object unknown_elements;
        for (const Node& c : n.children) {
            if (c.uri != kDashNamespace) {
                ext_child(ext, c);
                continue;
            }
            int place = 0;
            const schema::Particle* p = schema::element(t, c.local, &place);
            if (!p) {
                if (schema::attribute(t, "", c.local))
                    refuse(c.path, std::format("{} is an attribute of {} in the schema, and here a child element: one key cannot "
                                               "be both",
                                               c.local, t.name));
                check_unknown(c.local, false, c.path);
                if (unknown_attributes.kind(c.local))
                    refuse(c.path, std::format("{} is here both an attribute and a child element: one key cannot be both", c.local));
                note(c.path, std::format("not a child element of {} in the schema: converted without a type", t.name));
                add_element(unknown_elements, c.local, unnamed(c), c.path);
                continue;
            }
            J value = of_particle(c, *p);
            std::optional<J>& slot = elements[static_cast<std::size_t>(place)];
            if (p->array()) {
                if (!slot) slot = J::array();
                slot->items.push_back(std::move(value));
            } else if (!slot) {
                slot = std::move(value);
            } else {
                // More than the schema allows: an array keeps them all, and
                // to_xml writes an element for each of its items.
                if (!spilled[static_cast<std::size_t>(place)]) {
                    spilled[static_cast<std::size_t>(place)] = true;
                    J first = std::move(*slot);
                    slot    = J::array();
                    slot->items.push_back(std::move(first));
                    note(c.path, std::format("{} stands more than once where the schema allows one: written as an array", c.local));
                }
                slot->items.push_back(std::move(value));
            }
        }

        // No prefix "at the same object level where the prefix key would
        // appear" may be a DASH name of that level.
        for (const auto& g : ext.groups) check_level(g.first, t, n.path);
        for (const auto& m : ext.defaults.obj.members) check_level(m.first, t, n.path);

        Object o;
        const std::string text = n.text();
        if (t.simple_content >= 0) {
            bool failed = false;
            o.put("$value", coerce(text, t.simple_content, n.path, failed), Object::Key::Attribute);
        } else if (!xmltree::blank(text)) {
            if (!t.mixed)
                note(n.path, std::format("text in an element whose type, {}, has none: kept as \"$value\"", t.name));
            else if (!n.children.empty())
                note(n.path, "text among child elements: it comes back as one text before them");
            o.put("$value", str(text, n.path), Object::Key::Attribute);
        }
        for (std::size_t i = 0; i < declared.size(); ++i)
            if (known[i]) o.put(std::string(declared[i].name), std::move(*known[i]), Object::Key::Attribute);
        for (auto& m : unknown_attributes.obj.members) o.put(std::move(m.first), std::move(m.second), Object::Key::Attribute);
        for (std::size_t i = 0; i < particles.size(); ++i)
            if (elements[i]) o.put(std::string(particles[i].name), std::move(*elements[i]), Object::Key::Element);
        for (auto& m : unknown_elements.obj.members) o.put(std::move(m.first), std::move(m.second), Object::Key::Element);
        merge(o, ext, n.path);
        return std::move(o.obj);
    }

    void check_level(const std::string& prefix, const schema::Complex& t, const std::string& where)
    {
        if (schema::attribute(t, "", prefix) || schema::element(t, prefix))
            refuse(where, std::format("the namespace prefix {} is also the name of a DASH property of this element ({})", prefix,
                                      t.name));
    }

    // The child element `c`, declared by the particle `p`.
    J of_particle(const Node& c, const schema::Particle& p)
    {
        if (p.complex >= 0) return typed(c, p.complex);
        // A text-only element: a string. With an attribute or a child
        // element, which its type has not, it is written as an object.
        const bool bare = p.simple >= 0 && c.children.empty()
                          && std::all_of(c.attributes.begin(), c.attributes.end(),
                                         [](const xmltree::Attribute& a) { return a.uri == kXsiNamespace; });
        if (!bare) {
            note(c.path, std::format("{} is a text-only element in the schema and has attributes or child elements here: "
                                     "written as an object",
                                     c.local));
            J value = generic(c);
            if (value.is_scalar()) {
                J wrapped;
                wrapped.members.emplace_back("$value", std::move(value));
                return wrapped;
            }
            return value;
        }
        for (const xmltree::Attribute& a : c.attributes)
            note(std::format("{}/@{}:{}", c.path, a.prefix, a.local), "dropped: the XML Schema Instance namespace is not carried over");
        bool failed = false;
        return coerce(c.text(), p.simple, c.path, failed);
    }
};

} // namespace

std::string error_text(const ConvertedJson& c)
{
    return std::format("{}: {}", c.where.empty() ? std::string_view("the document") : std::string_view(c.where), c.why);
}

ConvertedJson to_json(std::string_view xml_text, JsonLayout layout)
{
    ConvertedJson out;
    xmltree::Parsed doc = xmltree::parse(xml_text);
    if (!doc.ok) {
        out.where = std::move(doc.where);
        out.why   = std::move(doc.why);
        return out;
    }
    Writer writer(out);
    const J mpd = writer.run(doc.root);
    if (writer.refused()) return out;
    write(out.json, mpd, layout, 0);
    out.json += '\n';
    out.ok = true;
    return out;
}

} // namespace dashjson
