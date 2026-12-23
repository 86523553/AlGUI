#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/utf8.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

// 分段控件（segmented）：一排选项 + 一个滑动的"药丸"
struct SegmentedState {
    uint32_t magic;
    std::vector<std::string> items;
    int32_t  selected;
    int32_t  hover;
    int32_t  changes;
    algui_segmented_change_fn on_change;
    void*    change_user;
    // 药丸滑动：from → to 之间按缓动插值。
    // 为什么按"像素"而不是"第几段"插值：段宽将来可能不等（内容自适应），像素插值两种情况都对。
    float    pill_x, pill_w;      ///< 当前渲染位置（PAINT 写，select 读作动画起点）
    float    from_x, from_w;      ///< 动画起点
    float    to_x, to_w;          ///< 动画终点
    float    anim;                ///< 0..1
    int32_t  animating;           ///< 非 0 = 还要帧
    float    anim_ms;             ///< 动画时长，非正值表示禁用
};

constexpr uint32_t kSegmentedMagic = 0x53454721u;   // 'SEG!'

/// 每一项的矩形（等分宽度）
alg_rect segment_rect_of(alg_widget self, const SegmentedState& state, const alg_rect& body,
                         int32_t index) {
    const float pad = style_num(self, ALGUI_STYLE_SEGMENT_PAD, 3.0f);
    const float gap = style_num(self, ALGUI_STYLE_GAP, 2.0f);
    const int32_t n = static_cast<int32_t>(state.items.size());
    if (n <= 0) return alg_rect{body.x, body.y, 0.0f, 0.0f};
    const float inner_w = body.w - pad * 2.0f - gap * static_cast<float>(n - 1);
    const float each = inner_w / static_cast<float>(n);
    return alg_rect{body.x + pad + static_cast<float>(index) * (each + gap), body.y + pad, each,
                    body.h - pad * 2.0f};
}

/// 指针局部坐标 → 第几段（不在任何一段上返回 -1）。
/// 段矩形采用窗口坐标，命中前需减去控件原点。
int32_t segmented_index_at(alg_widget self, const SegmentedState& state, const alg_rect& body,
                           float x, float y) {
    if (y < 0.0f || y > body.h) return -1;
    const alg_rect local{0.0f, 0.0f, body.w, body.h};
    for (int32_t i = 0; i < static_cast<int32_t>(state.items.size()); ++i) {
        const alg_rect r = segment_rect_of(self, state, local, i);
        if (x >= r.x && x <= r.x + r.w) return i;
    }
    return -1;
}

/// 药丸在第 index 段时的目标几何（窗口坐标）
void segmented_pill_target(alg_widget self, const SegmentedState& state, const alg_rect& body,
                           int32_t index, float& x, float& w) {
    const alg_rect r = segment_rect_of(self, state, body, index);
    x = r.x;
    w = r.w;
}

/// 切换选中项。fire_callback = 用户点选/键盘（发回调）；程序化设置传 false。
/// 药丸从"当前渲染位置"滑到目标段；anim_ms<=0 则直接到位。
void segmented_select(alg_widget self, SegmentedState& state, int32_t index,
                      bool fire_callback = true) {
    if (index < 0 || index >= static_cast<int32_t>(state.items.size())) return;
    if (state.selected == index) return;
    const alg_rect body = alg_widget_get_bounds(self);
    // 从上一帧的位置开始，首帧按原索引计算。
    if (state.pill_w <= 0.0f) segmented_pill_target(self, state, body, state.selected, state.pill_x, state.pill_w);
    state.from_x = state.pill_x;
    state.from_w = state.pill_w;
    segmented_pill_target(self, state, body, index, state.to_x, state.to_w);

    state.selected = index;
    ++state.changes;
    if (state.anim_ms > 0.0f) {
        state.anim = 0.0f;
        state.animating = 1;
        alg_widget_request_frame(self, 8.0f);     // 帧时钟只在动画期间要
    } else {
        state.anim = 1.0f;
        state.animating = 0;
        state.pill_x = state.to_x;
        state.pill_w = state.to_w;
    }
    alg_widget_invalidate(self);
    if (fire_callback && state.on_change != nullptr) state.on_change(self, index, state.change_user);
}

int32_t ALG_CALL segmented_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) SegmentedState();     // 带 vector：必须 placement new
        fresh->magic = kSegmentedMagic;
        fresh->selected = 0;
        fresh->hover = -1;
        fresh->changes = 0;
        fresh->on_change = nullptr;
        fresh->change_user = nullptr;
        fresh->pill_x = fresh->pill_w = 0.0f;
        fresh->from_x = fresh->from_w = fresh->to_x = fresh->to_w = 0.0f;
        fresh->anim = 1.0f;                            // 初始视为"已到位"，首帧 PAINT 会把几何算出来
        fresh->animating = 0;
        fresh->anim_ms = 180.0f;
        return 1;
    }
    auto* state = static_cast<SegmentedState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (state->magic == kSegmentedMagic) state->~SegmentedState();
        return 0;
    }
    if (state->magic != kSegmentedMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const float pad = style_num(self, ALGUI_STYLE_SEGMENT_PAD, 3.0f);
            const alg_color track = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kSegTrack,
                                                          ALG_STYLE_ANY_STATE);
            const alg_color pill = alg_widget_style_color(self, ALGUI_STYLE_SEGMENT_PILL, kSegPill,
                                                         ALG_STYLE_ANY_STATE);
            const alg_color fg = alg_widget_style_color(self, ALGUI_STYLE_SEGMENT_TEXT, kSegText,
                                                       ALG_STYLE_ANY_STATE);
            const alg_color fg_active = alg_widget_style_color(
                self, ALGUI_STYLE_SEGMENT_TEXT_ACTIVE, kSegTextActive, ALG_STYLE_ANY_STATE);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 9.0f);
            alg_canvas_fill_round_rect(canvas, &body, radius, track);
            const int32_t n = static_cast<int32_t>(state->items.size());
            if (n <= 0) return 1;
            // 药丸：动画中就用插值后的几何；否则用选中段的矩形（并把它记下来当下一段动画的起点）
            alg_rect sel = segment_rect_of(self, *state, body, state->selected);
            if (state->pill_w > 0.0f) {
                sel.x = state->pill_x;
                sel.w = state->pill_w;
            } else {
                state->pill_x = sel.x;
                state->pill_w = sel.w;
            }
            // 圆角夹一下：药丸比两倍圆角还窄时（段很多、控件很窄）圆角必须缩，否则画不出来
            float pill_radius = radius - pad;
            if (pill_radius < 0.0f) pill_radius = 0.0f;
            if (pill_radius > sel.w * 0.5f) pill_radius = sel.w * 0.5f;
            if (pill_radius > sel.h * 0.5f) pill_radius = sel.h * 0.5f;
            alg_canvas_fill_round_rect(canvas, &sel, pill_radius, pill);
            for (int32_t i = 0; i < n; ++i) {
                const alg_rect r = segment_rect_of(self, *state, body, i);
                alg_canvas_draw_text(canvas, self, state->items[static_cast<size_t>(i)].c_str(), &r,
                                     i == state->selected ? fg_active : fg, ALG_ALIGN_CENTER,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            const alg_rect body = alg_widget_get_bounds(self);
            const int32_t hover = segmented_index_at(self, *state, body, info->x, info->y);
            if (hover != state->hover) {
                state->hover = hover;
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            if (state->hover != -1) {
                state->hover = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN: {
            const alg_rect body = alg_widget_get_bounds(self);
            segmented_select(self, *state, segmented_index_at(self, *state, body, info->x, info->y));
            return 1;
        }

        case ALG_WE_TICK: {
            if (!state->animating) return 0;
            const float dur = state->anim_ms > 0.0f ? state->anim_ms : 1.0f;
            state->anim += info->delta / dur;
            if (state->anim >= 1.0f) {
                state->anim = 1.0f;
                state->animating = 0;
                state->pill_x = state->to_x;
                state->pill_w = state->to_w;
                return 0;
            }
            const float t = alg_easing_in_out_quad(state->anim);
            state->pill_x = state->from_x + (state->to_x - state->from_x) * t;
            state->pill_w = state->from_w + (state->to_w - state->from_w) * t;
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            const int32_t n = static_cast<int32_t>(state->items.size());
            if (n <= 0) return 0;
            if (info->key == ALG_KEY_RIGHT) {
                segmented_select(self, *state, (state->selected + 1) % n);
                return 1;
            }
            if (info->key == ALG_KEY_LEFT) {
                segmented_select(self, *state, (state->selected + n - 1) % n);
                return 1;
            }
            // 段多的时候（十几段）Home/End 比连按方向键实用
            if (info->key == ALG_KEY_HOME) {
                segmented_select(self, *state, 0);
                return 1;
            }
            if (info->key == ALG_KEY_END) {
                segmented_select(self, *state, n - 1);
                return 1;
            }
            return 0;
        }

        default:
            return 0;
    }
}

} // namespace

// 分段控件
int32_t ALG_CALL algui_segmented_add(alg_widget widget, const char* text_utf8) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return -1;
    state->items.push_back(text_utf8 != nullptr ? text_utf8 : "");
    state->pill_w = 0.0f;          // 段数变化后重新计算各段宽度。
    alg_widget_invalidate(widget);
    return static_cast<int32_t>(state->items.size()) - 1;
}

int32_t ALG_CALL algui_segmented_selected(alg_widget widget) {
    const auto* state = static_cast<const SegmentedState*>(state_of(widget, kSegmentedMagic));
    return state != nullptr ? state->selected : -1;
}

void ALG_CALL algui_segmented_set_selected(alg_widget widget, int32_t index) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return;
    if (index < 0 || index >= static_cast<int32_t>(state->items.size())) return;
    // 程序切换仍播放动画，但不触发回调。
    segmented_select(widget, *state, index, /*fire_callback=*/false);
}

void ALG_CALL algui_segmented_set_anim_ms(alg_widget widget, float ms) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return;
    state->anim_ms = ms;
    if (ms <= 0.0f && state->animating) {
        // 关掉动画时立刻收尾，否则会停在半路等帧
        state->animating = 0;
        state->anim = 1.0f;
        state->pill_x = state->to_x;
        state->pill_w = state->to_w;
        alg_widget_invalidate(widget);
    }
}

float ALG_CALL algui_segmented_anim(alg_widget widget) {
    const auto* state = static_cast<const SegmentedState*>(state_of(widget, kSegmentedMagic));
    return state != nullptr ? state->anim : 1.0f;
}

int32_t ALG_CALL algui_segmented_segment_rect(alg_widget widget, int32_t index,
                                              alg_rect* out_rect) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr || out_rect == nullptr) return 0;
    if (index < 0 || index >= static_cast<int32_t>(state->items.size())) return 0;
    *out_rect = segment_rect_of(widget, *state, alg_widget_get_bounds(widget), index);
    return 1;
}

int32_t ALG_CALL algui_segmented_count(alg_widget widget) {
    const auto* state = static_cast<const SegmentedState*>(state_of(widget, kSegmentedMagic));
    return state != nullptr ? static_cast<int32_t>(state->items.size()) : 0;
}

void ALG_CALL algui_segmented_on_change(alg_widget widget, algui_segmented_change_fn fn,
                                        void* user) {
    auto* state = static_cast<SegmentedState*>(state_of(widget, kSegmentedMagic));
    if (state == nullptr) return;
    state->on_change = fn;
    state->change_user = user;
}

int32_t algui_segmented_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SEGMENTED;
    cls.user_data_size = static_cast<uint32_t>(sizeof(SegmentedState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &segmented_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
