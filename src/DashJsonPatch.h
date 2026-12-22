#pragma once

// The MPD Patch profile of the JSON MPD (DECISIONS.md D-141): the part "MPD
// Patch Documents" of the DASH-IF document "JSON Representation of DASH MPD",
// Community Review draft v0.9, as its text stands at tag v0.9-cr (commit
// 3ea53ad), and no other version. Written from that text. The profile has no
// test vector in that tag; where the text does not decide, and where its
// examples contradict it, docs/JSON_MPD.md lists the place and the reading.
//
// apply_patch() applies a JSON MPD patch to a JSON MPD:
//
// - On the JSON document itself (src/JsonDoc.h), never on XML: the text
//   forbids converting the MPD to XML to apply an operation. What the
//   selectors and the payloads need of the MPD schema comes from the table of
//   src/DashJsonModel.h: which child element is an array and which a single
//   value, by the type of its parent; which element has its text in "$value";
//   the type a predicate's value and a "$value" payload are coerced to.
// - Selectors: an absolute path from /MPD; child element steps, of another
//   namespace with the prefix the MPD's "$ns" gives it; a terminal @attribute;
//   one predicate a step, [n] (from 1), [@attribute='value'] or [.='value'],
//   in either kind of quotes. Anything else of RFC 5261 is refused: a
//   relative path, a root other than MPD, text(), comment(),
//   processing-instruction(), id(), namespace::, "*", an axis, "//", a second
//   predicate, a predicate that is no equality of an attribute or of ".", a
//   qualified attribute name.
// - Operations, in the order of the "operations" array, each on the document
//   as the ones before it left it: add (an attribute with "type" and
//   "$value"; an element appended to its array or set as a single value, or
//   with "pos" prepend, before, after), replace (an attribute's value, an
//   element's text with "$value", an element with a payload of its own
//   name), remove (an attribute, an item of an array, a whole array, a single
//   element; "ws" is accepted and has no effect). An array whose last item
//   is removed stays, empty; a whole array or a single element goes with its
//   member.
// - A "$value" payload is coerced to the type of its target: a string to an
//   integer, a number or a boolean where the type is one, a number or a
//   boolean to a string where it is a string, a string to the items of a
//   list. A value that is not of the type refuses the operation.
// - Atomic: the first operation that is not in the profile, or does not
//   apply, refuses the whole patch, and nothing is written. Every operation's
//   form and selector is read before the first one is applied.
// - The result is checked: it must convert, by to_xml() with schema_model()
//   (src/DashJson.h), as the document did before the patch. That check is the
//   one use of XML here, after the operations and not for them. It is no
//   validation: neither the MPD XSD nor the draft's JSON Schema is applied,
//   and a patch that removes a required attribute is not refused.
//
// What it does not do: resolve remote elements before the patch (the text
// has patches apply to the resolved MPD); fetch a patch from a
// PatchLocation; compare the patch's mpdId and originalPublishTime with the
// MPD and refuse on a difference (a difference is said in a note).
//
// No FFmpeg, no pugixml. Unit-tested in tests/test_dash_json_patch.cpp.

#include "DashJson.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dashjson {

// Why a patch was not applied.
enum class PatchRefusal : std::uint8_t {
    None,
    // The inputs are not what the processor takes.
    MpdText,          // the MPD is not JSON
    MpdDocument,      // ... or no JSON MPD that to_xml() converts
    PatchText,        // the patch is not JSON
    PatchDocument,    // ... or no patch document: no "operations" array, an item that is no operation,
                      // an operation without "sel", a member of another kind than the text gives it
    // The patch is refused whole.
    Namespaces,       // the patch's "$ns" does not agree with the MPD's
    Selector,         // a selector outside the supported subset
    Feature,          // an operation's form outside the profile: namespace:: in "type", a "pos" that is
                      // none of the three, a payload in remove, "$value" where the profile has no use for it
    NotFound,         // the selector names nothing in the MPD
    OutOfBounds,      // a positional predicate beyond its array
    Ambiguous,        // a predicate that more than one element satisfies
    Shape,            // the selector and the MPD's shape do not fit: a step into an array without a
                      // predicate, a positional predicate on a single element, a whole array where one
                      // element is wanted, an element that is an array where the schema has a single value
    Exists,           // add: the attribute or the single element is there already
    Payload,          // the payload is missing, is more than one, or is not what the target takes
    Value,            // a "$value" that is not of the target's type
    Result,           // the patched document no longer converts
};

// "selector", "not-found", ...: one word for each, for reports.
std::string_view refusal_name(PatchRefusal r);

struct Patched {
    bool        ok = false;
    std::string json;             // the patched JSON MPD, UTF-8, ending with a line feed
    std::size_t operations = 0;   // how many the patch has

    // Not ok.
    PatchRefusal refusal = PatchRefusal::None;
    // The operation refused: its place in "operations" counted from 1, 0 when
    // the refusal is of no single operation; then "add", "replace" or
    // "remove" and its "sel" as written, as far as they were read.
    std::size_t operation = 0;
    std::string kind, selector;
    // Of a text that is not JSON, "line 3, column 14"; of a document that
    // does not convert, a JSON Pointer; else empty.
    std::string where;
    std::string why;

    // What was chosen or seen and not refused. `path`: a JSON Pointer into
    // the patch, or empty.
    std::vector<Note> notes;
};

// "operation 3 of 7 (replace, sel "/MPD/@x"): ..." for an operation;
// "the patch: ...", "the JSON MPD: ..." or "the patched JSON MPD: ..." else.
std::string error_text(const Patched& p);

// The JSON MPD `mpd_json` with the JSON MPD patch `patch_json` applied.
Patched apply_patch(std::string_view mpd_json, std::string_view patch_json, JsonLayout layout = JsonLayout::Indented);

} // namespace dashjson
