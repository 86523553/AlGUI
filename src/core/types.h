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

/// 控件视觉状态。顺序与公共 ABI 的 alg_widget_state 一一对应，
/// 直接当调色板数组下标用。
enum class WidgetState {
    Normal = 0,
    Hover = 1,
    Pressed = 2,
    Checked = 3,
    Disabled = 4,
    Focused = 5,
    Count = 6
};

/// 鼠标光标（平台后端映射到各自的原生光标）
enum class Cursor { Arrow = 0, Hand = 1, Text = 2 };

/// 归一化按键：平台后端把 VK_* / XK_* 映射到这一组，core 只认这些。
/// 注意：枚举值刻意不叫 None —— X11 的 X.h 里有 `#define None 0L`，
/// 叫 None 会在 Linux 侧被宏替换成语法错误（跨平台实测踩到）。
enum class Key { Unknown = 0, Tab, Space, Enter, Escape, Left, Right, Up, Down };

constexpr int state_index(WidgetState s) noexcept { return static_cast<int>(s); }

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
