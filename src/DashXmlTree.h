#pragma once

// An XML document as a tree with its namespaces resolved, for the JSON MPD
// (src/DashJson.h: to_json) and for the comparison of two XML MPDs
// (src/DashXmlCompare.h): every element and attribute with its namespace
// URI, its local name and the prefix it was written with, every namespace
// declaration where it stands, and text as it was written, white space
// included. Comments and processing instructions are not kept.
//
// Read with pugixml, which is lenient; refused here besides what pugixml
// refuses, each with its place:
// - no element, a second element or text beside the root element;
// - a name that is not an XML name, a prefix that is not declared, an
//   attribute given twice on one element (by its written name, or by its
//   namespace and local name);
// - bytes that are not UTF-8 in a name, a value or text;
// - a document type declaration: pugixml reads no DTD, so an entity it
//   declares would stay unexpanded and be taken for text.
//
// A place is "line 3, column 14" where the text stops being XML, else a path
// of element names with their position among siblings of the same name:
// "/MPD/Period[2]/AdaptationSet[1]". Elements of another namespace than the
// DASH one are written with their prefix as in the document.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace dashjson::xmltree {

struct Attribute {
    std::string uri;        // "" = in no namespace, as every attribute without a prefix
    std::string local;
    std::string prefix;     // as written; "" = none
    std::string value;
};

struct Declaration {
    std::string prefix;     // "" = xmlns="…"
    std::string uri;
};

struct Node {
    std::string uri;        // "" = in no namespace
    std::string local;
    std::string prefix;     // as written; "" = none
    std::vector<Attribute>   attributes;     // without the namespace declarations, in the document's order
    std::vector<Declaration> declarations;   // those on this element
    std::vector<Node>        children;       // the child elements, in order
    // The content in order: a run of text, or the child element children[element].
    struct Item {
        std::string text;
        int         element = -1;
    };
    std::vector<Item> content;
    std::string       path;   // "/MPD/Period[2]"

    // All text directly in the element, joined.
    std::string text() const;
    // The name as written: "Period", "cenc:pssh".
    std::string name() const { return prefix.empty() ? local : prefix + ":" + local; }
    const Attribute* attribute(std::string_view uri_, std::string_view local_) const;
};

// Space, tab, line feed and carriage return only (or nothing).
bool blank(std::string_view text);

struct Parsed {
    bool        ok = false;
    Node        root;
    std::string where, why;   // not ok
};

Parsed parse(std::string_view xml);

} // namespace dashjson::xmltree
