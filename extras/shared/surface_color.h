#pragma once

#include <algui/algui.h>

namespace algui::extras {

// BT.601 的 RGB 加权亮度，取整到 0..255。
constexpr int color_luma(alg_color c) noexcept {
    return (299 * c.r + 587 * c.g + 114 * c.b) / 1000;
}

constexpr bool is_dark_surface(alg_color background) noexcept {
    return color_luma(background) < 128;
}

// These are fallback colors. Resolve an explicit state or control style at the call site.
// Applications following the OS theme update their surface styles on notification.
struct SemanticColors {
    alg_color surface, text, secondary, border, accent, selected, hover, pressed, disabled, success;
};

constexpr SemanticColors palette(alg_color surface) {
    const int luma = color_luma(surface);
    if (luma < 128) {
        const alg_color muted = luma >= 80 ? alg_color{218,222,231,255} : alg_color{146,153,169,255};
        return {surface, {244,247,252,255}, luma >= 80 ? muted : alg_color{177,184,198,255}, {76,80,91,255},
                {160,150,255,255}, {66,62,113,255}, {57,61,71,255}, {74,79,92,255},
                muted, {74,222,128,255}};
    }
    const alg_color muted = luma < 205 ? alg_color{52,58,68,255} : alg_color{106,113,128,255};
    return {surface, {23,26,33,255}, luma < 205 ? muted : alg_color{110,118,133,255}, {206,213,222,255},
            {79,70,229,255}, {238,238,252,255}, {242,243,247,255}, {226,230,238,255},
            muted, {22,163,74,255}};
}

// A fully transparent child borrows the nearest painted parent for contrast only.
// Its own alpha remains unchanged when painting.
inline SemanticColors semantic_colors(alg_widget self, alg_color bg) {
    for (auto parent = self; !bg.a && parent;) {
        parent = alg_widget_parent(parent);
        if (parent) bg = alg_widget_style_color(parent, ALG_STYLE_BACKGROUND, {}, ALG_STATE_NORMAL);
    }
    return palette(bg.a ? bg : alg_color{255,255,255,255});
}

}  // namespace algui::extras
