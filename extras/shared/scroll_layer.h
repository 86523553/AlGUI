#pragma once

#include <algui/algui.h>

#include "extras_util.h"
#include "scroll_motion.h"

#include <cstdint>

namespace {

struct ScrollViewState {
    uint32_t magic = 0;
    algui::extras::Viewport vp;    // 与 list_view 共用滚动视口。
    algui::extras::ScrollMotion motion;
    float    applied = 0.0f;       ///< 已经作用到孩子身上的偏移
    float    applied_x = 0.0f;     ///< 上一次结算时滚动区自己的位置 —— 容器挪了，孩子也要跟着挪
    float    applied_y = 0.0f;
    int32_t  count = 0;            ///< 上一次结算时的孩子个数（用来认出这一轮新加的孩子）
};

constexpr uint32_t kScrollMagic = 0x53435256u;   // 'SCRV'
constexpr alg_color kScrollBar = {140, 148, 164, 190};

// 子控件只平移目标偏移和已应用偏移的差值。
// 容器移动时只修正原有子控件，新子控件已按当前位置布局。
void scroll_view_settle(alg_widget widget, ScrollViewState* state) {
    const alg_rect body = alg_widget_get_bounds(widget);
    const int32_t count = alg_widget_child_count(widget);
    const int32_t old_count = state->count;

    // 内容高度：孩子的最大下边界（相对滚动区）。也可以用 content-height 属性覆盖 ——
    // 内容还没建全、或者故意留白时用得上。
    float content = style_num(widget, ALGUI_STYLE_CONTENT_HEIGHT, 0.0f);
    if (content <= 0.0f) {
        float bottom = 0.0f;
        for (int32_t i = 0; i < count; ++i) {
            alg_widget child = alg_widget_child_at(widget, i);
            if (child == 0 || (state->vp.bar(true) && algui::extras::is_hosted_scrollbar(child))) continue;
            const alg_rect r = alg_widget_get_bounds(child);
            const float child_bottom = (r.y - body.y) + state->applied + r.h;
            if (child_bottom > bottom) bottom = child_bottom;
        }
        content = bottom;
    }
    state->vp.set_view(body.w, body.h);
    state->vp.set_content(body.w, content);

    const float clamped = clamp_float(state->vp.y, 0.0f, state->vp.max_y());
    const float move_x = body.x - state->applied_x;
    const float move_y = body.y - state->applied_y;
    const float scroll = clamped - state->applied;
    if (move_x != 0.0f || move_y != 0.0f || scroll != 0.0f) {
        for (int32_t i = 0; i < count; ++i) {
            alg_widget child = alg_widget_child_at(widget, i);
            if (child == 0 || (state->vp.bar(true) && algui::extras::is_hosted_scrollbar(child))) continue;
            const bool fresh = i >= old_count;       // 这一轮才加进来的孩子
            alg_rect r = alg_widget_get_bounds(child);
            if (!fresh) {
                r.x += move_x;
                r.y += move_y;
            }
            r.y -= scroll;
            alg_widget_set_bounds(child, &r);
        }
    }
    state->applied = clamped;
    state->applied_x = body.x;
    state->applied_y = body.y;
    state->count = count;
    state->vp.y = clamped;
}

} // namespace
