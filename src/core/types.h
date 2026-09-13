// ============================================================================
//  内核基础几何与颜色类型（不依赖任何平台头）
// ============================================================================
#pragma once

#include <cstdint>

namespace alg {

struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;
};

constexpr Color rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) noexcept { return Color{r, g, b, a}; }

/// 按比例调亮/调暗（用于 hover / pressed 视觉状态），alpha 保持
inline Color scale_rgb(Color c, float factor) noexcept {
    auto clamp8 = [](float v) -> uint8_t {
        if (v <= 0.0f) return 0;
        if (v >= 255.0f) return 255;
        return static_cast<uint8_t>(v + 0.5f);
    };
    return Color{clamp8(c.r * factor), clamp8(c.g * factor), clamp8(c.b * factor), c.a};
}

struct SizeF { float w = 0.0f, h = 0.0f; };

/// 文本对齐方式属于 core 概念（控件属性），所以放在这里而不是后端头里 ——
/// 否则 core 的 widget.h 就不得不 include backend.h，分层立刻破掉
enum class HAlign { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

struct RectF {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
};

constexpr bool contains(const RectF& r, float px, float py) noexcept {
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}

constexpr RectF inset(const RectF& r, float d) noexcept {
    return RectF{r.x + d, r.y + d, r.w - 2.0f * d, r.h - 2.0f * d};
}

} // namespace alg
