#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// The native transfer backend supplies these operations. No platform types
// cross the boundary of the rich-text editor or the RTF parser.
namespace algrich::win32 {
uint32_t clipboard_sequence();
std::string decode_codepage(std::string_view bytes, int codepage);
std::string encode_codepage(std::string_view utf8, int codepage);
}  // namespace algrich::win32
