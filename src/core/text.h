// 内核存储 UTF-8，只在 Win32 和 DirectWrite 边界转换并缓存 UTF-16。
// 解码逻辑不依赖平台 API，确保各后端对非法字节的处理一致。
#pragma once

#include "core/types.h"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace alg {

/// UTF-8 → UTF-16。严格校验（拒绝过长编码 / 代理区 / >U+10FFFF），
/// 非法字节序列替换为 U+FFFD，绝不截断后续内容。
std::u16string utf8_to_utf16(std::string_view utf8);
/// 把 UTF-16 码元下标（如 DirectWrite/SkParagraph 行首位置）换算成 UTF-8 字节偏移；下标单调不减。
std::vector<int32_t> utf16_starts_to_utf8_offsets(std::string_view utf8, const std::vector<size_t>& u16_starts);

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
    std::string font_family_utf8{default_font_family};
    float       size   = 14.0f;
    int         weight = 400;    // 400 normal / 600 semibold / 700 bold
    bool        italic = false;
    bool        wrap   = false;
    /// 单行且超出可用宽度时裁成"…"（DWrite 的 trimming / Pango 的 ellipsize）。
    /// 观感上很重要：不裁的话长文案会硬切一个半个字，看起来像画错了。
    bool        ellipsis = false;
};

// 字体族类型标志与 Win32 nFontType 对齐，可同时包含多个类型。
constexpr uint32_t kFontTypeRaster     = 0x0001u;   ///< RASTER_FONTTYPE（位图，不可缩放）
constexpr uint32_t kFontTypeDevice     = 0x0002u;   ///< DEVICE_FONTTYPE
constexpr uint32_t kFontTypeTrueType   = 0x0004u;   ///< TRUETYPE_FONTTYPE
constexpr uint32_t kFontTypePsOpenType = 0x10000u;  ///< PS_OPENTYPE_FONTTYPE
constexpr uint32_t kFontTypeTtOpenType = 0x20000u;  ///< TT_OPENTYPE_FONTTYPE
constexpr uint32_t kFontTypeType1      = 0x40000u;  ///< TYPE1_FONTTYPE

constexpr uint32_t kFontFaceRegular    = 0x1u;      ///< 族里有常规字形
constexpr uint32_t kFontFaceBold       = 0x2u;      ///< 族里有粗体字形（真实存在，不是合成）
constexpr uint32_t kFontFaceItalic     = 0x4u;
constexpr uint32_t kFontFaceBoldItalic = 0x8u;

struct FontFamilyInfo {
    std::string name_utf8;
    uint32_t    type  = 0;   ///< kFontType* 组合标志
    uint32_t    faces = 0;   ///< kFontFace*：这个族真实提供了哪些字形
};

} // namespace alg
