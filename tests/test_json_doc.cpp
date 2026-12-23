// A JSON text as a document that is changed and written out again
// (src/JsonDoc.h): numbers kept as their literals, strings and structure as
// json::parse reads them, and the writer's two layouts.

#include <catch2/catch_test_macros.hpp>

#include "JsonDoc.h"

#include <string>

using namespace std::string_literals;

namespace {

json::Node doc(const std::string& text)
{
    json::Error err;
    std::optional<json::Node> n = json::read(text, err);
    INFO(text);
    INFO(json::error_text(err));
    REQUIRE(n);
    return *n;
}

std::string compact(const std::string& text) { return json::write(doc(text), json::Layout::Compact); }

} // namespace

TEST_CASE("json::read keeps every number as the text wrote it", "[json][json_doc]")
{
    // An integer beyond 64 bits, a fraction with a trailing zero, exponents, -0.
    const std::string text = R"({"a":18446744073709551616,"b":-99999999999999999999999,"c":5.0,"d":1e3,"e":-0,)"
                             R"("f":1E+2,"g":0.10,"h":9223372036854775807,"i":7})";
    CHECK(compact(text) == text);
    const json::Node n = doc(text);
    REQUIRE(n.find("a"));
    REQUIRE(n.find("a")->number());
    CHECK(n.find("a")->number()->text == "18446744073709551616");
    CHECK(n.find("c")->number()->text == "5.0");
    CHECK_FALSE(n.find("a")->string());
    // A string of digits stays a string, also beyond 64 bits.
    const std::string strings = R"({"a":"18446744073709551616","b":["7","-0"]})";
    CHECK(compact(strings) == strings);
    CHECK(doc(strings).find("a")->string());
    // Two numbers are the same when their literals are.
    CHECK(doc("5") == doc(" 5 "));
    CHECK_FALSE(doc("5") == doc("5.0"));
    CHECK_FALSE(doc("5") == doc("\"5\""));
}

TEST_CASE("json::read tells a member's key from a value, whatever the strings hold", "[json][json_doc]")
{
    // Keys and values that look like the other, like numbers, and like the grammar's signs.
    const std::string text = R"({"1":"2","k\"":["a:","b",":",3],"true":true,"null":null,"-4":{"5":"6\\","x":[[],{}]},"e":"1e5",)"
                             R"("n":[-1,"-1",0.5,"0.5",false]})";
    CHECK(compact(text) == text);
    const json::Node n = doc(text);
    CHECK(n.find("1")->string());
    CHECK(*n.find("1")->string() == "2");
    CHECK(n.find("k\"")->array()->at(3).number());
    CHECK(n.find("null")->is_null());
    CHECK(*n.find("true")->boolean());
    CHECK(*n.find("-4")->find("5")->string() == "6\\");
    CHECK(n.find("e")->string());
    const json::Node::Array& list = *n.find("n")->array();
    CHECK(list[0].number());
    CHECK(list[1].string());
    CHECK(list[2].number());
    CHECK(list[3].string());
    CHECK(list[4].boolean());
    // White space between a key and its colon; a byte order mark; non-ASCII text.
    CHECK(compact("\xEF\xBB\xBF{ \"k\"\t\n :\r 1 , \"s\" : \"\\u00e9\\ud83d\\ude00\" }") == "{\"k\":1,\"s\":\"\xC3\xA9\xF0\x9F\x98\x80\"}");
    // One scalar is a document.
    CHECK(compact(" 12.50 ") == "12.50");
    CHECK(compact("\"x\"") == "\"x\"");
}

TEST_CASE("json::read refuses what json::parse refuses, with its place", "[json][json_doc]")
{
    json::Error err;
    CHECK_FALSE(json::read("{\"a\": 1,}", err));
    CHECK(err.line == 1);
    CHECK(err.column == 9);
    CHECK_FALSE(json::read("{\"a\": 1, \"a\": 2}", err));
    CHECK_FALSE(json::read("[01]", err));
    CHECK_FALSE(json::read("", err));
}

TEST_CASE("json::write: the indented layout and the compact one", "[json][json_doc]")
{
    const json::Node n = doc(R"({"a":{"b":[1,2,"x"],"c":[{"d":true},[]],"e":{}},"f":null})");
    CHECK(json::write(n, json::Layout::Indented) == "{\n"
                                                    "  \"a\": {\n"
                                                    "    \"b\": [1, 2, \"x\"],\n"
                                                    "    \"c\": [\n"
                                                    "      {\n"
                                                    "        \"d\": true\n"
                                                    "      },\n"
                                                    "      []\n"
                                                    "    ],\n"
                                                    "    \"e\": {}\n"
                                                    "  },\n"
                                                    "  \"f\": null\n"
                                                    "}");
    CHECK(json::write(n, json::Layout::Compact) == R"({"a":{"b":[1,2,"x"],"c":[{"d":true},[]],"e":{}},"f":null})");
    // What is written reads back as the same document.
    CHECK(doc(json::write(n, json::Layout::Indented)) == n);
}

TEST_CASE("json::Node: a document is changed in place", "[json][json_doc]")
{
    json::Node n = doc(R"({"a":[1,2],"b":"x"})");
    n.find("a")->array()->push_back(json::Node(json::Node::Number{ "36893488147419103232" }));
    *n.find("b") = json::Node(true);
    n.object()->emplace_back("c", json::Node("y"));
    CHECK(json::write(n, json::Layout::Compact) == R"({"a":[1,2,36893488147419103232],"b":true,"c":"y"})");
    CHECK(n.find("z") == nullptr);
    CHECK(json::kind_name(*n.find("a")) == "an array");
    CHECK(json::kind_name(*n.find("b")) == "a boolean");
    CHECK(n.find("c")->scalar());
    CHECK_FALSE(n.find("a")->scalar());
}

TEST_CASE("json::number_literal and json::integer_literal", "[json][json_doc]")
{
    for (const char* ok : { "0", "-0", "7", "-12", "1.5", "0.0", "1e5", "1E-5", "2.5e+10", "18446744073709551616" }) {
        INFO(ok);
        CHECK(json::number_literal(ok));
    }
    for (const char* no : { "", "-", "+1", "01", "1.", ".5", "1e", "1e+", "0x10", "1 ", "NaN", "Infinity", "1.5.2" }) {
        INFO(no);
        CHECK_FALSE(json::number_literal(no));
    }
    CHECK(json::integer_literal("-12"));
    CHECK(json::integer_literal("18446744073709551616"));
    CHECK_FALSE(json::integer_literal("1.0"));
    CHECK_FALSE(json::integer_literal("1e3"));
    CHECK_FALSE(json::integer_literal("x"));
}
