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

struct SliderState {
    uint32_t magic = 0;
    int32_t  dragging = 0;         ///< 滑块拖拽中（与滚动无关，所以不借 Viewport）
    algui_slider_change_fn on_change = nullptr;
    void*    user = nullptr;
};

constexpr uint32_t kSliderMagic = 0x534C4452u;  // 'SLDR'

constexpr alg_color kSliderTrack = {58, 62, 74, 255};
constexpr alg_color kSliderFill  = {62, 130, 214, 255};
constexpr alg_color kSliderThumb = {236, 240, 248, 255};

float slider_min(alg_widget widget) { return style_num(widget, ALGUI_STYLE_SLIDER_MIN, 0.0f); }
float slider_max(alg_widget widget) {
    const float hi = style_num(widget, ALGUI_STYLE_SLIDER_MAX, 100.0f);
    const float lo = slider_min(widget);
    return hi > lo ? hi : lo + 1.0f;                 // 非法上限使用默认区间以免除零。
}
float slider_value(alg_widget widget) {
    return clamp_float(style_num(widget, ALGUI_STYLE_SLIDER_VALUE, 0.0f), slider_min(widget),
                       slider_max(widget));
}

void slider_commit(alg_widget widget, SliderState* state, float value) {
    const float clamped = clamp_float(value, slider_min(widget), slider_max(widget));
    if (clamped == slider_value(widget)) return;      // 值没变：不写属性、不重绘、不回调
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_VALUE, clamped, ALG_STYLE_ANY_STATE);
    if (state->on_change != nullptr) state->on_change(widget, clamped, state->user);
}

/// 滑块轨道 + 手柄的几何：控件内居中的一条细轨道，手柄直径默认取控件高度
void slider_geometry(alg_widget widget, alg_rect& track, float& thumb_side, float& ratio) {
    const alg_rect body = alg_widget_get_bounds(widget);
    const bool vertical = style_on(widget, ALGUI_STYLE_ORIENTATION, false);
    float thumb = style_num(widget, ALGUI_STYLE_THUMB_SIZE, 0.0f);
    if (thumb <= 0.0f) thumb = body.h;
    if (thumb > body.h) thumb = body.h;
    if (thumb < 8.0f) thumb = 8.0f;
    const float thickness = style_num(widget, ALGUI_STYLE_TRACK_THICKNESS, 6.0f);

    if (vertical) {
        const float w = thickness < body.w ? thickness : body.w;
        track = alg_rect{body.x + (body.w - w) * 0.5f, body.y + thumb * 0.5f, w,
                         body.h - thumb > 1.0f ? body.h - thumb : 1.0f};
    } else {
        const float h = thickness < body.h ? thickness : body.h;
        track = alg_rect{body.x + thumb * 0.5f, body.y + (body.h - h) * 0.5f,
                         body.w - thumb > 1.0f ? body.w - thumb : 1.0f, h};
    }
    thumb_side = thumb;
    const float lo = slider_min(widget);
    const float hi = slider_max(widget);
    ratio = (slider_value(widget) - lo) / (hi - lo);
}

// 将控件局部坐标换算成滑块值。
float slider_value_at(alg_widget widget, float local_x, float local_y) {
    const alg_rect body = alg_widget_get_bounds(widget);
    alg_rect track{};
    float thumb = 0.0f;
    float ratio = 0.0f;
    slider_geometry(widget, track, thumb, ratio);
    const bool vertical = style_on(widget, ALGUI_STYLE_ORIENTATION, false);
    const float pos = vertical ? body.y + local_y : body.x + local_x;
    const float start = vertical ? track.y : track.x;
    const float length = vertical ? track.h : track.w;
    float t = length > 0.5f ? (pos - start) / length : 0.0f;
    t = clamp_float(t, 0.0f, 1.0f);
    return slider_min(widget) + t * (slider_max(widget) - slider_min(widget));
}

int32_t ALG_CALL slider_proc(alg_widget self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<SliderState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            state->magic = kSliderMagic;
            state->dragging = 0;
            state->on_change = nullptr;
            state->user = nullptr;
            return 1;

        case ALG_WE_POINTER_DOWN:
            state->dragging = 1;
            slider_commit(self, state, slider_value_at(self, info->x, info->y));
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_POINTER_MOVE:
            if (!state->dragging) return 0;
            slider_commit(self, state, slider_value_at(self, info->x, info->y));
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_POINTER_UP:
            if (state->dragging) {
                slider_commit(self, state, slider_value_at(self, info->x, info->y));
                state->dragging = 0;
                alg_widget_invalidate(self);
            }
            return 1;

        case ALG_WE_KEY_DOWN: {
            const bool vertical = style_on(self, ALGUI_STYLE_ORIENTATION, false);
            const float step = style_num(self, ALGUI_STYLE_SLIDER_STEP,
                                        (slider_max(self) - slider_min(self)) / 100.0f);
            const float current = slider_value(self);
            switch (info->key) {
                case ALG_KEY_LEFT:
                case ALG_KEY_UP:
                    slider_commit(self, state, current - step);
                    break;
                case ALG_KEY_RIGHT:
                case ALG_KEY_DOWN:
                    slider_commit(self, state, current + step);
                    break;
                case ALG_KEY_HOME:
                    slider_commit(self, state, slider_min(self));
                    break;
                case ALG_KEY_END:
                    slider_commit(self, state, slider_max(self));
                    break;
                case ALG_KEY_TAB:
                    return 0;                        // Tab 放行：焦点导航
                default:
                    (void)vertical;
                    return 1;                        // 其余按键由控件处理，阻止默认操作。
            }
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);
            alg_rect track{};
            float thumb = 0.0f;
            float ratio = 0.0f;
            slider_geometry(self, track, thumb, ratio);
            const bool vertical = style_on(self, ALGUI_STYLE_ORIENTATION, false);
            const float radius = track.h * 0.5f;

            const alg_color track_color = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                                 kSliderTrack, slot);
            alg_canvas_fill_round_rect(canvas, &track, radius, track_color);

            alg_rect filled = track;                 // 已滑过的轨道
            if (vertical) {
                const float used = track.h * ratio;
                filled.y = track.y + track.h - used;
                filled.h = used;
            } else {
                filled.w = track.w * ratio;
            }
            if (filled.w > 0.5f && filled.h > 0.5f) {
                const alg_color fill_color = alg_widget_style_color(
                    self, ALGUI_STYLE_PROGRESS_COLOR, kSliderFill, slot);
                // 同进度条：填充不带圆角，裁进轨道的圆角里 ——
                // 否则比例很小时填充会从轨道端头戳出来（一眼就是"画错了"）
                // 同进度条：铺满时两头都圆（别把轨道的圆角涂方），否则起点圆角 + 终点直角
                if (filled.w >= track.w - 0.5f) {
                    float rad = radius;
                    const float half = filled.h * 0.5f;
                    if (rad > half) rad = half;
                    alg_canvas_fill_round_rect(canvas, &filled, rad < 0.0f ? 0.0f : rad, fill_color);
                } else {
                    fill_round_start(canvas, filled, radius, fill_color, false);
                }
            }

            const float travel = vertical ? track.h : track.w;
            const float cx = vertical ? track.x + track.w * 0.5f : track.x + travel * ratio;
            const float cy = vertical ? track.y + travel * ratio : track.y + track.h * 0.5f;
            alg_rect knob{cx - thumb * 0.5f, cy - thumb * 0.5f, thumb, thumb};
            const alg_color thumb_color = alg_widget_style_color(self, ALGUI_STYLE_THUMB_COLOR,
                                                                kSliderThumb, slot);
            alg_canvas_fill_ellipse(canvas, &knob, thumb_color);
            if (style_on(self, ALGUI_STYLE_FOCUS_RING, true) &&
                alg_widget_get_state(self) == ALG_STATE_FOCUSED) {
                alg_rect ring = shrink_rect(knob, -2.0f, -2.0f);
                alg_canvas_stroke_round_rect(canvas, &ring, thumb * 0.5f + 2.0f,
                                             alg_color{96, 150, 220, 200}, 2.0f);
            }
            (void)body;
            return 1;
        }

        default:
            return 0;
    }
}

} // namespace

// 滑块
void ALG_CALL algui_slider_set_value(alg_widget widget, float value) {
    if (state_of(widget, kSliderMagic) == nullptr) return;
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_VALUE,
                                clamp_float(value, slider_min(widget), slider_max(widget)),
                                ALG_STYLE_ANY_STATE);
}

float ALG_CALL algui_slider_value(alg_widget widget) {
    if (state_of(widget, kSliderMagic) == nullptr) return 0.0f;
    return slider_value(widget);
}

void ALG_CALL algui_slider_set_range(alg_widget widget, float min_value, float max_value) {
    if (state_of(widget, kSliderMagic) == nullptr) return;
    if (max_value <= min_value) return;                 // 拒绝无效区间，避免除零。
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_MIN, min_value, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(widget, ALGUI_STYLE_SLIDER_MAX, max_value, ALG_STYLE_ANY_STATE);
    algui_slider_set_value(widget, slider_value(widget));   // 夹回新区间
}

void ALG_CALL algui_slider_on_change(alg_widget widget, algui_slider_change_fn fn, void* user) {
    auto* state = static_cast<SliderState*>(state_of(widget, kSliderMagic));
    if (state == nullptr) return;
    state->on_change = fn;
    state->user = user;
}

int32_t algui_slider_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SLIDER;
    cls.user_data_size = static_cast<uint32_t>(sizeof(SliderState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &slider_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
