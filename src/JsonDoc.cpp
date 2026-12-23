#include "JsonDoc.h"

#include "JsonText.h"

#include <algorithm>

namespace json {

namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

// A scalar value of a JSON text: whether it is a number, and where.
struct Leaf {
    bool        number = false;
    std::size_t at = 0, size = 0;
};

// The scalar values of `s`, a text json::parse has accepted, in the text's
// order. A string followed by ':' is a member's key and no value; nothing
// else of the grammar needs telling apart once the text is known to be JSON.
std::vector<Leaf> leaves(std::string_view s)
{
    std::vector<Leaf> out;
    std::size_t i = s.starts_with("\xEF\xBB\xBF") ? 3 : 0;
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
    while (i < s.size()) {
        const char c = s[i];
        if (c == '"') {
            std::size_t j = i + 1;
            while (j < s.size() && s[j] != '"') j += s[j] == '\\' ? 2 : 1;
            i = j + 1;
            std::size_t k = i;
            while (k < s.size() && blank(s[k])) ++k;
            if (k >= s.size() || s[k] != ':') out.push_back({});
        } else if (c == '-' || digit(c)) {
            std::size_t j = i;
            while (j < s.size() && (digit(s[j]) || s[j] == '-' || s[j] == '+' || s[j] == '.' || s[j] == 'e' || s[j] == 'E')) ++j;
            out.push_back({ true, i, j - i });
            i = j;
        } else if (c == 't' || c == 'f' || c == 'n') {
            while (i < s.size() && s[i] >= 'a' && s[i] <= 'z') ++i;
            out.push_back({});
        } else {
            ++i;
        }
    }
    return out;
}

// `v` as a Node, its numbers taken from the text. False when the values and
// the leaves do not go together, which they do for every text json::parse
// accepts.
bool build(const Value& v, std::string_view text, const std::vector<Leaf>& all, std::size_t& next, Node& out)
{
    if (const Value::Object* o = v.object()) {
        Node::Object members;
        members.reserve(o->size());
        for (const auto& [key, value] : *o) {
            Node child;
            if (!build(value, text, all, next, child)) return false;
            members.emplace_back(key, std::move(child));
        }
        out.v = std::move(members);
        return true;
    }
    if (const Value::Array* a = v.array()) {
        Node::Array items;
        items.reserve(a->size());
        for (const Value& value : *a) {
            Node child;
            if (!build(value, text, all, next, child)) return false;
            items.push_back(std::move(child));
        }
        out.v = std::move(items);
        return true;
    }
    if (next >= all.size()) return false;
    const Leaf& leaf = all[next++];
    if (leaf.number) {
        // An integer, a double, or the digits of an integer beyond 64 bits.
        if (!v.number() && !v.string()) return false;
        const std::string_view literal = text.substr(leaf.at, leaf.size);
        if (!number_literal(literal)) return false;
        out.v = Node::Number{ std::string(literal) };
    } else if (const std::string* s = v.string()) {
        out.v = *s;
    } else if (const bool* b = v.boolean()) {
        out.v = *b;
    } else if (v.is_null()) {
        out.v = std::monostate{};
    } else {
        return false;
    }
    return true;
}

void put(std::string& out, const Node& n, Layout layout, int depth)
{
    const bool indent = layout == Layout::Indented;
    const auto line = [&](int d) {
        if (!indent) return;
        out += '\n';
        out.append(static_cast<std::size_t>(d) * 2, ' ');
    };
    if (n.is_null()) {
        out += "null";
    } else if (const bool* b = n.boolean()) {
        out += *b ? "true" : "false";
    } else if (const Node::Number* num = n.number()) {
        out += num->text;
    } else if (const std::string* s = n.string()) {
        out += quote(*s);
    } else if (const Node::Object* o = n.object()) {
        if (o->empty()) {
            out += "{}";
            return;
        }
        out += '{';
        for (std::size_t i = 0; i < o->size(); ++i) {
            if (i) out += ',';
            line(depth + 1);
            out += quote((*o)[i].first);
            out += indent ? ": " : ":";
            put(out, (*o)[i].second, layout, depth + 1);
        }
        line(depth);
        out += '}';
    } else if (const Node::Array* a = n.array()) {
        if (a->empty()) {
            out += "[]";
            return;
        }
        const bool flat = std::all_of(a->begin(), a->end(), [](const Node& x) { return !x.array() && !x.object(); });
        out += '[';
        for (std::size_t i = 0; i < a->size(); ++i) {
            if (i) out += flat && indent ? ", " : ",";
            if (!flat) line(depth + 1);
            put(out, (*a)[i], layout, depth + 1);
        }
        if (!flat) line(depth);
        out += ']';
    }
}

} // namespace

const Node* Node::find(std::string_view key) const
{
    const Object* o = object();
    if (!o) return nullptr;
    for (const Member& m : *o)
        if (m.first == key) return &m.second;
    return nullptr;
}

Node* Node::find(std::string_view key)
{
    return const_cast<Node*>(std::as_const(*this).find(key));
}

std::string_view kind_name(const Node& n)
{
    switch (n.v.index()) {
    case 0:  return "null";
    case 1:  return "a boolean";
    case 2:  return "a number";
    case 3:  return "a string";
    case 4:  return "an array";
    default: return "an object";
    }
}

bool number_literal(std::string_view s)
{
    std::size_t i = 0;
    const auto digits = [&] {
        const std::size_t from = i;
        while (i < s.size() && digit(s[i])) ++i;
        return i - from;
    };
    if (i < s.size() && s[i] == '-') ++i;
    if (i < s.size() && s[i] == '0') ++i;
    else if (digits() == 0) return false;
    if (i < s.size() && s[i] == '.') {
        ++i;
        if (digits() == 0) return false;
    }
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
        if (digits() == 0) return false;
    }
    return i == s.size();
}

bool integer_literal(std::string_view s)
{
    return number_literal(s) && s.find_first_of(".eE") == std::string_view::npos;
}

std::optional<Node> read(std::string_view text, Error& err, std::size_t max_depth)
{
    const std::optional<Value> doc = parse(text, err, max_depth, BigIntegers::AsText);
    if (!doc) return std::nullopt;
    const std::vector<Leaf> all = leaves(text);
    std::size_t next = 0;
    Node out;
    if (!build(*doc, text, all, next, out) || next != all.size()) {
        err = Error{ 0, 1, 1, "the text's scalar values could not be matched with the values read from it" };
        return std::nullopt;
    }
    return out;
}

std::string write(const Node& n, Layout layout)
{
    std::string out;
    put(out, n, layout, 0);
    return out;
}

} // namespace json
