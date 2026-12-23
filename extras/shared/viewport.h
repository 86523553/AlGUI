#pragma once

#include <algui/algui_extras.h>
#include "widget_access.h"

// Scrollbar factories implemented by the six viewport hosts.
alg_widget make_scrollview_bar(alg_widget host, bool vertical);
alg_widget make_list_bar(alg_widget host, bool vertical);
alg_widget make_tree_bar(alg_widget host, bool vertical);
alg_widget make_edit_bar(alg_widget host, bool vertical);
alg_widget make_console_bar(alg_widget host, bool vertical);
alg_widget make_code_editor_bar(alg_widget host, bool vertical);

namespace algui {
namespace extras {

// Leave scroll units to the host. Bubble the original delta at a boundary.
constexpr float wheel_delta(float delta, int alt, int ctrl) noexcept {
    return alt && !ctrl ? delta * 5.0f : delta;
}

inline float vp_clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline bool vp_inside(const alg_rect& r, float x, float y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

/// 按比例缩放颜色的 alpha（淡出用）。rgb 不动 —— 只有"多明显"在变。
inline alg_color vp_fade(alg_color c, float k) {
    const float a = static_cast<float>(c.a) * vp_clamp(k, 0.0f, 1.0f);
    return alg_color{c.r, c.g, c.b, static_cast<uint8_t>(a + 0.5f)};
}

// 计算动画的缓动进度。
inline float vp_ease(float t) { return alg_easing_in_out_quad(vp_clamp(t, 0.0f, 1.0f)); }

/// 滚动条出现策略（样式属性 scrollbar-mode）
enum VpBarMode {
    kVpBarAuto = 0,     ///< 悬停/滚动时出现，静止约 800ms 后淡出（覆盖式滚动条，macOS/Chrome 默认）
    kVpBarAlways = 1,   ///< 内容溢出时始终显示
    kVpBarNever = 2,    ///< 不画、也不参与命中（= 用户要的"可以隐藏"）
};

/// 滚动条命中的位置（hit_bar 的返回）
enum VpHit {
    kVpHitNone = 0,      ///< 没碰到
    kVpHitThumb = 1,     ///< 按在滑块上（开始拖）
    kVpHitTrack = 2,     ///< 按在轨道上（翻一页）
    kVpHitArrowBack = 3, ///< 按在前端箭头（上/左）
    kVpHitArrowFwd = 4,  ///< 按在末端箭头（下/右）
};

/// 悬停放大后的粗细（基准粗细由样式属性 scrollbar-width 给，默认 4）
constexpr float kVpHoverThickness = 10.0f;
/// 放大/淡出的时长（毫秒）
constexpr float kVpAnimMs = 140.0f;
/// AUTO 模式：静止多久后开始淡出（毫秒）
constexpr float kVpIdleFadeMs = 800.0f;
/// 箭头按钮的最小可用粗细：比这更细时不画箭头 —— 4px 宽的箭头谁也点不中
constexpr float kVpArrowMinThickness = 8.0f;
/// 按住箭头：首次重复前的延迟 / 之后的重复间隔（毫秒）。
/// 重复不用新定时器：帧时钟（ALG_WE_TICK）本来就在，箭头的重复与观感动画共用一个 tick。
constexpr float kVpArrowDelayMs = 350.0f;
constexpr float kVpArrowRepeatMs = 45.0f;

struct Viewport;
alg_widget bind_scrollbar(alg_widget host, Viewport& viewport, bool vertical);
bool is_hosted_scrollbar(alg_widget widget);
bool scrollbar_draw_override(alg_widget bar, alg_canvas* canvas, int32_t part,
                             const alg_rect& rect, int32_t state, float alpha);

struct Viewport {
    alg_widget bars[2]{};
    bool fixed_thickness = false;
    float content_w = 0.0f, content_h = 0.0f;   ///< 内容总尺寸
    float view_w = 0.0f, view_h = 0.0f;         ///< 可视区尺寸
    float x = 0.0f, y = 0.0f;                   ///< 滚动位置

    int32_t dragging = 0;      ///< 0 = 没在拖，1 = 拖竖条，2 = 拖横条
    float   drag_origin = 0.0f;///< 按下时的指针位置（按轴取 x 或 y）
    float   drag_offset = 0.0f;///< 按下时的滚动位置

    // 从控件样式读取滚动条参数。
    float   bar_w = 4.0f;              ///< 基准粗细（scrollbar-width；<= 0 = 不画）
    float   pad = 3.0f;                ///< 条与内容边缘的间距
    float   step = 24.0f;              ///< 两端箭头点一次滚多少（一行 / 24px）
    int32_t bar_mode = kVpBarAlways;   ///< VpBarMode

    // 滚动条的"状态"（由控件的指针事件与 tick 维护）
    bool    hot = false;        ///< 指针在这一根条上（含宽容带，见 in_bar_zone）
    float   zoom_t = 0.0f;      ///< 0..1：悬停放大进度（thickness() 才是像素值）
    float   show_t = 1.0f;      ///< 0..1：AUTO 模式的淡入淡出进度
    float   idle_ms = 0.0f;     ///< AUTO：静止了多久
    int32_t arrow_dir = 0;      ///< 按住的箭头：-1 = 前端，+1 = 末端，0 = 没按
    int32_t track_press_axis = 0; ///< 0 = 未按，1 = 竖轨道，2 = 横轨道
    int32_t arrow_axis = 0;     ///< 按住的是哪一根：0 = 竖条，1 = 横条
    float   arrow_held = 0.0f;  ///< 按住累计（毫秒）
    float   arrow_gap = kVpArrowDelayMs;   ///< 距下一次重复还差多久

    float max_x() const { return content_w > view_w ? content_w - view_w : 0.0f; }
    float max_y() const { return content_h > view_h ? content_h - view_h : 0.0f; }
    bool  needs_v() const { return content_h > view_h + 0.5f; }
    bool  needs_h() const { return content_w > view_w + 0.5f; }

    void set_view(float w, float h) { view_w = w; view_h = h; }
    void set_content(float w, float h) { content_w = w; content_h = h; }
    void clamp() { x = vp_clamp(x, 0.0f, max_x()); y = vp_clamp(y, 0.0f, max_y()); }

    /// 滑块的最小长度（太短的滑块在小视口里抓不住）
    static constexpr float kThumbMin = 24.0f;

    // 观感（只读：外面据此画、据此判命中）
    /// 当前粗细（含悬停放大后的动画值）。布局不许用它 —— 那会让悬停时列宽跳动；
    /// 布局（排水沟）永远用基准粗细 bar_w。
    alg_widget bar(bool vertical) const { return bars[vertical ? 0 : 1]; }
    float width(bool vertical) const {
        auto style = bar(vertical);
        return style ? alg_widget_style_number(style, ALGUI_STYLE_SCROLLBAR_WIDTH,
                                                bar_w, ALG_STYLE_ANY_STATE) : bar_w;
    }
    // Reserve the base width only. Hover animation must not change wrapping or hit tests.
    float gutter(bool vertical, float fallback) const {
        if (!(vertical ? needs_v() : needs_h())) return 0.0f;
        const auto style = bar(vertical);
        const float base = style ? alg_widget_style_number(style, ALGUI_STYLE_SCROLLBAR_WIDTH,
                                                          fallback, ALG_STYLE_ANY_STATE) : fallback;
        return base > 0.0f ? base + 3.0f : 0.0f;
    }
    float gutter(bool vertical) const { return gutter(vertical, bar_w); }
    int32_t mode(bool vertical) const {
        auto style = bar(vertical);
        return style ? static_cast<int32_t>(alg_widget_style_number(style,
            ALGUI_STYLE_SCROLLBAR_MODE, static_cast<float>(bar_mode), ALG_STYLE_ANY_STATE)) : bar_mode;
    }
    float thickness(bool vertical = true) const {
        const float base = width(vertical);
        if (fixed_thickness || (bar(vertical) && base >= kVpHoverThickness)) return base;
        return base + (kVpHoverThickness - base) * vp_ease(zoom_t);
    }
    float alpha(bool vertical = true) const {
        return mode(vertical) == kVpBarAuto ? vp_ease(show_t) : 1.0f;
    }
    bool visible(bool vertical = true) const {
        return mode(vertical) != kVpBarNever && width(vertical) > 0.0f;
    }
    bool arrows_on(bool vertical = true) const { return thickness(vertical) >= kVpArrowMinThickness; }
    bool arrows_fit(bool vertical, const alg_rect& body) const {
        return arrows_on(vertical) && 2 * thickness(vertical) < (vertical ? body.h : body.w);
    }
    float zone_reach(bool vertical) const {
        const float base = width(vertical);
        const float wide = base > kVpHoverThickness ? base : kVpHoverThickness;
        return wide + 3.0f;
    }

    /// 轨道与滑块几何（局部坐标）。两轴同一套算法 —— 这就是"统一"的意义。
    /// 两端有箭头时轨道自动让开（滑块长度按轨道算，所以箭头不会把滑块顶出去）。
    void bar_geometry(bool vertical, const alg_rect& body, alg_rect* out_track,
                      alg_rect* out_thumb) const {
        const float bw = thickness(vertical);
        const alg_rect strip = vertical
            ? alg_rect{body.x + body.w - bw - pad, body.y, bw, body.h}
            : alg_rect{body.x, body.y + body.h - bw - pad, body.w, bw};
        const float arrow = arrows_fit(vertical, body) ? bw : 0.0f;
        const alg_rect track = vertical
            ? alg_rect{strip.x, strip.y + arrow, strip.w, strip.h - arrow * 2.0f}
            : alg_rect{strip.x + arrow, strip.y, strip.w - arrow * 2.0f, strip.h};

        const float track_len = vertical ? track.h : track.w;
        const float content = vertical ? content_h : content_w;
        const float view = vertical ? view_h : view_w;
        float thumb_len = content > 0.0f ? track_len * (view / content) : track_len;
        if (thumb_len < kThumbMin) thumb_len = kThumbMin;
        if (thumb_len > track_len) thumb_len = track_len;
        const float max_off = vertical ? max_y() : max_x();
        const float off = vertical ? y : x;
        const float t = max_off > 0.0f ? vp_clamp(off / max_off, 0.0f, 1.0f) : 0.0f;
        const float thumb_pos = (track_len - thumb_len) * t;
        if (vertical) {
            *out_track = track;
            *out_thumb = alg_rect{track.x, track.y + thumb_pos, track.w, thumb_len};
        } else {
            *out_track = track;
            *out_thumb = alg_rect{track.x + thumb_pos, track.y, thumb_len, track.h};
        }
    }

    /// 两端箭头按钮的矩形（at_end = 非 0 取末端那个）。只在 arrows_on() 时有意义。
    alg_rect arrow_rect(bool vertical, bool at_end, const alg_rect& body) const {
        const float bw = thickness(vertical);
        if (vertical) {
            return alg_rect{body.x + body.w - bw - pad,
                            at_end ? body.y + body.h - bw : body.y, bw, bw};
        }
        return alg_rect{at_end ? body.x + body.w - bw : body.x,
                        body.y + body.h - bw - pad, bw, bw};
    }

    /// 指针在不在这根条上（含宽容带）。悬停放大与光标裁决都用它。
    /// 判据用 zone_reach()：条是往内容一侧长的，用动画后的粗细判定会抖（见 zone_reach）。
    bool in_bar_zone(bool vertical, const alg_rect& body, float lx, float ly) const {
        if (!visible(vertical) || body.w <= 0.0f || body.h <= 0.0f) return false;
        const float reach = zone_reach(vertical);
        if (!vertical) {
            if (ly < body.y + body.h - reach || ly > body.y + body.h) return false;
            return lx >= body.x && lx <= body.x + body.w;
        }
        if (lx < body.x + body.w - reach || lx > body.x + body.w) return false;
        return ly >= body.y && ly <= body.y + body.h;
    }

    /// 一次把"按在条的哪里"说清楚：箭头 → 滑块 → 轨道。
    /// 轨道用宽带判定（与悬停/光标同一套）—— 否则会出现"光标是手型、点下去却没反应"。
    /// thumb_out 可为空（不需要精确滑块矩形时）。
    int32_t hit_bar(bool vertical, const alg_rect& body, float lx, float ly,
                    alg_rect* thumb_out = nullptr) const {
        if (!visible(vertical) || !in_bar_zone(vertical, body, lx, ly)) return kVpHitNone;
        alg_rect track{}, thumb{};
        bar_geometry(vertical, body, &track, &thumb);
        if (thumb_out != nullptr) *thumb_out = thumb;
        if (arrows_fit(vertical, body)) {
            if (vp_inside(arrow_rect(vertical, false, body), lx, ly)) return kVpHitArrowBack;
            if (vp_inside(arrow_rect(vertical, true, body), lx, ly)) return kVpHitArrowFwd;
        }
        if (vp_inside(thumb, lx, ly)) return kVpHitThumb;
        return kVpHitTrack;
    }

    /// 悬停态更新（控件的 POINTER_MOVE 调它）：on_bar = 指针在任何一根条上。
    /// 只收一个布尔而不是坐标，是因为两个轴各查一次再"或"起来才是对的 ——
    /// 让每根条各自写 hot 的话，后查的那根会把先查的那根的结果盖掉（同时有两条时必错）。
    /// 重置自动隐藏计时。返回 true 时请求重绘和下一帧。
    bool set_hot(bool on_bar) {
        poke();
        if (on_bar == hot) return on_bar && (bars[0] || bars[1]);
        hot = on_bar;
        return true;
    }

    /// 自动模式下，交互后延迟淡出。
    void poke() { idle_ms = 0.0f; }

    /// 开始拖：记住指针位置与当时的滚动位置
    void begin_drag(int32_t which, float origin) {
        dragging = which;
        drag_origin = origin;
        drag_offset = (which == 2) ? x : y;
    }

    /// 拖动中：把指针位移换算成内容位移。
    /// 注意换算比是 (内容-视口)/(轨道-滑块) —— 滑块走满一轨道正好等于内容走到底。
    void drag_to(bool vertical, const alg_rect& body, float pointer) {
        if (dragging == 0) return;
        alg_rect track{}, thumb{};
        bar_geometry(vertical, body, &track, &thumb);
        const float track_len = vertical ? track.h : track.w;
        const float thumb_len = vertical ? thumb.h : thumb.w;
        const float span = track_len - thumb_len;
        if (span <= 0.0f) return;
        const float max_off = vertical ? max_y() : max_x();
        const float delta = (pointer - drag_origin) * (max_off / span);
        if (vertical) {
            y = drag_offset + delta;
        } else {
            x = drag_offset + delta;
        }
        clamp();
    }

    /// 点轨道：翻一页（视口高度的 90%，与常见控件一致）
    void page(bool vertical, int32_t direction) {
        const float step_px = (vertical ? view_h : view_w) * 0.9f;
        if (vertical) {
            y += direction > 0 ? step_px : -step_px;
        } else {
            x += direction > 0 ? step_px : -step_px;
        }
        clamp();
    }

    /// 按住两端箭头：按下立刻走一步，之后靠 tick 累加重复（不新开定时器）
    void press_arrow(bool vertical, int32_t dir) {
        arrow_axis = vertical ? 0 : 1;
        arrow_dir = dir;
        arrow_held = 0.0f;
        arrow_gap = kVpArrowDelayMs;
        if (vertical) {
            y += static_cast<float>(dir) * step;
        } else {
            x += static_cast<float>(dir) * step;
        }
        clamp();
        poke();
    }

    void press_track(bool vertical, int32_t dir) {
        track_press_axis = vertical ? 1 : 2;
        page(vertical, dir);
    }

    void release_bar_press() {
        track_press_axis = 0;
        arrow_dir = 0;
        arrow_held = 0.0f;
        arrow_gap = kVpArrowDelayMs;
    }

    /// 将进度推进一步，返回进度是否改变。
    static bool step_toward(float& v, float target, float delta) {
        if (v == target) return false;
        if (target > v) {
            v = (v + delta < target) ? (v + delta) : target;
        } else {
            v = (v - delta > target) ? (v - delta) : target;
        }
        return true;
    }

    // 推进滚动条动画和箭头按住重复。
    bool tick(float dt_ms) {
        const float dt = dt_ms > 0.0f ? dt_ms : 16.0f;
        bool busy = false;

        // 1) 悬停放大（拖动/按住箭头期间不缩回去）
        const float zoom_target = (hot || dragging != 0 || arrow_dir != 0) ? 1.0f : 0.0f;
        if (step_toward(zoom_t, zoom_target, dt / kVpAnimMs)) busy = true;

        // 2) AUTO：悬停/拖动/按住时保持可见，静止够久就淡出
        if (mode(true) == kVpBarAuto || mode(false) == kVpBarAuto) {
            if (hot || dragging != 0 || arrow_dir != 0) idle_ms = 0.0f;
            else idle_ms += dt;
            const float show_target = idle_ms < kVpIdleFadeMs ? 1.0f : 0.0f;
            if (step_toward(show_t, show_target, dt / kVpAnimMs)) busy = true;
        } else {
            show_t = 1.0f;
        }

        // 3) 按住箭头：先等 kVpArrowDelayMs，然后每 kVpArrowRepeatMs 走一步
        if (arrow_dir != 0) {
            busy = true;
            arrow_held += dt;
            while (arrow_held >= arrow_gap) {
                arrow_held -= arrow_gap;
                arrow_gap = kVpArrowRepeatMs;
                if (arrow_axis == 1) {
                    x += static_cast<float>(arrow_dir) * step;
                } else {
                    y += static_cast<float>(arrow_dir) * step;
                }
                clamp();
            }
        }
        return busy;
    }

    /// 滚轮：notches > 0 = 向上/向左（与平台事件同一约定）；horizontal = Shift 横向
    void wheel(float notches, float step_px, bool horizontal) {
        if (horizontal) {
            x -= notches * step_px;
        } else {
            y -= notches * step_px;
        }
        clamp();
        poke();
    }

    /// 把内容里的一个矩形滚进视野（键盘导航、定位到某条）。
    /// 只做最小移动：已经在视野里就不动。
    void scroll_into_view(float rx, float ry, float rw, float rh, float margin = 0.0f) {
        if (ry - margin < y) {
            y = ry - margin;
        } else if (ry + rh + margin > y + view_h) {
            y = ry + rh + margin - view_h;
        }
        if (rx - margin < x) {
            x = rx - margin;
        } else if (rx + rw + margin > x + view_w) {
            x = rx + rw + margin - view_w;
        }
        clamp();
    }

    /// 画一根"整套"滚动条：轨道（条够粗时）→ 滑块 → 两端箭头。
    /// 为什么把绘制也放在这里：列表 / 滚动区 / 以后的下拉框与树要的是同一根条，
    /// 各画一份的话"悬停放大 / AUTO 淡出 / 箭头位置"就得各改一遍。
    /// color 由控件的样式属性给（scrollbar-color），这里只负责按 alpha 淡出。
    void paint_bar(alg_canvas* canvas, bool vertical, const alg_rect& body, alg_color color) const {
        if (canvas == nullptr || !visible(vertical)) return;
        const float a = alpha(vertical);
        if (a <= 0.02f || body.w <= 0 || body.h <= 0) return;
        const float bw = thickness(vertical);
        const auto handle = bar(vertical);
        float px = 0, py = 0;
        const bool have_pointer = handle && alg_window_pointer_pos(alg_widget_window(handle), &px, &py);
        auto state_for = [&](const alg_rect& rect, bool down) {
            if (!handle) return ALG_STATE_NORMAL;
            if (alg_widget_get_state(handle) == ALG_STATE_DISABLED) return ALG_STATE_DISABLED;
            if (down) return ALG_STATE_PRESSED;
            return have_pointer && vp_inside(rect, px, py) ? ALG_STATE_HOVER : ALG_STATE_NORMAL;
        };
        auto part_color = [&](const char* key, alg_color fallback, int32_t state) {
            return handle ? alg_widget_style_color(handle, key, fallback, state) : fallback;
        };
        const float radius = handle ? alg_widget_style_number(handle, ALGUI_STYLE_SCROLLBAR_RADIUS,
                                                                bw * 0.5f, ALG_STYLE_ANY_STATE)
                                    : bw * 0.5f;
        color = part_color(ALGUI_STYLE_SCROLLBAR_COLOR, color, ALG_STATE_NORMAL);

        alg_rect track{}, thumb{};
        bar_geometry(vertical, body, &track, &thumb);
        const bool arrows = arrows_fit(vertical, body);
        const auto draw_image = [&](const char* key, const alg_rect& bounds, int32_t state) {
            auto image = handle ? alg_widget_style_image(handle, key, 0, state) : 0;
            if (!image) return false;
            alg_canvas_draw_image(canvas, image, &bounds, static_cast<uint8_t>(a * 255.0f + 0.5f));
            return true;
        };
        const auto fill = [&](const alg_rect& bounds, alg_color c) {
            if (c.a) alg_canvas_fill_round_rect(canvas, &bounds, radius, vp_fade(c, a));
        };
        const int32_t axis = vertical ? 1 : 2;
        const bool track_pressed = track_press_axis == axis;
        const bool arrow_pressed = arrow_dir != 0 && arrow_axis == axis - 1;
        const alg_rect strip = vertical ? alg_rect{track.x, body.y, track.w, body.h}
                                       : alg_rect{body.x, track.y, body.w, track.h};
        const int32_t background_state = state_for(strip, track_pressed || arrow_pressed || dragging == axis);
        if (!scrollbar_draw_override(handle, canvas, ALGUI_SCROLLBAR_BACKGROUND, strip, background_state, a)) {
            fill(strip, part_color(ALG_STYLE_BACKGROUND, {}, background_state));
            draw_image(ALG_STYLE_BACKGROUND_IMAGE, strip, background_state);
        }
        const int32_t track_state = state_for(track, track_pressed);
        if (!scrollbar_draw_override(handle, canvas, ALGUI_SCROLLBAR_TRACK, track, track_state, a)) {
            const alg_rect track_fill = arrows ? strip : track;
            const alg_color track_color = part_color(ALGUI_STYLE_SCROLLBAR_TRACK_COLOR,
                arrows ? vp_fade(color, 0.22f) : alg_color{}, track_state);
            fill(track_fill, track_color);
            draw_image(ALGUI_STYLE_SCROLLBAR_TRACK_IMAGE, track, track_state);
        }
        const int32_t thumb_state = state_for(thumb, dragging == (vertical ? 1 : 2));
        if (!scrollbar_draw_override(handle, canvas, ALGUI_SCROLLBAR_THUMB, thumb, thumb_state, a)) {
            alg_rect thumb_draw = thumb;
            float thumb_r = radius;
            if (!handle && arrows && bw >= 8.0f) {
                // 悬停展开成轨道形态时给滑块留 1px 侧向呼吸缝，保持中心像素不变
                if (vertical && thumb_draw.w >= 6.0f) {
                    thumb_draw.x += 1.0f;
                    thumb_draw.w -= 2.0f;
                    thumb_r = thumb_draw.w * 0.5f;
                } else if (!vertical && thumb_draw.h >= 6.0f) {
                    thumb_draw.y += 1.0f;
                    thumb_draw.h -= 2.0f;
                    thumb_r = thumb_draw.h * 0.5f;
                }
            }
            alg_color tc = part_color(ALGUI_STYLE_SCROLLBAR_THUMB_COLOR, color, thumb_state);
            if (!handle && dragging == axis) {
                tc.r = static_cast<uint8_t>(tc.r + (255 - tc.r) / 4);
                tc.g = static_cast<uint8_t>(tc.g + (255 - tc.g) / 4);
                tc.b = static_cast<uint8_t>(tc.b + (255 - tc.b) / 4);
                tc.a = static_cast<uint8_t>(tc.a + (255 - tc.a) / 3);
            }
            if (tc.a) alg_canvas_fill_round_rect(canvas, &thumb_draw, thumb_r, vp_fade(tc, a));
            draw_image(ALGUI_STYLE_SCROLLBAR_THUMB_IMAGE, thumb, thumb_state);
        }
        if (!arrows) return;

        const float arrow_fade = vp_clamp((bw - 7.5f) / 2.0f, 0.25f, 1.0f);
        for (int end = 0; end < 2; ++end) {
            const alg_rect r = arrow_rect(vertical, end != 0, body);
            const int32_t state = state_for(r, arrow_axis == (vertical ? 0 : 1) &&
                                               arrow_dir == (end ? 1 : -1));
            const int32_t part = end ? ALGUI_SCROLLBAR_INCREMENT : ALGUI_SCROLLBAR_DECREMENT;
            if (scrollbar_draw_override(handle, canvas, part, r, state, a)) continue;
            const alg_color bg = part_color(ALGUI_STYLE_SCROLLBAR_ARROW_BACKGROUND, {}, state);
            fill(r, bg);
            if (draw_image(end ? ALGUI_STYLE_SCROLLBAR_INCREMENT_IMAGE : ALGUI_STYLE_SCROLLBAR_DECREMENT_IMAGE,
                           r, state)) continue;
            const alg_color ac = vp_fade(part_color(ALGUI_STYLE_SCROLLBAR_ARROW_COLOR,
                                                    vp_fade(color, 0.85f), state), a * arrow_fade);
            alg_point tri[3];
            const float cx = r.x + r.w * 0.5f;
            const float cy = r.y + r.h * 0.5f;
            const float u = r.w * 0.28f;
            if (vertical) {
                const float tip = (end == 0) ? r.y + r.h * 0.24f : r.y + r.h * 0.76f;
                const float base = (end == 0) ? r.y + r.h * 0.72f : r.y + r.h * 0.28f;
                tri[0] = alg_point{cx, tip};
                tri[1] = alg_point{cx - u, base};
                tri[2] = alg_point{cx + u, base};
            } else {
                const float tip = (end == 0) ? r.x + r.w * 0.24f : r.x + r.w * 0.76f;
                const float base = (end == 0) ? r.x + r.w * 0.72f : r.x + r.w * 0.28f;
                tri[0] = alg_point{tip, cy};
                tri[1] = alg_point{base, cy - u};
                tri[2] = alg_point{base, cy + u};
            }
            alg_canvas_fill_polygon(canvas, tri, 3, ac);
        }
    }
};

} // namespace extras
} // namespace algui
