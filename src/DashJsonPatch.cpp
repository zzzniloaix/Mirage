// dashjson::apply_patch (src/DashJsonPatch.h): a JSON MPD patch applied to a
// JSON MPD, by the part "MPD Patch Documents" of the draft at tag v0.9-cr and
// the table of src/DashJsonModel.h. Where the text does not decide,
// docs/JSON_MPD.md lists the reading; the rule here is the conservative one:
// what the text gives no meaning to is refused, and a refusal is of the
// whole patch.

#include "DashJsonPatch.h"

#include "DashJsonModel.h"
#include "JsonDoc.h"
#include "JsonText.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>
#include <utility>

namespace dashjson {

namespace {

using json::Node;
using Refusal = PatchRefusal;

constexpr std::size_t kNone = static_cast<std::size_t>(-1);

bool upper_initial(std::string_view name) { return !name.empty() && name.front() >= 'A' && name.front() <= 'Z'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_blank(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// A scalar, or an array of scalars: what an attribute's value can be.
bool primitive(const Node& v)
{
    if (const Node::Array* a = v.array()) return std::all_of(a->begin(), a->end(), [](const Node& x) { return x.scalar(); });
    return v.scalar();
}

std::string plural(std::size_t n, std::string_view what) { return std::format("{} {}{}", n, what, n == 1 ? "" : "s"); }

// ── Selectors ────────────────────────────────────────────────────────────────

// One step of a selector: a child element's name, of another namespace with
// its prefix, and at most one predicate.
struct Step {
    enum class Predicate : std::uint8_t { None, Position, Attribute, Value };
    std::string prefix, name;
    Predicate   predicate = Predicate::None;
    std::size_t position = 0;     // Position: as written, from 1; kNone when it is beyond a size_t
    std::string attribute;        // Attribute: its name
    std::string value;            // Attribute, Value: what it is compared with
    std::string text;             // the step as written, for messages

    std::string qname() const { return prefix.empty() ? name : prefix + ":" + name; }
    std::string predicate_text() const { return text.substr(qname().size()); }
};

struct Selector {
    std::vector<Step>          steps;       // after /MPD
    std::optional<std::string> attribute;   // the terminal @name
};

// The name without a colon that starts at s[i]: a letter, '_' or a byte of a
// UTF-8 sequence, then those, digits, '-' and '.'. Empty when none starts there.
std::string_view ncname(std::string_view s, std::size_t& i)
{
    const auto start = [](unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c >= 0x80; };
    const std::size_t from = i;
    if (i >= s.size() || !start(static_cast<unsigned char>(s[i]))) return {};
    while (i < s.size()) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (!start(c) && !is_digit(s[i]) && c != '-' && c != '.') break;
        ++i;
    }
    return s.substr(from, i - from);
}

std::string shown(char c)
{
    const auto u = static_cast<unsigned char>(c);
    return u >= 0x20 && u < 0x7f ? std::format("\"{}\"", c) : std::format("byte 0x{:02x}", u);
}

// The predicate that starts at s[i], a '['. On success i is after its ']'.
bool parse_predicate(std::string_view s, std::size_t& i, Step& step, std::string& why)
{
    const auto no = [&](std::string w) {
        why = std::move(w);
        return false;
    };
    constexpr std::string_view kForms = "the profile's predicates are [n], [@attribute='value'] and [.='value']";
    ++i;
    if (i < s.size() && is_digit(s[i])) {
        std::size_t j = i, n = 0;
        bool beyond = false;
        for (; j < s.size() && is_digit(s[j]); ++j) {
            const std::size_t d = static_cast<std::size_t>(s[j] - '0');
            if (n > (kNone - 1 - d) / 10) beyond = true;
            else n = n * 10 + d;
        }
        if (j >= s.size() || s[j] != ']')
            return no(std::format("a predicate that begins with a number and is no position: arithmetic is not in the profile; {}", kForms));
        step.predicate = Step::Predicate::Position;
        step.position  = beyond ? kNone : n;
        i = j + 1;
        return true;
    }
    bool attribute = false;
    if (i < s.size() && s[i] == '@') {
        attribute = true;
        ++i;
        const std::string_view name = ncname(s, i);
        if (name.empty()) return no(std::format("\"[@\" without an attribute name; {}", kForms));
        if (i < s.size() && s[i] == ':')
            return no(std::format("a qualified attribute name, @{}:..., in a predicate: the profile's attribute name has no prefix", name));
        step.attribute = std::string(name);
    } else if (i < s.size() && s[i] == '.' && !s.substr(i).starts_with("..")) {
        ++i;
    } else {
        const std::size_t close = s.find(']', i);
        const std::string_view inside = s.substr(i, close == std::string_view::npos ? std::string_view::npos : close - i);
        if (inside.find('(') != std::string_view::npos)
            return no(std::format("a function in a predicate, [{}]: {}", inside, kForms));
        std::size_t j = i;
        if (!ncname(s, j).empty())
            return no(std::format("a predicate on a child element, [{}]: {}", inside, kForms));
        return no(std::format("the predicate [{}]: {}", inside, kForms));
    }
    if (i >= s.size() || s[i] != '=') return no(std::format("a predicate that is no equality with a quoted value: {}", kForms));
    ++i;
    if (i >= s.size() || (s[i] != '\'' && s[i] != '"')) return no(std::format("a predicate's value without quotes: {}", kForms));
    const char        quote = s[i++];
    const std::size_t end   = s.find(quote, i);
    if (end == std::string_view::npos) return no("a predicate's value without its closing quote");
    step.value = std::string(s.substr(i, end - i));
    i = end + 1;
    if (i >= s.size() || s[i] != ']')
        return no(std::format("after a predicate's value comes \"]\": one equality a predicate, no \"and\" and no \"or\"; {}", kForms));
    ++i;
    step.predicate = attribute ? Step::Predicate::Attribute : Step::Predicate::Value;
    return true;
}

// `s` as a selector of the profile; false, with `why`, when it is outside it.
bool parse_selector(std::string_view s, Selector& out, std::string& why)
{
    const auto no = [&](std::string w) {
        why = std::move(w);
        return false;
    };
    constexpr std::string_view kId = "the id() function is not in the profile";
    constexpr std::string_view kDescendant = "\"//\", the descendant axis: only child steps from /MPD are in the profile";
    if (s.empty()) return no("an empty selector: every selector begins with /MPD");
    if (s.front() != '/') {
        if (s.starts_with("id(")) return no(std::string(kId));
        return no("a relative selector: every selector begins with /MPD");
    }
    if (s.starts_with("//")) return no(std::string(kDescendant));
    std::size_t i = 1;
    const std::string_view root = ncname(s, i);
    if (root == "id" && i < s.size() && s[i] == '(') return no(std::string(kId));
    if (root != "MPD" || (i < s.size() && s[i] != '/' && s[i] != '['))
        return no("a root step that is not MPD: every selector begins with /MPD");
    if (i < s.size() && s[i] == '[') return no("a predicate on the root step: /MPD is the root object and takes none");
    while (i < s.size()) {
        ++i;   // the '/'
        if (i == s.size()) return no("a selector that ends with \"/\"");
        if (s[i] == '/') return no(std::string(kDescendant));
        if (s[i] == '@') {
            ++i;
            const std::string_view name = ncname(s, i);
            if (name.empty()) return no("\"@\" without an attribute name");
            if (i < s.size() && s[i] == ':')
                return no(std::format("a qualified attribute name, @{}:...: the profile's attribute step takes a name without a prefix", name));
            if (i < s.size())
                return no(s[i] == '/' ? std::string("a step after an attribute step: the attribute step is the last")
                                      : std::format("{} after the attribute name {}", shown(s[i]), name));
            out.attribute = std::string(name);
            return true;
        }
        if (s[i] == '*') return no("the wildcard \"*\": each step names one property");
        if (s[i] == '.')
            return no(s.substr(i).starts_with("..") ? "\"..\", the parent axis: only child steps are in the profile"
                                                    : "\".\" as a step: each step names a child element");
        Step              step;
        const std::size_t from  = i;
        const std::string_view first = ncname(s, i);
        if (first.empty()) return no(std::format("{} where a step's name is expected", shown(s[i])));
        if (s.substr(i).starts_with("::"))
            return no(first == "namespace" ? std::string("namespace::...: namespace nodes are not in the profile; \"$ns\" is not patchable")
                                           : std::format("the axis {}::: only child steps, written as names, are in the profile", first));
        if (i < s.size() && s[i] == ':') {
            ++i;
            const std::string_view local = ncname(s, i);
            if (local.empty()) return no(std::format("the prefix {} without a name after its colon", first));
            step.prefix = std::string(first);
            step.name   = std::string(local);
        } else {
            step.name = std::string(first);
        }
        if (i < s.size() && s[i] == '(') {
            const std::string name = step.qname();
            if (name == "text") return no("text(): the JSON has no text nodes; the element is selected and its text given in \"$value\"");
            if (name == "comment") return no("comment(): the JSON has no comments");
            if (name == "processing-instruction") return no("processing-instruction(): the JSON has no processing instructions");
            if (name == "id") return no(std::string(kId));
            return no(std::format("{}(): functions are not in the profile", name));
        }
        if (i < s.size() && s[i] == '[') {
            if (!parse_predicate(s, i, step, why)) return false;
            if (i < s.size() && s[i] == '[') return no("a second predicate on one step: the profile has one predicate a step");
        }
        step.text = std::string(s.substr(from, i - from));
        if (i < s.size() && s[i] != '/') return no(std::format("{} after the step {}", shown(s[i]), step.text));
        out.steps.push_back(std::move(step));
    }
    return true;
}

// ── The namespaces of the MPD ────────────────────────────────────────────────

// An entry of the MPD's "$ns", which to_xml() has accepted.
struct Space {
    std::string uri, prefix;
    std::vector<std::string> attributes;
    bool default_ns     = false;
    bool attribute_only = false;   // XLink, XSI, xml: every primitive value is an attribute

    bool lists(std::string_view name) const
    {
        return attribute_only || std::find(attributes.begin(), attributes.end(), name) != attributes.end();
    }
};

std::vector<Space> registry(const Node& root)
{
    std::vector<Space> out;
    const Node* ns = root.find("$ns");
    if (!ns || !ns->object()) return out;
    for (const auto& [uri, v] : *ns->object()) {
        Space s;
        s.uri = uri;
        if (const std::string* p = v.string()) {
            s.prefix = *p;
        } else {
            if (const Node* own = v.find("prefix"); own && own->string()) s.prefix = *own->string();
            if (const Node* a = v.find("attributes"); a && a->array())
                for (const Node& name : *a->array())
                    if (name.string()) s.attributes.push_back(*name.string());
            if (const Node* d = v.find("defaultNs"); d && d->boolean()) s.default_ns = *d->boolean();
        }
        s.attribute_only = uri == kXlinkNamespace || uri == schema::kXsiNamespace || uri == schema::kXmlNamespace;
        out.push_back(std::move(s));
    }
    return out;
}

// ── A patch document ─────────────────────────────────────────────────────────

struct Operation {
    enum class Kind : std::uint8_t { Add, Replace, Remove };
    Kind        kind = Kind::Add;
    std::string sel;
    Selector    selector;
    std::string pos;                              // add: "", "prepend", "before" or "after"
    std::optional<std::string> attribute;         // add: the name in "type", without its '@'
    const Node* value = nullptr;                  // "$value"
    std::vector<const Node::Member*> payload;     // the members that are not the operation's own
};

std::string_view kind_word(Operation::Kind k)
{
    return k == Operation::Kind::Add ? "add" : k == Operation::Kind::Replace ? "replace" : "remove";
}

// ── Values by their type ─────────────────────────────────────────────────────

std::optional<double> as_double(std::string_view literal)
{
    double d = 0;
    const auto [end, ec] = std::from_chars(literal.data(), literal.data() + literal.size(), d);
    if (ec != std::errc() || end != literal.data() + literal.size() || !std::isfinite(d)) return std::nullopt;
    return d;
}

const schema::Simple* atomic(int type)
{
    if (type < 0) return nullptr;
    const schema::Simple& s = schema::simple(type);
    return s.variety == schema::Variety::Atomic ? &s : nullptr;
}

// Does the scalar `v` equal a predicate's `text`, coerced to what `v` is: a
// string as it is, a boolean from true, 1, false and 0, a number by its
// value (an integer where the type is one, digit for digit).
bool equal_scalar(const Node& v, std::string_view text, int type)
{
    if (const std::string* s = v.string()) return *s == text;
    if (const bool* b = v.boolean()) return *b ? (text == "true" || text == "1") : (text == "false" || text == "0");
    const Node::Number* n = v.number();
    if (!n) return false;
    const schema::Simple* t = atomic(type);
    const std::optional<std::string> wanted = schema::integer_text(text);
    const std::optional<std::string> have = json::integer_literal(n->text) ? schema::integer_text(n->text) : std::nullopt;
    if (wanted && have) return *wanted == *have;
    if (t && t->json == schema::Json::Integer && !wanted) return false;
    const std::optional<std::string> literal = schema::decimal_text(text);
    if (!literal) return false;
    const std::optional<double> a = as_double(n->text), b = as_double(*literal);
    return a && b && *a == *b;
}

std::vector<std::string_view> tokens(std::string_view s)
{
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && is_blank(s[i])) ++i;
        std::size_t end = i;
        while (end < s.size() && !is_blank(s[end])) ++end;
        if (end > i) out.push_back(s.substr(i, end - i));
        i = end;
    }
    return out;
}

// Does the attribute value or text `v`, of the simple type `type` (-1: not
// known), equal a predicate's `text`? A list: item by item, the text split at
// white space.
bool equal_value(const Node& v, std::string_view text, int type)
{
    if (const Node::Array* a = v.array()) {
        int item = -1;
        if (type >= 0 && schema::simple(type).variety == schema::Variety::List) item = schema::refs(schema::simple(type)).front();
        const std::vector<std::string_view> parts = tokens(text);
        if (parts.size() != a->size()) return false;
        for (std::size_t i = 0; i < parts.size(); ++i)
            if (!equal_scalar((*a)[i], parts[i], item)) return false;
        return true;
    }
    return equal_scalar(v, text, type);
}

// The scalar `v` as a value of the simple type `type`: the draft's "Payload
// Type Coercion". False, with `why`, when it is not one.
bool coerce(const Node& v, int type, Node& out, std::string& why)
{
    if (type < 0) {   // no type to coerce to: as given
        out = v;
        return true;
    }
    const schema::Simple& s = schema::simple(type);
    const auto shown_value = [&] { return json::write(v, json::Layout::Compact); };
    if (s.variety == schema::Variety::List) {
        const int   item = schema::refs(s).front();
        Node::Array list;
        if (const std::string* text = v.string()) {
            for (const std::string_view part : tokens(*text)) {
                Node one;
                if (!coerce(Node(std::string(part)), item, one, why)) return false;
                list.push_back(std::move(one));
            }
        } else {
            Node one;
            if (!coerce(v, item, one, why)) return false;
            list.push_back(std::move(one));
        }
        out = Node(std::move(list));
        return true;
    }
    if (s.variety == schema::Variety::Union) {
        for (const int member : schema::refs(s)) {
            std::string unused;
            if (coerce(v, member, out, unused)) return true;
        }
        why = std::format("{} is of no member type of {}", shown_value(), s.name);
        return false;
    }
    const auto not_a = [&](std::string_view what) {
        why = std::format("{} is not {} (xs:{})", shown_value(), what, s.builtin);
        return false;
    };
    const std::string*  text   = v.string();
    const Node::Number* number = v.number();
    switch (s.json) {
        case schema::Json::String:
            if (text) out = v;
            else if (number) out = Node(number->text);
            else out = Node(std::string(*v.boolean() ? "true" : "false"));
            return true;
        case schema::Json::Integer: {
            if (text) {
                std::optional<std::string> digits = schema::integer_text(schema::spaced(*text, schema::Space::Collapse));
                if (!digits) return not_a("an integer");
                out = Node(Node::Number{ std::move(*digits) });
                return true;
            }
            if (!number) return not_a("an integer");
            if (json::integer_literal(number->text)) {
                out = Node(Node::Number{ *schema::integer_text(number->text) });
                return true;
            }
            // 5.0 or 1e3: an integer by its value. Up to 2^53, where every integer is a double.
            const std::optional<double> d = as_double(number->text);
            if (!d || *d != std::floor(*d) || std::fabs(*d) > 9007199254740992.0) return not_a("an integer");
            out = Node(Node::Number{ *schema::integer_text(std::format("{:.0f}", *d)) });
            return true;
        }
        case schema::Json::Number: {
            if (number) {
                out = v;
                return true;
            }
            if (!text) return not_a("a number");
            const std::string t = schema::spaced(*text, schema::Space::Collapse);
            // What xs:double has and JSON has no number for stays a string, as to_json() writes it.
            if (t == "INF" || t == "+INF" || t == "-INF" || t == "NaN") {
                out = Node(t);
                return true;
            }
            const std::optional<std::string> literal = schema::decimal_text(t);
            const std::optional<double>      d       = literal ? as_double(*literal) : std::nullopt;
            if (!d) return not_a("a number");
            out = Node(Node::Number{ json::number(*d) });
            return true;
        }
        case schema::Json::Boolean: {
            if (const bool* b = v.boolean()) {
                out = Node(*b);
                return true;
            }
            if (!text) return not_a("a boolean");
            const std::string t = schema::spaced(*text, schema::Space::Collapse);
            if (t == "true" || t == "1") out = Node(true);
            else if (t == "false" || t == "0") out = Node(false);
            else return not_a("a boolean");
            return true;
        }
    }
    return false;
}

// ── The members of an object, in the order the draft recommends ──────────────

// Where `key` stands among the members of an element of type `type`: "$ns",
// "$value", the attributes and then the child elements in the schema's
// order, and after them what the type does not declare.
int rank(int type, std::string_view key)
{
    if (key == "$ns") return 0;
    if (key == "$value") return 1;
    if (type >= 0) {
        const schema::Complex& t = schema::complex(type);
        const std::span<const schema::Attribute> attributes = schema::attributes(t);
        for (std::size_t i = 0; i < attributes.size(); ++i)
            if (attributes[i].ns.empty() && attributes[i].name == key) return 2 + static_cast<int>(i);
        int place = 0;
        if (schema::element(t, key, &place)) return 100000 + place;
    }
    return 1000000;
}

// A new member: before the first one that the recommended order puts after it.
Node& insert_member(Node::Object& obj, int type, std::string key, Node value)
{
    const int  r  = rank(type, key);
    const auto it = std::find_if(obj.begin(), obj.end(), [&](const Node::Member& m) { return rank(type, m.first) > r; });
    return obj.insert(it, { std::move(key), std::move(value) })->second;
}

void erase_member(Node::Object& obj, std::string_view key)
{
    obj.erase(std::remove_if(obj.begin(), obj.end(), [&](const Node::Member& m) { return m.first == key; }), obj.end());
}

// ── The processor ────────────────────────────────────────────────────────────

// What a selector's steps have led to.
struct Place {
    enum class Kind : std::uint8_t { Element, Array, Attribute };
    Kind          kind = Kind::Element;
    Node*         node = nullptr;       // Element: its value; Array: the array; Attribute: its value, or nullptr
    Node::Object* holder = nullptr;     // the object that has the member; nullptr: the root
    std::string   key;                  // the member's name in `holder`
    std::size_t   index = kNone;        // Element: its place in the array under `key`; kNone: a single value
    // Where `holder` is the group under a prefix key: the element that has
    // the group, and the prefix.
    Node::Object* group_of = nullptr;
    std::string   group_key;
    // What the schema says of it.
    const schema::Particle* particle = nullptr;   // Element, Array: declared by the parent's type
    int           complex = -1;         // Element, Array: its complex type
    int           simple = -1;          // Element, Array: a text-only element's type; Attribute: its type
    int           parent = -1;          // the complex type of the element that has it
    const Space*  space = nullptr;      // an element of another namespace; nullptr: of the DASH namespace
    std::string   name;                 // for messages: "MPD", "Period[2]", "@id"

    // Element with an index: the array it is an item of.
    Node::Array& siblings() const
    {
        for (Node::Member& m : *holder)
            if (m.first == key) return *m.second.array();
        return *node->array();   // not reached: the member was found on the way here
    }
};

class Processor {
public:
    explicit Processor(Node& root) : root_(root), spaces_(registry(root)) {}

    bool apply(const Operation& op)
    {
        Place at;
        if (!resolve(op.selector, at)) return false;
        switch (op.kind) {
            case Operation::Kind::Add: return add(op, at);
            case Operation::Kind::Replace: return replace(op, at);
            case Operation::Kind::Remove: return remove(at);
        }
        return false;
    }

    Refusal            refusal() const { return refusal_; }
    const std::string& why() const { return why_; }
    const std::vector<Space>& spaces() const { return spaces_; }

private:
    Node&              root_;
    std::vector<Space> spaces_;
    Refusal            refusal_ = Refusal::None;
    std::string        why_;

    bool fail(Refusal r, std::string why)
    {
        refusal_ = r;
        why_     = std::move(why);
        return false;
    }

    const Space* space(std::string_view prefix) const
    {
        for (const Space& s : spaces_)
            if (s.prefix == prefix) return &s;
        return nullptr;
    }

    static std::string type_name(int complex) { return complex >= 0 ? std::string(schema::complex(complex).name) : "no type"; }

    // ── Selection ────────────────────────────────────────────────────────────

    bool resolve(const Selector& sel, Place& out)
    {
        Place at;
        at.node    = &root_;
        at.complex = schema::root();
        at.name    = "MPD";
        for (const Step& step : sel.steps)
            if (!descend(step, at)) return false;
        if (sel.attribute && !attribute_of(*sel.attribute, at)) return false;
        out = std::move(at);
        return true;
    }

    // One step down from `at`, which becomes what the step selects.
    bool descend(const Step& step, Place& at)
    {
        if (at.kind == Place::Kind::Array)
            return fail(Refusal::Shape, std::format("{} is an array: a step into it needs a predicate, [n], [@attribute='value'] or "
                                                    "[.='value']",
                                                    at.name));
        Node::Object* obj = at.node->object();
        if (!obj) return fail(Refusal::NotFound, std::format("{} has no child elements: it is {} here", at.name, json::kind_name(*at.node)));
        Place next;
        next.name   = step.text;
        next.parent = at.complex;
        Node* value = nullptr;
        if (step.prefix.empty()) {
            if (at.space)
                return fail(Refusal::NotFound,
                            std::format("{} is an element of another namespace: a step without a prefix names nothing in it", at.name));
            const schema::Particle* p = at.complex >= 0 ? schema::element(schema::complex(at.complex), step.name) : nullptr;
            if (!p) {
                if (at.complex >= 0 && schema::attribute(schema::complex(at.complex), "", step.name))
                    return fail(Refusal::NotFound, std::format("{} is an attribute of {}, not a child element: an attribute is selected "
                                                               "with @{} as the last step",
                                                               step.name, type_name(at.complex), step.name));
                if (const Space* s = space(step.name))
                    return fail(s->default_ns ? Refusal::Feature : Refusal::NotFound,
                                s->default_ns ? std::format("{} is an element that declares a default namespace (defaultNs): the text does "
                                                            "not say how a selector names one",
                                                            step.name)
                                              : std::format("{} is a namespace prefix of the MPD's \"$ns\", not an element: an element of "
                                                            "that namespace is named {}:name",
                                                            step.name, step.name));
            }
            value = at.node->find(step.name);
            if (!value) return fail(Refusal::NotFound, std::format("{} has no {}", at.name, step.name));
            if (!p && schema_model().property(at.complex, step.name, primitive(*value)).kind != Model::Kind::Element)
                return fail(Refusal::NotFound, std::format("{} is an attribute of {} here, not a child element", step.name, at.name));
            next.holder   = obj;
            next.key      = step.name;
            next.particle = p;
            if (p) {
                next.complex = p->complex;
                next.simple  = p->simple;
            }
        } else {
            const Space* s = space(step.prefix);
            if (!s) return fail(Refusal::NotFound, std::format("the MPD's \"$ns\" declares no prefix {}", step.prefix));
            if (s->default_ns)
                return fail(Refusal::Feature, std::format("{} is declared with defaultNs in the MPD's \"$ns\": the text does not say how a "
                                                          "selector names an element that declares a default namespace",
                                                          step.prefix));
            Node::Object* group = obj;
            if (at.space != s) {
                // Under the prefix key; inside an element of the same namespace, its own members.
                Node* g = at.node->find(step.prefix);
                if (!g || !g->object())
                    return fail(Refusal::NotFound, std::format("{} has no content of the namespace prefix {}", at.name, step.prefix));
                group          = g->object();
                next.group_of  = obj;
                next.group_key = step.prefix;
            }
            for (Node::Member& m : *group)
                if (m.first == step.name) value = &m.second;
            if (!value) return fail(Refusal::NotFound, std::format("{} has no {}", at.name, step.qname()));
            if (value->scalar() && s->lists(step.name))
                return fail(Refusal::NotFound, std::format("{} is an attribute here, not a child element", step.qname()));
            next.holder = group;
            next.key    = step.name;
            next.space  = s;
        }
        return select(step, *value, next, at);
    }

    // The step's predicate applied to `value`, the member the step names.
    bool select(const Step& step, Node& value, Place& next, Place& at)
    {
        Node::Array* items = value.array();
        if (next.particle && next.particle->array() != (items != nullptr))
            return fail(Refusal::Shape,
                        items ? std::format("{} is an array here and a single element in the schema ({})", step.qname(), type_name(at.complex))
                              : std::format("{} is a single value here and an array in the schema ({})", step.qname(),
                                            type_name(at.complex)));
        switch (step.predicate) {
            case Step::Predicate::None:
                next.kind = items ? Place::Kind::Array : Place::Kind::Element;
                next.node = &value;
                break;
            case Step::Predicate::Position:
                if (!items) {
                    if (next.particle)
                        return fail(Refusal::Shape, std::format("{} is a single element in the schema ({}): it takes no positional "
                                                                "predicate",
                                                                step.qname(), type_name(at.complex)));
                    if (step.position != 1)
                        return fail(Refusal::OutOfBounds, std::format("{}: there is one {} here", step.text, step.qname()));
                    next.node = &value;
                } else {
                    if (step.position < 1 || step.position == kNone || step.position > items->size())
                        return fail(Refusal::OutOfBounds, std::format("{}: the array has {}, counted from 1", step.text,
                                                                      plural(items->size(), "item")));
                    next.index = step.position - 1;
                    next.node  = &(*items)[next.index];
                }
                break;
            case Step::Predicate::Attribute:
            case Step::Predicate::Value: {
                const std::size_t n = items ? items->size() : 1;
                std::size_t found = kNone, count = 0;
                for (std::size_t k = 0; k < n; ++k) {
                    if (!satisfies(step, items ? (*items)[k] : value, next)) continue;
                    if (count++ == 0) found = k;
                }
                if (count == 0)
                    return fail(Refusal::NotFound, std::format("no {} of {} satisfies {}", step.qname(), at.name, step.predicate_text()));
                if (count > 1)
                    return fail(Refusal::Ambiguous, std::format("{} of the {} {} of {} satisfy {}: a selector names one element", count, n,
                                                                step.qname(), at.name, step.predicate_text()));
                if (items) next.index = found;
                next.node = items ? &(*items)[found] : &value;
                break;
            }
        }
        at = std::move(next);
        return true;
    }

    // Does `item`, one element the step names, satisfy the step's predicate?
    bool satisfies(const Step& step, const Node& item, const Place& of) const
    {
        if (step.predicate == Step::Predicate::Value) {
            if (item.scalar()) return equal_value(item, step.value, of.simple);
            const Node* text = item.find("$value");
            if (!text) return false;
            return equal_value(*text, step.value, of.complex >= 0 ? schema::complex(of.complex).simple_content : -1);
        }
        const Node* a = item.find(step.attribute);
        if (!a || !primitive(*a)) return false;
        if (of.space) return a->scalar() && of.space->lists(step.attribute) && equal_value(*a, step.value, -1);
        if (of.complex >= 0) {
            const schema::Complex& t = schema::complex(of.complex);
            if (const schema::Attribute* declared = schema::attribute(t, "", step.attribute))
                return equal_value(*a, step.value, declared->type);
            if (schema::element(t, step.attribute)) return false;
        }
        // Not the schema's: an attribute by the naming convention, as to_xml() reads it.
        if (upper_initial(step.attribute) || space(step.attribute)) return false;
        return equal_value(*a, step.value, -1);
    }

    // The terminal @name: the attribute `name` of the element `at`.
    bool attribute_of(const std::string& name, Place& at)
    {
        if (at.kind == Place::Kind::Array)
            return fail(Refusal::Shape, std::format("{} is an array: an attribute is of one of its elements, which a predicate selects",
                                                    at.name));
        Node::Object* obj = at.node->object();
        if (!obj) return fail(Refusal::NotFound, std::format("{} has no attributes: it is {} here", at.name, json::kind_name(*at.node)));
        Place next;
        next.kind   = Place::Kind::Attribute;
        next.holder = obj;
        next.key    = name;
        next.name   = "@" + name;
        next.parent = at.complex;
        next.space  = at.space;
        if (at.space) {
            if (!at.space->lists(name))
                return fail(Refusal::NotFound, std::format("{} is not an attribute of the namespace of {}: the \"attributes\" list of its "
                                                           "\"$ns\" entry does not name it",
                                                           name, at.name));
        } else {
            const schema::Attribute* declared = at.complex >= 0 ? schema::attribute(schema::complex(at.complex), "", name) : nullptr;
            if (declared) {
                next.simple = declared->type;
            } else if (at.complex >= 0 && schema::element(schema::complex(at.complex), name)) {
                return fail(Refusal::NotFound, std::format("{} is a child element of {}, not an attribute", name, type_name(at.complex)));
            } else if (upper_initial(name) || space(name)) {
                return fail(Refusal::NotFound, std::format("{} is not an attribute of {}", name, at.name));
            }
        }
        next.node = at.node->find(name);
        if (next.node && !primitive(*next.node))
            return fail(Refusal::NotFound, std::format("{} of {} is not an attribute here: its value is {}", name, at.name,
                                                       json::kind_name(*next.node)));
        at = std::move(next);
        return true;
    }

    // ── remove ───────────────────────────────────────────────────────────────

    bool remove(Place& at)
    {
        if (!at.holder) return fail(Refusal::Feature, "the root element is not removed: what is left would be no MPD");
        if (at.kind == Place::Kind::Attribute && !at.node)
            return fail(Refusal::NotFound, std::format("the element has no attribute {}", at.key));
        if (at.kind == Place::Kind::Element && at.index != kNone) {
            // The array stays, also when this was its last item: what the
            // effects the text shows for a remove leave (filter, splice).
            Node::Array& items = at.siblings();
            items.erase(items.begin() + static_cast<std::ptrdiff_t>(at.index));
        } else {
            erase_member(*at.holder, at.key);
        }
        if (at.group_of && at.holder->empty()) erase_member(*at.group_of, at.group_key);
        return true;
    }

    // ── replace ──────────────────────────────────────────────────────────────

    bool replace(const Operation& op, Place& at)
    {
        if (at.kind == Place::Kind::Array)
            return fail(Refusal::Shape, std::format("{} names a whole array, which is valid for remove only: replace takes one element, "
                                                    "which a predicate selects",
                                                    at.name));
        if (at.kind == Place::Kind::Attribute) {
            if (!op.payload.empty())
                return fail(Refusal::Payload, std::format("an element payload ({}) where the selector names an attribute: its new value "
                                                          "is given in \"$value\"",
                                                          op.payload.front()->first));
            if (!op.value) return fail(Refusal::Payload, "replace of an attribute without \"$value\"");
            if (!at.node)
                return fail(Refusal::NotFound, std::format("the element has no attribute {}: replace changes one that is there, add "
                                                           "with \"type\" puts one there",
                                                           at.key));
            Node value;
            if (!coerced(*op.value, at.simple, "the attribute " + at.key, value)) return false;
            *at.node = std::move(value);
            return true;
        }
        if (op.value && !op.payload.empty())
            return fail(Refusal::Payload, "both \"$value\" and an element payload: replace takes one of the two");
        if (op.value) return replace_text(*op.value, at);
        if (op.payload.empty()) return fail(Refusal::Payload, "replace without \"$value\" and without an element payload");
        if (op.payload.size() > 1)
            return fail(Refusal::Payload, std::format("{} payload members: replace puts one element in the place of one", op.payload.size()));
        if (!at.holder)
            return fail(Refusal::Feature, "the root element is not replaced: the text gives the root object no property name a "
                                          "payload could have, and \"$ns\" is not patchable");
        const Node* content = nullptr;
        if (!own_payload(*op.payload.front(), at, "replace puts an element in the place of one of its own name", content)) return false;
        if (content->array())
            return fail(Refusal::Payload, std::format("an array as the payload of replace: one {} is replaced by one", at.key));
        if (!item_fits(*content, at)) return false;
        *at.node = *content;
        return true;
    }

    // "$value" in the place of the text of the element `at`.
    bool replace_text(const Node& given, Place& at)
    {
        Node value;
        const auto into_object = [&](int type, std::string_view what) {
            Node::Object* obj = at.node->object();
            if (!obj) return fail(Refusal::Shape, std::format("{} is {} here, not an object with \"$value\"", at.name, json::kind_name(*at.node)));
            if (!coerced(given, type, what, value)) return false;
            if (Node* have = at.node->find("$value")) *have = std::move(value);
            else insert_member(*obj, at.complex, "$value", std::move(value));
            return true;
        };
        if (!at.space && at.complex >= 0) {
            const schema::Complex& t = schema::complex(at.complex);
            if (t.simple_content >= 0) return into_object(t.simple_content, "the text of " + at.key);
            // Mixed content: its text is a string.
            if (t.mixed) return into_object(schema::find_simple("xs:string"), "the text of " + at.key);
            return fail(Refusal::Payload, std::format("{} ({}) has no text in the schema: \"$value\" replaces the text of an element "
                                                      "that has one, and an element is replaced by a payload of its own name",
                                                      at.name, t.name));
        }
        // A text-only element (its type in at.simple), or one without a type:
        // the value itself where it is a scalar, "$value" where it is an object.
        if (at.node->object()) return into_object(at.simple, "the text of " + at.key);
        if (!coerced(given, at.simple, "the text of " + at.key, value)) return false;
        *at.node = std::move(value);
        return true;
    }

    // ── add ──────────────────────────────────────────────────────────────────

    bool add(const Operation& op, Place& at)
    {
        if (at.kind == Place::Kind::Array)
            return fail(Refusal::Shape, std::format("{} names a whole array, which is valid for remove only: add takes the parent "
                                                    "element, or with \"pos\" before or after one sibling, which a predicate selects",
                                                    at.name));
        if (op.attribute) return add_attribute(op, at);
        const Node::Member& payload = *op.payload.front();
        if (op.pos == "before" || op.pos == "after") return add_beside(op, at, payload);
        return add_into(op, at, payload);
    }

    bool add_attribute(const Operation& op, Place& at)
    {
        const std::string& name = *op.attribute;
        Node::Object*      obj  = at.node->object();
        if (!obj) return fail(Refusal::Shape, std::format("{} takes no attribute: it is {} here", at.name, json::kind_name(*at.node)));
        int type = -1;
        if (at.space) {
            if (!at.space->lists(name))
                return fail(Refusal::NotFound, std::format("{} is not an attribute of the namespace of {}: the \"attributes\" list of its "
                                                           "\"$ns\" entry does not name it, and \"$ns\" is not patchable",
                                                           name, at.name));
        } else {
            if (at.complex < 0)
                return fail(Refusal::NotFound, std::format("the schema has no type for {}: what an attribute {} of it is, is not known",
                                                           at.name, name));
            const schema::Attribute* declared = schema::attribute(schema::complex(at.complex), "", name);
            if (!declared)
                return fail(Refusal::NotFound, std::format("{} has no attribute {} in the schema", type_name(at.complex), name));
            type = declared->type;
        }
        if (at.node->find(name))
            return fail(Refusal::Exists, std::format("{} has the attribute {} already: add puts a new one there, replace changes one",
                                                     at.name, name));
        Node value;
        if (!coerced(*op.value, type, "the attribute " + name, value)) return false;
        insert_member(*obj, at.complex, name, std::move(value));
        return true;
    }

    // An element payload added to the element `at`: at the end of its array,
    // or with "pos" prepend at its beginning; or as the single value.
    bool add_into(const Operation& op, Place& at, const Node::Member& payload)
    {
        Node::Object* obj = at.node->object();
        if (!obj) return fail(Refusal::Shape, std::format("{} has no child elements: it is {} here", at.name, json::kind_name(*at.node)));
        const std::string& name    = payload.first;
        const bool         prepend = op.pos == "prepend";
        if (at.space)
            return fail(Refusal::Feature, std::format("an element added inside {}, an element of another namespace: the text does not "
                                                      "say how a payload names a child of one",
                                                      at.name));
        if (at.complex < 0)
            return fail(Refusal::NotFound, std::format("the schema has no type for {}: whether {} is an array in it is not known", at.name,
                                                       name));
        const schema::Complex& t = schema::complex(at.complex);
        if (const schema::Particle* p = schema::element(t, name)) {
            Node::Array items;
            if (!payload_items(payload.second, name, p, nullptr, items)) return false;
            Node* have = at.node->find(name);
            if (!p->array()) {
                if (have)
                    return fail(Refusal::Exists, std::format("{} has a {} already, a single element in the schema ({}): replace changes "
                                                             "it",
                                                             at.name, name, t.name));
                insert_member(*obj, at.complex, name, std::move(items.front()));
                return true;
            }
            if (have && !have->array())
                return fail(Refusal::Shape, std::format("{} is a single value here and an array in the schema ({})", name, t.name));
            if (items.empty()) return true;
            if (!have) have = &insert_member(*obj, at.complex, name, Node(Node::Array{}));
            Node::Array& all = *have->array();
            all.insert(prepend ? all.begin() : all.end(), std::make_move_iterator(items.begin()), std::make_move_iterator(items.end()));
            return true;
        }
        if (schema::attribute(t, "", name))
            return fail(Refusal::Payload, std::format("{} is an attribute of {}, not a child element: an attribute is added with "
                                                      "\"type\": \"@{}\" and \"$value\"",
                                                      name, t.name, name));
        if (const Space* s = space(name)) {
            if (s->default_ns)
                return fail(Refusal::Feature, std::format("{} is an element that declares a default namespace (defaultNs): the text does "
                                                          "not say how one is added",
                                                          name));
            return add_group(*s, payload.second, *obj, prepend);
        }
        return fail(Refusal::NotFound, std::format("{} has no child element {} in the schema", t.name, name));
    }

    // The payload {"prefix": {"name": element, ...}} added to the element
    // `obj`: each element of the group to those of its name, an array when
    // more than one then stands there.
    bool add_group(const Space& s, const Node& group, Node::Object& obj, bool prepend)
    {
        const Node::Object* members = group.object();
        if (!members)
            return fail(Refusal::Payload, std::format("the payload under the namespace prefix {} is an object of that namespace's "
                                                      "elements, not {}",
                                                      s.prefix, json::kind_name(group)));
        Node* have = nullptr;
        for (Node::Member& m : obj)
            if (m.first == s.prefix) have = &m.second;
        if (have && !have->object())
            return fail(Refusal::Shape, std::format("{} is {} here, not an object of the namespace's content", s.prefix, json::kind_name(*have)));
        if (members->empty()) return true;
        if (!have) {
            obj.emplace_back(s.prefix, Node(Node::Object{}));
            have = &obj.back().second;
        }
        Node::Object& into = *have->object();
        for (const auto& [name, value] : *members) {
            Node::Array items;
            if (!payload_items(value, s.prefix + ":" + name, nullptr, &s, items)) return false;
            Node* there = nullptr;
            for (Node::Member& m : into)
                if (m.first == name) there = &m.second;
            if (!there) {
                into.emplace_back(name, value);
                continue;
            }
            if (there->scalar() && s.lists(name))
                return fail(Refusal::Payload, std::format("{}:{} is an attribute here: an element of that name beside it has no key", s.prefix,
                                                          name));
            if (!there->array()) {
                Node first = std::move(*there);
                *there     = Node(Node::Array{});
                there->array()->push_back(std::move(first));
            }
            Node::Array& all = *there->array();
            all.insert(prepend ? all.begin() : all.end(), std::make_move_iterator(items.begin()), std::make_move_iterator(items.end()));
        }
        return true;
    }

    // An element payload added before or after the sibling `at`.
    bool add_beside(const Operation& op, Place& at, const Node::Member& payload)
    {
        if (!at.holder) return fail(Refusal::Shape, std::format("\"pos\": \"{}\" with the root element: it has no sibling", op.pos));
        const Node* content = nullptr;
        if (!own_payload(payload, at,
                         "before and after place an element among those of its own name; the JSON has no order between elements of "
                         "different names",
                         content))
            return false;
        Node::Array items;
        if (!payload_items(*content, at.name, at.particle, at.space, items)) return false;
        const bool after = op.pos == "after";
        if (at.index == kNone) {
            if (at.particle)
                return fail(Refusal::Exists, std::format("{} is a single element in the schema ({}): another cannot stand {} it", at.key,
                                                         type_name(at.parent), op.pos));
            // No schema for it: one element is a value, more are an array.
            if (items.empty()) return true;
            Node::Array all;
            if (after) all.push_back(std::move(*at.node));
            for (Node& item : items) all.push_back(std::move(item));
            if (!after) all.push_back(std::move(*at.node));
            *at.node = Node(std::move(all));
            return true;
        }
        Node::Array& all = at.siblings();
        all.insert(all.begin() + static_cast<std::ptrdiff_t>(at.index + (after ? 1 : 0)), std::make_move_iterator(items.begin()),
                   std::make_move_iterator(items.end()));
        return true;
    }

    // ── Payloads ─────────────────────────────────────────────────────────────

    // The content of `payload` for the element `at`: the payload's value
    // where it is named like the element; of an element of another
    // namespace, the one member of the object under its prefix.
    bool own_payload(const Node::Member& payload, const Place& at, std::string_view rule, const Node*& content)
    {
        if (!at.space) {
            if (payload.first != at.key)
                return fail(Refusal::Payload, std::format("the payload is named {} and the element selected {}: {}", payload.first, at.key,
                                                          rule));
            content = &payload.second;
            return true;
        }
        const Node::Object* group = payload.second.object();
        if (payload.first != at.space->prefix || !group || group->size() != 1 || group->front().first != at.key)
            return fail(Refusal::Payload, std::format("the element selected is {}:{}: its payload is {{\"{}\": {{\"{}\": ...}}}}, the "
                                                      "one element under its namespace's prefix; {}",
                                                      at.space->prefix, at.key, at.space->prefix, at.key, rule));
        content = &group->front().second;
        return true;
    }

    // Is `v` one element as the mapping writes it: an object for an element
    // of a complex type, a scalar for a text-only one, either without a schema?
    bool item_fits(const Node& v, std::string_view name, const schema::Particle* p, const Space* s)
    {
        if (p && p->complex >= 0 && !v.object())
            return fail(Refusal::Payload, std::format("a {} is an object in the MPD mapping, not {}", name, json::kind_name(v)));
        if (p && p->complex < 0 && !v.scalar())
            return fail(Refusal::Payload, std::format("a {} is a string, a number or a boolean in the MPD mapping, not {}", name,
                                                      json::kind_name(v)));
        if (!v.object() && !v.scalar())
            return fail(Refusal::Payload, std::format("{} as an element: the mapping has an object or a scalar there", json::kind_name(v)));
        if (s && v.scalar() && s->lists(local_name(name)))
            return fail(Refusal::Payload, std::format("{} is an attribute of its namespace (the \"attributes\" list of \"$ns\"): a "
                                                      "scalar under that name is no element",
                                                      name));
        return true;
    }
    bool item_fits(const Node& v, const Place& at)
    {
        return item_fits(v, at.space ? at.space->prefix + ":" + at.key : at.key, at.particle, at.space);
    }

    static std::string_view local_name(std::string_view qname)
    {
        const std::size_t colon = qname.find(':');
        return colon == std::string_view::npos ? qname : qname.substr(colon + 1);
    }

    // The elements a payload value holds: itself, or the items of an array
    // where more than one may stand.
    bool payload_items(const Node& value, std::string_view name, const schema::Particle* p, const Space* s, Node::Array& items)
    {
        const Node::Array* many = value.array();
        if (!many) {
            if (!item_fits(value, name, p, s)) return false;
            items.push_back(value);
            return true;
        }
        if (p && !p->array())
            return fail(Refusal::Payload, std::format("{} is a single element in the schema: its payload is one value, not an array", name));
        for (const Node& item : *many) {
            if (!item_fits(item, name, p, s)) return false;
            items.push_back(item);
        }
        return true;
    }

    bool coerced(const Node& given, int type, std::string_view what, Node& out)
    {
        std::string why;
        if (coerce(given, type, out, why)) return true;
        return fail(Refusal::Value, std::format("\"$value\" for {}: {}", what, why));
    }
};

// ── A patch document read ────────────────────────────────────────────────────

// Why a patch document, or one operation of it, is refused before any is applied.
struct Unread {
    Refusal     refusal = Refusal::None;
    std::size_t operation = 0;   // from 1; 0: of no single operation
    std::string kind, selector, why;
};

// "type" of an add: "@name", the attribute to add.
bool read_type(const std::string& type, Operation& op, Unread& no)
{
    const auto refuse = [&](Refusal r, std::string why) {
        no.refusal = r;
        no.why     = std::move(why);
        return false;
    };
    if (type.starts_with("namespace::"))
        return refuse(Refusal::Feature, "\"type\": \"namespace::...\" adds a namespace declaration: namespace nodes are not in the "
                                        "profile, and \"$ns\" is not patchable");
    if (!type.starts_with("@"))
        return refuse(Refusal::Feature, std::format("\"type\": {}: the profile has \"type\" for adding an attribute, \"@\" and its name",
                                                    json::quote(type)));
    std::size_t i = 1;
    const std::string_view name = ncname(type, i);
    if (name.empty()) return refuse(Refusal::Feature, "\"type\": \"@\" without an attribute name");
    if (i < type.size() && type[i] == ':')
        return refuse(Refusal::Feature, std::format("\"type\": a qualified attribute name, @{}:...: the profile's attribute name has no "
                                                    "prefix",
                                                    name));
    if (i < type.size()) return refuse(Refusal::Feature, std::format("\"type\": {} after the attribute name {}", shown(type[i]), name));
    op.attribute = std::string(name);
    return true;
}

// One item of "operations". `no.kind` and `no.selector` are set as far as
// they are read, also when the item is refused.
bool read_operation(const Node& item, Operation& op, Unread& no)
{
    const auto refuse = [&](Refusal r, std::string why) {
        no.refusal = r;
        no.why     = std::move(why);
        return false;
    };
    const Node::Object* wrapper = item.object();
    if (!wrapper)
        return refuse(Refusal::PatchDocument, std::format("an item of \"operations\" is an object with one property, add, replace or "
                                                          "remove, not {}",
                                                          json::kind_name(item)));
    const Node::Member* found = nullptr;
    for (const Node::Member& m : *wrapper)
        if (m.first == "add" || m.first == "replace" || m.first == "remove") {
            if (found || wrapper->size() != 1)
                return refuse(Refusal::PatchDocument, "an item of \"operations\" with more than one property: each item has exactly one, "
                                                      "add, replace or remove");
            found = &m;
        }
    if (!found)
        return refuse(Refusal::Feature, "an item of \"operations\" that is none of add, replace and remove: an operation outside the "
                                        "profile");
    no.kind = found->first;
    op.kind = found->first == "add" ? Operation::Kind::Add : found->first == "replace" ? Operation::Kind::Replace : Operation::Kind::Remove;
    const Node::Object* body = found->second.object();
    if (!body)
        return refuse(Refusal::PatchDocument, std::format("\"{}\" is an object with \"sel\", not {}", no.kind, json::kind_name(found->second)));
    const Node* sel = found->second.find("sel");
    if (!sel) return refuse(Refusal::PatchDocument, std::format("\"{}\" without \"sel\"", no.kind));
    if (!sel->string()) return refuse(Refusal::PatchDocument, std::format("\"sel\" is a string, not {}", json::kind_name(*sel)));
    op.sel      = *sel->string();
    no.selector = op.sel;
    std::string why;
    if (!parse_selector(op.sel, op.selector, why)) return refuse(Refusal::Selector, std::move(why));

    std::optional<std::string> type;
    for (const Node::Member& m : *body) {
        const std::string& key = m.first;
        if (key == "sel") continue;
        if (op.kind == Operation::Kind::Remove) {
            // "ws" is accepted, whatever it holds, and has no effect.
            if (key == "ws") continue;
            return refuse(Refusal::Feature, std::format("remove with {}: remove takes \"sel\" and \"ws\"", json::quote(key)));
        }
        if (key == "$value") {
            if (!m.second.scalar())
                return refuse(Refusal::Payload, std::format("\"$value\" is a scalar, a string, a number or a boolean, not {}",
                                                            json::kind_name(m.second)));
            op.value = &m.second;
        } else if (op.kind == Operation::Kind::Add && (key == "pos" || key == "type")) {
            if (!m.second.string())
                return refuse(Refusal::PatchDocument, std::format("\"{}\" is a string, not {}", key, json::kind_name(m.second)));
            if (key == "type") {
                type = *m.second.string();
            } else {
                op.pos = *m.second.string();
                if (op.pos != "before" && op.pos != "after" && op.pos != "prepend")
                    return refuse(Refusal::Feature, std::format("\"pos\": {}: it is before, after or prepend", json::quote(op.pos)));
            }
        } else {
            op.payload.push_back(&m);
        }
    }
    if (op.kind != Operation::Kind::Add) return true;

    if (op.selector.attribute)
        return refuse(Refusal::Selector, "add with a selector that ends in an attribute step: the selector of add names the element to "
                                         "add to, and \"type\" the attribute");
    if (type) {
        if (!read_type(*type, op, no)) return false;
        if (!op.pos.empty()) return refuse(Refusal::Feature, "\"pos\" with \"type\": an attribute has no position");
        if (!op.payload.empty())
            return refuse(Refusal::Payload, std::format("an element payload ({}) with \"type\": an attribute's value is given in "
                                                        "\"$value\"",
                                                        op.payload.front()->first));
        if (!op.value) return refuse(Refusal::Payload, "add of an attribute without \"$value\"");
        return true;
    }
    if (op.value)
        return refuse(Refusal::Feature, "\"$value\" in an add without \"type\": the text does not say what such an add adds to; an "
                                        "attribute is added with \"type\", and an element's text is changed with replace");
    if (op.payload.empty()) return refuse(Refusal::Payload, "add without a payload");
    if (op.payload.size() > 1)
        return refuse(Refusal::Payload, std::format("{} payload members in one add: the text describes one, the property named like "
                                                    "the element",
                                                    op.payload.size()));
    return true;
}

// The patch's own "$ns": every namespace it lists must be in the MPD's, with
// the same prefix.
bool agree(const Node& ns, const std::vector<Space>& spaces, Unread& no)
{
    const auto refuse = [&](Refusal r, std::string why) {
        no.refusal = r;
        no.why     = std::move(why);
        return false;
    };
    const Node::Object* entries = ns.object();
    if (!entries) return refuse(Refusal::PatchDocument, std::format("the patch's \"$ns\" is an object, not {}", json::kind_name(ns)));
    for (const auto& [uri, v] : *entries) {
        const Node* prefix = v.string() ? &v : v.find("prefix");
        if (!prefix || !prefix->string())
            return refuse(Refusal::PatchDocument, std::format("the patch's \"$ns\" entry of {} is a prefix, or an object with one", uri));
        const auto it = std::find_if(spaces.begin(), spaces.end(), [&](const Space& s) { return s.uri == uri; });
        if (it == spaces.end())
            return refuse(Refusal::Namespaces, std::format("the patch's \"$ns\" declares the namespace {}, and the MPD's does not: the "
                                                           "text has no rule for a patch's \"$ns\", and \"$ns\" is not patchable",
                                                           uri));
        if (it->prefix != *prefix->string())
            return refuse(Refusal::Namespaces, std::format("the patch's \"$ns\" gives the namespace {} the prefix {}, the MPD's {}: "
                                                           "selectors and payloads are read with the MPD's prefixes",
                                                           uri, *prefix->string(), it->prefix));
    }
    return true;
}

// The patch document `patch` as its operations. Notes what the patch schema
// requires and the patch has not, and how the patch names the MPD.
bool read_patch(const Node& patch, const Node& mpd, const std::vector<Space>& spaces, std::vector<Operation>& ops, Unread& no,
                std::vector<Note>& notes)
{
    const auto refuse = [&](Refusal r, std::string why) {
        no.refusal = r;
        no.why     = std::move(why);
        return false;
    };
    if (!patch.object())
        return refuse(Refusal::PatchDocument, std::format("a patch document is one object, not {}", json::kind_name(patch)));
    const Node* list = patch.find("operations");
    if (!list) return refuse(Refusal::PatchDocument, "a patch document has an \"operations\" array, and this object has none");
    if (!list->array()) return refuse(Refusal::PatchDocument, std::format("\"operations\" is an array, not {}", json::kind_name(*list)));
    if (const Node* ns = patch.find("$ns"))
        if (!agree(*ns, spaces, no)) return false;

    // mpdId, publishTime, originalPublishTime: strings. What the MPD says of
    // itself is compared for a note, never for a refusal.
    std::string missing;
    for (const std::string_view key : { "mpdId", "publishTime", "originalPublishTime" }) {
        const Node* v = patch.find(key);
        if (!v) missing += std::format("{}\"{}\"", missing.empty() ? "" : ", ", key);
        else if (!v->string())
            return refuse(Refusal::PatchDocument, std::format("\"{}\" is a string, not {}", key, json::kind_name(*v)));
    }
    if (!missing.empty())
        notes.push_back({ "", std::format("the patch has no {}, which the patch schema requires: the processor does not ask for "
                                          "them",
                                          missing) });
    const auto compare = [&](std::string_view of_patch, std::string_view of_mpd) {
        const Node* a = patch.find(of_patch);
        if (!a) return;
        const Node* b = mpd.find(of_mpd);
        if (b && b->string() && *b->string() == *a->string()) return;
        notes.push_back({ std::format("/{}", of_patch),
                          std::format("the patch's \"{}\" is {} and the MPD {}: no reason for a refusal here, the text not saying "
                                      "that a processor compares them",
                                      of_patch, json::quote(*a->string()),
                                      b ? std::format("has \"{}\": {}", of_mpd, json::write(*b, json::Layout::Compact))
                                        : std::format("has no \"{}\"", of_mpd)) });
    };
    compare("mpdId", "id");
    compare("originalPublishTime", "publishTime");

    const Node::Array& items = *list->array();
    if (items.empty())
        notes.push_back({ "/operations", "the patch has no operation, where the patch schema requires one: there is nothing to apply" });
    ops.resize(items.size());
    for (std::size_t i = 0; i < items.size(); ++i) {
        no.kind.clear();
        no.selector.clear();
        if (read_operation(items[i], ops[i], no)) continue;
        no.operation = i + 1;
        return false;
    }
    return true;
}

} // namespace

// ── Public ───────────────────────────────────────────────────────────────────

std::string_view refusal_name(PatchRefusal r)
{
    switch (r) {
        case PatchRefusal::None: return "none";
        case PatchRefusal::MpdText: return "mpd-not-json";
        case PatchRefusal::MpdDocument: return "mpd-not-converted";
        case PatchRefusal::PatchText: return "patch-not-json";
        case PatchRefusal::PatchDocument: return "patch-not-a-patch";
        case PatchRefusal::Namespaces: return "namespaces";
        case PatchRefusal::Selector: return "selector";
        case PatchRefusal::Feature: return "feature";
        case PatchRefusal::NotFound: return "not-found";
        case PatchRefusal::OutOfBounds: return "out-of-bounds";
        case PatchRefusal::Ambiguous: return "ambiguous";
        case PatchRefusal::Shape: return "shape";
        case PatchRefusal::Exists: return "exists";
        case PatchRefusal::Payload: return "payload";
        case PatchRefusal::Value: return "value";
        case PatchRefusal::Result: return "result";
    }
    return "none";
}

std::string error_text(const Patched& p)
{
    const std::string at = p.where.empty() ? std::string() : p.where + ": ";
    if (p.operation > 0) {
        std::string head = std::format("operation {} of {}", p.operation, p.operations);
        if (!p.kind.empty()) head += std::format(" ({}{})", p.kind, p.selector.empty() ? std::string() : ", sel " + json::quote(p.selector));
        if (p.refusal == PatchRefusal::Result) return std::format("{}: the JSON MPD no longer converts after it: {}{}", head, at, p.why);
        return std::format("{}: {}", head, p.why);
    }
    switch (p.refusal) {
        case PatchRefusal::MpdText:
        case PatchRefusal::MpdDocument: return std::format("the JSON MPD: {}{}", at, p.why);
        case PatchRefusal::Result: return std::format("the patched JSON MPD: {}{}", at, p.why);
        default: return std::format("the patch: {}{}", at, p.why);
    }
}

Patched apply_patch(std::string_view mpd_json, std::string_view patch_json, JsonLayout layout)
{
    Patched out;
    const auto refuse = [&](PatchRefusal r, std::string where, std::string why) {
        out.refusal = r;
        out.where   = std::move(where);
        out.why     = std::move(why);
    };
    json::Error err;
    std::optional<Node> mpd = json::read(mpd_json, err);
    if (!mpd) {
        refuse(PatchRefusal::MpdText, std::format("line {}, column {}", err.line, err.column), "not JSON: " + err.what);
        return out;
    }
    // What does not convert is no JSON MPD: nothing is applied to it.
    const Converted before = to_xml(mpd_json, schema_model());
    if (!before.ok) {
        refuse(PatchRefusal::MpdDocument, before.where.empty() ? "the root" : before.where, before.why);
        return out;
    }
    const std::optional<Node> patch = json::read(patch_json, err);
    if (!patch) {
        refuse(PatchRefusal::PatchText, std::format("line {}, column {}", err.line, err.column), "not JSON: " + err.what);
        return out;
    }

    Processor processor(*mpd);
    std::vector<Operation> ops;
    Unread no;
    const bool read = read_patch(*patch, *mpd, processor.spaces(), ops, no, out.notes);
    if (const Node* list = patch->find("operations"); list && list->array()) out.operations = list->array()->size();
    if (!read) {
        refuse(no.refusal, "", std::move(no.why));
        out.operation = no.operation;
        out.kind      = std::move(no.kind);
        out.selector  = std::move(no.selector);
        return out;
    }
    const auto refused_at = [&](std::size_t i, PatchRefusal r, std::string where, std::string why) {
        refuse(r, std::move(where), std::move(why));
        out.operation = i + 1;
        out.kind      = std::string(kind_word(ops[i].kind));
        out.selector  = ops[i].sel;
    };
    for (std::size_t i = 0; i < ops.size(); ++i) {
        if (processor.apply(ops[i])) continue;
        refused_at(i, processor.refusal(), "", processor.why());
        return out;
    }

    const auto text_of = [](const Node& n, JsonLayout l) {
        return json::write(n, l == JsonLayout::Indented ? json::Layout::Indented : json::Layout::Compact) + "\n";
    };
    std::string text = text_of(*mpd, layout);
    const Converted after = to_xml(text, schema_model());
    if (!after.ok) {
        // Which operation left a document that does not convert: the patch
        // applied once more to the document as it was, converting after each.
        std::optional<Node> again = json::read(mpd_json, err);
        Processor second(*again);
        for (std::size_t i = 0; i < ops.size(); ++i) {
            if (!second.apply(ops[i])) break;
            const Converted c = to_xml(text_of(*again, JsonLayout::Compact), schema_model());
            if (c.ok) continue;
            refused_at(i, PatchRefusal::Result, c.where.empty() ? "the root" : c.where, c.why);
            return out;
        }
        refuse(PatchRefusal::Result, after.where.empty() ? "the root" : after.where, after.why);
        return out;
    }
    // What the conversion of the result notes and that of the document did
    // not: a payload with something the converter had to choose about.
    std::vector<std::pair<std::string, int>> more;
    const auto count = [&](const std::string& what, int by) {
        auto it = std::find_if(more.begin(), more.end(), [&](const auto& m) { return m.first == what; });
        if (it == more.end()) it = more.insert(more.end(), { what, 0 });
        it->second += by;
    };
    for (const Note& n : after.notes) count(n.what, 1);
    for (const Note& n : before.notes) count(n.what, -1);
    for (const auto& [what, n] : more)
        if (n > 0)
            out.notes.push_back({ "", std::format("the patched JSON MPD converts with {} more than the JSON MPD did, of this kind: {}",
                                                  plural(static_cast<std::size_t>(n), "note"), what) });
    out.ok   = true;
    out.json = std::move(text);
    return out;
}

} // namespace dashjson
