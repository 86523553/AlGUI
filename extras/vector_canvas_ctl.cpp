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
#include <string>
#include <vector>

namespace {

constexpr float    kPi               = 3.14159265358979323846f;
constexpr uint32_t kVectorCanvasMagic = 0x56434E56u; // 'VCNV'

struct ShapeItem {
    algui_vector_shape desc{};
    std::string        label;
    bool               selected = false;
};

struct VectorCanvasState {
    uint32_t               magic       = 0;
    std::vector<ShapeItem> shapes;
    bool                   show_grid   = true;
    float                  grid_step   = 16.0f;
    bool                   snap_on     = true;
    float                  snap_thresh = 6.0f;

    // 交互状态：0=无, 1=移动, 2=缩放(handle 0..7), 3=旋转(handle 8), 4=框选
    int32_t  drag_mode    = 0;
    int32_t  drag_shape   = -1;
    int32_t  drag_handle  = -1;
    float    drag_start_x = 0.0f;
    float    drag_start_y = 0.0f;
    alg_rect orig_bounds{};
    float    orig_angle   = 0.0f;

    bool     marquee_on   = false;
    alg_rect marquee_rc{};

    bool     guide_v_on   = false;
    float    guide_v_x    = 0.0f;
    bool     guide_h_on   = false;
    float    guide_h_y    = 0.0f;

    algui_vector_change_fn on_change   = nullptr;
    void*                  change_user = nullptr;
};

VectorCanvasState* vcanvas_of(alg_widget w) {
    return static_cast<VectorCanvasState*>(state_of(w, kVectorCanvasMagic));
}

/// 8 缩放柄 (0..7: NW, N, NE, E, SE, S, SW, W) + 旋转柄 (8) 的局部坐标（围绕对象中心旋转后）
alg_point shape_handle_pos(const alg_rect& r, float angle_deg, int32_t h_idx) {
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float hw = r.w * 0.5f;
    const float hh = r.h * 0.5f;
    float lx = 0.0f, ly = 0.0f;
    switch (h_idx) {
        case 0: lx = -hw; ly = -hh; break;
        case 1: lx = 0.0f; ly = -hh; break;
        case 2: lx = hw;  ly = -hh; break;
        case 3: lx = hw;  ly = 0.0f; break;
        case 4: lx = hw;  ly = hh;  break;
        case 5: lx = 0.0f; ly = hh; break;
        case 6: lx = -hw; ly = hh;  break;
        case 7: lx = -hw; ly = 0.0f; break;
        default: lx = 0.0f; ly = -hh - 20.0f; break; // 顶部旋转柄
    }
    const float rad = angle_deg * (kPi / 180.0f);
    const float cs = std::cos(rad), sn = std::sin(rad);
    return alg_point{cx + lx * cs - ly * sn, cy + lx * sn + ly * cs};
}

bool hit_shape_local(const ShapeItem& item, float lx, float ly) {
    const alg_rect& r = item.desc.bounds;
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float rad = -item.desc.angle_deg * (kPi / 180.0f);
    const float dx = lx - cx, dy = ly - cy;
    const float rx = dx * std::cos(rad) - dy * std::sin(rad);
    const float ry = dx * std::sin(rad) + dy * std::cos(rad);
    return std::fabs(rx) <= r.w * 0.5f + 4.0f && std::fabs(ry) <= r.h * 0.5f + 4.0f;
}

int32_t hit_selected_handle(const VectorCanvasState& s, float lx, float ly, int32_t& out_shape) {
    out_shape = -1;
    for (int32_t i = static_cast<int32_t>(s.shapes.size()) - 1; i >= 0; --i) {
        if (!s.shapes[static_cast<size_t>(i)].selected) continue;
        const auto& sh = s.shapes[static_cast<size_t>(i)].desc;
        for (int32_t h = 8; h >= 0; --h) {
            const alg_point hp = shape_handle_pos(sh.bounds, sh.angle_deg, h);
            if (std::fabs(lx - hp.x) <= 6.0f && std::fabs(ly - hp.y) <= 6.0f) {
                out_shape = i;
                return h;
            }
        }
    }
    return -1;
}

void draw_polygon_outline(alg_canvas* cv, const alg_point* pts, int32_t n, float sw,
                          int32_t lstyle, alg_color color) {
    if (color.a == 0 || n < 2) return;
    for (int32_t i = 0; i < n; ++i) {
        const alg_point& a = pts[i];
        const alg_point& b = pts[(i + 1) % n];
        algui_draw_styled_line(cv, a.x, a.y, b.x, b.y, sw, lstyle, color);
    }
}

void draw_single_shape(alg_canvas* cv, alg_widget owner, const alg_rect& canvas_b,
                       const ShapeItem& item) {
    const algui_vector_shape& d = item.desc;
    const alg_rect r{canvas_b.x + d.bounds.x, canvas_b.y + d.bounds.y, d.bounds.w, d.bounds.h};
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float sw = d.stroke_width > 0.0f ? d.stroke_width : 1.5f;
    const int32_t ls = d.line_style != ALGUI_LINE_NONE ? d.line_style : ALGUI_LINE_SOLID;

    const bool rotated = std::fabs(d.angle_deg) > 0.05f;
    if (rotated) alg_canvas_push_rotation(cv, d.angle_deg, cx, cy);

    switch (d.kind) {
        case ALGUI_SHAPE_RECT: {
            if (d.hatch_style != ALGUI_HATCH_NONE) {
                algui_draw_hatch_rect(cv, &r, d.hatch_style, d.hatch_fg, d.fill, 7.0f);
            } else if (d.fill.a > 0) {
                alg_canvas_fill_rect(cv, &r, d.fill);
            }
            const algui_border_side bs{ls, sw, d.stroke};
            algui_draw_compound_border(cv, &r, &bs, &bs, &bs, &bs);
            break;
        }
        case ALGUI_SHAPE_ROUND_RECT: {
            const float rad = std::min(10.0f, std::min(r.w, r.h) * 0.25f);
            if (d.fill.a > 0) alg_canvas_fill_round_rect(cv, &r, rad, d.fill);
            if (d.stroke.a > 0) alg_canvas_stroke_round_rect(cv, &r, rad, d.stroke, sw);
            break;
        }
        case ALGUI_SHAPE_ELLIPSE: {
            if (d.fill.a > 0) alg_canvas_fill_ellipse(cv, &r, d.fill);
            if (d.stroke.a > 0) {
                const float r_in = std::max(0.0f, std::min(r.w, r.h) * 0.5f - sw);
                alg_canvas_fill_ring_sector(cv, &r, r_in, 0.0f, 360.0f, d.stroke);
            }
            break;
        }
        case ALGUI_SHAPE_DIAMOND: {
            const alg_point pts[4] = {
                {cx, r.y}, {r.x + r.w, cy}, {cx, r.y + r.h}, {r.x, cy}
            };
            if (d.fill.a > 0) alg_canvas_fill_polygon(cv, pts, 4, d.fill);
            draw_polygon_outline(cv, pts, 4, sw, ls, d.stroke);
            break;
        }
        case ALGUI_SHAPE_FLOW_PROCESS: {
            if (d.fill.a > 0) alg_canvas_fill_rect(cv, &r, d.fill);
            const algui_border_side bs{ls, sw, d.stroke};
            algui_draw_compound_border(cv, &r, &bs, &bs, &bs, &bs);
            const float inset = std::min(12.0f, r.w * 0.16f);
            draw_fluent_segment(cv, r.x + inset, r.y, r.x + inset, r.y + r.h, sw, d.stroke);
            draw_fluent_segment(cv, r.x + r.w - inset, r.y, r.x + r.w - inset, r.y + r.h, sw, d.stroke);
            break;
        }
        case ALGUI_SHAPE_FLOW_DOCUMENT: {
            // 波浪形底边。
            alg_point pts[24]{};
            pts[0] = {r.x, r.y};
            pts[1] = {r.x + r.w, r.y};
            const float base_y = r.y + r.h - 6.0f;
            const float amp = std::min(6.0f, r.h * 0.14f);
            for (int32_t k = 0; k <= 20; ++k) {
                const float t = 1.0f - static_cast<float>(k) / 20.0f;
                const float px = r.x + r.w * t;
                const float py = base_y + std::sin(t * 2.0f * kPi) * amp;
                pts[2 + k] = {px, py};
            }
            if (d.fill.a > 0) alg_canvas_fill_polygon(cv, pts, 23, d.fill);
            draw_polygon_outline(cv, pts, 23, sw, ls, d.stroke);
            break;
        }
        case ALGUI_SHAPE_ARROW_LINE: {
            algui_draw_arrow_line(cv, r.x, r.y + r.h * 0.5f, r.x + r.w, r.y + r.h * 0.5f,
                                  sw, ls, d.start_arrow, d.end_arrow, d.stroke);
            break;
        }
        default:
            break;
    }

    if (!item.label.empty()) {
        alg_canvas_draw_text_sized(cv, owner, item.label.c_str(), &r,
                                   alg_color{28, 38, 54, 255}, ALG_ALIGN_CENTER,
                                   ALG_VALIGN_MIDDLE, 11.5f);
    }

    if (rotated) alg_canvas_pop_rotation(cv);
}

void draw_selection_chrome(alg_canvas* cv, alg_widget owner, const alg_rect& canvas_b,
                           const ShapeItem& item) {
    const alg_rect& r = item.desc.bounds;
    const float ang = item.desc.angle_deg;
    const alg_color accent{36, 114, 234, 255};

    // 旋转选框轮廓（虚线）
    const alg_point corners[4] = {
        shape_handle_pos(r, ang, 0),
        shape_handle_pos(r, ang, 2),
        shape_handle_pos(r, ang, 4),
        shape_handle_pos(r, ang, 6),
    };
    for (int32_t i = 0; i < 4; ++i) {
        const alg_point& a = corners[i];
        const alg_point& b = corners[(i + 1) % 4];
        algui_draw_styled_line(cv, canvas_b.x + a.x, canvas_b.y + a.y,
                               canvas_b.x + b.x, canvas_b.y + b.y, 1.15f, ALGUI_LINE_DASH, accent);
    }

    // 顶部旋转柄连杆 + 圆形旋转节点
    const alg_point top_mid = shape_handle_pos(r, ang, 1);
    const alg_point rot_pt  = shape_handle_pos(r, ang, 8);
    draw_fluent_segment(cv, canvas_b.x + top_mid.x, canvas_b.y + top_mid.y,
                        canvas_b.x + rot_pt.x, canvas_b.y + rot_pt.y, 1.2f, accent);
    const alg_rect rot_outer{canvas_b.x + rot_pt.x - 4.5f, canvas_b.y + rot_pt.y - 4.5f, 9.0f, 9.0f};
    const alg_rect rot_inner{canvas_b.x + rot_pt.x - 2.8f, canvas_b.y + rot_pt.y - 2.8f, 5.6f, 5.6f};
    alg_canvas_fill_ellipse(cv, &rot_outer, accent);
    alg_canvas_fill_ellipse(cv, &rot_inner, alg_color{255, 255, 255, 255});

    // 角度读数小徽标（当非 0° 时显示）
    if (std::fabs(ang) > 0.5f) {
        char abuf[20];
        std::snprintf(abuf, sizeof(abuf), "%.0f°", ang);
        const alg_rect ar{canvas_b.x + rot_pt.x + 8.0f, canvas_b.y + rot_pt.y - 8.0f, 34.0f, 16.0f};
        alg_canvas_fill_round_rect(cv, &ar, 4.0f, alg_color{30, 41, 59, 228});
        alg_canvas_draw_text_sized(cv, owner, abuf, &ar, alg_color{255, 255, 255, 255},
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    }

    // 8 向缩放控点（白芯 + 蓝边圆角方块）
    for (int32_t h = 0; h < 8; ++h) {
        const alg_point hp = shape_handle_pos(r, ang, h);
        const alg_rect hr{canvas_b.x + hp.x - 3.8f, canvas_b.y + hp.y - 3.8f, 7.6f, 7.6f};
        alg_canvas_fill_round_rect(cv, &hr, 1.8f, alg_color{255, 255, 255, 255});
        alg_canvas_stroke_round_rect(cv, &hr, 1.8f, accent, 1.5f);
    }
}

int32_t ALG_CALL vector_canvas_proc(alg_widget self, int32_t event,
                                    const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) VectorCanvasState{};
        s->magic = kVectorCanvasMagic;
        return 1;
    }
    auto* s = static_cast<VectorCanvasState*>(raw);
    if (s->magic != kVectorCanvasMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~VectorCanvasState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;
            alg_canvas_push_clip_rect(cv, &b);
            alg_canvas_fill_round_rect(cv, &b, 6.0f, alg_color{250, 252, 255, 255});

            // 绘制点阵网格。
            if (s->show_grid && s->grid_step >= 6.0f) {
                const alg_color dot_c{206, 214, 226, 255};
                for (float y = b.y + s->grid_step; y < b.y + b.h - 2.0f; y += s->grid_step) {
                    for (float x = b.x + s->grid_step; x < b.x + b.w - 2.0f; x += s->grid_step) {
                        const alg_rect dr{x - 0.8f, y - 0.8f, 1.6f, 1.6f};
                        alg_canvas_fill_rect(cv, &dr, dot_c);
                    }
                }
            }

            // 2. 绘制全部矢量对象
            for (const auto& item : s->shapes) {
                draw_single_shape(cv, self, b, item);
            }

            // 吸附参考线。
            const alg_color snap_c{232, 62, 140, 220};
            if (s->guide_v_on) {
                algui_draw_styled_line(cv, b.x + s->guide_v_x, b.y, b.x + s->guide_v_x, b.y + b.h,
                                       1.0f, ALGUI_LINE_DASH, snap_c);
            }
            if (s->guide_h_on) {
                algui_draw_styled_line(cv, b.x, b.y + s->guide_h_y, b.x + b.w, b.y + s->guide_h_y,
                                       1.0f, ALGUI_LINE_DASH, snap_c);
            }

            // 4. 选中对象的 8 向缩放柄 + 旋转柄
            for (const auto& item : s->shapes) {
                if (item.selected) draw_selection_chrome(cv, self, b, item);
            }

            // 半透明拖选框。
            if (s->marquee_on && s->marquee_rc.w > 1.0f && s->marquee_rc.h > 1.0f) {
                const alg_rect mr{b.x + s->marquee_rc.x, b.y + s->marquee_rc.y,
                                  s->marquee_rc.w, s->marquee_rc.h};
                alg_canvas_fill_rect(cv, &mr, alg_color{38, 114, 232, 34});
                const algui_border_side ms{ALGUI_LINE_DASH, 1.2f, {38, 114, 232, 230}};
                algui_draw_compound_border(cv, &mr, &ms, &ms, &ms, &ms);
            }

            alg_canvas_stroke_round_rect(cv, &b, 6.0f, alg_color{204, 212, 224, 255}, 1.0f);
            alg_canvas_pop_clip(cv);
            return 1;
        }
        case ALG_WE_POINTER_DOWN: {
            int32_t h_shape = -1;
            const int32_t h = hit_selected_handle(*s, info->x, info->y, h_shape);
            if (h >= 0 && h_shape >= 0) {
                s->drag_shape = h_shape;
                s->drag_handle = h;
                s->drag_mode = (h == 8) ? 3 : 2;
                s->drag_start_x = info->x;
                s->drag_start_y = info->y;
                s->orig_bounds = s->shapes[static_cast<size_t>(h_shape)].desc.bounds;
                s->orig_angle = s->shapes[static_cast<size_t>(h_shape)].desc.angle_deg;
                return 1;
            }
            int32_t hit_idx = -1;
            for (int32_t i = static_cast<int32_t>(s->shapes.size()) - 1; i >= 0; --i) {
                if (hit_shape_local(s->shapes[static_cast<size_t>(i)], info->x, info->y)) {
                    hit_idx = i;
                    break;
                }
            }
            if (hit_idx >= 0) {
                const bool additive = (info->shift != 0);
                if (!additive) {
                    for (auto& it : s->shapes) it.selected = false;
                }
                s->shapes[static_cast<size_t>(hit_idx)].selected = true;
                s->drag_mode = 1;
                s->drag_shape = hit_idx;
                s->drag_start_x = info->x;
                s->drag_start_y = info->y;
                s->orig_bounds = s->shapes[static_cast<size_t>(hit_idx)].desc.bounds;
            } else {
                for (auto& it : s->shapes) it.selected = false;
                s->drag_mode = 4;
                s->drag_start_x = info->x;
                s->drag_start_y = info->y;
                s->marquee_on = true;
                s->marquee_rc = alg_rect{info->x, info->y, 0.0f, 0.0f};
            }
            alg_widget_invalidate(self);
            return 1;
        }
        case ALG_WE_POINTER_MOVE: {
            if (s->drag_mode == 0) return 0;
            s->guide_v_on = false;
            s->guide_h_on = false;
            const float dx = info->x - s->drag_start_x;
            const float dy = info->y - s->drag_start_y;
            if (s->drag_mode == 1 && s->drag_shape >= 0) {
                auto& r = s->shapes[static_cast<size_t>(s->drag_shape)].desc.bounds;
                r.x = s->orig_bounds.x + dx;
                r.y = s->orig_bounds.y + dy;
                // 与其他图元的左/中/右边自动吸附
                if (s->snap_on) {
                    const float my_cx = r.x + r.w * 0.5f;
                    const float my_cy = r.y + r.h * 0.5f;
                    for (int32_t i = 0; i < static_cast<int32_t>(s->shapes.size()); ++i) {
                        if (i == s->drag_shape) continue;
                        const alg_rect& o = s->shapes[static_cast<size_t>(i)].desc.bounds;
                        const float ocx = o.x + o.w * 0.5f;
                        const float ocy = o.y + o.h * 0.5f;
                        if (std::fabs(my_cx - ocx) <= s->snap_thresh) {
                            r.x = ocx - r.w * 0.5f;
                            s->guide_v_on = true; s->guide_v_x = ocx;
                        } else if (std::fabs(r.x - o.x) <= s->snap_thresh) {
                            r.x = o.x;
                            s->guide_v_on = true; s->guide_v_x = o.x;
                        }
                        if (std::fabs(my_cy - ocy) <= s->snap_thresh) {
                            r.y = ocy - r.h * 0.5f;
                            s->guide_h_on = true; s->guide_h_y = ocy;
                        } else if (std::fabs(r.y - o.y) <= s->snap_thresh) {
                            r.y = o.y;
                            s->guide_h_on = true; s->guide_h_y = o.y;
                        }
                    }
                }
            } else if (s->drag_mode == 2 && s->drag_shape >= 0) {
                alg_rect r = s->orig_bounds;
                const int32_t h = s->drag_handle;
                if (h == 0 || h == 6 || h == 7) { r.x += dx; r.w -= dx; }
                if (h == 2 || h == 3 || h == 4) { r.w += dx; }
                if (h == 0 || h == 1 || h == 2) { r.y += dy; r.h -= dy; }
                if (h == 4 || h == 5 || h == 6) { r.h += dy; }
                if (r.w < 16.0f) r.w = 16.0f;
                if (r.h < 16.0f) r.h = 16.0f;
                s->shapes[static_cast<size_t>(s->drag_shape)].desc.bounds = r;
            } else if (s->drag_mode == 3 && s->drag_shape >= 0) {
                const alg_rect& r = s->shapes[static_cast<size_t>(s->drag_shape)].desc.bounds;
                const float cx = r.x + r.w * 0.5f;
                const float cy = r.y + r.h * 0.5f;
                float ang = std::atan2(info->y - cy, info->x - cx) * (180.0f / kPi) + 90.0f;
                if (info->shift != 0) ang = std::round(ang / 15.0f) * 15.0f;
                s->shapes[static_cast<size_t>(s->drag_shape)].desc.angle_deg = ang;
            } else if (s->drag_mode == 4) {
                s->marquee_rc.x = std::min(s->drag_start_x, info->x);
                s->marquee_rc.y = std::min(s->drag_start_y, info->y);
                s->marquee_rc.w = std::fabs(info->x - s->drag_start_x);
                s->marquee_rc.h = std::fabs(info->y - s->drag_start_y);
                for (auto& it : s->shapes) {
                    const alg_rect& o = it.desc.bounds;
                    const bool ov = !(o.x + o.w < s->marquee_rc.x || o.x > s->marquee_rc.x + s->marquee_rc.w ||
                                      o.y + o.h < s->marquee_rc.y || o.y > s->marquee_rc.y + s->marquee_rc.h);
                    it.selected = ov;
                }
            }
            alg_widget_invalidate(self);
            return 1;
        }
        case ALG_WE_POINTER_UP: {
            if (s->drag_mode != 0) {
                const int32_t changed = s->drag_shape;
                s->drag_mode = 0;
                s->drag_shape = -1;
                s->drag_handle = -1;
                s->marquee_on = false;
                s->guide_v_on = false;
                s->guide_h_on = false;
                if (changed >= 0 && s->on_change) s->on_change(self, changed, s->change_user);
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }
        case ALG_WE_CURSOR_QUERY: {
            int32_t hs = -1;
            const int32_t h = hit_selected_handle(*s, info->x, info->y, hs);
            if (h == 0 || h == 4) return ALG_CURSOR_SIZE_NWSE;
            if (h == 2 || h == 6) return ALG_CURSOR_SIZE_NESW;
            if (h == 1 || h == 5) return ALG_CURSOR_SIZE_NS;
            if (h == 3 || h == 7) return ALG_CURSOR_SIZE_WE;
            if (h == 8) return ALG_CURSOR_HAND;
            for (const auto& it : s->shapes) {
                if (hit_shape_local(it, info->x, info->y)) return ALG_CURSOR_SIZE_ALL;
            }
            return ALG_CURSOR_ARROW;
        }
        default:
            return 0;
    }
}

} // namespace

int32_t algui_vector_canvas_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_VECTOR_CANVAS;
    cls.user_data_size = sizeof(VectorCanvasState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &vector_canvas_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_vector_canvas_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_VECTOR_CANVAS, rect);
}
void ALG_CALL algui_vector_canvas_clear(alg_widget w) {
    if (auto* s = vcanvas_of(w)) { s->shapes.clear(); alg_widget_invalidate(w); }
}
int32_t ALG_CALL algui_vector_canvas_add_shape(alg_widget w, const algui_vector_shape* shape) {
    auto* s = vcanvas_of(w);
    if (s == nullptr || shape == nullptr) return -1;
    ShapeItem it{};
    it.desc = *shape;
    it.label = shape->label_utf8 ? shape->label_utf8 : "";
    it.desc.label_utf8 = nullptr;
    s->shapes.push_back(std::move(it));
    alg_widget_invalidate(w);
    return static_cast<int32_t>(s->shapes.size()) - 1;
}
int32_t ALG_CALL algui_vector_canvas_count(alg_widget w) {
    auto* s = vcanvas_of(w);
    return s ? static_cast<int32_t>(s->shapes.size()) : 0;
}
int32_t ALG_CALL algui_vector_canvas_get_shape(alg_widget w, int32_t index,
                                               algui_vector_shape* out) {
    auto* s = vcanvas_of(w);
    if (s == nullptr || out == nullptr || index < 0 || index >= static_cast<int32_t>(s->shapes.size())) {
        return 0;
    }
    const ShapeItem& it = s->shapes[static_cast<size_t>(index)];
    *out = it.desc;
    out->label_utf8 = it.label.c_str();
    return 1;
}
void ALG_CALL algui_vector_canvas_select(alg_widget w, int32_t index, int32_t additive) {
    auto* s = vcanvas_of(w);
    if (s == nullptr) return;
    if (!additive) {
        for (auto& it : s->shapes) it.selected = false;
    }
    if (index >= 0 && index < static_cast<int32_t>(s->shapes.size())) {
        s->shapes[static_cast<size_t>(index)].selected = true;
    }
    alg_widget_invalidate(w);
}
void ALG_CALL algui_vector_canvas_clear_selection(alg_widget w) {
    if (auto* s = vcanvas_of(w)) {
        for (auto& it : s->shapes) it.selected = false;
        alg_widget_invalidate(w);
    }
}
void ALG_CALL algui_vector_canvas_set_show_grid(alg_widget w, int32_t show, float step_px) {
    if (auto* s = vcanvas_of(w)) {
        s->show_grid = (show != 0);
        if (step_px >= 6.0f) s->grid_step = step_px;
        alg_widget_invalidate(w);
    }
}
void ALG_CALL algui_vector_canvas_set_snap(alg_widget w, int32_t enabled, float threshold_px) {
    if (auto* s = vcanvas_of(w)) {
        s->snap_on = (enabled != 0);
        if (threshold_px > 0.0f) s->snap_thresh = threshold_px;
    }
}
void ALG_CALL algui_vector_canvas_set_marquee(alg_widget w, const alg_rect* rect, int32_t active) {
    if (auto* s = vcanvas_of(w)) {
        s->marquee_on = (active != 0 && rect != nullptr);
        if (rect) s->marquee_rc = *rect;
        alg_widget_invalidate(w);
    }
}
void ALG_CALL algui_vector_canvas_on_change(alg_widget w, algui_vector_change_fn fn, void* user) {
    if (auto* s = vcanvas_of(w)) { s->on_change = fn; s->change_user = user; }
}

} // extern "C"
