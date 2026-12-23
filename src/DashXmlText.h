#pragma once

// What XML 1.0 can hold, as the JSON MPD's code checks it wherever it writes
// XML or reads it (DECISIONS.md D-141). Defined in src/DashJson.cpp.

#include <string_view>

namespace dashjson::detail {

// An XML name without a colon, as far as ASCII goes: a letter or '_', then
// letters, digits, '_', '-' and '.'; a byte of a UTF-8 sequence passes.
bool xml_name(std::string_view s);

// Can XML 1.0 hold every character of `s` (valid UTF-8)? Not the control
// characters but tab, LF and CR, nor U+FFFE and U+FFFF.
bool xml_chars(std::string_view s);

} // namespace dashjson::detail
