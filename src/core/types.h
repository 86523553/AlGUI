
//  内核基础几何与颜色类型（不依赖任何平台头）

#pragma once

#include <cstdint>

namespace alg {

#ifdef ALGUI_DEFAULT_FONT_FAMILY
inline constexpr char default_font_family[] = ALGUI_DEFAULT_FONT_FAMILY;
#else
inline constexpr char default_font_family[] = "Microsoft YaHei UI";
#endif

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

/// 一个点（自绘形状用：多边形/勾号/箭头）。与公共 ABI 的 alg_point 逐字段对应。
struct PointF { float x = 0.0f, y = 0.0f; };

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

/// 鼠标光标（平台后端映射到各自的原生光标）。
/// 值必须与公共 ABI 的 alg_cursor 一一对应（ABI 层只做 static_cast，不查表）。
enum class Cursor {
    Arrow = 0, Hand, Text, SizeNS, SizeWE, SizeAll, RightArrow, SizeNWSE, SizeNESW, Cross, Count
};

constexpr bool valid_cursor(int id) noexcept {
    return id >= 0 && id < static_cast<int>(Cursor::Count);
}

constexpr Cursor cursor_or_arrow(int id) noexcept {
    return valid_cursor(id) ? static_cast<Cursor>(id) : Cursor::Arrow;
}

/// 归一化按键：平台后端把 VK_* / XK_* 映射到这一组，core 只认这些。
/// 注意：枚举值刻意不叫 None —— X11 的 X.h 里有 `#define None 0L`，
/// 叫 None 会在 Linux 侧被宏替换成语法错误（跨平台实测踩到）。
/// 值必须与公共 ABI 的 alg_key 一一对应（ABI 层只做 static_cast，不查表）。
enum class Key {
    Unknown = 0, Tab, Space, Enter, Escape, Left, Right, Up, Down,
    Backspace, Delete, Home, End, PageUp, PageDown,
    // 独立的修饰键事件供热键控件使用。以下三项与公共 ABI 的 15、16、17 对应。
    Shift, Control, Menu
};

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

constexpr bool empty(const RectF& r) noexcept { return r.w <= 0.0f || r.h <= 0.0f; }

/// 两个矩形是否相交（脏矩形剔除用）
constexpr bool intersects(const RectF& a, const RectF& b) noexcept {
    return !(a.x >= b.x + b.w || b.x >= a.x + a.w || a.y >= b.y + b.h || b.y >= a.y + a.h);
}

constexpr RectF unite(const RectF& a, const RectF& b) noexcept {
    if (empty(a)) return b;
    if (empty(b)) return a;
    const float x0 = a.x < b.x ? a.x : b.x;
    const float y0 = a.y < b.y ? a.y : b.y;
    const float x1 = (a.x + a.w) > (b.x + b.w) ? (a.x + a.w) : (b.x + b.w);
    const float y1 = (a.y + a.h) > (b.y + b.h) ? (a.y + a.h) : (b.y + b.h);
    return RectF{x0, y0, x1 - x0, y1 - y0};
}

/// 对齐到整数像素并向外扩 1px：脏区重绘时避免边缘出现缝隙
inline RectF align_out(const RectF& r) noexcept {
    const float x0 = static_cast<float>(static_cast<int>(r.x)) - 1.0f;
    const float y0 = static_cast<float>(static_cast<int>(r.y)) - 1.0f;
    const float x1 = static_cast<float>(static_cast<int>(r.x + r.w + 0.999f)) + 1.0f;
    const float y1 = static_cast<float>(static_cast<int>(r.y + r.h + 0.999f)) + 1.0f;
    return RectF{x0, y0, x1 - x0, y1 - y0};
}

constexpr RectF clip_to(const RectF& r, const RectF& bounds) noexcept {
    const float x0 = r.x > bounds.x ? r.x : bounds.x;
    const float y0 = r.y > bounds.y ? r.y : bounds.y;
    const float x1 = (r.x + r.w) < (bounds.x + bounds.w) ? (r.x + r.w) : (bounds.x + bounds.w);
    const float y1 = (r.y + r.h) < (bounds.y + bounds.h) ? (r.y + r.h) : (bounds.y + bounds.h);
    if (x1 <= x0 || y1 <= y0) return RectF{x0, y0, 0.0f, 0.0f};
    return RectF{x0, y0, x1 - x0, y1 - y0};
}

} // namespace alg
