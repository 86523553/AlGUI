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

constexpr float kPi = 3.14159265358979323846f;

struct StripeSpec {
    float offset = 0.0f; ///< 从外边缘向内偏移到本条子线中心 (px)
    float width  = 1.0f; ///< 本条子线宽度 (px)
};

struct BorderDecomposition {
    int32_t    count       = 0;
    StripeSpec stripes[3]  = {};
    float      total_width = 0.0f;
    bool       dashed      = false;
    int32_t    dash_style  = ALGUI_LINE_SOLID;
};

BorderDecomposition decompose_border(int32_t style, float base_w) {
    BorderDecomposition d{};
    if (style == ALGUI_LINE_NONE) return d;
    const float w = base_w > 0.25f ? base_w : 1.0f;
    const float gap = std::max(1.5f, w * 1.15f);

    switch (style) {
        case ALGUI_LINE_DOUBLE_EQUAL: {
            d.count = 2;
            d.stripes[0] = {w * 0.5f, w};
            d.stripes[1] = {w + gap + w * 0.5f, w};
            d.total_width = w * 2.0f + gap;
            break;
        }
        case ALGUI_LINE_THICK_THIN: {
            const float w0 = std::max(2.0f, w * 1.8f);
            const float w1 = std::max(1.0f, w * 0.85f);
            d.count = 2;
            d.stripes[0] = {w0 * 0.5f, w0};
            d.stripes[1] = {w0 + gap + w1 * 0.5f, w1};
            d.total_width = w0 + gap + w1;
            break;
        }
        case ALGUI_LINE_THIN_THICK: {
            const float w0 = std::max(1.0f, w * 0.85f);
            const float w1 = std::max(2.0f, w * 1.8f);
            d.count = 2;
            d.stripes[0] = {w0 * 0.5f, w0};
            d.stripes[1] = {w0 + gap + w1 * 0.5f, w1};
            d.total_width = w0 + gap + w1;
            break;
        }
        case ALGUI_LINE_TRIPLE: {
            const float w_thin = std::max(1.0f, w * 0.8f);
            const float w_mid  = std::max(1.8f, w * 1.5f);
            const float g = std::max(1.4f, w * 0.95f);
            d.count = 3;
            d.stripes[0] = {w_thin * 0.5f, w_thin};
            d.stripes[1] = {w_thin + g + w_mid * 0.5f, w_mid};
            d.stripes[2] = {w_thin + g + w_mid + g + w_thin * 0.5f, w_thin};
            d.total_width = w_thin * 2.0f + w_mid + g * 2.0f;
            break;
        }
        case ALGUI_LINE_DASH:
        case ALGUI_LINE_DOT:
        case ALGUI_LINE_DASH_DOT:
        case ALGUI_LINE_DASH_DOT_DOT: {
            d.count = 1;
            d.stripes[0] = {w * 0.5f, w};
            d.total_width = w;
            d.dashed = true;
            d.dash_style = style;
            break;
        }
        default: {
            d.count = 1;
            d.stripes[0] = {w * 0.5f, w};
            d.total_width = w;
            break;
        }
    }
    return d;
}

void draw_dashed_segment(alg_canvas* canvas, float x0, float y0, float x1, float y1,
                         float width, int32_t style, alg_color color) {
    if (canvas == nullptr || color.a == 0 || width <= 0.0f) return;
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.001f) return;

    if (style == ALGUI_LINE_SOLID) {
        draw_fluent_segment(canvas, x0, y0, x1, y1, width, color);
        return;
    }

    const float ux = dx / len;
    const float uy = dy / len;
    const float unit = std::max(1.5f, width);
    float pattern[6]{};
    int32_t pat_n = 0;
    switch (style) {
        case ALGUI_LINE_DASH:
            pattern[0] = unit * 4.0f; pattern[1] = unit * 2.4f; pat_n = 2;
            break;
        case ALGUI_LINE_DOT:
            pattern[0] = unit * 1.1f; pattern[1] = unit * 2.0f; pat_n = 2;
            break;
        case ALGUI_LINE_DASH_DOT:
            pattern[0] = unit * 4.5f; pattern[1] = unit * 2.0f;
            pattern[2] = unit * 1.1f; pattern[3] = unit * 2.0f; pat_n = 4;
            break;
        case ALGUI_LINE_DASH_DOT_DOT:
            pattern[0] = unit * 4.5f; pattern[1] = unit * 1.8f;
            pattern[2] = unit * 1.1f; pattern[3] = unit * 1.8f;
            pattern[4] = unit * 1.1f; pattern[5] = unit * 1.8f; pat_n = 6;
            break;
        default:
            draw_fluent_segment(canvas, x0, y0, x1, y1, width, color);
            return;
    }

    float t = 0.0f;
    int32_t idx = 0;
    while (t < len) {
        const float seg = pattern[idx % pat_n];
        const float t_end = std::min(len, t + seg);
        if ((idx & 1) == 0 && t_end > t + 0.01f) {
            draw_fluent_segment(canvas, x0 + ux * t, y0 + uy * t,
                                x0 + ux * t_end, y0 + uy * t_end, width, color);
        }
        t = t_end;
        ++idx;
    }
}

/// 计算相邻边的缩进，使内外边线对齐。
float corner_inset_for_stripe(const BorderDecomposition& adj, int32_t stripe_idx,
                              int32_t self_count) {
    if (adj.count <= 0) return 0.0f;
    if (stripe_idx == 0) return 0.0f; // 最外侧线顶满外角
    if (adj.count == 1) return adj.total_width;
    if (stripe_idx == self_count - 1) {
        // 最内侧线对齐邻边最内侧线的中心向内半宽处（正好严丝合缝）
        const StripeSpec& last = adj.stripes[adj.count - 1];
        return std::max(0.0f, last.offset - last.width * 0.5f);
    }
    // 三线的中间线对齐邻边中间线
    const int32_t mapped = std::min(stripe_idx, adj.count - 1);
    const StripeSpec& s = adj.stripes[mapped];
    return std::max(0.0f, s.offset - s.width * 0.5f);
}

void draw_arrow_head(alg_canvas* canvas, float tip_x, float tip_y, float dir_x, float dir_y,
                     float width, int32_t style, alg_color color) {
    if (canvas == nullptr || color.a == 0 || style == ALGUI_ARROW_NONE) return;
    const float sz = std::max(6.5f, width * 3.8f);
    const float hw = sz * 0.52f;
    const float nx = -dir_y;
    const float ny = dir_x;
    const float bx = tip_x - dir_x * sz;
    const float by = tip_y - dir_y * sz;

    switch (style) {
        case ALGUI_ARROW_TRIANGLE: {
            const alg_point pts[3] = {
                {tip_x, tip_y},
                {bx + nx * hw, by + ny * hw},
                {bx - nx * hw, by - ny * hw},
            };
            alg_canvas_fill_polygon(canvas, pts, 3, color);
            break;
        }
        case ALGUI_ARROW_OPEN_V: {
            const float sw = std::max(1.3f, width);
            draw_fluent_segment(canvas, tip_x, tip_y, bx + nx * hw, by + ny * hw, sw, color);
            draw_fluent_segment(canvas, tip_x, tip_y, bx - nx * hw, by - ny * hw, sw, color);
            break;
        }
        case ALGUI_ARROW_DIAMOND: {
            const float mx = tip_x - dir_x * (sz * 0.55f);
            const float my = tip_y - dir_y * (sz * 0.55f);
            const float tail_x = tip_x - dir_x * (sz * 1.1f);
            const float tail_y = tip_y - dir_y * (sz * 1.1f);
            const alg_point pts[4] = {
                {tip_x, tip_y},
                {mx + nx * hw * 0.85f, my + ny * hw * 0.85f},
                {tail_x, tail_y},
                {mx - nx * hw * 0.85f, my - ny * hw * 0.85f},
            };
            alg_canvas_fill_polygon(canvas, pts, 4, color);
            break;
        }
        case ALGUI_ARROW_CIRCLE: {
            const float r = std::max(3.2f, width * 1.85f);
            const float cx = tip_x - dir_x * r;
            const float cy = tip_y - dir_y * r;
            const alg_rect er{cx - r, cy - r, r * 2.0f, r * 2.0f};
            alg_canvas_fill_ellipse(canvas, &er, color);
            break;
        }
        case ALGUI_ARROW_STEALTH: {
            const float notch_x = tip_x - dir_x * (sz * 0.72f);
            const float notch_y = tip_y - dir_y * (sz * 0.72f);
            const alg_point pts[4] = {
                {tip_x, tip_y},
                {bx + nx * hw, by + ny * hw},
                {notch_x, notch_y},
                {bx - nx * hw, by - ny * hw},
            };
            alg_canvas_fill_polygon(canvas, pts, 4, color);
            break;
        }
        case ALGUI_ARROW_BAR: {
            const float sw = std::max(1.5f, width * 1.1f);
            draw_fluent_segment(canvas, tip_x + nx * hw, tip_y + ny * hw,
                                tip_x - nx * hw, tip_y - ny * hw, sw, color);
            break;
        }
        default:
            break;
    }
}

float arrow_shaft_trim(float width, int32_t style) {
    if (style == ALGUI_ARROW_TRIANGLE || style == ALGUI_ARROW_STEALTH) {
        return std::max(4.5f, width * 2.6f);
    }
    if (style == ALGUI_ARROW_DIAMOND) return std::max(4.0f, width * 2.2f);
    if (style == ALGUI_ARROW_CIRCLE) return std::max(2.8f, width * 1.5f);
    return 0.0f;
}

std::vector<std::string> split_utf8_chars(const char* text) {
    std::vector<std::string> chars;
    if (text == nullptr) return chars;
    const size_t n = std::strlen(text);
    size_t i = 0;
    while (i < n) {
        const unsigned char b = static_cast<unsigned char>(text[i]);
        size_t len = 1;
        if (b < 0x80u) len = 1;
        else if ((b & 0xE0u) == 0xC0u) len = 2;
        else if ((b & 0xF0u) == 0xE0u) len = 3;
        else if ((b & 0xF8u) == 0xF0u) len = 4;
        if (i + len > n) len = n - i;
        chars.emplace_back(text + i, len);
        i += len;
    }
    return chars;
}

constexpr uint32_t kSlashTableMagic = 0x534C5442u; // 'SLTB'

struct SlashCell {
    std::string text;
    alg_color   bg{255, 255, 255, 255};
    int32_t     hatch_style = ALGUI_HATCH_NONE;
    alg_color   hatch_fg{214, 224, 238, 255};
};

struct SlashTableState {
    uint32_t               magic = 0;
    int32_t                rows  = 0;
    int32_t                cols  = 0;
    std::vector<float>     col_w;
    std::vector<float>     row_h;
    std::vector<SlashCell> cells;

    algui_border_side outer_border{ALGUI_LINE_DOUBLE_EQUAL, 1.2f, {42, 68, 108, 255}};
    algui_border_side header_border{ALGUI_LINE_THICK_THIN, 1.1f, {58, 92, 146, 255}};
    algui_border_side grid_border{ALGUI_LINE_DASH, 1.0f, {196, 206, 220, 255}};

    int32_t                  diag_mode = 2;
    std::vector<std::string> diag_labels;

    alg_widget cell_tip  = 0;
    int32_t    hover_row = -1;
    int32_t    hover_col = -1;
};

SlashTableState* slash_table_of(alg_widget w) {
    return static_cast<SlashTableState*>(state_of(w, kSlashTableMagic));
}

bool slash_cell_rect_local(const SlashTableState& s, const alg_rect& b,
                           int32_t r, int32_t c, alg_rect& out) {
    if (r < 0 || r >= s.rows || c < 0 || c >= s.cols) return false;
    const float pad = 4.0f;
    float x = b.x + pad;
    float y = b.y + pad;
    for (int32_t i = 0; i < c; ++i) x += s.col_w[static_cast<size_t>(i)];
    for (int32_t i = 0; i < r; ++i) y += s.row_h[static_cast<size_t>(i)];
    out = alg_rect{x, y, s.col_w[static_cast<size_t>(c)], s.row_h[static_cast<size_t>(r)]};
    return true;
}

void slash_table_hit(const SlashTableState& s, const alg_rect& b, float lx, float ly,
                     int32_t& out_r, int32_t& out_c) {
    out_r = -1;
    out_c = -1;
    const float wx = b.x + lx;
    const float wy = b.y + ly;
    for (int32_t r = 0; r < s.rows; ++r) {
        for (int32_t c = 0; c < s.cols; ++c) {
            alg_rect rc{};
            slash_cell_rect_local(s, b, r, c, rc);
            if (wx >= rc.x && wx <= rc.x + rc.w && wy >= rc.y && wy <= rc.y + rc.h) {
                out_r = r;
                out_c = c;
                return;
            }
        }
    }
}

int32_t ALG_CALL slash_table_proc(alg_widget self, int32_t event,
                                  const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) SlashTableState{};
        s->magic = kSlashTableMagic;
        return 1;
    }
    auto* s = static_cast<SlashTableState*>(raw);
    if (s->magic != kSlashTableMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~SlashTableState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;
            alg_canvas_fill_rect(cv, &b, alg_color{255, 255, 255, 255});
            if (s->rows <= 0 || s->cols <= 0) return 1;

            float total_w = 0.0f, total_h = 0.0f;
            for (float w : s->col_w) total_w += w;
            for (float h : s->row_h) total_h += h;
            const alg_rect table_rc{b.x + 4.0f, b.y + 4.0f, total_w, total_h};

            alg_canvas_push_clip_rect(cv, &b);
            // 1. 单元格底色 / 底纹 / 文本
            for (int32_t r = 0; r < s->rows; ++r) {
                for (int32_t c = 0; c < s->cols; ++c) {
                    alg_rect rc{};
                    slash_cell_rect_local(*s, b, r, c, rc);
                    const SlashCell& cell = s->cells[static_cast<size_t>(r * s->cols + c)];
                    if (r == 0 && c == 0 && !s->diag_labels.empty()) {
                        std::vector<const char*> ptrs;
                        ptrs.reserve(s->diag_labels.size());
                        for (const auto& str : s->diag_labels) ptrs.push_back(str.c_str());
                        algui_draw_diagonal_header(
                            cv, self, &rc, s->diag_mode, ptrs.data(),
                            static_cast<int32_t>(ptrs.size()), s->header_border.color,
                            alg_color{34, 42, 58, 255}, cell.bg, 10.5f);
                        continue;
                    }
                    if (cell.hatch_style != ALGUI_HATCH_NONE) {
                        algui_draw_hatch_rect(cv, &rc, cell.hatch_style, cell.hatch_fg, cell.bg,
                                              7.0f);
                    } else if (cell.bg.a > 0) {
                        alg_canvas_fill_rect(cv, &rc, cell.bg);
                    }
                    if (r == s->hover_row && c == s->hover_col && (r > 0 || c > 0)) {
                        alg_canvas_fill_rect(cv, &rc, alg_color{58, 123, 213, 24});
                    }
                    if (!cell.text.empty()) {
                        const alg_rect tr{rc.x + 6.0f, rc.y + 2.0f,
                                          std::max(0.0f, rc.w - 12.0f),
                                          std::max(0.0f, rc.h - 4.0f)};
                        alg_canvas_push_clip_rect(cv, &tr);
                        const alg_color tc = (r == 0 || c == 0) ? alg_color{28, 38, 56, 255}
                                                                : alg_color{52, 58, 70, 255};
                        const alg_halign ha = (r == 0) ? ALG_ALIGN_CENTER : ALG_ALIGN_LEFT;
                        if (r == 0) {
                            alg_canvas_draw_text_weighted(cv, self, cell.text.c_str(), &tr, tc, ha,
                                                          ALG_VALIGN_MIDDLE, 600);
                        } else {
                            alg_canvas_draw_text_sized(cv, self, cell.text.c_str(), &tr, tc, ha,
                                                       ALG_VALIGN_MIDDLE, 11.5f);
                        }
                        alg_canvas_pop_clip(cv);
                    }
                }
            }

            // 2. 内部网格线（普通虚线/细线）+ 表头下复合分隔线
            float y = table_rc.y;
            for (int32_t r = 0; r < s->rows - 1; ++r) {
                y += s->row_h[static_cast<size_t>(r)];
                const algui_border_side& bs = (r == 0) ? s->header_border : s->grid_border;
                algui_draw_styled_line(cv, table_rc.x + 3.0f, y,
                                       table_rc.x + table_rc.w - 3.0f, y, bs.width, bs.style,
                                       bs.color);
            }
            float x = table_rc.x;
            for (int32_t c = 0; c < s->cols - 1; ++c) {
                x += s->col_w[static_cast<size_t>(c)];
                const algui_border_side& bs = (c == 0) ? s->header_border : s->grid_border;
                algui_draw_styled_line(cv, x, table_rc.y + 3.0f, x,
                                       table_rc.y + table_rc.h - 3.0f, bs.width, bs.style,
                                       bs.color);
            }

            // 3. 四周复合边框（自动拐角衔接！）
            algui_draw_compound_border(cv, &table_rc, &s->outer_border, &s->outer_border,
                                       &s->outer_border, &s->outer_border);
            alg_canvas_pop_clip(cv);
            return 1;
        }
        case ALG_WE_POINTER_MOVE: {
            int32_t hr = -1, hc = -1;
            slash_table_hit(*s, b, info->x, info->y, hr, hc);
            if (hr != s->hover_row || hc != s->hover_col) {
                s->hover_row = hr;
                s->hover_col = hc;
                if (s->cell_tip != 0) {
                    if (hr >= 0 && hc >= 0 && !(hr == 0 && hc == 0 && !s->diag_labels.empty())) {
                        alg_rect rc{};
                        slash_cell_rect_local(*s, b, hr, hc, rc);
                        const std::string& txt =
                            s->cells[static_cast<size_t>(hr * s->cols + hc)].text;
                        algui_cell_tip_show_if_overflow(s->cell_tip, self, &rc, txt.c_str(), 6.0f);
                    } else {
                        algui_cell_tip_hide(s->cell_tip);
                    }
                }
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_LEAVE: {
            if (s->hover_row != -1 || s->hover_col != -1) {
                s->hover_row = -1;
                s->hover_col = -1;
                if (s->cell_tip != 0) algui_cell_tip_hide(s->cell_tip);
                alg_widget_invalidate(self);
            }
            return 1;
        }
        default:
            return 0;
    }
}

} // namespace

int32_t algui_slash_table_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SLASH_TABLE;
    cls.user_data_size = sizeof(SlashTableState);
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &slash_table_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

void ALG_CALL algui_draw_styled_line(alg_canvas* canvas, float x0, float y0, float x1, float y1,
                                     float width, int32_t line_style, alg_color color) {
    if (canvas == nullptr || color.a == 0 || line_style == ALGUI_LINE_NONE) return;
    const BorderDecomposition dec = decompose_border(line_style, width);
    if (dec.count <= 0) return;

    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.001f) return;

    if (dec.count == 1) {
        draw_dashed_segment(canvas, x0, y0, x1, y1, dec.stripes[0].width,
                            dec.dashed ? dec.dash_style : ALGUI_LINE_SOLID, color);
        return;
    }
    const float nx = -dy / len;
    const float ny = dx / len;
    const float half_total = dec.total_width * 0.5f;
    for (int32_t i = 0; i < dec.count; ++i) {
        const float shift = dec.stripes[i].offset - half_total;
        draw_fluent_segment(canvas, x0 + nx * shift, y0 + ny * shift,
                            x1 + nx * shift, y1 + ny * shift, dec.stripes[i].width, color);
    }
}

void ALG_CALL algui_draw_compound_border(alg_canvas* canvas, const alg_rect* rect,
                                         const algui_border_side* top,
                                         const algui_border_side* right,
                                         const algui_border_side* bottom,
                                         const algui_border_side* left) {
    if (canvas == nullptr || rect == nullptr || rect->w <= 0.0f || rect->h <= 0.0f) return;
    const algui_border_side none{ALGUI_LINE_NONE, 0.0f, {0, 0, 0, 0}};
    const algui_border_side& st = top ? *top : none;
    const algui_border_side& sr = right ? *right : none;
    const algui_border_side& sb = bottom ? *bottom : none;
    const algui_border_side& sl = left ? *left : none;

    const BorderDecomposition dt = decompose_border(st.style, st.width);
    const BorderDecomposition dr = decompose_border(sr.style, sr.width);
    const BorderDecomposition db = decompose_border(sb.style, sb.width);
    const BorderDecomposition dl = decompose_border(sl.style, sl.width);

    const float x0 = rect->x;
    const float y0 = rect->y;
    const float x1 = rect->x + rect->w;
    const float y1 = rect->y + rect->h;

    // 顶边（向内为 +y）
    for (int32_t k = 0; k < dt.count; ++k) {
        const float y = y0 + dt.stripes[k].offset;
        const float in_l = corner_inset_for_stripe(dl, k, dt.count);
        const float in_r = corner_inset_for_stripe(dr, k, dt.count);
        draw_dashed_segment(canvas, x0 + in_l, y, x1 - in_r, y, dt.stripes[k].width,
                            dt.dashed ? dt.dash_style : ALGUI_LINE_SOLID, st.color);
    }
    // 底边（向内为 -y）
    for (int32_t k = 0; k < db.count; ++k) {
        const float y = y1 - db.stripes[k].offset;
        const float in_l = corner_inset_for_stripe(dl, k, db.count);
        const float in_r = corner_inset_for_stripe(dr, k, db.count);
        draw_dashed_segment(canvas, x0 + in_l, y, x1 - in_r, y, db.stripes[k].width,
                            db.dashed ? db.dash_style : ALGUI_LINE_SOLID, sb.color);
    }
    // 左边（向内为 +x）
    for (int32_t k = 0; k < dl.count; ++k) {
        const float x = x0 + dl.stripes[k].offset;
        const float in_t = corner_inset_for_stripe(dt, k, dl.count);
        const float in_b = corner_inset_for_stripe(db, k, dl.count);
        draw_dashed_segment(canvas, x, y0 + in_t, x, y1 - in_b, dl.stripes[k].width,
                            dl.dashed ? dl.dash_style : ALGUI_LINE_SOLID, sl.color);
    }
    // 右边（向内为 -x）
    for (int32_t k = 0; k < dr.count; ++k) {
        const float x = x1 - dr.stripes[k].offset;
        const float in_t = corner_inset_for_stripe(dt, k, dr.count);
        const float in_b = corner_inset_for_stripe(db, k, dr.count);
        draw_dashed_segment(canvas, x, y0 + in_t, x, y1 - in_b, dr.stripes[k].width,
                            dr.dashed ? dr.dash_style : ALGUI_LINE_SOLID, sr.color);
    }
}

void ALG_CALL algui_draw_hatch_rect(alg_canvas* canvas, const alg_rect* rect, int32_t hatch_style,
                                    alg_color fg, alg_color bg, float spacing) {
    if (canvas == nullptr || rect == nullptr || rect->w <= 0.0f || rect->h <= 0.0f) return;
    if (bg.a > 0) alg_canvas_fill_rect(canvas, rect, bg);
    if (hatch_style == ALGUI_HATCH_NONE || fg.a == 0) return;

    const float sp = spacing >= 3.0f ? spacing : 7.0f;
    const float sw = 1.0f;
    alg_canvas_push_clip_rect(canvas, rect);

    const float x0 = rect->x, y0 = rect->y;
    const float x1 = rect->x + rect->w, y1 = rect->y + rect->h;

    if (hatch_style == ALGUI_HATCH_HORIZONTAL || hatch_style == ALGUI_HATCH_CROSS) {
        for (float y = y0 + sp * 0.5f; y < y1; y += sp) {
            draw_fluent_segment(canvas, x0, y, x1, y, sw, fg);
        }
    }
    if (hatch_style == ALGUI_HATCH_VERTICAL || hatch_style == ALGUI_HATCH_CROSS) {
        for (float x = x0 + sp * 0.5f; x < x1; x += sp) {
            draw_fluent_segment(canvas, x, y0, x, y1, sw, fg);
        }
    }
    if (hatch_style == ALGUI_HATCH_FDIAG || hatch_style == ALGUI_HATCH_DIAGCROSS) {
        for (float d = -rect->h; d < rect->w + rect->h; d += sp) {
            draw_fluent_segment(canvas, x0 + d, y1, x0 + d + rect->h, y0, sw, fg);
        }
    }
    if (hatch_style == ALGUI_HATCH_BDIAG || hatch_style == ALGUI_HATCH_DIAGCROSS) {
        for (float d = -rect->h; d < rect->w + rect->h; d += sp) {
            draw_fluent_segment(canvas, x0 + d, y0, x0 + d + rect->h, y1, sw, fg);
        }
    }
    if (hatch_style == ALGUI_HATCH_DOTS) {
        const float r = std::max(1.0f, sp * 0.16f);
        for (float y = y0 + sp * 0.5f; y < y1; y += sp) {
            for (float x = x0 + sp * 0.5f; x < x1; x += sp) {
                const alg_rect dr{x - r, y - r, r * 2.0f, r * 2.0f};
                alg_canvas_fill_ellipse(canvas, &dr, fg);
            }
        }
    }
    if (hatch_style == ALGUI_HATCH_BRICK) {
        const float rh = sp;
        const float bw = sp * 2.0f;
        int32_t row = 0;
        for (float y = y0; y < y1 + rh; y += rh, ++row) {
            draw_fluent_segment(canvas, x0, y, x1, y, sw, fg);
            const float off = (row & 1) ? bw * 0.5f : 0.0f;
            for (float x = x0 + off; x < x1; x += bw) {
                draw_fluent_segment(canvas, x, y, x, std::min(y1, y + rh), sw, fg);
            }
        }
    }
    alg_canvas_pop_clip(canvas);
}

void ALG_CALL algui_draw_arrow_line(alg_canvas* canvas, float x0, float y0, float x1, float y1,
                                    float width, int32_t line_style, int32_t start_arrow,
                                    int32_t end_arrow, alg_color color) {
    if (canvas == nullptr || color.a == 0) return;
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.001f) return;
    const float ux = dx / len;
    const float uy = dy / len;
    const float w = width > 0.25f ? width : 1.5f;

    const float trim0 = std::min(len * 0.35f, arrow_shaft_trim(w, start_arrow));
    const float trim1 = std::min(len * 0.35f, arrow_shaft_trim(w, end_arrow));
    algui_draw_styled_line(canvas, x0 + ux * trim0, y0 + uy * trim0,
                           x1 - ux * trim1, y1 - uy * trim1, w,
                           line_style == ALGUI_LINE_NONE ? ALGUI_LINE_SOLID : line_style, color);
    if (start_arrow != ALGUI_ARROW_NONE) {
        draw_arrow_head(canvas, x0, y0, -ux, -uy, w, start_arrow, color);
    }
    if (end_arrow != ALGUI_ARROW_NONE) {
        draw_arrow_head(canvas, x1, y1, ux, uy, w, end_arrow, color);
    }
}

void ALG_CALL algui_draw_diagonal_header(alg_canvas* canvas, alg_widget owner,
                                         const alg_rect* rect, int32_t mode,
                                         const char* const* labels_utf8, int32_t count,
                                         alg_color line_color, alg_color text_color,
                                         alg_color bg_color, float font_size) {
    if (canvas == nullptr || rect == nullptr || rect->w <= 2.0f || rect->h <= 2.0f) return;
    if (bg_color.a > 0) alg_canvas_fill_rect(canvas, rect, bg_color);

    const float x0 = rect->x, y0 = rect->y;
    const float x1 = rect->x + rect->w, y1 = rect->y + rect->h;
    const float w = rect->w, h = rect->h;
    const float fs = font_size > 0.0f ? font_size : 10.5f;

    alg_canvas_push_clip_rect(canvas, rect);
    auto draw_lbl = [&](int32_t idx, float rx, float ry, float rw, float rh,
                        alg_halign ha, alg_valign va) {
        if (owner == 0 || labels_utf8 == nullptr || idx >= count || labels_utf8[idx] == nullptr) {
            return;
        }
        const alg_rect lr{x0 + rx * w, y0 + ry * h, rw * w, rh * h};
        alg_canvas_draw_text_sized(canvas, owner, labels_utf8[idx], &lr, text_color, ha, va, fs);
    };

    switch (mode) {
        case 1: { // 反斜线 (左下→右上)
            draw_fluent_segment(canvas, x0, y1, x1, y0, 1.1f, line_color);
            draw_lbl(0, 0.05f, 0.06f, 0.52f, 0.44f, ALG_ALIGN_LEFT, ALG_VALIGN_TOP);
            draw_lbl(1, 0.44f, 0.50f, 0.51f, 0.44f, ALG_ALIGN_RIGHT, ALG_VALIGN_BOTTOM);
            break;
        }
        case 2: { // 双射线三区（中文报表经典三栏斜线表头）
            draw_fluent_segment(canvas, x0, y0, x0 + w * 0.52f, y1, 1.1f, line_color);
            draw_fluent_segment(canvas, x0, y0, x1, y0 + h * 0.48f, 1.1f, line_color);
            draw_lbl(0, 0.04f, 0.56f, 0.42f, 0.38f, ALG_ALIGN_LEFT, ALG_VALIGN_BOTTOM);
            draw_lbl(1, 0.45f, 0.48f, 0.48f, 0.44f, ALG_ALIGN_CENTER, ALG_VALIGN_BOTTOM);
            draw_lbl(2, 0.48f, 0.05f, 0.47f, 0.38f, ALG_ALIGN_RIGHT, ALG_VALIGN_TOP);
            break;
        }
        case 3: { // 三射线四区
            draw_fluent_segment(canvas, x0, y0, x0 + w * 0.35f, y1, 1.0f, line_color);
            draw_fluent_segment(canvas, x0, y0, x1, y1, 1.0f, line_color);
            draw_fluent_segment(canvas, x0, y0, x1, y0 + h * 0.36f, 1.0f, line_color);
            draw_lbl(0, 0.02f, 0.62f, 0.32f, 0.34f, ALG_ALIGN_LEFT, ALG_VALIGN_BOTTOM);
            draw_lbl(1, 0.32f, 0.66f, 0.38f, 0.30f, ALG_ALIGN_CENTER, ALG_VALIGN_BOTTOM);
            draw_lbl(2, 0.60f, 0.38f, 0.37f, 0.32f, ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE);
            draw_lbl(3, 0.56f, 0.04f, 0.40f, 0.30f, ALG_ALIGN_RIGHT, ALG_VALIGN_TOP);
            break;
        }
        default: { // mode 0: 单斜线 (左上→右下)
            draw_fluent_segment(canvas, x0, y0, x1, y1, 1.1f, line_color);
            draw_lbl(0, 0.05f, 0.50f, 0.50f, 0.44f, ALG_ALIGN_LEFT, ALG_VALIGN_BOTTOM);
            draw_lbl(1, 0.44f, 0.06f, 0.51f, 0.44f, ALG_ALIGN_RIGHT, ALG_VALIGN_TOP);
            break;
        }
    }
    alg_canvas_pop_clip(canvas);
}

void ALG_CALL algui_draw_arc_text(alg_canvas* canvas, alg_widget owner, const char* text_utf8,
                                  float cx, float cy, float rx, float ry, float center_deg,
                                  float span_deg, int32_t inward_bottom, float font_size,
                                  alg_color color) {
    if (canvas == nullptr || owner == 0 || text_utf8 == nullptr || rx <= 2.0f || ry <= 2.0f) return;
    const std::vector<std::string> chars = split_utf8_chars(text_utf8);
    if (chars.empty()) return;

    const float fs = font_size > 0.0f ? font_size : 14.0f;
    const int32_t n = static_cast<int32_t>(chars.size());
    const float step = (n > 1) ? (span_deg / static_cast<float>(n - 1)) : 0.0f;
    const float start = (n > 1) ? (center_deg - span_deg * 0.5f) : center_deg;

    for (int32_t i = 0; i < n; ++i) {
        const float deg = start + step * static_cast<float>(i);
        const float rad = deg * (kPi / 180.0f);
        const float px = cx + rx * std::cos(rad);
        const float py = cy + ry * std::sin(rad);

        // 椭圆上点 (rx cos t, ry sin t) 的顺时针切向向量 (-rx sin t, ry cos t)
        const float tx = -rx * std::sin(rad);
        const float ty = ry * std::cos(rad);
        float rot_deg = std::atan2(ty, tx) * (180.0f / kPi);
        if (inward_bottom) {
            rot_deg += 180.0f;
        }

        const float box = fs * 1.9f;
        const alg_rect cr{px - box * 0.5f, py - box * 0.5f, box, box};
        alg_canvas_push_rotation(canvas, rot_deg, px, py);
        alg_canvas_draw_text_sized(canvas, owner, chars[static_cast<size_t>(i)].c_str(), &cr,
                                   color, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, fs);
        alg_canvas_pop_rotation(canvas);
    }
}

alg_widget ALG_CALL algui_slash_table_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_SLASH_TABLE, rect);
}

int32_t ALG_CALL algui_slash_table_set_size(alg_widget w, int32_t rows, int32_t cols) {
    auto* s = slash_table_of(w);
    if (s == nullptr || rows <= 0 || cols <= 0 || rows > 64 || cols > 32) return 0;
    s->rows = rows;
    s->cols = cols;
    s->col_w.assign(static_cast<size_t>(cols), 84.0f);
    s->row_h.assign(static_cast<size_t>(rows), 26.0f);
    s->row_h[0] = 44.0f;
    s->col_w[0] = 112.0f;
    s->cells.assign(static_cast<size_t>(rows * cols), SlashCell{});
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_col_width(alg_widget w, int32_t col, float width) {
    auto* s = slash_table_of(w);
    if (s == nullptr || col < 0 || col >= s->cols || width < 16.0f) return 0;
    s->col_w[static_cast<size_t>(col)] = width;
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_row_height(alg_widget w, int32_t row, float height) {
    auto* s = slash_table_of(w);
    if (s == nullptr || row < 0 || row >= s->rows || height < 14.0f) return 0;
    s->row_h[static_cast<size_t>(row)] = height;
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_cell_text(alg_widget w, int32_t row, int32_t col,
                                                 const char* text_utf8) {
    auto* s = slash_table_of(w);
    if (s == nullptr || row < 0 || row >= s->rows || col < 0 || col >= s->cols) return 0;
    s->cells[static_cast<size_t>(row * s->cols + col)].text = text_utf8 ? text_utf8 : "";
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_cell_bg(alg_widget w, int32_t row, int32_t col,
                                               alg_color bg, int32_t hatch_style,
                                               alg_color hatch_fg) {
    auto* s = slash_table_of(w);
    if (s == nullptr || row < 0 || row >= s->rows || col < 0 || col >= s->cols) return 0;
    SlashCell& cell = s->cells[static_cast<size_t>(row * s->cols + col)];
    cell.bg = bg;
    cell.hatch_style = hatch_style;
    cell.hatch_fg = hatch_fg;
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_outer_border(alg_widget w, int32_t style, float width,
                                                    alg_color color) {
    auto* s = slash_table_of(w);
    if (s == nullptr) return 0;
    s->outer_border = algui_border_side{style, width, color};
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_header_border(alg_widget w, int32_t style, float width,
                                                     alg_color color) {
    auto* s = slash_table_of(w);
    if (s == nullptr) return 0;
    s->header_border = algui_border_side{style, width, color};
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_grid_border(alg_widget w, int32_t style, float width,
                                                   alg_color color) {
    auto* s = slash_table_of(w);
    if (s == nullptr) return 0;
    s->grid_border = algui_border_side{style, width, color};
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_set_diagonal_header(alg_widget w, int32_t mode,
                                                       const char* const* labels_utf8,
                                                       int32_t count) {
    auto* s = slash_table_of(w);
    if (s == nullptr) return 0;
    s->diag_mode = mode;
    s->diag_labels.clear();
    if (labels_utf8 != nullptr && count > 0) {
        for (int32_t i = 0; i < count; ++i) {
            s->diag_labels.emplace_back(labels_utf8[i] ? labels_utf8[i] : "");
        }
    }
    alg_widget_invalidate(w);
    return 1;
}

int32_t ALG_CALL algui_slash_table_cell_rect(alg_widget w, int32_t row, int32_t col,
                                             alg_rect* out_rect) {
    auto* s = slash_table_of(w);
    if (s == nullptr || out_rect == nullptr) return 0;
    const alg_rect b = alg_widget_get_bounds(w);
    return slash_cell_rect_local(*s, b, row, col, *out_rect) ? 1 : 0;
}

void ALG_CALL algui_slash_table_set_cell_tip(alg_widget w, alg_widget cell_tip) {
    auto* s = slash_table_of(w);
    if (s == nullptr) return;
    s->cell_tip = cell_tip;
}

} // extern "C"
