#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct CodepointRange { uint32_t first, last; };

constexpr CodepointRange kExtendRanges[] = {
    {0x0300, 0x036F}, {0x0483, 0x0489}, {0x0591, 0x05BD}, {0x05BF, 0x05BF},
    {0x05C1, 0x05C2}, {0x05C4, 0x05C5}, {0x05C7, 0x05C7}, {0x0610, 0x061A},
    {0x064B, 0x065F}, {0x0670, 0x0670}, {0x06D6, 0x06DC}, {0x06DF, 0x06E4},
    {0x06E7, 0x06E8}, {0x06EA, 0x06ED}, {0x0711, 0x0711}, {0x0730, 0x074A},
    {0x07A6, 0x07B0}, {0x07EB, 0x07F3}, {0x0816, 0x0819}, {0x081B, 0x0823},
    {0x0825, 0x0827}, {0x0829, 0x082D}, {0x0900, 0x0903}, {0x093A, 0x093C},
    {0x0941, 0x0948}, {0x094D, 0x094D}, {0x0951, 0x0957}, {0x0962, 0x0963},
    {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E}, {0x0EB1, 0x0EB1},
    {0x0EB4, 0x0EBC}, {0x0EC8, 0x0ECD}, {0x1AB0, 0x1AFF}, {0x1DC0, 0x1DFF},
    {0x20D0, 0x20F0}, {0x20E3, 0x20E3}, {0xFE00, 0xFE0F}, {0xFE20, 0xFE2F},
    {0x1F3FB, 0x1F3FF}, {0xE0020, 0xE007F}, {0xE0100, 0xE01EF},
};

bool is_extend_codepoint(uint32_t cp) {
    if (cp < kExtendRanges[0].first) return false;
    for (const CodepointRange& r : kExtendRanges) {
        if (cp >= r.first && cp <= r.last) return true;
    }
    return false;
}

/// 区域指示符（U+1F1E6..U+1F1FF）：两个连在一起才是一面旗 🇨🇳 —— 算一个簇
bool is_regional_indicator(uint32_t cp) { return cp >= 0x1F1E6u && cp <= 0x1F1FFu; }

/// 返回下一码点边界，非法首字节跳过一个字节。
size_t next_codepoint(std::string_view s, size_t i) {
    if (i >= s.size()) return s.size();
    const unsigned char lead = static_cast<unsigned char>(s[i]);
    size_t n = 1;
    if ((lead & 0xE0u) == 0xC0u) n = 2;
    else if ((lead & 0xF0u) == 0xE0u) n = 3;
    else if ((lead & 0xF8u) == 0xF0u) n = 4;
    const size_t j = i + n;
    return j > s.size() ? s.size() : j;
}

uint32_t decode_codepoint(std::string_view s, size_t i) {
    const unsigned char b0 = static_cast<unsigned char>(s[i]);
    const size_t n = next_codepoint(s, i) - i;
    if (n == 1) return b0;
    static const uint32_t kLeadMask[5] = {0u, 0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
    uint32_t cp = b0 & kLeadMask[n];
    for (size_t k = 1; k < n; ++k) {
        const unsigned char b = static_cast<unsigned char>(s[i + k]);
        if ((b & 0xC0u) != 0x80u) return 0xFFFDu;      // 非法序列：当替换符，不猜
        cp = (cp << 6) | (b & 0x3Fu);
    }
    return cp;
}

/// 从 pos 前进一个字符簇
size_t cluster_next(std::string_view s, size_t pos) {
    if (pos >= s.size()) return s.size();
    // Two adjacent ASCII bytes cannot start a combining, ZWJ or regional-indicator pair.
    // If the following byte is non-ASCII, the base may still have combining marks.
    if (pos + 1 < s.size() && static_cast<unsigned char>(s[pos]) < 0x80 &&
        static_cast<unsigned char>(s[pos + 1]) < 0x80) return pos + 1;
    size_t i = next_codepoint(s, pos);
    const uint32_t base = decode_codepoint(s, pos);

    if (is_regional_indicator(base)) {              // 旗帜：两个 RI 一起走
        if (i < s.size()) {
            const size_t j = next_codepoint(s, i);
            if (is_regional_indicator(decode_codepoint(s, i))) return j;
        }
        return i;
    }
    for (;;) {
        if (i >= s.size()) break;
        const uint32_t cp = decode_codepoint(s, i);
        if (is_extend_codepoint(cp)) { i = next_codepoint(s, i); continue; }
        if (cp == 0x200Du) {                        // ZWJ：把下一个基字符一起吞进来
            i = next_codepoint(s, i);
            if (i >= s.size()) break;
            i = next_codepoint(s, i);
            continue;                               // 后面还可能再跟附加记号/ZMJ
        }
        break;
    }
    return i;
}

size_t prev_codepoint(std::string_view s, size_t i) {
    if (i == 0) return 0;
    size_t j = i - 1;
    while (j > 0 && (static_cast<unsigned char>(s[j]) & 0xC0u) == 0x80u) --j;
    return j;
}

/// 从 pos 后退一个字符簇。
/// 退格时肤色修饰符和对应表情必须一起删除。
inline size_t cluster_prev(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    size_t i = prev_codepoint(s, pos);
    for (;;) {
        const uint32_t cur = decode_codepoint(s, i);
        if (cur == 0x200Du || is_extend_codepoint(cur)) {
            // ZWJ 与附加字符都属于前面那个基字符 → 继续往前
            if (i == 0) break;
            i = prev_codepoint(s, i);
            continue;
        }
        if (i == 0) break;
        const size_t before = prev_codepoint(s, i);
        const uint32_t prev = decode_codepoint(s, before);
        if (prev == 0x200Du) {                  // 前面是 ZWJ：它把 cur 连到了更前面
            i = before;
            continue;
        }
        if (is_regional_indicator(cur) && is_regional_indicator(prev)) {
            // 区域指示符从连续序列的左端配对，奇数个时最后一个单独成簇。
            bool pair = false;
            size_t scan = i;
            while (scan > 0) {
                scan = prev_codepoint(s, scan);
                if (!is_regional_indicator(decode_codepoint(s, scan))) break;
                pair = !pair;
            }
            if (pair) i = before;
        }
        break;
    }
    return i;
}

// 回退到不大于给定字节位置的最近字符簇边界，供截断和光标定位使用。
size_t clamp_caret(std::string_view s, size_t pos) {
    if (pos >= s.size()) return s.size();
    size_t last = 0;        // 最后一个 ≤ pos 的簇边界
    size_t i = 0;
    while (i < s.size()) {
        const size_t next = cluster_next(s, i);
        if (next > pos) {
            return last;
        }
        last = next;
        if (next == pos) return last;
        i = next;
    }
    return last;
}

/// 这里要的是手感可预期：连续字母、数字和中文字符属于词，标点与空白是分隔符。
bool cluster_is_word(std::string_view s, size_t pos) {
    if (pos >= s.size()) return false;
    const uint32_t cp = decode_codepoint(s, pos);
    if (cp >= 0x80u) {
        // 排除常见中文全角标点、引号、括号及数学运算符（＝＞＜＋－×÷≠≥≤“”（）【】，。！？；：、），
        // 避免双击易语言中文标识符或字符串内容时把运算符与标点整段连选进来。
        if (cp == 0x00A0u || cp == 0x00B7u || cp == 0x00D7u || cp == 0x00F7u) return false;
        if (cp >= 0x2000u && cp <= 0x206Fu) return false; // 广义标点：“”‘’—…
        if (cp >= 0x2190u && cp <= 0x27FFu) return false; // 数学/箭头符号：≠≤≥≈
        if (cp >= 0x3000u && cp <= 0x303Fu) return false; // CJK 标点：　、。《》【】「」
        if (cp >= 0xFE10u && cp <= 0xFE6Fu) return false; // 兼容/小写标点
        if ((cp >= 0xFF01u && cp <= 0xFF0Fu) ||           // ！＂＃＄％＆＇（）＊＋，－．／
            (cp >= 0xFF1Au && cp <= 0xFF20u) ||           // ：；＜＝＞？＠
            (cp >= 0xFF3Bu && cp <= 0xFF3Eu) ||           // ［＼］＾
            cp == 0xFF40u ||                              // ｀
            (cp >= 0xFF5Bu && cp <= 0xFF65u)) {           // ｛｜｝～
            return false;
        }
        return true;                                      // 汉字 / 假名 / 谚文 / 扩展字母等
    }
    return (cp >= '0' && cp <= '9') || (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') ||
           cp == '_';
}

// 向左跳过分隔字符，再移动到前一个词的开头。
inline size_t word_prev_start(std::string_view s, size_t pos) {
    if (pos == 0) return 0;
    // 从 pos 所在簇的左边界往回看一个簇；pos 恰好落在簇尾（= 下一簇的左边界）时，
    // clamp 会给到下一个簇的左边界，所以那种情况下要直接看该位置左边的簇。
    size_t i = clamp_caret(s, pos);
    if (i == pos && i > 0) i = cluster_prev(s, i);
    // ① 跳过非词字符（空格 / 标点）
    while (i > 0 && !cluster_is_word(s, i)) i = cluster_prev(s, i);
    if (!cluster_is_word(s, i)) return 0;            // 全是分隔符：停在开头
    // 逐簇回退到词首。
    // 偏移 0 也要看是不是词字符；例如 " abc" 的词首在 1。
    while (i > 0) {
        const size_t before = cluster_prev(s, i);
        if (!cluster_is_word(s, before)) break;
        i = before;
    }
    return i;
}

// 向右越过当前词和分隔字符，停在下一个词的开头。
inline size_t word_next_start(std::string_view s, size_t pos) {
    if (pos >= s.size()) return s.size();
    // 游标始终停在簇的左边界上（与 word_prev_start 对称）
    size_t i = clamp_caret(s, pos);
    if (i < pos) {
        const size_t next = cluster_next(s, i);
        i = next <= s.size() ? next : s.size();
    }
    // ① 走完当前词：只要"下一个簇"还是词就继续
    while (i < s.size() && cluster_is_word(s, i)) {
        const size_t next = cluster_next(s, i);
        if (next >= s.size() || !cluster_is_word(s, next)) break;
        i = next;
    }
    if (i < s.size() && cluster_is_word(s, i)) i = cluster_next(s, i);   // 挪到词尾之后
    // ② 跳过空格 / 标点
    while (i < s.size() && !cluster_is_word(s, i)) i = cluster_next(s, i);
    return i;
}

/// 双击选词：返回要选中的 [lo, hi) 字节区间。
/// 双击词内字符选中整个词，空格和标点只选中对应字符簇。
inline void word_range_at(std::string_view s, size_t pos, size_t& lo, size_t& hi) {
    const size_t at = clamp_caret(s, pos);
    if (at >= s.size()) {
        lo = hi = s.size();
        return;
    }
    lo = at;
    hi = cluster_next(s, at);
    if (!cluster_is_word(s, at)) return;
    while (lo > 0) {
        const size_t before = cluster_prev(s, lo);
        if (!cluster_is_word(s, before)) break;
        lo = before;
    }
    while (hi < s.size() && cluster_is_word(s, hi)) hi = cluster_next(s, hi);
}

} // namespace
