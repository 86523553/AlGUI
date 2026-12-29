#include "core/text.h"

namespace alg {

std::u16string utf8_to_utf16(std::string_view s) {
    constexpr char16_t kReplacement = 0xFFFD;
    std::u16string out;
    out.reserve(s.size());

    auto push_cp = [&out](uint32_t cp) {
        if (cp <= 0xFFFF) {
            out.push_back(static_cast<char16_t>(cp));
        } else {
            cp -= 0x10000u;                                   // 非 BMP：拆成代理对
            out.push_back(static_cast<char16_t>(0xD800u + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00u + (cp & 0x3FFu)));
        }
    };

    const size_t n = s.size();
    size_t i = 0;
    while (i < n) {
        const uint8_t b0 = static_cast<uint8_t>(s[i]);

        if (b0 < 0x80) { out.push_back(static_cast<char16_t>(b0)); ++i; continue; }

        size_t   len = 0;
        uint32_t cp = 0;
        uint32_t min_cp = 0;                                  // 用于拒绝过长编码
        if ((b0 & 0xE0u) == 0xC0u)      { len = 2; cp = b0 & 0x1Fu; min_cp = 0x80u; }
        else if ((b0 & 0xF0u) == 0xE0u) { len = 3; cp = b0 & 0x0Fu; min_cp = 0x800u; }
        else if ((b0 & 0xF8u) == 0xF0u) { len = 4; cp = b0 & 0x07u; min_cp = 0x10000u; }
        else { push_cp(kReplacement); ++i; continue; }        // 0x80..0xBF 或 0xF8..0xFF

        if (i + len > n) { push_cp(kReplacement); break; }     // 尾部被截断

        bool ok = true;
        for (size_t k = 1; k < len; ++k) {
            const uint8_t bk = static_cast<uint8_t>(s[i + k]);
            if ((bk & 0xC0u) != 0x80u) { ok = false; break; }  // 续字节格式错
            cp = (cp << 6) | (bk & 0x3Fu);
        }
        if (!ok || cp < min_cp || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
            push_cp(kReplacement);
            ++i;                                              // 只跳 1 字节，保证后续内容不丢
            continue;
        }
        push_cp(cp);
        i += len;
    }
    return out;
}


std::vector<int32_t> utf16_starts_to_utf8_offsets(std::string_view s, const std::vector<size_t>& u16_starts) {
    std::vector<int32_t> out;
    out.reserve(u16_starts.size());
    size_t ti = 0;
    size_t i = 0;
    size_t u16 = 0;
    auto flush = [&](size_t byte_off) {
        while (ti < u16_starts.size() && u16_starts[ti] <= u16) {
            out.push_back(static_cast<int32_t>(byte_off));
            ++ti;
        }
    };
    while (i < s.size() && ti < u16_starts.size()) {
        flush(i);
        if (ti >= u16_starts.size()) break;
        const uint8_t b0 = static_cast<uint8_t>(s[i]);
        size_t len = 1;
        uint32_t cp = b0;
        if (b0 >= 0x80u) {
            if ((b0 & 0xE0u) == 0xC0u)      { len = 2; cp = b0 & 0x1Fu; }
            else if ((b0 & 0xF0u) == 0xE0u) { len = 3; cp = b0 & 0x0Fu; }
            else if ((b0 & 0xF8u) == 0xF0u) { len = 4; cp = b0 & 0x07u; }
            else { len = 1; cp = 0xFFFD; }
            bool ok = (i + len <= s.size());
            if (ok) {
                for (size_t k = 1; k < len; ++k) {
                    const uint8_t bk = static_cast<uint8_t>(s[i + k]);
                    if ((bk & 0xC0u) != 0x80u) { ok = false; break; }
                    cp = (cp << 6) | (bk & 0x3Fu);
                }
            }
            if (!ok || cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) { len = 1; cp = 0xFFFD; }
        }
        u16 += (cp > 0xFFFFu) ? 2u : 1u;
        i += len;
    }
    while (ti < u16_starts.size()) {
        out.push_back(static_cast<int32_t>(s.size()));
        ++ti;
    }
    return out;
}

} // namespace alg
