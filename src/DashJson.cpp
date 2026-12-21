#include "DashJson.h"

#include "DashXmlText.h"
#include "JsonRead.h"
#include "JsonText.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <utility>

namespace dashjson {

namespace {

constexpr std::string_view kXsiNamespace = "http://www.w3.org/2001/XMLSchema-instance";
constexpr std::string_view kXmlNamespace = "http://www.w3.org/XML/1998/namespace";

// ── The naming convention ────────────────────────────────────────────────────

bool upper_initial(std::string_view name) { return !name.empty() && name.front() >= 'A' && name.front() <= 'Z'; }

class NamingConvention final : public Model {
public:
    Type root() const override { return kNoType; }
    Property property(Type, std::string_view name, bool primitive) const override
    {
        Property p;
        p.kind = primitive && !upper_initial(name) ? Kind::Attribute : Kind::Element;
        // The three elements of the MPD schema whose type is a plain
        // xs:string, in ProgramInformation: a string in JSON as well.
        p.known = primitive && (name == "Title" || name == "Source" || name == "Copyright");
        return p;
    }
    bool dash_name(Type, std::string_view) const override { return false; }
    int  extension_order(Type) const override { return 0; }
    bool xlink_fixed(Type, std::string_view) const override { return true; }
};

// ── XML text ─────────────────────────────────────────────────────────────────

} // namespace

namespace detail {

bool xml_name(std::string_view s)
{
    if (s.empty()) return false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        const bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c >= 0x80;
        const bool more = (c >= '0' && c <= '9') || c == '-' || c == '.';
        if (!letter && !(more && i > 0)) return false;
    }
    return true;
}

// (Valid UTF-8 here: json::parse reads no other string.)
bool xml_chars(std::string_view s)
{
    for (std::size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') return false;
        if (c == 0xEF && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xBF
            && static_cast<unsigned char>(s[i + 2]) >= 0xBE)
            return false;
    }
    return true;
}

} // namespace detail

namespace {

using detail::xml_chars;
using detail::xml_name;

void escape(std::string& out, std::string_view s, bool attribute)
{
    for (const char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '\r': out += "&#13;"; break;
            case '"':
                if (attribute) out += "&quot;";
                else out += c;
                break;
            // In an attribute a parser turns these into spaces unless they are references.
            case '\t':
                if (attribute) out += "&#9;";
                else out += c;
                break;
            case '\n':
                if (attribute) out += "&#10;";
                else out += c;
                break;
            default: out += c;
        }
    }
}

// An element being built: what the JSON says of it, before it is written.
struct Node {
    std::string name;                                            // as written: "Period", "cenc:pssh"
    std::string xmlns;                                           // the default namespace declared on it; empty = none
    std::vector<std::pair<std::string, std::string>> attrs;      // in the JSON text's order
    std::string text;                                            // "$value"; written before the child elements
    std::vector<Node> children;
    int order = 0;                                               // Model::Property::order
};

// An element with text is written on one line, its child elements with it,
// so that no white space is added to its text; any other with a line and two
// more spaces of indentation per child element.
void write(std::string& out, const Node& n, int depth, bool inline_)
{
    if (!inline_) out.append(static_cast<std::size_t>(depth) * 2, ' ');
    out += '<';
    out += n.name;
    if (!n.xmlns.empty()) {
        out += " xmlns=\"";
        escape(out, n.xmlns, true);
        out += '"';
    }
    for (const auto& [name, value] : n.attrs) {
        out += ' ';
        out += name;
        out += "=\"";
        escape(out, value, true);
        out += '"';
    }
    if (n.text.empty() && n.children.empty()) {
        out += "/>";
    } else {
        out += '>';
        const bool flat = inline_ || !n.text.empty();
        escape(out, n.text, false);
        if (!flat) out += '\n';
        for (const Node& c : n.children) write(out, c, depth + 1, flat);
        if (!flat) out.append(static_cast<std::size_t>(depth) * 2, ' ');
        out += "</";
        out += n.name;
        out += '>';
    }
    if (!inline_) out += '\n';
}

// ── The conversion ───────────────────────────────────────────────────────────

// An entry of the root's "$ns".
struct Namespace {
    std::string uri, prefix;
    std::vector<std::string> attributes;   // the local names that are attributes
    bool default_ns = false;               // declared on its element as xmlns="…", the prefix being the element's name
    bool attribute_only = false;           // XLink, XSI, xml: every primitive value is an attribute

    bool has_attribute(std::string_view name) const
    {
        return std::find(attributes.begin(), attributes.end(), name) != attributes.end();
    }
};

bool scalar(const json::Value& v) { return v.boolean() || v.number() || v.string(); }

// A scalar, or an array of scalars: what an attribute's value can be.
bool primitive(const json::Value& v)
{
    if (const json::Value::Array* a = v.array()) return std::all_of(a->begin(), a->end(), scalar);
    return scalar(v);
}

constexpr std::string_view kNull = "null has no counterpart in the mapping";
constexpr std::string_view kNested = "an array in an array has no counterpart in the mapping";

class Converter {
public:
    Converter(const Model& model, Converted& out) : model_(model), out_(out) {}

    bool run(const json::Value& root)
    {
        const json::Value::Object* obj = root.object();
        if (!obj)
            return fail(std::format("a JSON MPD is one object, the MPD element; the text holds {}", json::kind_name(root)));
        if (const json::Value* ns = root.find("$ns"))
            if (!registry(*ns)) return false;
        Node mpd;
        mpd.name  = "MPD";
        mpd.xmlns = std::string(kDashNamespace);
        // Every declaration on the root, used or not; the xml prefix is never declared.
        for (const Namespace& n : spaces_)
            if (!n.default_ns && n.uri != kXmlNamespace) mpd.attrs.emplace_back("xmlns:" + n.prefix, n.uri);
        if (!dash_element(*obj, mpd, model_.root(), true)) return false;
        out_.xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        write(out_.xml, mpd, 0, false);
        return true;
    }

private:
    const Model&           model_;
    Converted&             out_;
    std::vector<Namespace> spaces_;
    std::string            path_;   // the JSON Pointer of the value being read

    // One step down the path, undone when it goes out of scope.
    struct Step {
        std::string& path;
        std::size_t  size;
        Step(std::string& p, std::string_view key) : path(p), size(p.size())
        {
            path += '/';
            for (const char c : key) {
                if (c == '~') path += "~0";
                else if (c == '/') path += "~1";
                else path += c;
            }
        }
        Step(std::string& p, std::size_t index) : path(p), size(p.size()) { path += std::format("/{}", index); }
        ~Step() { path.resize(size); }
        Step(const Step&)            = delete;
        Step& operator=(const Step&) = delete;
    };

    bool fail(std::string why)
    {
        if (out_.why.empty()) {
            out_.where = path_;
            out_.why   = std::move(why);
        }
        return false;
    }
    void note(std::string what) { out_.notes.push_back({ path_, std::move(what) }); }

    const Namespace* space(std::string_view prefix) const
    {
        for (const Namespace& n : spaces_)
            if (n.prefix == prefix) return &n;
        return nullptr;
    }

    bool name_ok(std::string_view name)
    {
        if (name == "xmlns")
            return fail("xmlns is not a property: namespaces are declared in the root's \"$ns\"");
        if (!xml_name(name)) return fail(std::format("{} cannot be the name of an XML attribute or element", json::quote(name)));
        return true;
    }

    // The text of a scalar: a string as it is, true or false, an integer's
    // digits, the shortest text that reads back as a double.
    bool scalar_text(const json::Value& v, std::string& out)
    {
        if (const std::string* s = v.string()) {
            if (!xml_chars(*s)) return fail("a string with a character XML 1.0 cannot hold");
            out += *s;
        } else if (const bool* b = v.boolean()) {
            out += *b ? "true" : "false";
        } else if (const std::int64_t* i = v.integer()) {
            out += std::to_string(*i);
        } else if (const auto d = v.number()) {
            out += json::number(*d);
        } else {
            return fail(std::format("{} where a string, a number or a boolean is expected", json::kind_name(v)));
        }
        return true;
    }

    // A primitive()'s text: an array's items with a space between them (an xs:list).
    bool primitive_text(const json::Value& v, std::string& out)
    {
        const json::Value::Array* a = v.array();
        if (!a) return scalar_text(v, out);
        for (std::size_t i = 0; i < a->size(); ++i) {
            const Step step(path_, i);
            if (i) out += ' ';
            if (!scalar_text((*a)[i], out)) return false;
        }
        return true;
    }

    bool attribute(Node& node, std::string name, const json::Value& v)
    {
        for (const auto& a : node.attrs)
            if (a.first == name) return fail(std::format("the attribute {} twice on one element", name));
        std::string text;
        if (!primitive_text(v, text)) return false;
        node.attrs.emplace_back(std::move(name), std::move(text));
        return true;
    }

    // "$value": the element's text.
    bool text(const json::Value& v, Node& node)
    {
        if (!primitive(v))
            return fail(std::format("\"$value\" is the element's text: a string, a number or a boolean, not {}",
                                    v.array() ? std::string_view("an array with other values") : json::kind_name(v)));
        return primitive_text(v, node.text);
    }

    // ── "$ns" ────────────────────────────────────────────────────────────────

    bool registry(const json::Value& ns)
    {
        const Step step(path_, "$ns");
        const json::Value::Object* entries = ns.object();
        if (!entries)
            return fail(std::format("\"$ns\" is an object of namespace URIs, not {}", json::kind_name(ns)));
        for (const auto& [uri, v] : *entries) {
            const Step at(path_, uri);
            Namespace n;
            n.uri = uri;
            if (uri.empty()) return fail("an empty namespace URI");
            if (!xml_chars(uri)) return fail("a namespace URI with a character XML 1.0 cannot hold");
            if (uri == kDashNamespace)
                return fail("the DASH namespace is the implicit default: \"$ns\" does not declare it");
            if (const std::string* p = v.string()) {
                n.prefix = *p;
            } else if (const json::Value::Object* e = v.object()) {
                bool prefix = false;
                for (const auto& [key, x] : *e) {
                    const Step member(path_, key);
                    if (key == "prefix") {
                        if (!x.string()) return fail(std::format("\"prefix\" is a string, not {}", json::kind_name(x)));
                        n.prefix = *x.string();
                        prefix = true;
                    } else if (key == "attributes") {
                        const json::Value::Array* names = x.array();
                        if (!names)
                            return fail(std::format("\"attributes\" is an array of local names, not {}", json::kind_name(x)));
                        for (std::size_t i = 0; i < names->size(); ++i) {
                            const Step item(path_, i);
                            const std::string* name = (*names)[i].string();
                            if (!name) return fail(std::format("a local name is a string, not {}", json::kind_name((*names)[i])));
                            if (!name_ok(*name)) return false;
                            n.attributes.push_back(*name);
                        }
                    } else if (key == "defaultNs") {
                        if (!x.boolean()) return fail(std::format("\"defaultNs\" is true or false, not {}", json::kind_name(x)));
                        n.default_ns = *x.boolean();
                    } else {
                        note("not a member of a \"$ns\" entry (prefix, attributes, defaultNs): ignored");
                    }
                }
                if (!prefix) return fail("a \"$ns\" entry in its extended form without \"prefix\"");
            } else {
                return fail(std::format("a \"$ns\" entry is a prefix, or an object with one, not {}", json::kind_name(v)));
            }
            if (n.prefix == "$ns" || n.prefix == "$value")
                return fail(std::format("the prefix {} is a reserved property name", n.prefix));
            if (n.prefix == "xmlns") return fail("xmlns cannot be a namespace prefix");
            if (!xml_name(n.prefix)) return fail(std::format("{} cannot be a namespace prefix", json::quote(n.prefix)));
            if ((n.prefix == "xml") != (uri == kXmlNamespace))
                return fail(std::format("the prefix xml and the namespace {} belong to each other alone", kXmlNamespace));
            if (const Namespace* other = space(n.prefix))
                return fail(std::format("the prefix {} is bound to two namespaces, {} and {}", n.prefix, other->uri, uri));
            // "The synthetic prefix (the element's local name) SHALL NOT
            // collide with any DASH element name, DASH attribute name".
            if (n.default_ns && model_.any_dash_name(n.prefix))
                return fail(std::format("the defaultNs prefix {} is the name of a DASH attribute or element", n.prefix));
            n.attribute_only = uri == kXlinkNamespace || uri == kXsiNamespace || uri == kXmlNamespace;
            spaces_.push_back(std::move(n));
        }
        return true;
    }

    // ── Content of the DASH namespace ────────────────────────────────────────

    bool dash_element(const json::Value::Object& obj, Node& node, Model::Type type, bool root)
    {
        for (const auto& [key, val] : obj) {
            const Step step(path_, key);
            if (key == "$ns") {
                if (!root) note("a \"$ns\" below the root is ignored: the registry is the root's alone");
                continue;
            }
            if (key == "$value") {
                if (!text(val, node)) return false;
                continue;
            }
            if (val.is_null()) return fail(std::string(kNull));
            const bool prim = primitive(val);
            if (const Namespace* ns = space(key)) {
                // A prefix must not be a DASH name "at the same object level
                // where the prefix key would appear". Where it is one, the
                // key is the DASH property if that is an attribute and the
                // value can be one; anything else could be either.
                const bool dash = model_.dash_name(type, key);
                if (dash && !(prim && model_.property(type, key, prim).kind == Model::Kind::Attribute))
                    return fail(std::format("the namespace prefix {} is also the name of a DASH property of this element", key));
                if (!dash) {
                    if (!extension(*ns, val, node, type, true)) return false;
                    continue;
                }
            }
            if (!name_ok(key)) return false;
            const Model::Property p = model_.property(type, key, prim);
            if (p.kind == Model::Kind::Attribute) {
                if (!prim)
                    return fail(std::format("{} is an attribute of this element: its value cannot be {}", key,
                                            val.array() ? std::string_view("an array with objects") : json::kind_name(val)));
                if (!attribute(node, key, val)) return false;
                continue;
            }
            if (!p.known) {
                if (key == "xlink" && val.object())
                    return fail("an \"xlink\" property without the XLink namespace declared in the root's \"$ns\"");
                if (prim)
                    note("taken as a text-only child element, by its upper-case initial");
                else if (!upper_initial(key))
                    note("taken as a child element, though its name has no upper-case initial: the content of another "
                         "namespace needs its prefix declared in the root's \"$ns\"");
            }
            if (!elements(key, val, p, node)) return false;
        }
        std::stable_sort(node.children.begin(), node.children.end(),
                         [](const Node& a, const Node& b) { return a.order < b.order; });
        return true;
    }

    // One child element per item of an array, or one for any other value.
    template <class One>
    bool each(const json::Value& val, One&& one)
    {
        const json::Value::Array* a = val.array();
        if (!a) return one(val);
        for (std::size_t i = 0; i < a->size(); ++i) {
            const Step step(path_, i);
            if (!one((*a)[i])) return false;
        }
        return true;
    }

    bool elements(const std::string& name, const json::Value& val, const Model::Property& p, Node& parent)
    {
        return each(val, [&](const json::Value& item) {
            if (item.is_null()) return fail(std::string(kNull));
            if (item.array()) return fail(std::string(kNested));
            Node c;
            c.name  = name;
            c.order = p.order;
            if (const json::Value::Object* o = item.object()) {
                if (!dash_element(*o, c, p.type, false)) return false;
            } else if (!scalar_text(item, c.text)) {
                return false;
            }
            parent.children.push_back(std::move(c));
            return true;
        });
    }

    // ── Content of other namespaces ──────────────────────────────────────────

    // The value under the prefix key of `ns`, in an element of the DASH
    // namespace (`dash`, of type `type`) or inside another namespace's.
    bool extension(const Namespace& ns, const json::Value& val, Node& node, Model::Type type, bool dash)
    {
        const int order = dash ? model_.extension_order(type) : 0;
        if (ns.default_ns) {
            // The prefix is the element's own name, and the value the element.
            return each(val, [&](const json::Value& item) {
                if (item.is_null()) return fail(std::string(kNull));
                if (item.array()) return fail(std::string(kNested));
                Node c;
                c.name  = ns.prefix;
                c.xmlns = ns.uri;
                c.order = order;
                if (!extension_content(item, c, ns)) return false;
                node.children.push_back(std::move(c));
                return true;
            });
        }
        const json::Value::Object* group = val.object();
        if (!group)
            return fail(std::format("{} is a namespace prefix of \"$ns\": its value is an object of that namespace's attributes "
                                    "and elements, not {}; a prefix must not be the name of a DASH property",
                                    ns.prefix, json::kind_name(val)));
        for (const auto& [name, v] : *group) {
            const Step step(path_, name);
            if (v.is_null()) return fail(std::string(kNull));
            if (!name_ok(name)) return false;
            if (scalar(v) && (ns.attribute_only || ns.has_attribute(name))) {
                if (!attribute(node, ns.prefix + ":" + name, v)) return false;
            } else if (!extension_elements(ns, name, v, node, order)) {
                return false;
            }
        }
        return !dash || ns.uri != kXlinkNamespace || xlink_fixed(ns, *group, node, type);
    }

    // xlink:type and xlink:show of an element of the DASH namespace: fixed
    // where the JSON has them, added where it has an href without them.
    bool xlink_fixed(const Namespace& ns, const json::Value::Object& group, Node& node, Model::Type type)
    {
        const auto find = [&](std::string_view name) -> const json::Value* {
            for (const auto& [k, v] : group)
                if (k == name) return &v;
            return nullptr;
        };
        std::string added;
        static constexpr std::pair<std::string_view, std::string_view> kFixed[] = { { "type", "simple" }, { "show", "embed" } };
        for (const auto& [local, fixed] : kFixed) {
            if (const json::Value* have = find(local)) {
                const Step step(path_, local);
                if (!have->string() || *have->string() != fixed)
                    return fail(std::format("xlink:{} is fixed to \"{}\"", local, fixed));
            } else if (find("href") && model_.xlink_fixed(type, local)) {
                node.attrs.emplace_back(std::format("{}:{}", ns.prefix, local), std::string(fixed));
                added += std::format("{}{}:{}=\"{}\"", added.empty() ? "" : " and ", ns.prefix, local, fixed);
            }
        }
        if (!added.empty()) note(std::format("{} added: fixed in the MPD schema", added));
        return true;
    }

    bool extension_elements(const Namespace& ns, const std::string& name, const json::Value& val, Node& parent, int order)
    {
        return each(val, [&](const json::Value& item) {
            if (item.is_null()) return fail(std::string(kNull));
            if (item.array()) return fail(std::string(kNested));
            Node c;
            c.name  = ns.default_ns ? name : ns.prefix + ":" + name;   // inside xmlns="…" no prefix is needed
            c.order = order;
            if (!extension_content(item, c, ns)) return false;
            parent.children.push_back(std::move(c));
            return true;
        });
    }

    // What an element of the namespace `ns` holds: text, or an object whose
    // members are its attributes (the names of the namespace's list, written
    // without a prefix), its child elements (of the same namespace), its
    // text, and the content of further namespaces under their prefix keys.
    bool extension_content(const json::Value& item, Node& node, const Namespace& ns)
    {
        const json::Value::Object* obj = item.object();
        if (!obj) return scalar_text(item, node.text);
        for (const auto& [key, val] : *obj) {
            const Step step(path_, key);
            if (key == "$value") {
                if (!text(val, node)) return false;
                continue;
            }
            if (key == "$ns") {
                note("a \"$ns\" below the root is ignored: the registry is the root's alone");
                continue;
            }
            if (val.is_null()) return fail(std::string(kNull));
            if (const Namespace* other = space(key); other && other != &ns && !scalar(val)) {
                if (!extension(*other, val, node, Model::kNoType, false)) return false;
                continue;
            }
            if (!name_ok(key)) return false;
            if (scalar(val) && ns.has_attribute(key)) {
                if (!attribute(node, key, val)) return false;
            } else if (!extension_elements(ns, key, val, node, 0)) {
                return false;
            }
        }
        return true;
    }
};

} // namespace

// ── Public ───────────────────────────────────────────────────────────────────

bool looks_like_json(std::string_view text)
{
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    for (const char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        return c == '{';
    }
    return false;
}

const Model& naming_convention()
{
    static const NamingConvention model;
    return model;
}

std::string error_text(const Converted& c)
{
    return std::format("{}: {}", c.where.empty() ? std::string_view("the root") : std::string_view(c.where), c.why);
}

Converted to_xml(std::string_view json_text, const Model& model)
{
    Converted out;
    json::Error err;
    const std::optional<json::Value> doc = json::parse(json_text, err, json::kMaxDepth, json::BigIntegers::AsText);
    if (!doc) {
        out.where = std::format("line {}, column {}", err.line, err.column);
        out.why   = "not JSON: " + err.what;
        return out;
    }
    out.ok = Converter(model, out).run(*doc);
    if (!out.ok) out.xml.clear();
    return out;
}

MpdInput read_mpd_text(std::string& text)
{
    MpdInput in;
    if (!looks_like_json(text)) return in;
    in.json = true;
    Converted c = to_xml(text);
    in.notes = std::move(c.notes);
    if (c.ok) text = std::move(c.xml);
    else in.error = error_text(c);
    return in;
}

std::string input_line()
{
    return std::format("a JSON MPD (DASH-IF JSON Representation of DASH MPD, draft {}), converted to XML in memory", kDraftTag);
}

std::string with_input(std::string text, const MpdInput& in)
{
    if (!in.json || !text.ends_with("\n}\n")) return text;
    text.resize(text.size() - 3);
    text += std::format(",\n  \"mpd_input\": {{\"format\": \"JSON MPD\", \"specification\": \"DASH-IF JSON Representation of DASH MPD\", "
                        "\"draft\": {}, \"commit\": {}, \"read\": \"converted to XML in memory\", \"notes\": [",
                        json::quote(kDraftTag), json::quote(kDraftCommit));
    for (std::size_t i = 0; i < in.notes.size(); ++i)
        text += std::format("{}\n    {{\"path\": {}, \"note\": {}}}", i ? "," : "", json::quote(in.notes[i].path),
                            json::quote(in.notes[i].what));
    text += in.notes.empty() ? "]}\n}\n" : "\n  ]}\n}\n";
    return text;
}

} // namespace dashjson
