#pragma once

// Two XML MPDs compared as trees, by the types of the MPD schema
// (src/DashJsonModel.h): the level of mirage_mpdjson check that reaches what
// dash::parse_mpd does not model, an EventStream, a descriptor's content, the
// elements and attributes of other namespaces (DECISIONS.md D-141).
//
// Equal, and not reported:
// - the order of attributes, namespace prefixes and where a namespace is
//   declared (names are compared by namespace URI and local name), comments,
//   processing instructions, white space between the child elements of an
//   element that has no text;
// - two values of one type written differently: "1" and "true", "0" and
//   "false" of an xs:boolean; "7.500" and "7.5" of an xs:double or xs:float,
//   "007" and "7" of an integer; the white space the type's whiteSpace facet
//   collapses, in a list between its items. They are counted, by kind.
//
// Every other difference is one entry with its class and its place. The
// classes, of which the first three are what the draft's mapping itself
// makes of a document that converts and converts back:
//   xsi-attribute          an attribute of the XML Schema Instance namespace
//                          on one side only (it is not carried over)
//   xlink-fixed-attribute  xlink:type="simple" or xlink:show="embed" on one
//                          side only (the JSON may omit it, and it is
//                          reconstructed)
//   sibling-order          the same child elements, those of different names
//                          in another order (JSON members have no order);
//                          elements of one name are compared in their order
//   attribute-missing      an attribute of the first that the second lacks
//   attribute-added        an attribute of the second that the first lacks
//   attribute-value        an attribute both have, with another value
//   element-missing        child elements of a name the second has none of
//   element-added          child elements of a name the first has none of
//   element-count          child elements of a name both have, in different
//                          numbers; as many as both have are compared
//   text                   the text of an element
//   text-position          the same text, at another place among the child
//                          elements
//   root                   the root elements are not the same element; nothing
//                          below is compared
// A value is typed where the schema types it: an attribute or the text of an
// element of the DASH namespace that its parent's type declares. Any other
// value is compared as written (an attribute's as the XML parser normalises
// it).

#include <string>
#include <string_view>
#include <vector>

namespace dashjson {

struct XmlDifference {
    std::string kind;     // the class, as above
    std::string where;    // "/MPD/Period[2]/@start", "/MPD/Period[1]/EventStream[1]"
    std::string first, second;   // each side's, as text; "absent" where it has none
};

struct XmlComparison {
    bool ok = false;      // both were read
    std::string where, why;   // not ok: "the first document, line 3, column 14", the reason
    std::vector<XmlDifference> differences;
    // Values equal by their type and written differently.
    int equal_boolean = 0, equal_number = 0, equal_space = 0;
};

XmlComparison compare_xml(std::string_view first, std::string_view second);

} // namespace dashjson
