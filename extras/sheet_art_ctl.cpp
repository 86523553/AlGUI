#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

constexpr float    kPi             = 3.14159265358979323846f;
constexpr uint32_t kSheetTabsMagic = 0x53485442u; // 'SHTB'
constexpr uint32_t kArtTextMagic   = 0x41525458u; // 'ARTX'
constexpr uint32_t kSealStampMagic = 0x5345414Cu; // 'SEAL'

// 一、工作表底部梯形标签栏 (algui.sheet_tabs)
struct SheetTabItem {
    std::string name;
    alg_color   accent{38, 114, 232, 255};
};

struct SheetTabsState {
    uint32_t                  magic        = 0;
    std::vector<SheetTabItem> tabs;
    int32_t                   active_idx   = 0;
    int32_t                   hover_idx    = -1;
    int32_t                   first_vis    = 0;
    float                     split_ratio  = 0.64f;
    float                     hscroll_pos  = 0.20f;
    float                     hscroll_page = 0.38f;
    bool                      drag_split   = false;
    algui_sheet_tab_fn        on_change    = nullptr;
    void*                     change_user  = nullptr;
    algui_split_btn_fn        on_add       = nullptr;
    void*                     add_user     = nullptr;
    algui_sheet_split_fn      on_split     = nullptr;
    void*                     split_user   = nullptr;
};

SheetTabsState* sheet_tabs_of(alg_widget w) {
    return static_cast<SheetTabsState*>(state_of(w, kSheetTabsMagic));
}

float sheet_tab_width(const SheetTabItem& t) {
    // 估算梯形标签宽度（含左右斜边）
    float w = 36.0f;
    const size_t n = t.name.size();
    for (size_t i = 0; i < n; ) {
        const unsigned char c = static_cast<unsigned char>(t.name[i]);
        if (c < 0x80u) { w += 7.0f; i += 1; }
        else { w += 12.0f; i += std::min<size_t>(((c & 0xE0u) == 0xC0u) ? 2 : 3, n - i); }
    }
    return std::clamp(w, 64.0f, 150.0f);
}

void draw_trapezoid_tab(alg_canvas* cv, alg_widget owner, float x, float y, float w, float h,
                        const SheetTabItem& t, bool active, bool hovered) {
    const float slant = 9.0f;
    const alg_point poly[4] = {
        {x,             y},
        {x + w,         y},
        {x + w - slant, y + h - 1.0f},
        {x + slant,     y + h - 1.0f},
    };
    const alg_color fill = active ? alg_color{255, 255, 255, 255}
                                  : (hovered ? alg_color{236, 241, 248, 255}
                                             : alg_color{224, 230, 240, 255});
    const alg_color edge = active ? alg_color{160, 174, 196, 255}
                                  : alg_color{188, 198, 212, 255};

    alg_canvas_fill_polygon(cv, poly, 4, fill);
    draw_fluent_segment(cv, poly[0].x, poly[0].y, poly[3].x, poly[3].y, 1.0f, edge);
    draw_fluent_segment(cv, poly[3].x, poly[3].y, poly[2].x, poly[2].y, 1.0f, edge);
    draw_fluent_segment(cv, poly[2].x, poly[2].y, poly[1].x, poly[1].y, 1.0f, edge);
    if (!active) {
        draw_fluent_segment(cv, poly[0].x, poly[0].y, poly[1].x, poly[1].y, 1.0f, edge);
    } else if (t.accent.a > 0) {
        // 活动标签底部彩色强调条
        const alg_rect bar{x + slant + 1.0f, y + h - 3.6f, std::max(4.0f, w - slant * 2.0f - 2.0f), 2.6f};
        alg_canvas_fill_round_rect(cv, &bar, 1.2f, t.accent);
    }

    const alg_rect tr{x + slant, y + 1.0f, std::max(4.0f, w - slant * 2.0f), h - 4.0f};
    const alg_color tc = active ? alg_color{22, 34, 52, 255} : alg_color{72, 84, 102, 255};
    if (active) {
        alg_canvas_draw_text_weighted(cv, owner, t.name.c_str(), &tr, tc, ALG_ALIGN_CENTER,
                                      ALG_VALIGN_MIDDLE, 600);
    } else {
        alg_canvas_draw_text_sized(cv, owner, t.name.c_str(), &tr, tc, ALG_ALIGN_CENTER,
                                   ALG_VALIGN_MIDDLE, 11.0f);
    }
}

int32_t ALG_CALL sheet_tabs_proc(alg_widget self, int32_t event,
                                 const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) SheetTabsState{};
        s->magic = kSheetTabsMagic;
        return 1;
    }
    auto* s = static_cast<SheetTabsState*>(raw);
    if (s->magic != kSheetTabsMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~SheetTabsState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    const float nav_w = 72.0f;
    const float split_x = b.x + std::clamp(b.w * s->split_ratio, nav_w + 80.0f, b.w - 72.0f);
    const float split_w = 8.0f;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;
            alg_canvas_push_clip_rect(cv, &b);
            alg_canvas_fill_rect(cv, &b, alg_color{236, 240, 247, 255});
            draw_fluent_segment(cv, b.x, b.y + 0.5f, b.x + b.w, b.y + 0.5f, 1.0f,
                                alg_color{194, 204, 218, 255});

            // 1. 左侧 4 枚导航按钮 (|<  <  >  >|)
            const float bw = nav_w / 4.0f;
            const alg_color nav_c{76, 88, 108, 255};
            for (int32_t i = 0; i < 4; ++i) {
                const float cx = b.x + bw * (static_cast<float>(i) + 0.5f);
                const float cy = b.y + b.h * 0.5f;
                if (i == 0) {
                    draw_fluent_segment(cv, cx - 3.5f, cy - 4.0f, cx - 3.5f, cy + 4.0f, 1.3f, nav_c);
                    draw_fluent_chevron(cv, cx + 1.5f, cy, 0, 3.2f, 1.2f, nav_c);
                } else if (i == 1) {
                    draw_fluent_chevron(cv, cx, cy, 0, 3.4f, 1.25f, nav_c);
                } else if (i == 2) {
                    draw_fluent_chevron(cv, cx, cy, 1, 3.4f, 1.25f, nav_c);
                } else {
                    draw_fluent_chevron(cv, cx - 1.5f, cy, 1, 3.2f, 1.2f, nav_c);
                    draw_fluent_segment(cv, cx + 3.5f, cy - 4.0f, cx + 3.5f, cy + 4.0f, 1.3f, nav_c);
                }
            }
            draw_fluent_segment(cv, b.x + nav_w, b.y + 3.0f, b.x + nav_w, b.y + b.h - 3.0f,
                                1.0f, alg_color{204, 212, 224, 255});

            // 2. 梯形工作表标签区（先画非活动，最后画活动标签保证斜边正确压盖！）
            const alg_rect tab_clip{b.x + nav_w + 2.0f, b.y,
                                    std::max(0.0f, split_x - (b.x + nav_w + 2.0f)), b.h};
            alg_canvas_push_clip_rect(cv, &tab_clip);
            std::vector<float> tab_xs;
            float cur_x = b.x + nav_w + 4.0f;
            for (int32_t i = s->first_vis; i < static_cast<int32_t>(s->tabs.size()); ++i) {
                tab_xs.push_back(cur_x);
                cur_x += sheet_tab_width(s->tabs[static_cast<size_t>(i)]) - 8.0f;
            }
            for (int32_t i = s->first_vis; i < static_cast<int32_t>(s->tabs.size()); ++i) {
                if (i == s->active_idx) continue;
                const float x = tab_xs[static_cast<size_t>(i - s->first_vis)];
                const float w = sheet_tab_width(s->tabs[static_cast<size_t>(i)]);
                draw_trapezoid_tab(cv, self, x, b.y + 1.0f, w, b.h - 2.0f,
                                   s->tabs[static_cast<size_t>(i)], false, i == s->hover_idx);
            }
            if (s->active_idx >= s->first_vis && s->active_idx < static_cast<int32_t>(s->tabs.size())) {
                const float x = tab_xs[static_cast<size_t>(s->active_idx - s->first_vis)];
                const float w = sheet_tab_width(s->tabs[static_cast<size_t>(s->active_idx)]);
                draw_trapezoid_tab(cv, self, x, b.y, w, b.h - 1.0f,
                                   s->tabs[static_cast<size_t>(s->active_idx)], true,
                                   s->active_idx == s->hover_idx);
            }
            // "+" 新建工作表小圆按钮
            const float plus_x = cur_x + 12.0f;
            const float plus_y = b.y + b.h * 0.5f;
            if (plus_x + 10.0f < split_x) {
                const alg_rect pr{plus_x - 8.5f, plus_y - 8.5f, 17.0f, 17.0f};
                alg_canvas_fill_ellipse(cv, &pr, alg_color{220, 228, 240, 255});
                draw_fluent_segment(cv, plus_x - 4.0f, plus_y, plus_x + 4.0f, plus_y, 1.4f, nav_c);
                draw_fluent_segment(cv, plus_x, plus_y - 4.0f, plus_x, plus_y + 4.0f, 1.4f, nav_c);
            }
            alg_canvas_pop_clip(cv);

            const alg_rect sp_rc{split_x, b.y + 1.0f, split_w, b.h - 2.0f};
            alg_canvas_fill_rect(cv, &sp_rc,
                                 s->drag_split ? alg_color{200, 218, 244, 255}
                                               : alg_color{224, 230, 240, 255});
            for (int32_t k = -1; k <= 1; ++k) {
                const alg_rect gr{split_x + split_w * 0.5f - 1.2f,
                                  b.y + b.h * 0.5f + static_cast<float>(k) * 4.0f - 1.2f,
                                  2.4f, 2.4f};
                alg_canvas_fill_ellipse(cv, &gr, alg_color{128, 140, 160, 255});
            }

            // 4. 右侧同行内置横向滚动轨道与滑块
            const float tr_x = split_x + split_w + 6.0f;
            const float tr_w = std::max(20.0f, b.x + b.w - tr_x - 8.0f);
            const alg_rect track{tr_x, b.y + (b.h - 8.0f) * 0.5f, tr_w, 8.0f};
            alg_canvas_fill_round_rect(cv, &track, 4.0f, alg_color{220, 226, 236, 255});
            const float thumb_w = std::max(22.0f, tr_w * std::clamp(s->hscroll_page, 0.1f, 1.0f));
            const float thumb_x = tr_x + (tr_w - thumb_w) * std::clamp(s->hscroll_pos, 0.0f, 1.0f);
            const alg_rect thumb{thumb_x, track.y + 1.0f, thumb_w, 6.0f};
            alg_canvas_fill_round_rect(cv, &thumb, 3.0f, alg_color{140, 154, 176, 255});

            alg_canvas_pop_clip(cv);
            return 1;
        }
        case ALG_WE_POINTER_DOWN: {
            const float wx = b.x + info->x;
            if (wx >= split_x - 2.0f && wx <= split_x + split_w + 2.0f) {
                s->drag_split = true;
                return 1;
            }
            if (info->x < nav_w) {
                const int32_t btn = static_cast<int32_t>(info->x / (nav_w / 4.0f));
                const int32_t max_v = std::max(0, static_cast<int32_t>(s->tabs.size()) - 1);
                if (btn == 0) s->first_vis = 0;
                else if (btn == 1) s->first_vis = std::max(0, s->first_vis - 1);
                else if (btn == 2) s->first_vis = std::min(max_v, s->first_vis + 1);
                else if (btn == 3) s->first_vis = max_v;
                alg_widget_invalidate(self);
                return 1;
            }
            float cur_x = nav_w + 4.0f;
            for (int32_t i = s->first_vis; i < static_cast<int32_t>(s->tabs.size()); ++i) {
                const float w = sheet_tab_width(s->tabs[static_cast<size_t>(i)]);
                if (info->x >= cur_x && info->x <= cur_x + w - 4.0f) {
                    s->active_idx = i;
                    if (s->on_change) s->on_change(self, i, s->change_user);
                    alg_widget_invalidate(self);
                    return 1;
                }
                cur_x += w - 8.0f;
            }
            if (info->x >= cur_x + 2.0f && info->x <= cur_x + 24.0f && s->on_add) {
                s->on_add(self, s->add_user);
                return 1;
            }
            return 0;
        }
        case ALG_WE_POINTER_MOVE: {
            if (s->drag_split && b.w > 1.0f) {
                s->split_ratio = std::clamp(info->x / b.w, 0.25f, 0.88f);
                if (s->on_split) s->on_split(self, s->split_ratio, s->split_user);
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }
        case ALG_WE_POINTER_UP: {
            if (s->drag_split) {
                s->drag_split = false;
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }
        case ALG_WE_CURSOR_QUERY: {
            const float wx = b.x + info->x;
            if (s->drag_split || (wx >= split_x - 2.0f && wx <= split_x + split_w + 2.0f)) {
                return ALG_CURSOR_SIZE_WE;
            }
            return ALG_CURSOR_HAND;
        }
        default:
            return 0;
    }
}

// 二、艺术字控件 (algui.art_text)
struct ArtTextState {
    uint32_t             magic    = 0;
    std::string          text     = "AlGUI 艺术字";
    alg_text_effect_desc fx{};
    float                arc_span = 0.0f;
};

ArtTextState* art_text_of(alg_widget w) {
    return static_cast<ArtTextState*>(state_of(w, kArtTextMagic));
}

int32_t ALG_CALL art_text_proc(alg_widget self, int32_t event,
                               const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) ArtTextState{};
        s->magic = kArtTextMagic;
        s->fx.kind = ALG_TEXT_FX_GRADIENT;
        s->fx.size_pt = 26.0f;
        s->fx.weight = 700;
        s->fx.fill = {36, 114, 234, 255};
        s->fx.fill_end = {124, 58, 237, 255};
        s->fx.stroke = {255, 255, 255, 220};
        s->fx.stroke_width = 1.6f;
        s->fx.shadow = {15, 23, 42, 90};
        s->fx.shadow_dx = 2.5f;
        s->fx.shadow_dy = 2.5f;
        s->fx.extrude_steps = 6;
        s->fx.gradient_angle_deg = 90.0f;
        return 1;
    }
    auto* s = static_cast<ArtTextState*>(raw);
    if (s->magic != kArtTextMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~ArtTextState();
        return 1;
    }
    if (event == ALG_WE_PAINT && info->canvas != nullptr) {
        const alg_rect b = alg_widget_get_bounds(self);
        if (std::fabs(s->arc_span) > 1.0f) {
            const float cx = b.x + b.w * 0.5f;
            const float rx = b.w * 0.44f;
            const float ry = b.h * 0.85f;
            const bool arch_up = (s->arc_span > 0.0f);
            const float cy = arch_up ? (b.y + b.h * 1.15f) : (b.y - b.h * 0.15f);
            algui_draw_arc_text(info->canvas, self, s->text.c_str(), cx, cy, rx, ry,
                                arch_up ? -90.0f : 90.0f, std::fabs(s->arc_span),
                                arch_up ? 0 : 1, s->fx.size_pt > 0.0f ? s->fx.size_pt : 20.0f,
                                s->fx.fill);
        } else {
            alg_canvas_draw_text_effect(info->canvas, self, s->text.c_str(), &b,
                                        ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, &s->fx);
        }
        return 1;
    }
    return 0;
}

// 三、电子印章控件 (algui.seal_stamp)
struct SealStampState {
    uint32_t    magic       = 0;
    int32_t     shape       = ALGUI_SEAL_CIRCLE;
    alg_color   color{210, 32, 42, 238};
    std::string top_text    = "易语言现代图形引擎测试专用章";
    std::string center_text = "演示专用章";
    std::string bottom_text = "NO.20261211";
    bool        show_star   = true;
    float       top_arc_deg = 220.0f;
    float       outer_w     = 3.4f;
    float       inner_w     = 1.2f;
};

SealStampState* seal_of(alg_widget w) {
    return static_cast<SealStampState*>(state_of(w, kSealStampMagic));
}

void draw_pentagram(alg_canvas* cv, float cx, float cy, float r_out, alg_color color) {
    const float r_in = r_out * 0.381966f;
    alg_point pts[10]{};
    for (int32_t i = 0; i < 10; ++i) {
        const float deg = -90.0f + static_cast<float>(i) * 36.0f;
        const float rad = deg * (kPi / 180.0f);
        const float r = (i & 1) ? r_in : r_out;
        pts[i] = {cx + r * std::cos(rad), cy + r * std::sin(rad)};
    }
    alg_canvas_fill_polygon(cv, pts, 10, color);
}

int32_t ALG_CALL seal_stamp_proc(alg_widget self, int32_t event,
                                 const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) SealStampState{};
        s->magic = kSealStampMagic;
        return 1;
    }
    auto* s = static_cast<SealStampState*>(raw);
    if (s->magic != kSealStampMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~SealStampState();
        return 1;
    }

    if (event == ALG_WE_PAINT && info->canvas != nullptr) {
        alg_canvas* cv = info->canvas;
        const alg_rect b = alg_widget_get_bounds(self);
        const float cx = b.x + b.w * 0.5f;
        const float cy = b.y + b.h * 0.5f;

        if (s->shape == ALGUI_SEAL_RECT) {
            const alg_rect rc{b.x + 6.0f, b.y + 6.0f, std::max(10.0f, b.w - 12.0f),
                              std::max(10.0f, b.h - 12.0f)};
            const algui_border_side bs{ALGUI_LINE_THICK_THIN, 1.3f, s->color};
            algui_draw_compound_border(cv, &rc, &bs, &bs, &bs, &bs);
            if (!s->top_text.empty()) {
                const alg_rect tr{rc.x + 8.0f, rc.y + 8.0f, rc.w - 16.0f, rc.h * 0.45f};
                alg_canvas_draw_text_weighted(cv, self, s->top_text.c_str(), &tr, s->color,
                                              ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 700);
            }
            if (!s->center_text.empty()) {
                const alg_rect mr{rc.x + 8.0f, rc.y + rc.h * 0.48f, rc.w - 16.0f, rc.h * 0.42f};
                alg_canvas_draw_text_sized(cv, self, s->center_text.c_str(), &mr, s->color,
                                           ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.0f);
            }
            return 1;
        }

        // 圆形或椭圆公章
        float rx = std::max(16.0f, b.w * 0.5f - 6.0f);
        float ry = std::max(16.0f, b.h * 0.5f - 6.0f);
        if (s->shape == ALGUI_SEAL_CIRCLE) {
            const float r = std::min(rx, ry);
            rx = r; ry = r;
        }
        const float min_r = std::min(rx, ry);
        const alg_rect outer_rc{cx - rx, cy - ry, rx * 2.0f, ry * 2.0f};
        alg_canvas_fill_ring_sector(cv, &outer_rc, std::max(0.0f, min_r - s->outer_w),
                                    0.0f, 360.0f, s->color);
        if (s->inner_w > 0.2f) {
            const float gap = s->outer_w + 2.8f;
            const float irx = std::max(4.0f, rx - gap);
            const float iry = std::max(4.0f, ry - gap);
            const alg_rect inner_rc{cx - irx, cy - iry, irx * 2.0f, iry * 2.0f};
            alg_canvas_fill_ring_sector(cv, &inner_rc, std::max(0.0f, std::min(irx, iry) - s->inner_w),
                                        0.0f, 360.0f, s->color);
        }

        // 顶部沿弧线旋转排字（ObjectAligByEllipse 算法）
        const float text_inset = s->outer_w + s->inner_w + min_r * 0.20f;
        const float trx = std::max(8.0f, rx - text_inset);
        const float try_ = std::max(8.0f, ry - text_inset);
        if (!s->top_text.empty()) {
            algui_draw_arc_text(cv, self, s->top_text.c_str(), cx, cy, trx, try_,
                                -90.0f, s->top_arc_deg, 0, std::clamp(min_r * 0.19f, 10.0f, 17.0f),
                                s->color);
        }
        // 底部防伪码反向弧排（保持正向可读）
        if (!s->bottom_text.empty()) {
            algui_draw_arc_text(cv, self, s->bottom_text.c_str(), cx, cy, trx * 1.04f, try_ * 1.04f,
                                90.0f, -76.0f, 1, std::clamp(min_r * 0.13f, 8.5f, 11.5f),
                                s->color);
        }
        // 中心五角星
        if (s->show_star) {
            draw_pentagram(cv, cx, cy - ry * 0.04f, min_r * 0.27f, s->color);
        }
        // 中心下方横排专用章名称
        if (!s->center_text.empty()) {
            const alg_rect cr{cx - rx * 0.72f, cy + ry * 0.26f, rx * 1.44f, ry * 0.28f};
            alg_canvas_draw_text_sized(cv, self, s->center_text.c_str(), &cr, s->color,
                                       ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE,
                                       std::clamp(min_r * 0.17f, 10.0f, 14.5f));
        }
        return 1;
    }
    return 0;
}

} // namespace

int32_t algui_sheet_tabs_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SHEET_TABS;
    cls.user_data_size = sizeof(SheetTabsState);
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &sheet_tabs_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

int32_t algui_art_text_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_ART_TEXT;
    cls.user_data_size = sizeof(ArtTextState);
    cls.flags = 0;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &art_text_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

int32_t algui_seal_stamp_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SEAL_STAMP;
    cls.user_data_size = sizeof(SealStampState);
    cls.flags = 0;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &seal_stamp_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_sheet_tabs_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_SHEET_TABS, rect);
}
int32_t ALG_CALL algui_sheet_tabs_add(alg_widget w, const char* name_utf8, alg_color accent_color) {
    auto* s = sheet_tabs_of(w);
    if (s == nullptr) return -1;
    s->tabs.push_back(SheetTabItem{name_utf8 ? name_utf8 : "", accent_color});
    alg_widget_invalidate(w);
    return static_cast<int32_t>(s->tabs.size()) - 1;
}
void ALG_CALL algui_sheet_tabs_set_active(alg_widget w, int32_t index) {
    if (auto* s = sheet_tabs_of(w)) {
        if (index >= 0 && index < static_cast<int32_t>(s->tabs.size())) {
            s->active_idx = index;
            alg_widget_invalidate(w);
        }
    }
}
int32_t ALG_CALL algui_sheet_tabs_active(alg_widget w) {
    auto* s = sheet_tabs_of(w);
    return s ? s->active_idx : -1;
}
int32_t ALG_CALL algui_sheet_tabs_count(alg_widget w) {
    auto* s = sheet_tabs_of(w);
    return s ? static_cast<int32_t>(s->tabs.size()) : 0;
}
void ALG_CALL algui_sheet_tabs_set_split_ratio(alg_widget w, float ratio) {
    if (auto* s = sheet_tabs_of(w)) { s->split_ratio = std::clamp(ratio, 0.2f, 0.9f); alg_widget_invalidate(w); }
}
void ALG_CALL algui_sheet_tabs_set_hscroll(alg_widget w, float pos_ratio, float page_ratio) {
    if (auto* s = sheet_tabs_of(w)) {
        s->hscroll_pos = std::clamp(pos_ratio, 0.0f, 1.0f);
        s->hscroll_page = std::clamp(page_ratio, 0.1f, 1.0f);
        alg_widget_invalidate(w);
    }
}
void ALG_CALL algui_sheet_tabs_on_change(alg_widget w, algui_sheet_tab_fn fn, void* user) {
    if (auto* s = sheet_tabs_of(w)) { s->on_change = fn; s->change_user = user; }
}
void ALG_CALL algui_sheet_tabs_on_add(alg_widget w, algui_split_btn_fn fn, void* user) {
    if (auto* s = sheet_tabs_of(w)) { s->on_add = fn; s->add_user = user; }
}
void ALG_CALL algui_sheet_tabs_on_split(alg_widget w, algui_sheet_split_fn fn, void* user) {
    if (auto* s = sheet_tabs_of(w)) { s->on_split = fn; s->split_user = user; }
}

alg_widget ALG_CALL algui_art_text_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_ART_TEXT, rect);
}
void ALG_CALL algui_art_text_set_text(alg_widget w, const char* text_utf8) {
    if (auto* s = art_text_of(w)) { s->text = text_utf8 ? text_utf8 : ""; alg_widget_invalidate(w); }
}
void ALG_CALL algui_art_text_set_effect(alg_widget w, const alg_text_effect_desc* desc) {
    if (auto* s = art_text_of(w); s && desc) { s->fx = *desc; alg_widget_invalidate(w); }
}
void ALG_CALL algui_art_text_set_arc_span(alg_widget w, float span_deg) {
    if (auto* s = art_text_of(w)) { s->arc_span = span_deg; alg_widget_invalidate(w); }
}

alg_widget ALG_CALL algui_seal_stamp_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_SEAL_STAMP, rect);
}
void ALG_CALL algui_seal_stamp_set_shape(alg_widget w, int32_t shape) {
    if (auto* s = seal_of(w)) { s->shape = shape; alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_color(alg_widget w, alg_color color) {
    if (auto* s = seal_of(w)) { s->color = color; alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_top_text(alg_widget w, const char* text_utf8) {
    if (auto* s = seal_of(w)) { s->top_text = text_utf8 ? text_utf8 : ""; alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_center_text(alg_widget w, const char* text_utf8) {
    if (auto* s = seal_of(w)) { s->center_text = text_utf8 ? text_utf8 : ""; alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_bottom_text(alg_widget w, const char* text_utf8) {
    if (auto* s = seal_of(w)) { s->bottom_text = text_utf8 ? text_utf8 : ""; alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_show_star(alg_widget w, int32_t show) {
    if (auto* s = seal_of(w)) { s->show_star = (show != 0); alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_top_arc_deg(alg_widget w, float span_deg) {
    if (auto* s = seal_of(w)) { s->top_arc_deg = span_deg; alg_widget_invalidate(w); }
}
void ALG_CALL algui_seal_stamp_set_ring_widths(alg_widget w, float outer_w, float inner_w) {
    if (auto* s = seal_of(w)) { s->outer_w = outer_w; s->inner_w = inner_w; alg_widget_invalidate(w); }
}

} // extern "C"
