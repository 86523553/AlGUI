// ============================================================================
//  文本策略：内核只存 UTF-8；UTF-16 只在 Win32/DWrite 边界产生，并缓存。
//
//  为什么 hand-written 解码器而不是 MultiByteToWideChar：
//    * core 层不允许依赖 windows.h（否则跨平台的边界就破了）
//    * 需要可控的容错语义：非法序列替换成 U+FFFD 而不是丢字/截断
//    * 代理对（emoji 等非 BMP）在这里就正确拼好，上层永远拿到合法 UTF-16
// ============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace alg {

/// UTF-8 → UTF-16。严格校验（拒绝过长编码 / 代理区 / >U+10FFFF），
/// 非法字节序列替换为 U+FFFD，绝不截断后续内容。
std::u16string utf8_to_utf16(std::string_view utf8);

/// 文本存储：UTF-8 是唯一事实来源，UTF-16 按需转换并缓存（带 revision）。
/// 渲染层用 revision 做 layout 缓存键，避免每帧重复转换与重复排版。
class TextStore {
public:
    TextStore() = default;
    explicit TextStore(std::string_view utf8) { assign(utf8); }

    void assign(std::string_view utf8) {
        if (utf8_ == utf8) return;              // 同内容不递增 revision，缓存不失效
        utf8_.assign(utf8.data(), utf8.size());
        ++revision_;
        utf16_dirty_ = true;
    }

    const std::string& utf8() const noexcept { return utf8_; }
    bool empty() const noexcept { return utf8_.empty(); }
    uint64_t revision() const noexcept { return revision_; }

    /// 边界转换入口（DWrite / Win32 用）：首次调用转换，之后直接返回缓存
    const char16_t* utf16() const {
        if (utf16_dirty_) {
            utf16_ = utf8_to_utf16(utf8_);
            utf16_dirty_ = false;
        }
        return utf16_.c_str();
    }
    size_t utf16_len() const { utf16(); return utf16_.size(); }

private:
    std::string          utf8_{};
    mutable std::u16string utf16_{};
    mutable bool         utf16_dirty_ = false;
    uint64_t             revision_ = 0;
};

/// 文本样式（字体名沿用 UTF-8，转换发生在后端）
struct TextStyle {
    std::string font_family_utf8{"Microsoft YaHei UI"};
    float       size   = 14.0f;
    int         weight = 400;    // 400 normal / 600 semibold / 700 bold
    bool        italic = false;
    bool        wrap   = false;
    /// 单行且超出可用宽度时裁成"…"（DWrite 的 trimming / Pango 的 ellipsize）。
    /// 观感上很重要：不裁的话长文案会硬切一个半个字，看起来像画错了。
    bool        ellipsis = false;
};

} // namespace alg
