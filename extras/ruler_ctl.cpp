#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <new>

namespace {

constexpr uint32_t kRulerMagic = 0x52554C52u; // 'RULR'

struct RulerState {
    uint32_t magic       = 0;
    int32_t  orientation = ALGUI_RULER_HORIZONTAL;
    int32_t  unit        = ALGUI_RULER_UNIT_PX;
    float    scale       = 1.0f;
    float    origin_px   = 0.0f;
    float    margin_start = 0.0f;
    float    margin_end   = 0.0f;
    float    cursor_px    = -1.0f;
    float    first_indent = -1.0f; ///< 0 号滑块（上三角）
    float    hang_indent  = -1.0f; ///< 1 号滑块（下三角）
    float    right_indent = -1.0f; ///< 2 号滑块（右页边下三角）
    float    sel_start    = -1.0f;
    float    sel_end      = -1.0f;
    int32_t  drag_marker  = -1;    ///< -1 无, 0 首行, 1 悬挂, 2 右缩进

    algui_ruler_marker_fn on_marker = nullptr;
    void*                 marker_user = nullptr;
};

RulerState* ruler_of(alg_widget w) {
    return static_cast<RulerState*>(state_of(w, kRulerMagic));
}

/// 1 逻辑单位在 96 DPI、scale=1 下的像素数
float unit_pixels_base(int32_t unit) {
    switch (unit) {
        case ALGUI_RULER_UNIT_MM:   return 96.0f / 25.4f;
        case ALGUI_RULER_UNIT_CM:   return 96.0f / 2.54f;
        case ALGUI_RULER_UNIT_INCH: return 96.0f;
        case ALGUI_RULER_UNIT_PT:   return 96.0f / 72.0f;
        default:                    return 1.0f; // px
    }
}

/// 自适应主刻度步进（1-2-5 序列，确保相邻主刻度间距 >= min_major_px，绝不文字重叠）
void choose_ruler_steps(float px_per_unit, float min_major_px,
                        float& major_units, int32_t& subdivisions) {
    const float raw = min_major_px / std::max(0.001f, px_per_unit);
    const float exp10 = std::pow(10.0f, std::floor(std::log10(std::max(1e-4f, raw))));
    const float norm = raw / exp10;
    float nice = 1.0f;
    if (norm <= 1.0f)      nice = 1.0f;
    else if (norm <= 2.0f) nice = 2.0f;
    else if (norm <= 5.0f) nice = 5.0f;
    else                   nice = 10.0f;
    major_units = nice * exp10;

    const float major_px = major_units * px_per_unit;
    if (major_px >= 64.0f)      subdivisions = 10;
    else if (major_px >= 36.0f) subdivisions = 5;
    else if (major_px >= 20.0f) subdivisions = 2;
    else                        subdivisions = 1;
}

void draw_indent_marker(alg_canvas* cv, float cx, float base_y, bool point_down, bool active) {
    const alg_color fill = active ? alg_color{36, 108, 224, 255} : alg_color{96, 114, 142, 255};
    const alg_color edge = alg_color{255, 255, 255, 220};
    if (point_down) {
        const alg_point pts[5] = {
            {cx - 4.5f, base_y - 7.5f},
            {cx + 4.5f, base_y - 7.5f},
            {cx + 4.5f, base_y - 3.0f},
            {cx,        base_y + 1.0f},
            {cx - 4.5f, base_y - 3.0f},
        };
        alg_canvas_fill_polygon(cv, pts, 5, fill);
        draw_fluent_segment(cv, pts[0].x, pts[0].y, pts[1].x, pts[1].y, 1.0f, edge);
    } else {
        const alg_point pts[5] = {
            {cx,        base_y - 1.0f},
            {cx + 4.5f, base_y + 3.0f},
            {cx + 4.5f, base_y + 7.5f},
            {cx - 4.5f, base_y + 7.5f},
            {cx - 4.5f, base_y + 3.0f},
        };
        alg_canvas_fill_polygon(cv, pts, 5, fill);
        draw_fluent_segment(cv, pts[2].x, pts[2].y, pts[3].x, pts[3].y, 1.0f, edge);
    }
}

int32_t hit_indent_marker(const RulerState& s, const alg_rect& b, float lx, float ly) {
    if (s.orientation != ALGUI_RULER_HORIZONTAL) return -1;
    const float tol = 7.0f;
    if (s.first_indent >= 0.0f && std::fabs(lx - s.first_indent) <= tol && ly <= b.h * 0.55f) {
        return 0;
    }
    if (s.hang_indent >= 0.0f && std::fabs(lx - s.hang_indent) <= tol && ly >= b.h * 0.45f) {
        return 1;
    }
    if (s.right_indent >= 0.0f && std::fabs(lx - s.right_indent) <= tol && ly >= b.h * 0.45f) {
        return 2;
    }
    return -1;
}

int32_t ALG_CALL ruler_proc(alg_widget self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) RulerState{};
        s->magic = kRulerMagic;
        return 1;
    }
    auto* s = static_cast<RulerState*>(raw);
    if (s->magic != kRulerMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~RulerState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    const bool horiz = (s->orientation == ALGUI_RULER_HORIZONTAL);

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;

            const alg_color bg_active{252, 253, 255, 255};
            const alg_color bg_margin{232, 237, 245, 255};
            const alg_color border_c{202, 210, 222, 255};
            const alg_color tick_major{92, 104, 124, 255};
            const alg_color tick_minor{156, 166, 182, 255};
            const alg_color text_c{76, 86, 102, 255};
            const alg_color accent_c{38, 114, 232, 255};

            alg_canvas_push_clip_rect(cv, &b);
            alg_canvas_fill_rect(cv, &b, bg_active);

            const float axis_len = horiz ? b.w : b.h;
            const float cross_len = horiz ? b.h : b.w;

            // 1. 页边距灰区
            if (s->margin_start > 0.0f) {
                const alg_rect mr = horiz
                    ? alg_rect{b.x, b.y, std::min(b.w, s->margin_start), b.h}
                    : alg_rect{b.x, b.y, b.w, std::min(b.h, s->margin_start)};
                alg_canvas_fill_rect(cv, &mr, bg_margin);
            }
            if (s->margin_end > 0.0f) {
                const float me = std::min(axis_len, s->margin_end);
                const alg_rect mr = horiz
                    ? alg_rect{b.x + b.w - me, b.y, me, b.h}
                    : alg_rect{b.x, b.y + b.h - me, b.w, me};
                alg_canvas_fill_rect(cv, &mr, bg_margin);
            }

            // 2. 可选选区高亮带（例如当前选中控件的投影范围）
            if (s->sel_end > s->sel_start && s->sel_end > 0.0f) {
                const float a = std::max(0.0f, s->sel_start);
                const float z = std::min(axis_len, s->sel_end);
                if (z > a) {
                    const alg_rect sr = horiz
                        ? alg_rect{b.x + a, b.y + b.h - 4.0f, z - a, 4.0f}
                        : alg_rect{b.x + b.w - 4.0f, b.y + a, 4.0f, z - a};
                    alg_canvas_fill_rect(cv, &sr, alg_color{38, 114, 232, 80});
                }
            }

            // 3. 自适应主/半/副刻度绘制
            const float px_per_unit = unit_pixels_base(s->unit) * std::max(0.1f, s->scale);
            float major_units = 10.0f;
            int32_t subs = 10;
            choose_ruler_steps(px_per_unit, horiz ? 48.0f : 44.0f, major_units, subs);

            const float sub_units = major_units / static_cast<float>(subs);
            const float sub_px = sub_units * px_per_unit;
            const float first_u = std::floor((-s->origin_px) / std::max(1.0f, sub_px * subs)) *
                                  major_units;
            const float last_u = ((axis_len - s->origin_px) / px_per_unit) + major_units;

            const int32_t total_steps =
                std::min(4000, static_cast<int32_t>(std::ceil((last_u - first_u) / sub_units)) + 1);
            for (int32_t i = 0; i <= total_steps; ++i) {
                const float val = first_u + static_cast<float>(i) * sub_units;
                const float pos = s->origin_px + val * px_per_unit;
                if (pos < -2.0f || pos > axis_len + 2.0f) continue;

                const int32_t rem = ((i % subs) + subs) % subs;
                const bool is_major = (rem == 0);
                const bool is_half  = (!is_major && (subs % 2 == 0) && rem == subs / 2);
                const float tlen = is_major ? (cross_len * 0.44f)
                                            : (is_half ? (cross_len * 0.28f) : (cross_len * 0.16f));
                const alg_color tc = is_major ? tick_major : tick_minor;

                if (horiz) {
                    const float x = b.x + std::floor(pos) + 0.5f;
                    draw_fluent_segment(cv, x, b.y + b.h - tlen, x, b.y + b.h, 1.0f, tc);
                    if (is_major) {
                        char buf[24];
                        const float rounded = std::fabs(val) < 1e-3f ? 0.0f : val;
                        if (std::fabs(rounded - std::round(rounded)) < 0.01f) {
                            std::snprintf(buf, sizeof(buf), "%d",
                                          static_cast<int32_t>(std::round(rounded)));
                        } else {
                            std::snprintf(buf, sizeof(buf), "%.1f", rounded);
                        }
                        const alg_rect lr{x + 3.0f, b.y + 1.0f, 36.0f, cross_len * 0.56f};
                        alg_canvas_draw_text_sized(cv, self, buf, &lr, text_c, ALG_ALIGN_LEFT,
                                                   ALG_VALIGN_TOP, 9.5f);
                    }
                } else {
                    const float y = b.y + std::floor(pos) + 0.5f;
                    draw_fluent_segment(cv, b.x + b.w - tlen, y, b.x + b.w, y, 1.0f, tc);
                    if (is_major) {
                        char buf[24];
                        const float rounded = std::fabs(val) < 1e-3f ? 0.0f : val;
                        std::snprintf(buf, sizeof(buf), "%d",
                                      static_cast<int32_t>(std::round(rounded)));
                        // 垂直标尺数字逆时针旋转 90°，贴左侧紧凑排布
                        const float lx = b.x + cross_len * 0.34f;
                        const float ly = y + 14.0f;
                        const alg_rect lr{lx - 18.0f, ly - 7.0f, 36.0f, 14.0f};
                        alg_canvas_push_rotation(cv, -90.0f, lx, ly);
                        alg_canvas_draw_text_sized(cv, self, buf, &lr, text_c, ALG_ALIGN_CENTER,
                                                   ALG_VALIGN_MIDDLE, 9.0f);
                        alg_canvas_pop_rotation(cv);
                    }
                }
            }

            // 4. 水平标尺缩进滑块
            if (horiz) {
                if (s->first_indent >= 0.0f) {
                    draw_indent_marker(cv, b.x + s->first_indent, b.y + 9.0f, true,
                                       s->drag_marker == 0);
                }
                if (s->hang_indent >= 0.0f) {
                    draw_indent_marker(cv, b.x + s->hang_indent, b.y + b.h - 9.0f, false,
                                       s->drag_marker == 1);
                }
                if (s->right_indent >= 0.0f) {
                    draw_indent_marker(cv, b.x + s->right_indent, b.y + b.h - 9.0f, false,
                                       s->drag_marker == 2);
                }
            }

            // 实时游标参考线和指针。
            if (s->cursor_px >= 0.0f && s->cursor_px <= axis_len) {
                if (horiz) {
                    const float cx = b.x + s->cursor_px;
                    draw_fluent_segment(cv, cx, b.y, cx, b.y + b.h, 1.4f, accent_c);
                    const alg_point tri[3] = {
                        {cx, b.y + b.h - 5.5f},
                        {cx - 4.0f, b.y + b.h},
                        {cx + 4.0f, b.y + b.h},
                    };
                    alg_canvas_fill_polygon(cv, tri, 3, accent_c);
                } else {
                    const float cy = b.y + s->cursor_px;
                    draw_fluent_segment(cv, b.x, cy, b.x + b.w, cy, 1.4f, accent_c);
                    const alg_point tri[3] = {
                        {b.x + b.w - 5.5f, cy},
                        {b.x + b.w, cy - 4.0f},
                        {b.x + b.w, cy + 4.0f},
                    };
                    alg_canvas_fill_polygon(cv, tri, 3, accent_c);
                }
            }

            // 底/右边分割线
            if (horiz) {
                draw_fluent_segment(cv, b.x, b.y + b.h - 0.5f, b.x + b.w, b.y + b.h - 0.5f,
                                    1.0f, border_c);
            } else {
                draw_fluent_segment(cv, b.x + b.w - 0.5f, b.y, b.x + b.w - 0.5f, b.y + b.h,
                                    1.0f, border_c);
            }

            alg_canvas_pop_clip(cv);
            return 1;
        }
        case ALG_WE_POINTER_DOWN: {
            const int32_t m = hit_indent_marker(*s, b, info->x, info->y);
            if (m >= 0) {
                s->drag_marker = m;
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }
        case ALG_WE_POINTER_MOVE: {
            const float pos = horiz ? info->x : info->y;
            s->cursor_px = pos;
            if (s->drag_marker >= 0 && horiz) {
                const float clamped = std::clamp(info->x, 0.0f, b.w);
                if (s->drag_marker == 0) s->first_indent = clamped;
                else if (s->drag_marker == 1) s->hang_indent = clamped;
                else if (s->drag_marker == 2) s->right_indent = clamped;
                if (s->on_marker) s->on_marker(self, s->drag_marker, clamped, s->marker_user);
            }
            alg_widget_invalidate(self);
            return 1;
        }
        case ALG_WE_POINTER_UP: {
            if (s->drag_marker >= 0) {
                s->drag_marker = -1;
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }
        case ALG_WE_POINTER_LEAVE: {
            if (s->drag_marker < 0 && s->cursor_px >= 0.0f) {
                s->cursor_px = -1.0f;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_CURSOR_QUERY: {
            if (s->drag_marker >= 0 || hit_indent_marker(*s, b, info->x, info->y) >= 0) {
                return ALG_CURSOR_SIZE_WE;
            }
            return ALG_CURSOR_ARROW;
        }
        default:
            return 0;
    }
}

} // namespace

int32_t algui_ruler_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_RULER;
    cls.user_data_size = sizeof(RulerState);
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &ruler_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_ruler_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_RULER, rect);
}

void ALG_CALL algui_ruler_set_orientation(alg_widget w, int32_t orientation) {
    if (auto* s = ruler_of(w)) {
        s->orientation = (orientation == ALGUI_RULER_VERTICAL) ? ALGUI_RULER_VERTICAL
                                                               : ALGUI_RULER_HORIZONTAL;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_unit(alg_widget w, int32_t unit) {
    if (auto* s = ruler_of(w)) {
        s->unit = unit;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_scale(alg_widget w, float scale) {
    if (auto* s = ruler_of(w)) {
        s->scale = std::clamp(scale, 0.1f, 16.0f);
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_origin(alg_widget w, float origin_px) {
    if (auto* s = ruler_of(w)) {
        s->origin_px = origin_px;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_margins(alg_widget w, float start_px, float end_px) {
    if (auto* s = ruler_of(w)) {
        s->margin_start = std::max(0.0f, start_px);
        s->margin_end = std::max(0.0f, end_px);
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_cursor_pos(alg_widget w, float pos_px) {
    if (auto* s = ruler_of(w)) {
        s->cursor_px = pos_px;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_indents(alg_widget w, float first_line_px, float hanging_px,
                                      float right_indent_px) {
    if (auto* s = ruler_of(w)) {
        s->first_indent = first_line_px;
        s->hang_indent = hanging_px;
        s->right_indent = right_indent_px;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_set_selection_band(alg_widget w, float start_px, float end_px) {
    if (auto* s = ruler_of(w)) {
        s->sel_start = start_px;
        s->sel_end = end_px;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_ruler_on_marker_change(alg_widget w, algui_ruler_marker_fn fn, void* user) {
    if (auto* s = ruler_of(w)) {
        s->on_marker = fn;
        s->marker_user = user;
    }
}

} // extern "C"
