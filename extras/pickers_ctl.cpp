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

namespace {

constexpr uint32_t kMatrixPickerMagic = 0x4D545850u; // 'MTXP'
constexpr uint32_t kStylePickerMagic  = 0x53545950u; // 'STYP'
constexpr uint32_t kSplitButtonMagic  = 0x53504C42u; // 'SPLB'

// 一、algui.matrix_picker（插入表格行列矩阵选择器）
struct MatrixPickerState {
    uint32_t             magic      = 0;
    int32_t              init_rows  = 5;
    int32_t              init_cols  = 7;
    int32_t              max_rows   = 10;
    int32_t              max_cols   = 12;
    int32_t              cur_rows   = 5;
    int32_t              cur_cols   = 7;
    int32_t              hover_rows = 0;
    int32_t              hover_cols = 0;
    algui_matrix_pick_fn on_pick    = nullptr;
    void*                pick_user  = nullptr;
};

MatrixPickerState* matrix_of(alg_widget w) {
    return static_cast<MatrixPickerState*>(state_of(w, kMatrixPickerMagic));
}

void matrix_cell_geom(const MatrixPickerState& s, const alg_rect& b,
                      float& cell_w, float& cell_h, float& pad, float& gap, float& foot_h) {
    pad = 8.0f;
    gap = 3.0f;
    foot_h = 22.0f;
    const float gw = std::max(16.0f, b.w - pad * 2.0f);
    const float gh = std::max(16.0f, b.h - pad * 2.0f - foot_h);
    cell_w = (gw - gap * static_cast<float>(s.cur_cols - 1)) / static_cast<float>(s.cur_cols);
    cell_h = (gh - gap * static_cast<float>(s.cur_rows - 1)) / static_cast<float>(s.cur_rows);
}

int32_t ALG_CALL matrix_picker_proc(alg_widget self, int32_t event,
                                    const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) MatrixPickerState{};
        s->magic = kMatrixPickerMagic;
        return 1;
    }
    auto* s = static_cast<MatrixPickerState*>(raw);
    if (s->magic != kMatrixPickerMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~MatrixPickerState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    float cw = 0, ch = 0, pad = 0, gap = 0, foot_h = 0;
    matrix_cell_geom(*s, b, cw, ch, pad, gap, foot_h);

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;
            alg_canvas_fill_round_rect(cv, &b, 6.0f, alg_color{255, 255, 255, 255});
            alg_canvas_stroke_round_rect(cv, &b, 6.0f, alg_color{204, 212, 224, 255}, 1.0f);

            for (int32_t r = 0; r < s->cur_rows; ++r) {
                for (int32_t c = 0; c < s->cur_cols; ++c) {
                    const alg_rect rc{
                        b.x + pad + static_cast<float>(c) * (cw + gap),
                        b.y + pad + static_cast<float>(r) * (ch + gap),
                        cw, ch};
                    const bool active = (r < s->hover_rows && c < s->hover_cols);
                    alg_canvas_fill_round_rect(
                        cv, &rc, 2.0f,
                        active ? alg_color{216, 234, 255, 255} : alg_color{246, 248, 252, 255});
                    alg_canvas_stroke_round_rect(
                        cv, &rc, 2.0f,
                        active ? alg_color{38, 114, 232, 255} : alg_color{198, 206, 218, 255},
                        active ? 1.4f : 1.0f);
                }
            }

            char buf[64];
            if (s->hover_rows > 0 && s->hover_cols > 0) {
                std::snprintf(buf, sizeof(buf), "插入 %d × %d 表格", s->hover_rows, s->hover_cols);
            } else {
                std::snprintf(buf, sizeof(buf), "移动选择表格行列");
            }
            const alg_rect fr{b.x + pad, b.y + b.h - foot_h - 2.0f, b.w - pad * 2.0f, foot_h};
            alg_canvas_draw_text_sized(cv, self, buf, &fr,
                                       s->hover_rows > 0 ? alg_color{30, 88, 192, 255}
                                                         : alg_color{110, 120, 136, 255},
                                       ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
            return 1;
        }
        case ALG_WE_POINTER_MOVE: {
            const float gx = info->x - pad;
            const float gy = info->y - pad;
            int32_t hc = (gx >= 0.0f) ? (static_cast<int32_t>(gx / (cw + gap)) + 1) : 0;
            int32_t hr = (gy >= 0.0f) ? (static_cast<int32_t>(gy / (ch + gap)) + 1) : 0;
            hc = std::clamp(hc, 0, s->max_cols);
            hr = std::clamp(hr, 0, s->max_rows);
            // 靠近右/底边缘自动扩展矩阵（Word/OStar 经典行为）
            if (hc >= s->cur_cols && s->cur_cols < s->max_cols) s->cur_cols = std::min(s->max_cols, hc + 1);
            if (hr >= s->cur_rows && s->cur_rows < s->max_rows) s->cur_rows = std::min(s->max_rows, hr + 1);
            if (hc < s->init_cols && s->cur_cols > s->init_cols) s->cur_cols = std::max(s->init_cols, hc + 1);
            if (hr < s->init_rows && s->cur_rows > s->init_rows) s->cur_rows = std::max(s->init_rows, hr + 1);
            if (hr != s->hover_rows || hc != s->hover_cols) {
                s->hover_rows = hr;
                s->hover_cols = hc;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_UP: {
            if (s->hover_rows > 0 && s->hover_cols > 0 && s->on_pick) {
                s->on_pick(self, s->hover_rows, s->hover_cols, s->pick_user);
            }
            return 1;
        }
        default:
            return 0;
    }
}

// 二、algui.style_picker（线型 / 底纹 / 箭头 WYSIWYG 预览选择器）
struct ArrowPreset {
    int32_t start_a;
    int32_t end_a;
};
constexpr ArrowPreset kArrowPresets[8] = {
    {ALGUI_ARROW_NONE,     ALGUI_ARROW_NONE},
    {ALGUI_ARROW_NONE,     ALGUI_ARROW_TRIANGLE},
    {ALGUI_ARROW_TRIANGLE, ALGUI_ARROW_TRIANGLE},
    {ALGUI_ARROW_NONE,     ALGUI_ARROW_STEALTH},
    {ALGUI_ARROW_NONE,     ALGUI_ARROW_OPEN_V},
    {ALGUI_ARROW_CIRCLE,   ALGUI_ARROW_TRIANGLE},
    {ALGUI_ARROW_DIAMOND,  ALGUI_ARROW_DIAMOND},
    {ALGUI_ARROW_BAR,      ALGUI_ARROW_BAR},
};

struct StylePickerState {
    uint32_t            magic = 0;
    int32_t             kind  = ALGUI_STYLE_PICK_LINE;
    int32_t             value = 1;
    int32_t             hover = -1;
    alg_color           preview_color{36, 72, 134, 255};
    algui_style_pick_fn on_change   = nullptr;
    void*               change_user = nullptr;
};

StylePickerState* style_picker_of(alg_widget w) {
    return static_cast<StylePickerState*>(state_of(w, kStylePickerMagic));
}

int32_t style_item_count(int32_t kind) {
    if (kind == ALGUI_STYLE_PICK_LINE)  return 9; // SOLID(1)..TRIPLE(9)
    if (kind == ALGUI_STYLE_PICK_HATCH) return 8; // HORIZONTAL(1)..BRICK(8)
    return 8;                                     // 8 arrow combos
}

void style_grid_dims(int32_t kind, int32_t& rows, int32_t& cols) {
    if (kind == ALGUI_STYLE_PICK_LINE) {
        rows = 9; cols = 1;
    } else if (kind == ALGUI_STYLE_PICK_HATCH) {
        rows = 2; cols = 4;
    } else {
        rows = 4; cols = 2;
    }
}

alg_rect style_item_rect(const StylePickerState& s, const alg_rect& b, int32_t idx) {
    int32_t rows = 1, cols = 1;
    style_grid_dims(s.kind, rows, cols);
    const float pad = 6.0f;
    const float gap = (s.kind == ALGUI_STYLE_PICK_LINE) ? 2.0f : 5.0f;
    const float cw = (b.w - pad * 2.0f - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    const float ch = (b.h - pad * 2.0f - gap * static_cast<float>(rows - 1)) / static_cast<float>(rows);
    const int32_t r = idx / cols;
    const int32_t c = idx % cols;
    return alg_rect{b.x + pad + static_cast<float>(c) * (cw + gap),
                    b.y + pad + static_cast<float>(r) * (ch + gap), cw, ch};
}

int32_t style_hit_item(const StylePickerState& s, const alg_rect& b, float lx, float ly) {
    const float wx = b.x + lx;
    const float wy = b.y + ly;
    const int32_t n = style_item_count(s.kind);
    for (int32_t i = 0; i < n; ++i) {
        const alg_rect rc = style_item_rect(s, b, i);
        if (wx >= rc.x && wx <= rc.x + rc.w && wy >= rc.y && wy <= rc.y + rc.h) return i;
    }
    return -1;
}

int32_t ALG_CALL style_picker_proc(alg_widget self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) StylePickerState{};
        s->magic = kStylePickerMagic;
        return 1;
    }
    auto* s = static_cast<StylePickerState*>(raw);
    if (s->magic != kStylePickerMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~StylePickerState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;
            alg_canvas_fill_round_rect(cv, &b, 6.0f, alg_color{255, 255, 255, 255});
            alg_canvas_stroke_round_rect(cv, &b, 6.0f, alg_color{204, 212, 224, 255}, 1.0f);

            const int32_t n = style_item_count(s->kind);
            for (int32_t i = 0; i < n; ++i) {
                const alg_rect rc = style_item_rect(*s, b, i);
                const int32_t val = (s->kind == ALGUI_STYLE_PICK_ARROW) ? i : (i + 1);
                const bool sel = (val == s->value);
                const bool hov = (i == s->hover);

                if (sel) {
                    alg_canvas_fill_round_rect(cv, &rc, 3.0f, alg_color{226, 239, 255, 255});
                    alg_canvas_stroke_round_rect(cv, &rc, 3.0f, alg_color{38, 114, 232, 255}, 1.4f);
                } else if (hov) {
                    alg_canvas_fill_round_rect(cv, &rc, 3.0f, alg_color{241, 245, 250, 255});
                    alg_canvas_stroke_round_rect(cv, &rc, 3.0f, alg_color{184, 196, 214, 255}, 1.0f);
                } else if (s->kind != ALGUI_STYLE_PICK_LINE) {
                    alg_canvas_stroke_round_rect(cv, &rc, 3.0f, alg_color{218, 224, 234, 255}, 1.0f);
                }

                if (s->kind == ALGUI_STYLE_PICK_LINE) {
                    const float cy = rc.y + rc.h * 0.5f;
                    algui_draw_styled_line(cv, rc.x + 8.0f, cy, rc.x + rc.w - 8.0f, cy,
                                           1.35f, val, s->preview_color);
                } else if (s->kind == ALGUI_STYLE_PICK_HATCH) {
                    const alg_rect sw{rc.x + 3.0f, rc.y + 3.0f,
                                      std::max(1.0f, rc.w - 6.0f), std::max(1.0f, rc.h - 6.0f)};
                    algui_draw_hatch_rect(cv, &sw, val, s->preview_color,
                                          alg_color{250, 252, 255, 255}, 6.0f);
                } else {
                    const float cy = rc.y + rc.h * 0.5f;
                    const ArrowPreset ap = kArrowPresets[i];
                    algui_draw_arrow_line(cv, rc.x + 9.0f, cy, rc.x + rc.w - 9.0f, cy,
                                          1.6f, ALGUI_LINE_SOLID, ap.start_a, ap.end_a,
                                          s->preview_color);
                }
            }
            return 1;
        }
        case ALG_WE_POINTER_MOVE: {
            const int32_t h = style_hit_item(*s, b, info->x, info->y);
            if (h != s->hover) {
                s->hover = h;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_LEAVE: {
            if (s->hover != -1) {
                s->hover = -1;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_UP: {
            const int32_t idx = style_hit_item(*s, b, info->x, info->y);
            if (idx >= 0) {
                s->value = (s->kind == ALGUI_STYLE_PICK_ARROW) ? idx : (idx + 1);
                alg_widget_invalidate(self);
                if (s->on_change) s->on_change(self, s->value, s->change_user);
            }
            return 1;
        }
        default:
            return 0;
    }
}

// 三、algui.split_button（分体主动作 + 下拉箭头 + 底部预览条按钮）
struct SplitButtonState {
    uint32_t           magic         = 0;
    std::string        text          = "边框样式";
    alg_color          ind_color{38, 114, 232, 255};
    int32_t            ind_line      = ALGUI_LINE_DOUBLE_EQUAL;
    int32_t            hover_zone    = 0; ///< 0 无, 1 左主区, 2 右下拉区
    int32_t            pressed_zone  = 0;
    bool               dropdown_open = false;
    algui_split_btn_fn on_click      = nullptr;
    void*              click_user    = nullptr;
    algui_split_btn_fn on_dropdown   = nullptr;
    void*              dropdown_user = nullptr;
};

SplitButtonState* split_btn_of(alg_widget w) {
    return static_cast<SplitButtonState*>(state_of(w, kSplitButtonMagic));
}

int32_t split_hit_zone(const alg_rect& b, float lx, float ly) {
    if (lx < 0.0f || ly < 0.0f || lx > b.w || ly > b.h) return 0;
    const float drop_w = std::min(22.0f, b.w * 0.32f);
    return (lx >= b.w - drop_w) ? 2 : 1;
}

int32_t ALG_CALL split_button_proc(alg_widget self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) SplitButtonState{};
        s->magic = kSplitButtonMagic;
        return 1;
    }
    auto* s = static_cast<SplitButtonState*>(raw);
    if (s->magic != kSplitButtonMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~SplitButtonState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* cv = info->canvas;
            if (cv == nullptr) return 0;
            const float drop_w = std::min(22.0f, b.w * 0.32f);
            const float split_x = b.x + b.w - drop_w;

            const alg_color bg_base{250, 252, 255, 255};
            const alg_color bg_hov{232, 241, 253, 255};
            const alg_color bg_pre{210, 228, 252, 255};
            const alg_color border = (s->hover_zone != 0 || s->dropdown_open)
                                         ? alg_color{66, 128, 224, 255}
                                         : alg_color{198, 206, 218, 255};

            alg_canvas_fill_round_rect(cv, &b, 5.0f, bg_base);

            alg_canvas_push_clip_round_rect(cv, &b, 5.0f);
            const alg_rect left_rc{b.x, b.y, b.w - drop_w, b.h};
            const alg_rect right_rc{split_x, b.y, drop_w, b.h};
            if (s->pressed_zone == 1) alg_canvas_fill_rect(cv, &left_rc, bg_pre);
            else if (s->hover_zone == 1) alg_canvas_fill_rect(cv, &left_rc, bg_hov);
            if (s->pressed_zone == 2 || s->dropdown_open) alg_canvas_fill_rect(cv, &right_rc, bg_pre);
            else if (s->hover_zone == 2) alg_canvas_fill_rect(cv, &right_rc, bg_hov);
            alg_canvas_pop_clip(cv);

            // 中间竖分隔线
            draw_fluent_segment(cv, split_x, b.y + 4.0f, split_x, b.y + b.h - 4.0f, 1.0f,
                                alg_color{204, 212, 224, 255});
            alg_canvas_stroke_round_rect(cv, &b, 5.0f, border, 1.0f);

            // 主区文字 + 底部实时预览色条/线型
            const bool has_ind = (s->ind_color.a > 0);
            const alg_rect tr{b.x + 6.0f, b.y + 2.0f, std::max(0.0f, b.w - drop_w - 12.0f),
                              std::max(0.0f, b.h - (has_ind ? 10.0f : 4.0f))};
            alg_canvas_draw_text_sized(cv, self, s->text.c_str(), &tr,
                                       alg_color{30, 38, 52, 255}, ALG_ALIGN_CENTER,
                                       ALG_VALIGN_MIDDLE, 11.5f);
            if (has_ind) {
                const float iy = b.y + b.h - 5.0f;
                if (s->ind_line == ALGUI_LINE_NONE || s->ind_line == ALGUI_LINE_SOLID) {
                    const alg_rect ir{b.x + 8.0f, iy - 1.5f,
                                      std::max(4.0f, b.w - drop_w - 16.0f), 3.0f};
                    alg_canvas_fill_round_rect(cv, &ir, 1.5f, s->ind_color);
                } else {
                    algui_draw_styled_line(cv, b.x + 8.0f, iy, b.x + b.w - drop_w - 8.0f, iy,
                                           1.15f, s->ind_line, s->ind_color);
                }
            }

            // 右侧 Fluent 下拉折线箭头
            draw_fluent_chevron(cv, split_x + drop_w * 0.5f, b.y + b.h * 0.5f, 3, 3.8f, 1.3f,
                                alg_color{72, 84, 104, 255});
            return 1;
        }
        case ALG_WE_POINTER_MOVE: {
            const int32_t z = split_hit_zone(b, info->x, info->y);
            if (z != s->hover_zone) {
                s->hover_zone = z;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_LEAVE: {
            if (s->hover_zone != 0 || s->pressed_zone != 0) {
                s->hover_zone = 0;
                s->pressed_zone = 0;
                alg_widget_invalidate(self);
            }
            return 1;
        }
        case ALG_WE_POINTER_DOWN: {
            s->pressed_zone = split_hit_zone(b, info->x, info->y);
            alg_widget_invalidate(self);
            return 1;
        }
        case ALG_WE_POINTER_UP: {
            const int32_t z = split_hit_zone(b, info->x, info->y);
            const int32_t p = s->pressed_zone;
            s->pressed_zone = 0;
            if (z == p && z == 1 && s->on_click) s->on_click(self, s->click_user);
            if (z == p && z == 2 && s->on_dropdown) s->on_dropdown(self, s->dropdown_user);
            alg_widget_invalidate(self);
            return 1;
        }
        default:
            return 0;
    }
}

} // namespace

int32_t algui_matrix_picker_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_MATRIX_PICKER;
    cls.user_data_size = sizeof(MatrixPickerState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &matrix_picker_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

int32_t algui_style_picker_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_STYLE_PICKER;
    cls.user_data_size = sizeof(StylePickerState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &style_picker_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

int32_t algui_split_button_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SPLIT_BUTTON;
    cls.user_data_size = sizeof(SplitButtonState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &split_button_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_matrix_picker_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_MATRIX_PICKER, rect);
}

void ALG_CALL algui_matrix_picker_set_limits(alg_widget w, int32_t init_rows, int32_t init_cols,
                                             int32_t max_rows, int32_t max_cols) {
    if (auto* s = matrix_of(w)) {
        s->init_rows = std::clamp(init_rows, 1, 20);
        s->init_cols = std::clamp(init_cols, 1, 20);
        s->max_rows  = std::clamp(max_rows, s->init_rows, 20);
        s->max_cols  = std::clamp(max_cols, s->init_cols, 20);
        s->cur_rows  = s->init_rows;
        s->cur_cols  = s->init_cols;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_matrix_picker_set_hover(alg_widget w, int32_t rows, int32_t cols) {
    if (auto* s = matrix_of(w)) {
        s->hover_rows = std::clamp(rows, 0, s->max_rows);
        s->hover_cols = std::clamp(cols, 0, s->max_cols);
        if (s->hover_rows > s->cur_rows) s->cur_rows = s->hover_rows;
        if (s->hover_cols > s->cur_cols) s->cur_cols = s->hover_cols;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_matrix_picker_get_selection(alg_widget w, int32_t* rows, int32_t* cols) {
    auto* s = matrix_of(w);
    if (rows) *rows = s ? s->hover_rows : 0;
    if (cols) *cols = s ? s->hover_cols : 0;
}

void ALG_CALL algui_matrix_picker_on_pick(alg_widget w, algui_matrix_pick_fn fn, void* user) {
    if (auto* s = matrix_of(w)) { s->on_pick = fn; s->pick_user = user; }
}

alg_widget ALG_CALL algui_style_picker_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_STYLE_PICKER, rect);
}

void ALG_CALL algui_style_picker_set_kind(alg_widget w, int32_t kind) {
    if (auto* s = style_picker_of(w)) { s->kind = kind; alg_widget_invalidate(w); }
}

void ALG_CALL algui_style_picker_set_value(alg_widget w, int32_t value) {
    if (auto* s = style_picker_of(w)) { s->value = value; alg_widget_invalidate(w); }
}

int32_t ALG_CALL algui_style_picker_value(alg_widget w) {
    auto* s = style_picker_of(w);
    return s ? s->value : 0;
}

void ALG_CALL algui_style_picker_set_preview_color(alg_widget w, alg_color color) {
    if (auto* s = style_picker_of(w)) { s->preview_color = color; alg_widget_invalidate(w); }
}

void ALG_CALL algui_style_picker_on_change(alg_widget w, algui_style_pick_fn fn, void* user) {
    if (auto* s = style_picker_of(w)) { s->on_change = fn; s->change_user = user; }
}

alg_widget ALG_CALL algui_split_button_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_SPLIT_BUTTON, rect);
}

void ALG_CALL algui_split_button_set_text(alg_widget w, const char* text_utf8) {
    if (auto* s = split_btn_of(w)) {
        s->text = text_utf8 ? text_utf8 : "";
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_split_button_set_indicator(alg_widget w, alg_color color, int32_t line_style) {
    if (auto* s = split_btn_of(w)) {
        s->ind_color = color;
        s->ind_line = line_style;
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_split_button_set_dropdown_open(alg_widget w, int32_t open) {
    if (auto* s = split_btn_of(w)) {
        s->dropdown_open = (open != 0);
        alg_widget_invalidate(w);
    }
}

void ALG_CALL algui_split_button_on_click(alg_widget w, algui_split_btn_fn fn, void* user) {
    if (auto* s = split_btn_of(w)) { s->on_click = fn; s->click_user = user; }
}

void ALG_CALL algui_split_button_on_dropdown(alg_widget w, algui_split_btn_fn fn, void* user) {
    if (auto* s = split_btn_of(w)) { s->on_dropdown = fn; s->dropdown_user = user; }
}

} // extern "C"
