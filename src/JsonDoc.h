#pragma once

// A JSON text as a document that is changed and written out again: what the
// JSON MPD's patch processor works on (src/DashJsonPatch.h, DECISIONS.md
// D-141). json::Value (src/JsonRead.h) is what a reader of reports needs, and
// stays as it is; a document that is written back needs one thing more, that
// what it did not touch comes out as it went in:
//
// - A number is kept as its literal, the characters the text had. So an
//   integer beyond 64 bits keeps every digit, and 5.0, 1e3 and -0 are written
//   as they were read, where json::number would write 5, 1000 and -0.
// - The text is read by json::parse with BigIntegers::AsText, which decides
//   what is JSON; that option gives an integer beyond 64 bits as a string of
//   its digits and no longer says that the text had a number there. read()
//   tells the two apart by the text itself: it walks the scalar values of
//   the accepted text in order and takes each number's characters from it.
// - Objects keep their members in the text's order, as json::Value does.
//
// write() is the writer: indented by two spaces with an array of scalars on
// one line, the layout dashjson::to_json writes, or compact.
//
// No FFmpeg here; unit-tested in tests/test_json_doc.cpp.

#include "JsonRead.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace json {

struct Node {
    using Array  = std::vector<Node>;
    using Member = std::pair<std::string, Node>;
    using Object = std::vector<Member>;
    // A number, as its literal: "7", "-0", "5.0", "1e3",
    // "18446744073709551616". Always a number of RFC 8259 (number_literal()).
    struct Number {
        std::string text;
        friend bool operator==(const Number&, const Number&) = default;
    };

    std::variant<std::monostate, bool, Number, std::string, Array, Object> v;

    Node() = default;
    Node(bool b) : v(b) {}
    Node(Number n) : v(std::move(n)) {}
    Node(std::string s) : v(std::move(s)) {}
    Node(const char* s) : v(std::string(s)) {}
    Node(Array a) : v(std::move(a)) {}
    Node(Object o) : v(std::move(o)) {}

    bool is_null() const { return std::holds_alternative<std::monostate>(v); }
    // The value as that kind, or nullptr when it is another.
    const bool*        boolean() const { return std::get_if<bool>(&v); }
    const Number*      number() const { return std::get_if<Number>(&v); }
    const std::string* string() const { return std::get_if<std::string>(&v); }
    const Array*       array() const { return std::get_if<Array>(&v); }
    const Object*      object() const { return std::get_if<Object>(&v); }
    Array*             array() { return std::get_if<Array>(&v); }
    Object*            object() { return std::get_if<Object>(&v); }
    // A boolean, a number or a string.
    bool scalar() const { return boolean() || number() || string(); }
    // The member of an object named `key`; nullptr when there is none, or
    // when this isn't an object.
    const Node* find(std::string_view key) const;
    Node*       find(std::string_view key);

    // The same kind and the same content; two numbers when their literals
    // are the same characters (5 and 5.0 are not).
    friend bool operator==(const Node&, const Node&) = default;
};

// "null", "a boolean", "a number", "a string", "an array" or "an object".
std::string_view kind_name(const Node& n);

// Is `s` a number as RFC 8259 writes one: an optional '-', digits without a
// leading zero, an optional fraction, an optional exponent?
bool number_literal(std::string_view s);
// A number_literal() without a fraction and without an exponent.
bool integer_literal(std::string_view s);

// The document of the JSON text `text`; nullopt, with `err` set, when
// json::parse does not accept it.
std::optional<Node> read(std::string_view text, Error& err, std::size_t max_depth = kMaxDepth);

enum class Layout : std::uint8_t {
    Indented,   // two spaces a level, an array of scalars on one line
    Compact,    // no white space
};

// The JSON text of `n`, without a line feed at its end. Strings by
// json::quote, numbers as their literals.
std::string write(const Node& n, Layout layout = Layout::Indented);

} // namespace json
