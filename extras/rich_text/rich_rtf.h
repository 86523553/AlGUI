#pragma once

#include "rich_text_engine.h"

namespace algrich {

inline constexpr size_t kRtfLimit = 16 * 1024 * 1024;
inline constexpr size_t kRichImageLimit = 6 * 1024 * 1024;

bool read_rtf(std::string_view rtf, RichDoc& out, size_t text_limit);
std::string write_rtf(const RichDoc& doc);

}  // namespace algrich
