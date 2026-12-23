#include "DashJsonModel.h"

#include <algorithm>
#include <cstddef>
#include <string>

namespace dashjson::schema {

namespace {
#include "DashJsonModelTable.inc"
} // namespace

std::string_view tag() { return kTableTag; }
std::string_view commit() { return kTableCommit; }
std::span<const XsdFile> xsd_files() { return kXsdFiles; }

std::span<const Simple> simples() { return kSimples; }
std::span<const Complex> complexes() { return kComplexes; }
std::span<const ElementName> element_names() { return kElementNames; }

int root() { return kRoot; }
const Complex& complex(int index) { return kComplexes[static_cast<std::size_t>(index)]; }
const Simple& simple(int index) { return kSimples[static_cast<std::size_t>(index)]; }

std::span<const int> refs(const Simple& s)
{
    return std::span<const int>(kRefs).subspan(static_cast<std::size_t>(s.first), static_cast<std::size_t>(s.count));
}

std::span<const Attribute> attributes(const Complex& c)
{
    return std::span<const Attribute>(kAttributes)
        .subspan(static_cast<std::size_t>(c.attribute_first), static_cast<std::size_t>(c.attribute_count));
}

std::span<const Particle> particles(const Complex& c)
{
    return std::span<const Particle>(kParticles)
        .subspan(static_cast<std::size_t>(c.particle_first), static_cast<std::size_t>(c.particle_count));
}

const Attribute* attribute(const Complex& c, std::string_view ns, std::string_view name)
{
    for (const Attribute& a : attributes(c))
        if (a.name == name && a.ns == ns) return &a;
    return nullptr;
}

const Particle* element(const Complex& c, std::string_view name, int* place)
{
    if (name.empty()) return nullptr;
    const std::span<const Particle> all = particles(c);
    for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i].name == name) {
            if (place) *place = static_cast<int>(i);
            return &all[i];
        }
    return nullptr;
}

int any_place(const Complex& c)
{
    const std::span<const Particle> all = particles(c);
    for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i].any()) return static_cast<int>(i);
    return -1;
}

int find_complex(std::string_view name)
{
    for (std::size_t i = 0; i < std::size(kComplexes); ++i)
        if (kComplexes[i].name == name) return static_cast<int>(i);
    return -1;
}

int find_simple(std::string_view name)
{
    for (std::size_t i = 0; i < std::size(kSimples); ++i)
        if (kSimples[i].name == name) return static_cast<int>(i);
    return -1;
}

bool any_name(std::string_view name)
{
    if (name.empty()) return false;
    if (shape(name)) return true;
    return std::any_of(std::begin(kAttributes), std::end(kAttributes),
                       [&](const Attribute& a) { return a.ns.empty() && a.name == name; });
}

std::optional<Shape> shape(std::string_view element)
{
    // kElementNames is sorted by name.
    const auto it = std::lower_bound(std::begin(kElementNames), std::end(kElementNames), element,
                                     [](const ElementName& e, std::string_view n) { return e.name < n; });
    if (it == std::end(kElementNames) || it->name != element) return std::nullopt;
    return it->shape;
}

std::string spaced(std::string_view value, Space space)
{
    std::string out;
    if (space == Space::Preserve) return std::string(value);
    out.reserve(value.size());
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
    if (space == Space::Replace) {
        for (const char c : value) out += blank(c) ? ' ' : c;
        return out;
    }
    bool pending = false;
    for (const char c : value) {
        if (blank(c)) {
            pending = !out.empty();
            continue;
        }
        if (pending) out += ' ';
        pending = false;
        out += c;
    }
    return out;
}

namespace {

bool digits(std::string_view s) { return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; }); }

} // namespace

std::optional<std::string> integer_text(std::string_view s)
{
    bool minus = false;
    if (!s.empty() && (s.front() == '+' || s.front() == '-')) {
        minus = s.front() == '-';
        s.remove_prefix(1);
    }
    if (!digits(s)) return std::nullopt;
    while (s.size() > 1 && s.front() == '0') s.remove_prefix(1);
    if (s == "0") return std::string("0");
    return (minus ? "-" : "") + std::string(s);
}

std::optional<std::string> decimal_text(std::string_view s)
{
    std::string out;
    if (!s.empty() && (s.front() == '+' || s.front() == '-')) {
        if (s.front() == '-') out += '-';
        s.remove_prefix(1);
    }
    const auto run = [&](std::size_t& i) {
        const std::size_t from = i;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        return s.substr(from, i - from);
    };
    std::size_t i = 0;
    const std::string_view whole = run(i);
    std::string_view fraction;
    if (i < s.size() && s[i] == '.') {
        ++i;
        fraction = run(i);
    }
    if (whole.empty() && fraction.empty()) return std::nullopt;
    out += whole.empty() ? std::string_view("0") : whole;
    if (!fraction.empty()) {
        out += '.';
        out += fraction;
    }
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        out += 'e';
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
            if (s[i] == '-') out += '-';
            ++i;
        }
        const std::string_view exponent = run(i);
        if (exponent.empty()) return std::nullopt;
        out += exponent;
    }
    if (i != s.size()) return std::nullopt;
    return out;
}

} // namespace dashjson::schema

namespace dashjson {

namespace {

class SchemaModel final : public Model {
public:
    Type root() const override { return schema::root(); }

    Property property(Type parent, std::string_view name, bool primitive) const override
    {
        if (parent == kNoType) return naming_convention().property(parent, name, primitive);
        const schema::Complex& c = schema::complex(parent);
        Property p;
        if (schema::attribute(c, "", name)) {
            p.kind  = Kind::Attribute;
            p.known = true;
            return p;
        }
        int place = 0;
        if (const schema::Particle* e = schema::element(c, name, &place)) {
            p.kind  = Kind::Element;
            p.known = true;
            p.type  = e->complex;   // kNoType for a text-only element
            p.order = place;
            return p;
        }
        // Not the schema's: the naming convention, and after everything declared.
        p       = naming_convention().property(kNoType, name, primitive);
        p.known = false;
        p.order = c.particle_count + 1;
        return p;
    }

    bool dash_name(Type parent, std::string_view name) const override
    {
        if (parent == kNoType) return false;
        const schema::Complex& c = schema::complex(parent);
        return schema::attribute(c, "", name) || schema::element(c, name);
    }

    bool any_dash_name(std::string_view name) const override { return schema::any_name(name); }

    int extension_order(Type parent) const override
    {
        if (parent == kNoType) return 0;
        const schema::Complex& c = schema::complex(parent);
        const int place = schema::any_place(c);
        return place >= 0 ? place : c.particle_count;
    }

    bool xlink_fixed(Type element, std::string_view local) const override
    {
        if (element == kNoType) return naming_convention().xlink_fixed(element, local);
        const schema::Attribute* a = schema::attribute(schema::complex(element), kXlinkNamespace, local);
        return a && a->has_fixed;
    }
};

} // namespace

const Model& schema_model()
{
    static const SchemaModel model;
    return model;
}

} // namespace dashjson
