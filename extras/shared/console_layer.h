#pragma once

#include <algui/algui.h>

#include "extras_util.h"
#include "viewport.h"

namespace {

// 供滚动条读取的控制台视口。
bool console_viewport(alg_widget widget, algui::extras::Viewport* out_vp, const alg_rect* body,
                      bool* needs_v, bool* needs_h) {
    if (widget == 0 || out_vp == 0 || body == 0) return false;
    const int32_t count = algui_console_line_count(widget);
    if (count < 0) return false;              // 不是控制台 ⇒ 靠魔数静默拒绝
    alg_rect r{};
    const bool has_row = algui_console_line_rect(widget, 0, &r) == 1;
    const float row_h = has_row && r.h > 0.0f ? r.h : 1.0f;
    const int32_t visible = algui_console_visible_count(widget);
    const int32_t first = algui_console_visible_first(widget);
    const float scroll = algui_console_scroll(widget);
    // 行高恒定时（没折行的常见情形）由"可见条数"反推内容总高与视口高：
    // 视口高 = visible * row_h；内容高 = (first + visible) * row_h
    // 折行时这两个值只是下界（可见段里的行更高 ⇒ 真实值更大），
    // 于是 needs_v 可能报 0（那时条本来也不该画出来，因为内容确实没超出可见段）。
    const float view_h = static_cast<float>(visible) * row_h;
    const float content_h = static_cast<float>(first + visible) * row_h;
    vp_style(widget, *out_vp);
    out_vp->x = 0.0f;
    out_vp->y = scroll;
    out_vp->set_view(body->w, view_h);
    out_vp->set_content(body->w, content_h);
    if (needs_v != nullptr) *needs_v = out_vp->needs_v();
    if (needs_h != nullptr) *needs_h = out_vp->needs_h();
    return true;
}

} // namespace
