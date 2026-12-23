// 颜色转换、色板和取色器控件。
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_util.h"
#include "shared/surface_color.h"
#include "shared/widget_access.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

int32_t color_hex_digit(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

int32_t color_palette_cols_or_default(int32_t cols) {
    return cols > 0 ? cols : 8;
}

// 色板的绘制、命中和矩形查询共用 algui_color_palette_cell_rect。
constexpr uint32_t kColorPaletteMagic = 0x43504C54u;      // 'CPLT'

float cpal_luma(alg_color c) {
    return 0.299f * static_cast<float>(c.r)
         + 0.587f * static_cast<float>(c.g)
         + 0.114f * static_cast<float>(c.b);
}

alg_color cpal_with_alpha(alg_color c, float a01) {
    const float k = clamp_float(a01, 0.0f, 1.0f);
    return alg_color{c.r, c.g, c.b, static_cast<uint8_t>(k * 255.0f + 0.5f)};
}

alg_color cpal_center_dot_color(alg_color sw) {
    return cpal_luma(sw) >= 172.0f
        ? alg_color{24, 26, 36, 238}
        : alg_color{255, 255, 255, 248};
}

alg_color cpal_ring_color(alg_color sw, alg_color accent, bool dark_bg) {
    const float lum = cpal_luma(sw);
    if (dark_bg && lum < 54.0f) {
        return blend_color(sw, accent, lum < 18.0f ? 0.90f : 0.62f);
    }
    if (!dark_bg && lum > 218.0f) {
        return blend_color(sw, accent, lum > 238.0f ? 0.85f : 0.55f);
    }
    return sw;
}

alg_color cpal_pill_tint_color(alg_color sw, bool dark_bg) {
    const float lum = cpal_luma(sw);
    if (dark_bg && lum < 40.0f) {
        return blend_color(sw, alg_color{148, 154, 174, 255}, 0.55f);
    }
    if (!dark_bg && lum > 228.0f) {
        return blend_color(sw, alg_color{130, 138, 156, 255}, 0.45f);
    }
    return sw;
}

alg_color cpal_pill_text_color(alg_color sw, bool dark_bg) {
    const float lum = cpal_luma(sw);
    if (dark_bg) {
        if (lum >= 136.0f) return sw;
        const float need = clamp_float((148.0f - lum) / std::max(1.0f, 246.0f - lum), 0.0f, 0.82f);
        return blend_color(sw, alg_color{244, 246, 255, 255}, need);
    }
    if (lum <= 118.0f) return sw;
    const float need = clamp_float((lum - 106.0f) / std::max(1.0f, lum - 28.0f), 0.0f, 0.80f);
    return blend_color(sw, alg_color{26, 30, 42, 255}, need);
}

bool cpal_is_dark_surface(alg_widget self) {
    alg_color surf = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0},
                                            ALG_STYLE_ANY_STATE);
    if (surf.a == 0) {
        alg_widget p = alg_widget_parent(self);
        if (p != 0) {
            surf = alg_widget_style_color(p, ALGUI_STYLE_POPUP_BG, alg_color{0, 0, 0, 0},
                                          ALG_STYLE_ANY_STATE);
            if (surf.a == 0) {
                surf = alg_widget_style_color(p, ALG_STYLE_BACKGROUND, alg_color{255, 255, 255, 255},
                                              ALG_STYLE_ANY_STATE);
            }
        } else {
            surf = alg_color{255, 255, 255, 255};
        }
    }
    return algui::extras::is_dark_surface(surf);
}

struct ColorPaletteState {
    uint32_t magic = 0;
    std::vector<alg_color> colors;
    std::vector<alg_spring> swatch_scales; // 每色块 ~140ms 悬停平滑缩放弹簧
    int32_t index = -1;              // 选中的色块（-1 = 没选）
    int32_t hover = -1;
    float value = 1.0f;              // HSV 区的亮度（0..1；亮度条拖动改它）
    float hue = 0.0f;                // 当前色相（度）
    float sat = 1.0f;                // 当前饱和度（0..1）—— 十字标要跟着它走
    int32_t drag_hsv = 0;            // 正在拖 HSV 区/亮度条（拖动即实时预览）
    alg_spring ring_x{};             // 选中环局部横坐标
    alg_spring ring_y{};             // 选中环局部纵坐标
    alg_spring ring_scale{};         // 切换时的缩放进度
    alg_spring ring_alpha{};         // 选中环透明度
    int32_t ring_target_idx = -1;
    int32_t ring_color_idx = -1;
    bool ring_initialized = false;
    algui_color_palette_fn on_change = nullptr;
    void* user = nullptr;
};

ColorPaletteState* palette_of(alg_widget widget) {
    auto* s = static_cast<ColorPaletteState*>(alg_widget_user_data(widget));
    return (s != nullptr && s->magic == kColorPaletteMagic) ? s : nullptr;
}

int32_t palette_cols(alg_widget self) {
    const int32_t cols = static_cast<int32_t>(style_num(self, ALGUI_STYLE_COLORPAL_COLS, 8.0f));
    return cols > 0 ? cols : 8;
}

float palette_sw_w(alg_widget self) {
    const float v = style_num(self, ALGUI_STYLE_COLORPAL_SWATCH_W, 16.0f);
    return v > 1.0f ? v : 1.0f;
}

float palette_sw_h(alg_widget self) {
    const float v = style_num(self, ALGUI_STYLE_COLORPAL_SWATCH_H, 16.0f);
    return v > 1.0f ? v : 1.0f;
}

float palette_gap(alg_widget self) {
    const float v = style_num(self, ALGUI_STYLE_COLORPAL_GAP, 2.0f);
    return v < 0.0f ? 0.0f : v;
}

float palette_pad(alg_widget self) {
    const float v = style_num(self, ALGUI_STYLE_COLORPAL_PAD, 4.0f);
    return v < 0.0f ? 0.0f : v;
}

/// 网格原点（控件局部坐标）：留白之后就是第一块。
void palette_origin(alg_widget self, float* ox, float* oy) {
    const float pad = palette_pad(self);
    *ox = pad;
    *oy = pad;
}

/// 第 index 块的局部矩形（一律走纯函数）
alg_rect palette_cell(alg_widget self, int32_t index) {
    float ox = 0.0f, oy = 0.0f;
    palette_origin(self, &ox, &oy);
    alg_rect r{};
    algui_color_palette_cell_rect(ox, oy, palette_cols(self), palette_sw_w(self),
                                  palette_sw_h(self), palette_gap(self), index, &r);
    return r;
}

float palette_hsv_h(alg_widget self) {
    const float v = style_num(self, ALGUI_STYLE_COLORPAL_HSV_H, 0.0f);
    return v > 0.0f ? v : 0.0f;
}

float palette_value_w(alg_widget self) {
    const float v = style_num(self, ALGUI_STYLE_COLORPAL_VALUE_W, 16.0f);
    return v > 0.0f ? v : 0.0f;
}

/// HSV 区：网格下方、留白之内，右侧给亮度条让位。hsv_h = 0 ⇒ 高度 0（不显示）。
void palette_hsv_geo(alg_widget self, const ColorPaletteState& s, alg_rect* hsv, alg_rect* bar) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float pad = palette_pad(self);
    const float hsv_h = palette_hsv_h(self);
    const float value_w = palette_value_w(self);
    const int32_t n = static_cast<int32_t>(s.colors.size());
    const int32_t cols = palette_cols(self);
    const int32_t rows = n > 0 ? (n + cols - 1) / cols : 0;
    const float grid_h = rows > 0 ? static_cast<float>(rows) * palette_sw_h(self) +
                                        static_cast<float>(rows - 1) * palette_gap(self)
                                  : 0.0f;
    const float y = pad + grid_h + pad;
    const float w = body.w - pad * 2.0f;
    // 把选色区限制在可用高度内，保证绘制和命中范围一致。
    float eff_h = hsv_h;
    const float room = body.h - y - pad;
    if (eff_h > room) eff_h = room > 0.0f ? room : 0.0f;
    if (hsv != nullptr) {
        *hsv = alg_rect{pad, y, w - value_w - (value_w > 0.0f ? pad : 0.0f), eff_h};
    }
    if (bar != nullptr) {
        *bar = alg_rect{pad + (w - value_w), y, value_w, eff_h};
    }
}

// 按 2 像素的色块绘制 HSV 面板。
void palette_paint_hsv(alg_widget self, const ColorPaletteState& s, alg_canvas* canvas,
                       const alg_rect& body) {
    alg_rect hsv{}, bar{};
    palette_hsv_geo(self, s, &hsv, &bar);
    if (hsv.h <= 0.0f || hsv.w <= 0.0f) return;
    const float block = 2.0f;
    for (float y = 0.0f; y < hsv.h; y += block) {
        const float hgt = (y + block > hsv.h) ? (hsv.h - y) : block;
        for (float x = 0.0f; x < hsv.w; x += block) {
            const float wid = (x + block > hsv.w) ? (hsv.w - x) : block;
            const float hh = 360.0f * (x + wid * 0.5f) / hsv.w;
            const float ss = 1.0f - (y + hgt * 0.5f) / hsv.h;
            alg_color c{};
            algui_color_hsv_to_rgb(hh, ss, s.value, &c);
            const alg_rect cell{body.x + hsv.x + x, body.y + hsv.y + y, wid, hgt};
            alg_canvas_fill_rect(canvas, &cell, c);
        }
    }
    // 亮度条（一列 2px 行；用当前色相 + 满饱和，能看出"在变亮/变暗"）
    if (bar.w > 0.0f && bar.h > 0.0f) {
        for (float y = 0.0f; y < bar.h; y += block) {
            const float hgt = (y + block > bar.h) ? (bar.h - y) : block;
            const float v = algui_color_value_at_y(&bar, bar.y + y + hgt * 0.5f);
            alg_color c{};
            algui_color_hsv_to_rgb(s.hue, 1.0f, v, &c);
            const alg_rect cell{body.x + bar.x, body.y + bar.y + y, bar.w, hgt};
            alg_canvas_fill_rect(canvas, &cell, c);
        }
    }
    // 由当前颜色反查十字标位置，hsv_marker_xy 与 hsv_at_xy 互逆。
    float mx = 0.0f, my = 0.0f;
    if (algui_color_hsv_marker_xy(&hsv, s.hue, s.sat, &mx, &my) == 1) {
        const alg_rect outer{body.x + mx - 5.0f, body.y + my - 5.0f, 10.0f, 10.0f};
        const alg_rect inner{body.x + mx - 3.8f, body.y + my - 3.8f, 7.6f, 7.6f};
        alg_canvas_stroke_round_rect(canvas, &outer, 5.0f, alg_color{20, 22, 30, 220}, 1.4f);
        alg_canvas_stroke_round_rect(canvas, &inner, 3.8f, alg_color{255, 255, 255, 245}, 1.4f);
    }
    if (bar.w > 0.0f && bar.h > 0.0f) {
        const float by = algui_color_value_marker_y(&bar, s.value);
        const alg_rect mark{body.x + bar.x - 2.0f, body.y + by - 2.5f, bar.w + 4.0f, 5.0f};
        alg_canvas_fill_round_rect(canvas, &mark, 2.5f, alg_color{255, 255, 255, 245});
        alg_canvas_stroke_round_rect(canvas, &mark, 2.5f, alg_color{28, 32, 44, 210}, 1.0f);
    }
}

/// 从颜色同步 hue/value（选中色块后十字标要跟着走）
void palette_sync_hsv_from(ColorPaletteState& s, alg_color c) {
    float h = 0.0f, sat = 0.0f, v = 0.0f;
    algui_color_rgb_to_hsv(c, &h, &sat, &v);
    s.hue = h;
    s.sat = sat;
    s.value = v > 0.02f ? v : 0.02f;      // v=0（黑）时给个下限，免得十字标钉在角上
}

void palette_notify(alg_widget self, ColorPaletteState& s) {
    if (s.on_change != nullptr && s.index >= 0 && s.index < static_cast<int32_t>(s.colors.size())) {
        s.on_change(self, s.colors[static_cast<size_t>(s.index)], s.user);
    }
}

// 拖动 HSV 面板或亮度条时直接通知颜色值，不依赖色块索引。
void palette_notify_color(alg_widget self, ColorPaletteState& s, alg_color c) {
    if (s.on_change != nullptr) {
        s.on_change(self, c, s.user);
    }
}

void palette_init_springs(ColorPaletteState& s) {
    alg_spring_init(&s.ring_x, 0.0f, 0.24f, 0.62f);
    alg_spring_init(&s.ring_y, 0.0f, 0.24f, 0.62f);
    alg_spring_init(&s.ring_scale, 1.0f, 0.22f, 0.48f);
    alg_spring_init(&s.ring_alpha, 0.0f, 0.16f, 0.90f);
    s.ring_target_idx = -1;
    s.ring_color_idx = -1;
    s.ring_initialized = false;
}

void palette_ensure_swatch_springs(ColorPaletteState& s) {
    const size_t n = s.colors.size();
    if (s.swatch_scales.size() != n) {
        s.swatch_scales.resize(n);
        for (size_t i = 0; i < n; ++i) {
            alg_spring_init(&s.swatch_scales[i], 1.0f, 0.14f, 0.78f);
        }
    }
}

void palette_sync_springs(alg_widget self, ColorPaletteState& s, bool snap_only) {
    palette_ensure_swatch_springs(s);
    const int32_t n = static_cast<int32_t>(s.colors.size());
    for (int32_t i = 0; i < n; ++i) {
        const float want = (i == s.hover) ? 1.12f : 1.0f;
        if (snap_only) alg_spring_snap(&s.swatch_scales[static_cast<size_t>(i)], want);
        else alg_spring_set_target(&s.swatch_scales[static_cast<size_t>(i)], want);
    }
    const int32_t active = (s.index >= 0 && s.index < n) ? s.index : -1;
    if (active >= 0) {
        const alg_rect cell = palette_cell(self, active);
        const float tx = cell.x + cell.w * 0.5f;
        const float ty = cell.y + cell.h * 0.5f;
        s.ring_color_idx = active;
        if (snap_only || !s.ring_initialized) {
            alg_spring_snap(&s.ring_x, tx);
            alg_spring_snap(&s.ring_y, ty);
            alg_spring_snap(&s.ring_scale, 1.0f);
            alg_spring_snap(&s.ring_alpha, 1.0f);
            s.ring_target_idx = active;
            s.ring_initialized = true;
        } else {
            if (s.ring_alpha.value < 0.05f) {
                alg_spring_snap(&s.ring_x, tx);
                alg_spring_snap(&s.ring_y, ty);
            } else {
                alg_spring_set_target(&s.ring_x, tx);
                alg_spring_set_target(&s.ring_y, ty);
            }
            if (active != s.ring_target_idx) {
                alg_spring_set_target(&s.ring_scale, 1.0f);
                alg_spring_impulse(&s.ring_scale, 3.2f);
                s.ring_target_idx = active;
            }
            alg_spring_set_target(&s.ring_alpha, 1.0f);
        }
    } else {
        if (snap_only || !s.ring_initialized) {
            alg_spring_snap(&s.ring_scale, 1.0f);
            alg_spring_snap(&s.ring_alpha, 0.0f);
            s.ring_target_idx = -1;
            s.ring_initialized = true;
        } else {
            alg_spring_set_target(&s.ring_alpha, 0.0f);
            s.ring_target_idx = -1;
        }
    }
}

int32_t ALG_CALL color_palette_proc(alg_widget self, int32_t event,
                                    const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ColorPaletteState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            // 状态含 std::vector：必须在内核清零的裸内存上 placement new，
            // 并在 ALG_WE_DESTROY 显式析构，避免 UB 与堆泄漏。
            new (state) ColorPaletteState{};
            state->magic = kColorPaletteMagic;
            palette_init_springs(*state);
            return 1;

        case ALG_WE_DESTROY:
            if (state->magic == kColorPaletteMagic) {
                state->magic = 0;
                state->~ColorPaletteState();
            }
            return 1;

        case ALG_WE_TICK: {
            if (!state->ring_initialized) return 0;
            const float dt = info != nullptr ? std::max(0.0f, info->delta) : 0.0f;
            bool moving = false;
            bool stepped = false;
            auto step_one = [&](alg_spring& sp) {
                if (alg_spring_is_active(&sp) != 0) {
                    stepped = true;
                    if (alg_spring_step(&sp, dt) != 0) moving = true;
                }
            };
            step_one(state->ring_x);
            step_one(state->ring_y);
            step_one(state->ring_scale);
            step_one(state->ring_alpha);
            for (auto& sp : state->swatch_scales) {
                step_one(sp);
            }
            if (stepped) alg_widget_invalidate(self);
            if (moving) {
                alg_widget_request_frame(self, 16.0f);
                return 1;
            }
            return 0;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const float sw = palette_sw_w(self), sh = palette_sw_h(self);
            const float gap = palette_gap(self);
            const alg_color ring_style_c = alg_widget_style_color(self, ALGUI_STYLE_COLORPAL_RING,
                                                                  kPaletteRing, ALG_STYLE_ANY_STATE);
            const alg_color hover_c = alg_widget_style_color(self, ALGUI_STYLE_COLORPAL_HOVER,
                                                             kPaletteHover, ALG_STYLE_ANY_STATE);
            const alg_color border_c = alg_widget_style_color(self, ALGUI_STYLE_COLORPAL_BORDER,
                                                              alg_color{0, 0, 0, 0},
                                                              ALG_STYLE_ANY_STATE);
            const float ring_w = style_num(self, ALGUI_STYLE_COLORPAL_RING_W, 2.0f);
            const bool dark_bg = cpal_is_dark_surface(self);
            const bool custom_ring = (ring_style_c.r != kPaletteRing.r || ring_style_c.g != kPaletteRing.g ||
                                      ring_style_c.b != kPaletteRing.b || ring_style_c.a != kPaletteRing.a);

            palette_ensure_swatch_springs(*state);
            if (!state->ring_initialized) {
                palette_sync_springs(self, *state, true);
            }

            const int32_t count = static_cast<int32_t>(state->colors.size());
            for (int32_t i = 0; i < count; ++i) {
                alg_rect cell = palette_cell(self, i);
                cell.x += body.x;                     // 局部 → 窗口（绘制要窗口坐标）
                cell.y += body.y;
                const float cx = cell.x + cell.w * 0.5f;
                const float cy = cell.y + cell.h * 0.5f;
                const bool chosen = (i == state->index);
                const bool hovered = (i == state->hover);
                const alg_color sw_c = state->colors[static_cast<size_t>(i)];
                const float sc = clamp_float(state->swatch_scales[static_cast<size_t>(i)].value,
                                             0.90f, 1.24f);
                const float min_side = std::min(cell.w, cell.h);
                const float base_ins = std::min(1.5f, min_side * 0.12f);
                const float ins = chosen ? (base_ins * 0.65f) : base_ins;
                const alg_rect sw_rc{cell.x + ins, cell.y + ins,
                                     std::max(2.0f, cell.w - ins * 2.0f),
                                     std::max(2.0f, cell.h - ins * 2.0f)};
                const float sw_rad = std::min(sw_rc.w, sw_rc.h) * 0.5f;

                if (sc > 1.02f) {
                    const float lift = clamp_float((sc - 1.0f) / 0.12f, 0.0f, 1.0f);
                    const alg_rect sh_rc{cx - sw_rc.w * sc * 0.5f, cy - sw_rc.h * sc * 0.5f + 1.4f,
                                         sw_rc.w * sc, sw_rc.h * sc};
                    alg_canvas_fill_round_rect(canvas, &sh_rc, std::min(sh_rc.w, sh_rc.h) * 0.5f,
                                               alg_color{0, 0, 0, static_cast<uint8_t>((dark_bg ? 68.0f : 34.0f) * lift)});
                }

                alg_canvas_push_scale(canvas, sc, sc, cx, cy);
                alg_canvas_fill_round_rect(canvas, &sw_rc, sw_rad, sw_c);
                if (border_c.a > 0) {
                    alg_canvas_stroke_round_rect(canvas, &sw_rc, sw_rad, border_c, 1.0f);
                } else {
                    const float lum = cpal_luma(sw_c);
                    const alg_color rim = dark_bg
                        ? alg_color{255, 255, 255, static_cast<uint8_t>(lum < 50.0f ? 78 : 30)}
                        : alg_color{0, 0, 0, static_cast<uint8_t>(lum > 210.0f ? 62 : 28)};
                    alg_canvas_stroke_round_rect(canvas, &sw_rc, sw_rad, rim, 1.0f);
                }
                if (chosen) {
                    const float dot_r = clamp_float(min_side * 0.16f, 2.0f, 3.0f);
                    const alg_rect dot_rc{cx - dot_r, cy - dot_r, dot_r * 2.0f, dot_r * 2.0f};
                    alg_canvas_fill_ellipse(canvas, &dot_rc, cpal_center_dot_color(sw_c));
                }
                alg_canvas_pop_scale(canvas);

                if (hovered && !chosen) {
                    const float hpad = 0.8f;
                    const alg_rect hring{cell.x - hpad, cell.y - hpad,
                                         cell.w + hpad * 2.0f, cell.h + hpad * 2.0f};
                    const float hrad = std::min(hring.w, hring.h) * 0.5f;
                    alg_canvas_stroke_round_rect(canvas, &hring, hrad, cpal_with_alpha(hover_c, 0.72f), 1.25f);
                }
            }

            // 选中环的位置随选项变化。
            const float r_alpha = clamp_float(state->ring_alpha.value, 0.0f, 1.0f);
            if (r_alpha > 0.02f && count > 0) {
                const int32_t cidx = (state->index >= 0 && state->index < count)
                    ? state->index
                    : ((state->ring_color_idx >= 0 && state->ring_color_idx < count)
                        ? state->ring_color_idx : -1);
                alg_color rc_col = ring_style_c;
                if (!custom_ring && cidx >= 0) {
                    rc_col = cpal_ring_color(state->colors[static_cast<size_t>(cidx)], ring_style_c, dark_bg);
                }
                rc_col = cpal_with_alpha(rc_col, r_alpha);
                const float rx = body.x + state->ring_x.value;
                const float ry = body.y + state->ring_y.value;
                const float rsc = clamp_float(state->ring_scale.value, 0.84f, 1.24f);
                const float extra = std::min(gap * 0.65f, ring_w * 1.4f);
                const float rw = sw + extra;
                const float rh = sh + extra;
                const float rrad = std::min(rw, rh) * 0.5f;
                alg_canvas_push_scale(canvas, rsc, rsc, rx, ry);
                const alg_rect ring{rx - rw * 0.5f, ry - rh * 0.5f, rw, rh};
                alg_canvas_stroke_round_rect(canvas, &ring, rrad, rc_col, ring_w);
                alg_canvas_pop_scale(canvas);
            }

            palette_paint_hsv(self, *state, canvas, body);      // HSV 区 + 亮度条 + 十字标

            // 底部空间足够时显示十六进制色值。
            const float pad = palette_pad(self);
            const int32_t cols = palette_cols(self);
            const int32_t rows = count > 0 ? (count + cols - 1) / cols : 0;
            const float grid_h = rows > 0
                ? static_cast<float>(rows) * sh + static_cast<float>(rows - 1) * gap
                : 0.0f;
            alg_rect hsv{}, bar{};
            palette_hsv_geo(self, *state, &hsv, &bar);
            const float content_bottom_local = (hsv.h > 0.0f) ? (hsv.y + hsv.h) : (pad + grid_h);
            const float footer_y = body.y + content_bottom_local + 7.0f;
            const float footer_avail = (body.y + body.h - pad) - footer_y;
            if (footer_avail >= 22.0f && body.w >= 110.0f) {
                alg_color preview_c{};
                if (state->hover >= 0 && state->hover < count) {
                    preview_c = state->colors[static_cast<size_t>(state->hover)];
                } else if (state->index >= 0 && state->index < count) {
                    preview_c = state->colors[static_cast<size_t>(state->index)];
                } else {
                    algui_color_hsv_to_rgb(state->hue, state->sat, state->value, &preview_c);
                }
                const float pill_h = std::min(22.0f, footer_avail);
                const float cy = footer_y + pill_h * 0.5f;
                const float dot_r = 7.0f;
                const float dot_cx = body.x + pad + dot_r + 2.0f;
                const alg_rect dot_rc{dot_cx - dot_r, cy - dot_r, dot_r * 2.0f, dot_r * 2.0f};
                const alg_color dot_ring_c = cpal_ring_color(preview_c, ring_style_c, dark_bg);
                const float dr = dot_r + 2.0f;
                const alg_rect dr_rc{dot_cx - dr, cy - dr, dr * 2.0f, dr * 2.0f};
                alg_canvas_stroke_round_rect(canvas, &dr_rc, dr, cpal_with_alpha(dot_ring_c, 0.52f), 1.2f);
                alg_canvas_fill_ellipse(canvas, &dot_rc, preview_c);

                char hex_buf[16];
                std::snprintf(hex_buf, sizeof(hex_buf), "#%02X%02X%02X",
                              static_cast<unsigned>(preview_c.r),
                              static_cast<unsigned>(preview_c.g),
                              static_cast<unsigned>(preview_c.b));
                const float pill_w = std::min(82.0f, std::max(64.0f, body.w - pad * 2.0f - dot_r * 2.0f - 14.0f));
                const alg_rect pill_rc{body.x + body.w - pad - pill_w, cy - pill_h * 0.5f, pill_w, pill_h};
                const alg_color ptint = cpal_pill_tint_color(preview_c, dark_bg);
                const alg_color ptxt = cpal_pill_text_color(preview_c, dark_bg);
                alg_canvas_fill_round_rect(canvas, &pill_rc, pill_h * 0.5f,
                                           cpal_with_alpha(ptint, dark_bg ? 0.22f : 0.14f));
                alg_canvas_stroke_round_rect(canvas, &pill_rc, pill_h * 0.5f,
                                             cpal_with_alpha(ptint, dark_bg ? 0.66f : 0.58f), 1.0f);
                alg_canvas_draw_text_sized(canvas, self, hex_buf, &pill_rc, ptxt,
                                           ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.0f);
            }
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            const int32_t hit = algui_color_palette_hit_at(self, info->x, info->y);
            if (hit >= 0) {
                state->index = hit;
                palette_sync_hsv_from(*state, state->colors[static_cast<size_t>(hit)]);
                palette_sync_springs(self, *state, false);
                alg_widget_request_frame(self, 16.0f);
                palette_notify(self, *state);
                alg_widget_invalidate(self);
                return 1;
            }
            // 在色块外拖动时，按命中的颜色区域实时更新预览。
            alg_rect hsv{}, bar{};
            palette_hsv_geo(self, *state, &hsv, &bar);
            if (palette_hsv_h(self) > 0.0f && bar.w > 0.0f && info->x >= bar.x &&
                info->x <= bar.x + bar.w && info->y >= bar.y && info->y <= bar.y + bar.h) {
                state->value = algui_color_value_at_y(&bar, info->y);
                state->drag_hsv = 1;
                alg_color c{};
                algui_color_hsv_to_rgb(state->hue, state->sat, state->value, &c);
                state->index = -1;
                palette_sync_springs(self, *state, false);
                alg_widget_request_frame(self, 16.0f);
                palette_notify_color(self, *state, c);      // 索引已清为 -1，只能通知颜色值
                alg_widget_invalidate(self);
                return 1;
            }
            if (palette_hsv_h(self) > 0.0f && info->x >= hsv.x && info->x <= hsv.x + hsv.w &&
                info->y >= hsv.y && info->y <= hsv.y + hsv.h) {
                state->hue = 360.0f * (info->x - hsv.x) / hsv.w;
                state->sat = 1.0f - (info->y - hsv.y) / hsv.h;
                state->drag_hsv = 1;
                state->index = -1;
                palette_sync_springs(self, *state, false);
                alg_widget_request_frame(self, 16.0f);
                alg_color c{};
                algui_color_hsv_to_rgb(state->hue, state->sat, state->value, &c);
                palette_notify_color(self, *state, c);
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }

        case ALG_WE_POINTER_UP:
            state->drag_hsv = 0;
            return 0;

        case ALG_WE_POINTER_MOVE: {
            const int32_t hit = algui_color_palette_hit_at(self, info->x, info->y);
            if (hit != state->hover) {
                state->hover = hit;
                palette_sync_springs(self, *state, false);
                alg_widget_request_frame(self, 16.0f);
                alg_widget_invalidate(self);
            }
            if (state->drag_hsv == 1) {                 // 拖着走：实时预览（不松手也回调）
                alg_rect hsv{}, bar{};
                palette_hsv_geo(self, *state, &hsv, &bar);
                const bool in_bar = bar.w > 0.0f && info->x >= bar.x && info->x <= bar.x + bar.w;
                if (in_bar) {
                    state->value = algui_color_value_at_y(&bar, info->y);
                } else {
                    state->hue = 360.0f * std::max(0.0f, std::min(hsv.w, info->x - hsv.x)) / hsv.w;
                    state->sat = 1.0f - std::max(0.0f, std::min(hsv.h, info->y - hsv.y)) / hsv.h;
                }
                alg_color c{};
                algui_color_hsv_to_rgb(state->hue, state->sat, state->value, &c);
                palette_notify_color(self, *state, c);      // 拖动：实时预览同样报颜色
                alg_widget_invalidate(self);
                return 1;
            }
            return hit >= 0 ? 1 : 0;
        }

        case ALG_WE_POINTER_LEAVE:
            if (state->hover >= 0) {
                state->hover = -1;
                palette_sync_springs(self, *state, false);
                alg_widget_request_frame(self, 16.0f);
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_KEY_DOWN: {
            const int32_t n = static_cast<int32_t>(state->colors.size());
            if (n <= 0) return 0;
            const int32_t cols = palette_cols(self);
            int32_t idx = state->index;
            if (idx < 0) idx = 0;
            int32_t next = idx;
            switch (info->key) {
                case ALG_KEY_LEFT: next = idx - 1; break;
                case ALG_KEY_RIGHT: next = idx + 1; break;
                case ALG_KEY_UP: next = idx - cols; break;
                case ALG_KEY_DOWN: next = idx + cols; break;
                case ALG_KEY_HOME: next = idx - (idx % cols); break;
                case ALG_KEY_END: next = idx - (idx % cols) + cols - 1; break;
                case ALG_KEY_ENTER: palette_notify(self, *state); return 1;
                default: return 0;
            }
            if (next < 0) next = 0;
            if (next >= n) next = n - 1;
            if (next != state->index) {
                state->index = next;
                palette_sync_springs(self, *state, false);
                alg_widget_request_frame(self, 16.0f);
                alg_widget_invalidate(self);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// 取色字段在弹层打开后预览新颜色，取消时恢复原值。
constexpr uint32_t kColorPickerMagic = 0x43504B52u;      // 'CPKR'

struct ColorPickerState {
    uint32_t magic = 0;
    alg_color color{0, 0, 0, 255};
    alg_color opened_color{0, 0, 0, 255};    // 打开时的原色（取消要还原到这个）
    int32_t opened_none = 0;
    int32_t none = 0;                        // "无颜色"（清除）状态
    int32_t allow_none = 0;
    int32_t open = 0;
    int32_t hovered = 0;
    alg_spring hover_spring{};               // 悬停动画约 140ms，收敛后停止。
    alg_widget popup =  0;             // 弹层内容容器（algui_popup_open 给的）
    alg_widget palette =  0;           // 弹层里的色板
    algui_color_picker_fn on_change = nullptr;
    algui_color_picker_fn on_commit = nullptr;
    void* user = nullptr;
};

/// 色板回调（弹层里那个）：把颜色灌回字段 ⇒ 实时预览（user 就是字段自己）
void ALG_CALL picker_from_palette(alg_widget /*palette*/, alg_color color, void* user) {
    alg_widget self = alg_widget_from_user(user);
    if (self != 0) {
        (void)algui_color_picker_set_color(self, color);
    }
}

ColorPickerState* picker_of(alg_widget widget) {
    auto* s = static_cast<ColorPickerState*>(alg_widget_user_data(widget));
    return (s != nullptr && s->magic == kColorPickerMagic) ? s : nullptr;
}

void picker_change(alg_widget self, ColorPickerState& s) {
    if (s.on_change != nullptr) s.on_change(self, s.color, s.user);
}

int32_t ALG_CALL color_picker_proc(alg_widget self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ColorPickerState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kColorPickerMagic;      // 状态是清零分配的 ⇒ 逐个显式复位
            state->color = alg_color{0, 0, 0, 255};
            state->opened_color = state->color;
            state->none = 0;
            state->allow_none = 0;
            state->open = 0;
            state->hovered = 0;
            alg_spring_init(&state->hover_spring, 0.0f, 0.14f, 0.78f);
            state->popup = 0;
            state->palette = 0;
            state->on_change = nullptr;
            state->on_commit = nullptr;
            state->user = nullptr;
            return 1;

        case ALG_WE_TICK: {
            if (alg_spring_is_active(&state->hover_spring) == 0) return 0;
            const float dt = info != nullptr ? std::max(0.0f, info->delta) : 0.0f;
            const int32_t moving = alg_spring_step(&state->hover_spring, dt);
            alg_widget_invalidate(self);
            if (moving != 0) {
                alg_widget_request_frame(self, 16.0f);
                return 1;
            }
            return 0;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const alg_color border = alg_widget_style_color(self, ALGUI_STYLE_COLORPICK_BORDER,
                                                           alg_color{150, 158, 172, 255},
                                                           ALG_STYLE_ANY_STATE);
            const float inset = style_num(self, ALGUI_STYLE_COLORPICK_INSET, 3.0f);
            const alg_rect field{body.x, body.y, body.w, body.h};
            const float rad = std::min(6.0f, std::min(field.w, field.h) * 0.35f);
            const float ht = clamp_float(state->hover_spring.value, 0.0f, 1.0f);
            const bool dark_bg = cpal_is_dark_surface(self);
            const alg_color accent_c = cpal_ring_color(state->color, kPaletteRing, dark_bg);

            if (state->none != 0) {
                // 无颜色 = 棋盘格（圆角裁剪，成对 push/pop）
                const alg_color a = alg_widget_style_color(self, ALGUI_STYLE_COLORPICK_NONE_A,
                                                           alg_color{246, 247, 249, 255},
                                                           ALG_STYLE_ANY_STATE);
                const alg_color b = alg_widget_style_color(self, ALGUI_STYLE_COLORPICK_NONE_B,
                                                           alg_color{214, 218, 226, 255},
                                                           ALG_STYLE_ANY_STATE);
                const float cell = 4.0f;
                alg_canvas_push_clip_round_rect(canvas, &field, rad);
                for (float y = 0.0f; y < field.h; y += cell) {
                    for (float x = 0.0f; x < field.w; x += cell) {
                        const int32_t cx = static_cast<int32_t>(x / cell);
                        const int32_t cy = static_cast<int32_t>(y / cell);
                        const alg_rect c{field.x + x, field.y + y,
                                         std::min(cell, field.w - x), std::min(cell, field.h - y)};
                        alg_canvas_fill_rect(canvas, &c, ((cx + cy) & 1) ? b : a);
                    }
                }
                alg_canvas_pop_clip(canvas);
            } else if (field.w >= 92.0f && field.h >= 20.0f) {
                // 宽字段显示色点和十六进制色值。
                const alg_color ptint = cpal_pill_tint_color(state->color, dark_bg);
                const alg_color ptxt = cpal_pill_text_color(state->color, dark_bg);
                alg_canvas_fill_round_rect(canvas, &field, rad,
                                           cpal_with_alpha(ptint, (dark_bg ? 0.18f : 0.11f) + 0.06f * ht));
                const float cy = field.y + field.h * 0.5f;
                const float dot_r = std::min(6.5f, std::max(4.5f, (field.h - 10.0f) * 0.5f));
                const float dot_cx = field.x + 8.0f + dot_r;
                const float sc = 1.0f + 0.08f * ht;
                alg_canvas_push_scale(canvas, sc, sc, dot_cx, cy);
                const float orad = dot_r + 1.8f;
                const alg_rect outer_rc{dot_cx - orad, cy - orad, orad * 2.0f, orad * 2.0f};
                alg_canvas_stroke_round_rect(canvas, &outer_rc, orad,
                                             cpal_with_alpha(accent_c, 0.48f + 0.35f * ht), 1.2f);
                const alg_rect dot_rc{dot_cx - dot_r, cy - dot_r, dot_r * 2.0f, dot_r * 2.0f};
                alg_canvas_fill_ellipse(canvas, &dot_rc, state->color);
                alg_canvas_pop_scale(canvas);

                char hex_buf[16];
                std::snprintf(hex_buf, sizeof(hex_buf), "#%02X%02X%02X",
                              static_cast<unsigned>(state->color.r),
                              static_cast<unsigned>(state->color.g),
                              static_cast<unsigned>(state->color.b));
                const float tx = dot_cx + dot_r + 7.0f;
                const alg_rect tr{tx, field.y, std::max(0.0f, field.x + field.w - tx - 6.0f), field.h};
                alg_canvas_draw_text_sized(canvas, self, hex_buf, &tr, ptxt,
                                           ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 10.5f);
            } else {
                // 紧凑模式下只绘制色块。
                const alg_rect swatch{field.x + inset, field.y + inset,
                                      std::max(0.0f, field.w - inset * 2.0f),
                                      std::max(0.0f, field.h - inset * 2.0f)};
                const float inner_rad = std::max(2.0f, std::min(rad - inset * 0.45f,
                                                                std::min(swatch.w, swatch.h) * 0.5f));
                const float cx = swatch.x + swatch.w * 0.5f;
                const float cy = swatch.y + swatch.h * 0.5f;
                const float sc = 1.0f + 0.04f * ht;
                alg_canvas_push_scale(canvas, sc, sc, cx, cy);
                alg_canvas_fill_round_rect(canvas, &swatch, inner_rad, state->color);
                const float lum = cpal_luma(state->color);
                const alg_color rim = dark_bg
                    ? alg_color{255, 255, 255, static_cast<uint8_t>(lum < 50.0f ? 70 : 28)}
                    : alg_color{0, 0, 0, static_cast<uint8_t>(lum > 210.0f ? 58 : 24)};
                alg_canvas_stroke_round_rect(canvas, &swatch, inner_rad, rim, 1.0f);
                alg_canvas_pop_scale(canvas);
            }

            // 悬停或展开时，外描边渐变为当前色。
            const alg_rect br{field.x + 0.5f, field.y + 0.5f,
                              std::max(0.0f, field.w - 1.0f), std::max(0.0f, field.h - 1.0f)};
            const float emphasis = (state->open != 0) ? 1.0f : (0.55f * ht);
            const alg_color bcol = emphasis > 0.01f
                ? blend_color(border, state->none != 0 ? kPaletteRing : accent_c, emphasis)
                : border;
            alg_canvas_stroke_round_rect(canvas, &br, rad, bcol, state->open != 0 ? 1.5f : 1.0f);
            return 1;
        }

        case ALG_WE_POINTER_MOVE:
            if (state->hovered == 0) {
                state->hovered = 1;
                alg_spring_set_target(&state->hover_spring, 1.0f);
                alg_widget_request_frame(self, 16.0f);
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_LEAVE:
            if (state->hovered != 0) {
                state->hovered = 0;
                alg_spring_set_target(&state->hover_spring, 0.0f);
                alg_widget_request_frame(self, 16.0f);
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN:
            // 单击切换展开状态。
            if (state->open == 0 || !algui_popup_is_open(self)) {
                (void)algui_color_picker_open(self);
            } else {
                (void)algui_color_picker_close(self, 0);       // 点回去 = 提交
            }
            return 1;

        case ALG_WE_KEY_DOWN:
            if (state->open == 0) return 0;
            if (info->key == ALG_KEY_ESCAPE) {
                (void)algui_color_picker_close(self, 1);        // 取消 ⇒ 回滚
                return 1;
            }
            if (info->key == ALG_KEY_ENTER) {
                (void)algui_color_picker_close(self, 0);        // 提交
                return 1;
            }
            return 0;

        default:
            return 0;
    }
}

bool register_color_class(alg_engine engine, const char* name, uint32_t user_data_size,
                          alg_widget_proc proc, int32_t cursor) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = name;
    cls.user_data_size = user_data_size;
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = cursor;
    cls.proc = proc;
    cls.user = nullptr;
    return algui_register_scroll_host(engine, &cls, nullptr) != 0;
}

} // namespace

extern "C" {

// HSV 颜色转换。取色面板分别控制色相、饱和度和明度。
int32_t ALG_CALL algui_color_hsv_to_rgb(float h, float s, float v, alg_color* out) {
    if (out == nullptr) return 0;
    // h 取模到 [0,360)：负数也要正着走（fmod 对负数是负的，先 +360 再模一次）
    h = std::fmod(std::fmod(h, 360.0f) + 360.0f, 360.0f);
    s = clamp_float(s, 0.0f, 1.0f);
    v = clamp_float(v, 0.0f, 1.0f);
    const float c = v * s;
    const float x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
    const float m = v - c;
    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (h < 60.0f) { r = c; g = x; }
    else if (h < 120.0f) { r = x; g = c; }
    else if (h < 180.0f) { g = c; b = x; }
    else if (h < 240.0f) { g = x; b = c; }
    else if (h < 300.0f) { r = x; b = c; }
    else { r = c; b = x; }
    auto to8 = [](float f) {
        const float v255 = f * 255.0f + 0.5f;              // 四舍五入（不是截断）
        return static_cast<uint8_t>(v255 < 0.0f ? 0.0f : (v255 > 255.0f ? 255.0f : v255));
    };
    out->r = to8(r + m);
    out->g = to8(g + m);
    out->b = to8(b + m);
    out->a = 255;                                           // HSV 不带透明度：给不透明
    return 1;
}

int32_t ALG_CALL algui_color_rgb_to_hsv(alg_color in, float* h, float* s, float* v) {
    const float r = static_cast<float>(in.r) / 255.0f;
    const float g = static_cast<float>(in.g) / 255.0f;
    const float b = static_cast<float>(in.b) / 255.0f;
    const float mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    const float mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    const float d = mx - mn;
    float hh = 0.0f;
    if (d > 0.0f) {
        if (mx == r) {
            hh = 60.0f * std::fmod((g - b) / d, 6.0f);
        } else if (mx == g) {
            hh = 60.0f * ((b - r) / d + 2.0f);
        } else {
            hh = 60.0f * ((r - g) / d + 4.0f);
        }
        if (hh < 0.0f) hh += 360.0f;                        // 红色区间可能产生负角度
    }
    if (h != nullptr) *h = hh;
    if (s != nullptr) *s = mx > 0.0f ? d / mx : 0.0f;        // 黑：饱和度定义成 0
    if (v != nullptr) *v = mx;
    return 1;
}

int32_t ALG_CALL algui_color_parse(const char* text, alg_color* out) {
    if (text == nullptr || out == nullptr) return 0;
    const char* p = text;
    if (*p == '#') ++p;                                     // # 可省
    const size_t n = std::strlen(p);
    uint32_t digits[8] = {0};
    if (n != 3 && n != 6 && n != 8) return 0;               // 只接受这三种长度
    for (size_t i = 0; i < n; ++i) {
        const int32_t d = color_hex_digit(p[i]);
        if (d < 0) return 0;                                // 有非十六进制字符 ⇒ 非法（不猜）
        digits[i] = static_cast<uint32_t>(d);
    }
    alg_color c{};
    if (n == 3) {                                           // #RGB ⇒ 每位扩成两位（×17）
        c.r = static_cast<uint8_t>(digits[0] * 17);
        c.g = static_cast<uint8_t>(digits[1] * 17);
        c.b = static_cast<uint8_t>(digits[2] * 17);
        c.a = 255;
    } else if (n == 6) {
        c.r = static_cast<uint8_t>(digits[0] * 16 + digits[1]);
        c.g = static_cast<uint8_t>(digits[2] * 16 + digits[3]);
        c.b = static_cast<uint8_t>(digits[4] * 16 + digits[5]);
        c.a = 255;
    } else {                                                // #AARRGGBB
        c.a = static_cast<uint8_t>(digits[0] * 16 + digits[1]);
        c.r = static_cast<uint8_t>(digits[2] * 16 + digits[3]);
        c.g = static_cast<uint8_t>(digits[4] * 16 + digits[5]);
        c.b = static_cast<uint8_t>(digits[6] * 16 + digits[7]);
    }
    *out = c;
    return 1;
}

int32_t ALG_CALL algui_color_format(alg_color c, char* buf, int32_t cap) {
    if (buf == nullptr || cap < 10) return 0;               // #AARRGGBB + 结尾 0 = 10
    const char* hex = "0123456789ABCDEF";                   // 统一输出大写
    const uint8_t bytes[4] = {c.a, c.r, c.g, c.b};
    buf[0] = '#';
    for (int32_t i = 0; i < 4; ++i) {
        buf[1 + i * 2] = hex[(bytes[i] >> 4) & 0xF];
        buf[2 + i * 2] = hex[bytes[i] & 0xF];
    }
    buf[9] = '\0';
    return 9;
}

int32_t ALG_CALL algui_color_palette_default(alg_color* out, int32_t cap) {
    if (out == nullptr || cap <= 0) return 0;
    const int32_t cols = 8;
    const int32_t rows = 6;
    int32_t n = 0;
    for (int32_t row = 0; row < rows && n < cap; ++row) {
        // 色相沿行均匀（8 段），亮度/饱和度沿列（6 档：从"顶部实色"到"底部浅色"）
        for (int32_t col = 0; col < cols && n < cap; ++col) {
            const float h = 360.0f * static_cast<float>(col) / static_cast<float>(cols);
            const float v = 1.0f - 0.12f * static_cast<float>(row);
            const float s = row < 3 ? 1.0f : 1.0f - 0.18f * static_cast<float>(row - 3);
            alg_color c{};
            algui_color_hsv_to_rgb(h, s, v, &c);
            c.a = 255;
            out[n++] = c;
        }
    }
    return n;
}

int32_t ALG_CALL algui_color_palette_cell_rect(float origin_x, float origin_y, int32_t cols,
                                               float swatch_w, float swatch_h, float gap,
                                               int32_t index, alg_rect* out_rect) {
    if (out_rect == nullptr || index < 0) return 0;
    const int32_t c = color_palette_cols_or_default(cols);
    const int32_t col = index % c;
    const int32_t row = index / c;
    out_rect->x = origin_x + static_cast<float>(col) * (swatch_w + gap);
    out_rect->y = origin_y + static_cast<float>(row) * (swatch_h + gap);
    out_rect->w = swatch_w;
    out_rect->h = swatch_h;
    return 1;
}

int32_t ALG_CALL algui_color_palette_hit(float origin_x, float origin_y, int32_t cols,
                                         float swatch_w, float swatch_h, float gap, int32_t count,
                                         float x, float y) {
    if (count <= 0 || swatch_w <= 0.0f || swatch_h <= 0.0f) return -1;
    const int32_t c = color_palette_cols_or_default(cols);
    const float step_x = swatch_w + gap;
    const float step_y = swatch_h + gap;
    const float rx = x - origin_x;
    const float ry = y - origin_y;
    if (rx < 0.0f || ry < 0.0f) return -1;                       // 网格左上角之外
    const int32_t col = static_cast<int32_t>(std::floor(rx / step_x));
    const int32_t row = static_cast<int32_t>(std::floor(ry / step_y));
    if (col >= c) return -1;
    // 缝里不算命中：块内才认（否则"点在缝上"会选中相邻块，看着像错一块）
    if (rx - static_cast<float>(col) * step_x > swatch_w) return -1;
    if (ry - static_cast<float>(row) * step_y > swatch_h) return -1;
    const int32_t index = row * c + col;
    return index < count ? index : -1;                           // 末尾不满一行时也不许越界
}

// 公共 ABI：色板
alg_widget ALG_CALL algui_color_palette_create(alg_widget parent, const alg_rect* rect) {
    if (parent == 0 || rect == 0) return 0;
    alg_widget widget = alg_widget_create_ex(parent, ALGUI_CLASS_COLOR_PALETTE, rect);
    if (widget != 0) {
        algui_color_palette_set_colors(widget, nullptr, 0);      // 缺省 = 默认 8×6 色板
    }
    return widget;
}

int32_t ALG_CALL algui_color_palette_set_colors(alg_widget widget, const alg_color* colors,
                                                int32_t n) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return 0;
    s->colors.clear();
    if (colors == nullptr || n <= 0) {
        alg_color tmp[64] = {};
        const int32_t got = algui_color_palette_default(tmp, 64);
        s->colors.assign(tmp, tmp + got);
    } else {
        s->colors.assign(colors, colors + n);
    }
    if (s->index >= static_cast<int32_t>(s->colors.size())) s->index = -1;
    s->swatch_scales.clear();
    palette_ensure_swatch_springs(*s);
    s->ring_initialized = false;
    alg_widget_invalidate(widget);
    return static_cast<int32_t>(s->colors.size());
}

int32_t ALG_CALL algui_color_palette_count(alg_widget widget) {
    ColorPaletteState* s = palette_of(widget);
    return s == nullptr ? 0 : static_cast<int32_t>(s->colors.size());
}

int32_t ALG_CALL algui_color_palette_set_index(alg_widget widget, int32_t index) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return 0;
    if (index < 0 || index >= static_cast<int32_t>(s->colors.size())) {
        s->index = -1;
        if (s->ring_initialized) {
            palette_sync_springs(widget, *s, false);
            alg_widget_request_frame(widget, 16.0f);
        }
        alg_widget_invalidate(widget);
        return 0;
    }
    s->index = index;                       // 程序设置颜色时不触发回调
    if (s->ring_initialized) {
        palette_sync_springs(widget, *s, false);
        alg_widget_request_frame(widget, 16.0f);
    }
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_color_palette_index(alg_widget widget) {
    ColorPaletteState* s = palette_of(widget);
    return s == nullptr ? -1 : s->index;
}

alg_color ALG_CALL algui_color_palette_color(alg_widget widget) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr || s->index < 0 || s->index >= static_cast<int32_t>(s->colors.size())) {
        return alg_color{0, 0, 0, 0};
    }
    return s->colors[static_cast<size_t>(s->index)];
}

int32_t ALG_CALL algui_color_palette_set_color(alg_widget widget, alg_color color) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return -1;
    for (int32_t i = 0; i < static_cast<int32_t>(s->colors.size()); ++i) {
        const alg_color& c = s->colors[static_cast<size_t>(i)];
        if (c.r == color.r && c.g == color.g && c.b == color.b && c.a == color.a) {
            s->index = i;
            if (s->ring_initialized) {
                palette_sync_springs(widget, *s, false);
                alg_widget_request_frame(widget, 16.0f);
            }
            alg_widget_invalidate(widget);
            return i;
        }
    }
    s->index = -1;                          // 没有这个色 ⇒ 清空选中（不"就近选一个"）
    if (s->ring_initialized) {
        palette_sync_springs(widget, *s, false);
        alg_widget_request_frame(widget, 16.0f);
    }
    alg_widget_invalidate(widget);
    return -1;
}

int32_t ALG_CALL algui_color_palette_swatch_rect(alg_widget widget, int32_t index,
                                                 alg_rect* out_rect) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr || out_rect == nullptr || index < 0 ||
        index >= static_cast<int32_t>(s->colors.size())) {
        return 0;
    }
    *out_rect = palette_cell(widget, index);         // 控件局部坐标
    return 1;
}

int32_t ALG_CALL algui_color_palette_hit_at(alg_widget widget, float x, float y) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return -1;
    float ox = 0.0f, oy = 0.0f;
    palette_origin(widget, &ox, &oy);
    // 控件版只是纯函数的薄封装：几何/命中/对外 swatch_rect 共用同一份数学
    return algui_color_palette_hit(ox, oy, palette_cols(widget), palette_sw_w(widget),
                                   palette_sw_h(widget), palette_gap(widget),
                                   static_cast<int32_t>(s->colors.size()), x, y);
}

void ALG_CALL algui_color_palette_on_change(alg_widget widget, algui_color_palette_fn fn,
                                            void* user) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->user = user;
}

// HSV 区 / 亮度条（C3 模型层）：纯映射，绘制/命中/反查共用
int32_t ALG_CALL algui_color_hsv_at_xy(const alg_rect* area, float x, float y, float value,
                                       alg_color* out_color) {
    if (area == nullptr || out_color == nullptr || area->w <= 0.0f || area->h <= 0.0f) return 0;
    const float rx = clamp_float(x, area->x, area->x + area->w);       // 夹进区域（拖到外面也认）
    const float ry = clamp_float(y, area->y, area->y + area->h);
    const float h = 360.0f * (rx - area->x) / area->w;                 // 色相沿 x
    const float s = 1.0f - (ry - area->y) / area->h;                   // 饱和度沿 y（上 1 下 0）
    return algui_color_hsv_to_rgb(h, s, clamp_float(value, 0.0f, 1.0f), out_color);
}

int32_t ALG_CALL algui_color_hsv_marker_xy(const alg_rect* area, float h, float s, float* out_x,
                                           float* out_y) {
    if (area == nullptr || area->w <= 0.0f || area->h <= 0.0f) return 0;
    float hh = std::fmod(h, 360.0f);
    if (hh < 0.0f) hh += 360.0f;
    const float ss = clamp_float(s, 0.0f, 1.0f);
    if (out_x != nullptr) *out_x = area->x + area->w * (hh / 360.0f);
    if (out_y != nullptr) *out_y = area->y + area->h * (1.0f - ss);
    return 1;
}

float ALG_CALL algui_color_value_at_y(const alg_rect* bar, float y) {
    if (bar == nullptr || bar->h <= 0.0f) return 1.0f;
    const float ry = clamp_float(y, bar->y, bar->y + bar->h);
    return 1.0f - (ry - bar->y) / bar->h;                              // 上 1 下 0
}

float ALG_CALL algui_color_value_marker_y(const alg_rect* bar, float value) {
    if (bar == nullptr || bar->h <= 0.0f) return 0.0f;
    return bar->y + bar->h * (1.0f - clamp_float(value, 0.0f, 1.0f));
}

int32_t ALG_CALL algui_color_palette_hsv_rect(alg_widget widget, alg_rect* out_rect) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    if (palette_hsv_h(widget) <= 0.0f) {
        *out_rect = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};                  // 不显示
        return 0;
    }
    palette_hsv_geo(widget, *s, out_rect, nullptr);
    return 1;
}

int32_t ALG_CALL algui_color_palette_value_rect(alg_widget widget, alg_rect* out_rect) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    if (palette_hsv_h(widget) <= 0.0f || palette_value_w(widget) <= 0.0f) {
        *out_rect = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
        return 0;
    }
    palette_hsv_geo(widget, *s, nullptr, out_rect);
    return 1;
}

float ALG_CALL algui_color_palette_value(alg_widget widget) {
    ColorPaletteState* s = palette_of(widget);
    return s == nullptr ? 1.0f : clamp_float(s->value, 0.0f, 1.0f);
}

int32_t ALG_CALL algui_color_palette_set_value(alg_widget widget, float value) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return 0;
    s->value = clamp_float(value, 0.0f, 1.0f);
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_color_palette_hsv_hit(alg_widget widget, float x, float y,
                                             alg_color* out_color) {
    ColorPaletteState* s = palette_of(widget);
    if (s == nullptr) return 0;
    alg_rect hsv{}, bar{};
    palette_hsv_geo(widget, *s, &hsv, &bar);
    if (palette_hsv_h(widget) <= 0.0f) return 0;
    const bool in_hsv = x >= hsv.x && x <= hsv.x + hsv.w && y >= hsv.y && y <= hsv.y + hsv.h;
    if (in_hsv) {
        if (out_color != nullptr) {
            algui_color_hsv_at_xy(&hsv, x, y, s->value, out_color);
        }
        return 1;
    }
    const bool in_bar = bar.w > 0.0f && x >= bar.x && x <= bar.x + bar.w && y >= bar.y &&
                        y <= bar.y + bar.h;
    if (in_bar) {
        const float v = algui_color_value_at_y(&bar, y);
        if (out_color != nullptr) {
            // 亮度条上的颜色：用当前色相 + 满饱和（这样点亮条能看到颜色在变亮/变暗）
            algui_color_hsv_to_rgb(s->hue, 1.0f, v, out_color);
        }
        return 1;
    }
    return 0;
}

alg_widget ALG_CALL algui_color_picker_create(alg_widget parent, const alg_rect* rect) {
    if (parent == 0 || rect == 0) return 0;
    return alg_widget_create_ex(parent, ALGUI_CLASS_COLOR_PICKER, rect);
}

int32_t ALG_CALL algui_color_picker_set_color(alg_widget widget, alg_color color) {
    ColorPickerState* s = picker_of(widget);
    if (s == nullptr) return 0;
    s->color = color;
    s->none = 0;
    if (s->open != 0) picker_change(widget, *s);       // 打开期间变色 = 实时预览
    alg_widget_invalidate(widget);
    return 1;
}

alg_color ALG_CALL algui_color_picker_color(alg_widget widget) {
    ColorPickerState* s = picker_of(widget);
    return s == nullptr ? alg_color{0, 0, 0, 0} : s->color;
}

int32_t ALG_CALL algui_color_picker_set_none(alg_widget widget, int32_t none) {
    ColorPickerState* s = picker_of(widget);
    if (s == nullptr) return 0;
    if (none != 0 && s->allow_none == 0) return 0;     // 不允许"无颜色" ⇒ 不改（返回 0）
    s->none = none != 0 ? 1 : 0;
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_color_picker_is_none(alg_widget widget) {
    ColorPickerState* s = picker_of(widget);
    return s == nullptr ? 0 : s->none;
}

int32_t ALG_CALL algui_color_picker_set_allow_none(alg_widget widget, int32_t allow) {
    ColorPickerState* s = picker_of(widget);
    if (s == nullptr) return 0;
    s->allow_none = allow != 0 ? 1 : 0;
    return 1;
}

int32_t ALG_CALL algui_color_picker_open(alg_widget widget) {
    ColorPickerState* s = picker_of(widget);
    if (!s) return 0;
    if (s->open != 0) {
        if (algui_popup_is_open(widget)) return 0;
        algui_color_picker_close(widget, 0);
    }
    s->open = 1;
    s->opened_none = s->none;
    s->opened_color = s->color;                        // 记住原色 ⇒ 取消时回滚
    // 真弹层：复用 algui_popup_open（菜单/下拉/日期框走同一条路，不新造机制）。
    // close_on_outside = 1 ⇒ 点外面自动关（"点到外面就关"是弹层自己的职责）；
    // 控件自行处理 Esc 和 Enter。
    const alg_rect body = alg_widget_get_bounds(widget);
    const alg_rect client = alg_widget_get_bounds(top_ancestor(widget));
    if (client.w <= 0 || client.h <= 0) {
        s->open = 0;
        return 0;
    }
    const float pw = std::min(220.0f, client.w);
    const float ph = std::min(290.0f, client.h);
    const float right = client.x + client.w, bottom = client.y + client.h;
    const float below = bottom - (body.y + body.h + 2.0f);
    const float above = body.y - 2.0f - client.y;
    alg_popup_desc d{};
    d.struct_size = sizeof(d);
    d.owner = widget;
    d.x = std::clamp(body.x + pw <= right ? body.x : body.x + body.w - pw,
                     client.x, right - pw);
    d.y = std::clamp(below < ph && above > below ? body.y - 2.0f - ph : body.y + body.h + 2.0f,
                     client.y, bottom - ph);
    d.w = pw;
    d.h = ph;
    d.close_on_outside = 1;
    d.parent_popup = 0;
    alg_widget content = algui_popup_open(&d);
    if (content == 0) {
        s->open = 0;                                   // 弹层开不出来就别假装打开
        return 0;
    }
    s->popup = content;
    alg_widget_set_clip_children(content, 1);
    const alg_rect panel = alg_widget_get_bounds(content);
    const float pad_x = std::min(12.0f, panel.w / 2), pad_y = std::min(8.0f, panel.h / 2);
    const alg_rect pr{panel.x + pad_x, panel.y + pad_y, panel.w - 2 * pad_x, panel.h - 2 * pad_y};
    alg_widget pal = algui_color_palette_create(content, &pr);
    if (pal != 0) {
        alg_widget_set_focusable(pal, 0);
        if (panel.w >= 210.0f) {
            alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_SWATCH_W, 19.0f, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_SWATCH_H, 19.0f, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_GAP, 5.0f, ALG_STYLE_ANY_STATE);
        }
        alg_widget_set_style_number(pal, ALGUI_STYLE_COLORPAL_HSV_H, 90.0f, ALG_STYLE_ANY_STATE);
        // 色板一变 ⇒ 字段跟着变（实时预览）：回调 user 就是字段自己
        algui_color_palette_on_change(pal, &picker_from_palette, alg_widget_to_user(widget));
        if (s->none == 0) (void)algui_color_palette_set_color(pal, s->color);
    }
    s->palette = pal;
    alg_widget_set_focus(widget);
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_color_picker_close(alg_widget widget, int32_t cancel) {
    ColorPickerState* s = picker_of(widget);
    if (s == nullptr || s->open == 0) return 0;
    if (s->popup && algui_popup_is_open(widget)) algui_popup_close(s->popup);
    s->popup = 0;
    s->palette = 0;
    s->open = 0;
    if (cancel != 0) {
        const alg_color before = s->color;
        const bool was_none = s->none != 0;
        s->color = s->opened_color;
        s->none = s->opened_none;
        if (before.r != s->color.r || before.g != s->color.g || before.b != s->color.b ||
            before.a != s->color.a || was_none != (s->none != 0)) picker_change(widget, *s);
    } else if (s->on_commit != nullptr) {
        s->on_commit(widget, s->color, s->user);       // 提交：只报一次
    }
    alg_widget_invalidate(widget);
    return 1;
}

alg_widget ALG_CALL algui_color_picker_palette(alg_widget widget) {
    ColorPickerState* s = picker_of(widget);
    return s == 0 ? 0 : s->palette;
}

int32_t ALG_CALL algui_color_picker_is_open(alg_widget widget) {
    ColorPickerState* s = picker_of(widget);
    return s == nullptr ? 0 : s->open;
}

void ALG_CALL algui_color_picker_on_change(alg_widget widget, algui_color_picker_fn fn,
                                           void* user) {
    ColorPickerState* s = picker_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->user = user;
}

void ALG_CALL algui_color_picker_on_commit(alg_widget widget, algui_color_picker_fn fn,
                                           void* user) {
    ColorPickerState* s = picker_of(widget);
    if (s == nullptr) return;
    s->on_commit = fn;
    s->user = user;
}

} // extern "C"

int32_t algui_color_ctl_register_self(alg_engine engine) {
    int32_t registered = 0;
    if (register_color_class(engine, ALGUI_CLASS_COLOR_PALETTE,
                             static_cast<uint32_t>(sizeof(ColorPaletteState)),
                             &color_palette_proc, ALG_CURSOR_HAND)) {
        ++registered;
    }
    if (register_color_class(engine, ALGUI_CLASS_COLOR_PICKER,
                             static_cast<uint32_t>(sizeof(ColorPickerState)),
                             &color_picker_proc, ALG_CURSOR_ARROW)) {
        ++registered;
    }
    return registered;
}
