// 列表视图（algui.list_view）核心模型、排序分组、事件分发与公共 C 接口。
#include <algui/algui.h>
#include "../shared/control_proc.h"
#include <algui/algui_extras.h>

#include "list_view_state.h"
#include "../extras_components.h"
#include "../shared/console_layer.h"
#include "../shared/extras_util.h"
#include "../shared/item_model.h"
#include "../shared/scroll_layer.h"
#include "../shared/widget_access.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace algui::list_view {
namespace {

const std::string& list_cell(const ListViewState& state, int32_t row, int32_t col) {
    static const std::string kEmpty;
    const size_t index = static_cast<size_t>(row) * static_cast<size_t>(state.columns) +
                         static_cast<size_t>(col);
    if (index >= state.cells.size()) return kEmpty;
    return state.cells[index];
}

void list_sel_resize(ListViewState& s) {
    const size_t words = static_cast<size_t>(s.rows > 0 ? (s.rows + 63) / 64 : 0);
    if (s.sel_bits.size() < words) {
        s.sel_bits.resize(words, 0ull);          // 只增不减：保留已选的位（数据变多不该丢选中）
        return;
    }
    if (s.sel_bits.size() > words) {
        s.sel_bits.resize(words);                // 数据变少：截断并重算计数
        s.sel_count = 0;
        for (uint64_t w : s.sel_bits) {
            uint64_t v = w;
            while (v != 0) {
                s.sel_count += static_cast<int32_t>(v & 1ull);
                v >>= 1;
            }
        }
    }
}

void list_sel_set(ListViewState& s, int32_t id, bool on) {
    if (id < 0 || id >= s.rows) return;
    list_sel_resize(s);
    const size_t w = static_cast<size_t>(id) / 64u;
    if (w >= s.sel_bits.size()) return;
    const uint64_t bit = 1ull << (static_cast<unsigned>(id) % 64u);
    const bool was = (s.sel_bits[w] & bit) != 0;
    if (was == on) return;
    if (on) {
        s.sel_bits[w] |= bit;
        ++s.sel_count;
    } else {
        s.sel_bits[w] &= ~bit;
        if (s.sel_count > 0) --s.sel_count;
    }
}

void list_sel_clear(ListViewState& s) {
    std::fill(s.sel_bits.begin(), s.sel_bits.end(), 0ull);
    s.sel_count = 0;
}

// 分组头可以成为当前行。
void list_lead_group_row(ListViewState& s, int32_t display) {
    s.lead_display = display;
    s.lead = -1;
    s.selected = -1;
    list_sel_clear(s);
}

/// 单选模式下的"唯一选中"：清掉旧的，只留这一条
void list_sel_only(ListViewState& s, int32_t id) {
    list_sel_clear(s);
    list_sel_set(s, id, true);
    s.lead = id;
    s.selected = id;
}

/// 在两个 id 之间按显示顺序连选（Shift 语义）。anchor 由调用方保证有效。
void list_sel_range(ListViewState& s, int32_t from_id, int32_t to_id, bool add) {
    int32_t a = list_display_of_id(s, from_id);
    int32_t b = list_display_of_id(s, to_id);
    if (a < 0 || b < 0) return;
    if (a > b) std::swap(a, b);
    if (!add) list_sel_clear(s);
    for (int32_t d = a; d <= b; ++d) {
        const int32_t id = list_id_at(s, d);      // 分组头返回 -1，自动跳过
        if (id >= 0) list_sel_set(s, id, true);
    }
    s.lead = to_id;
    s.selected = to_id;
}

/// 组号 → 它在可见表里的显示位（分组头）。组号非法返回 -1。
int32_t list_header_display_of_group(const ListViewState& s, int32_t g) {
    if (g < 0) return -1;
    for (int32_t d = 0; d < static_cast<int32_t>(s.visible.size()); ++d) {
        const VisibleRow& e = s.visible[static_cast<size_t>(d)];
        if (e.kind == 1 && e.group == g) return d;
    }
    return -1;
}

ListViewState* list_layout_state(alg_widget self) {
    auto* state = static_cast<ListViewState*>(state_of(self, kListMagic));
    if (state) list_ensure_groups(self, *state);
    return state;
}

/// 用户点击某一行：按选择模式 + 修饰键落地（WinUI Extended 的语义）
void list_click_row(alg_widget self, ListViewState& state, int32_t id, bool shift, bool ctrl) {
    if (id < 0 || id >= state.rows) return;
    switch (state.sel_mode) {
        case ALG_LIST_SEL_MULTI:
            list_sel_set(state, id, !list_sel_test(state, id));
            state.lead = id;
            state.selected = id;
            break;
        case ALG_LIST_SEL_EXTENDED:
            if (ctrl) {
                list_sel_set(state, id, !list_sel_test(state, id));
                state.lead = id;
                state.selected = id;
            } else if (shift && state.anchor >= 0) {
                list_sel_range(state, state.anchor, id, /*add=*/false);
            } else {
                list_sel_only(state, id);
                state.anchor = id;
            }
            break;
        case ALG_LIST_SEL_SINGLE:
        default:
            list_sel_only(state, id);
            state.anchor = id;
            break;
    }
    ++state.activations;
    alg_widget_invalidate(self);
    if (state.on_select != nullptr) state.on_select(self, id, state.select_user);
}

/// 表头命中：返回列号；out_right_edge 返回该列右边界（局部坐标，拖宽判定用）。
int32_t list_header_col_at(alg_widget self, ListViewState& state, const alg_rect& body,
                           float x_local, float* out_right_edge, float* out_hit_right) {
    const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    std::vector<alg_rect> cols;
    const alg_rect content = list_content_rect(self, state, body);
    list_column_geometry(state, content, pad, cols);
    const int32_t col_count = std::min(state.columns, static_cast<int32_t>(cols.size()));
    const int32_t fc = list_eff_frozen_cols(state);
    const float frozen_right_local =
        (fc > 0) ? (list_frozen_right_x(state, cols, content) - body.x) : -1e9f;
    const float rz_hit = list_resize_hit(self);

    // 冻结列优先命中（不减 vp.x），并且其右边界允许 ±rz_hit 拖拽列宽
    for (int32_t c = 0; c < fc && c < col_count; ++c) {
        const float left = cols[static_cast<size_t>(c)].x - body.x;
        const float right = cols[static_cast<size_t>(c)].x + cols[static_cast<size_t>(c)].w - body.x;
        const float hit_right = (c + 1 == fc) ? (right + rz_hit) : right;
        if (x_local >= left && x_local <= hit_right) {
            if (out_right_edge != nullptr) *out_right_edge = right;
            if (out_hit_right != nullptr) *out_hit_right = right;
            return c;
        }
    }

    // 滚动列仅在冻结区右侧有效
    if (fc > 0 && x_local < frozen_right_local) return -1;
    for (int32_t c = fc; c < col_count; ++c) {
        const float left = cols[static_cast<size_t>(c)].x - body.x - state.vp.x;
        const float right = (c + 1 < col_count)
                                ? cols[static_cast<size_t>(c) + 1].x - body.x - state.vp.x
                                : cols[static_cast<size_t>(c)].x +
                                      cols[static_cast<size_t>(c)].w - body.x - state.vp.x;
        const float hit_right = (c + 1 < col_count)
                                    ? right
                                    : content.x + content.w - body.x - state.vp.x;
        const float eff_left = fc > 0 ? std::max(left, frozen_right_local) : left;
        if (x_local >= eff_left && x_local <= hit_right) {
            if (out_right_edge != nullptr) *out_right_edge = right;
            if (out_hit_right != nullptr) *out_hit_right = hit_right;
            return c;
        }
    }
    return -1;
}

/// 拖选过程中若指针略微滑入缝隙/边缘，解析到最近的合法数据行与列，保证框选手感顺滑
bool list_hit_cell_clamped(alg_widget self, ListViewState& state, float local_x, float local_y,
                           int32_t& out_d, int32_t& out_c) {
    if (algui_list_view_cell_at(self, local_x, local_y, &out_d, &out_c) == 1) return true;
    list_refresh_visible(self, state);
    const int32_t vis = list_visible_count(state);
    if (vis <= 0 || state.columns <= 0) return false;
    const alg_rect body = alg_widget_get_bounds(self);
    int32_t d = list_display_at(self, state, body, local_x, local_y);
    if (d < 0) {
        const float top_local = list_body_top(self, body) - body.y;
        d = (local_y < top_local) ? 0 : (vis - 1);
    }
    if (list_kind_at(state, d) != 0) {
        if (d + 1 < vis && list_kind_at(state, d + 1) == 0) ++d;
        else if (d - 1 >= 0 && list_kind_at(state, d - 1) == 0) --d;
        else return false;
    }
    const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    const alg_rect content = list_content_rect(self, state, body);
    std::vector<alg_rect> cols;
    list_column_geometry(state, content, pad, cols);
    if (cols.empty()) return false;
    const float wx = local_x + body.x;
    const int32_t fc = list_eff_frozen_cols(state);
    const float frozen_right = list_frozen_right_x(state, cols, content);
    int32_t best_c = 0;
    if (fc > 0 && wx < frozen_right) {
        best_c = fc - 1;
        for (int32_t c = 0; c < fc; ++c) {
            if (wx <= cols[static_cast<size_t>(c)].x + cols[static_cast<size_t>(c)].w) {
                best_c = c;
                break;
            }
        }
    } else {
        const float content_x = wx + state.vp.x;
        best_c = static_cast<int32_t>(cols.size()) - 1;
        for (int32_t c = fc; c < static_cast<int32_t>(cols.size()); ++c) {
            if (content_x <= cols[static_cast<size_t>(c)].x + cols[static_cast<size_t>(c)].w) {
                best_c = c;
                break;
            }
        }
    }
    out_d = d;
    out_c = best_c;
    return true;
}

void list_update_cell_tip(alg_widget self, ListViewState& state, float local_x, float local_y) {
    if (state.cell_tip == 0) return;
    if (state.view_mode != ALG_LIST_VIEW_REPORT || state.edit_active != 0 ||
        state.cell_dragging != 0 || state.resize_col >= 0 || state.vp.dragging != 0) {
        list_hide_cell_tip(state);
        return;
    }
    int32_t d = -1;
    int32_t c = -1;
    if (algui_list_view_cell_at(self, local_x, local_y, &d, &c) != 1) {
        list_hide_cell_tip(state);
        return;
    }
    if (d == state.tip_hover_row && c == state.tip_hover_col) return;
    state.tip_hover_row = d;
    state.tip_hover_col = c;
    const int32_t id = list_id_at(state, d);
    if (id < 0) {
        list_hide_cell_tip(state);
        return;
    }
    std::string text;
    list_cell_string(state, id, c, text);
    if (text.empty()) {
        algui_cell_tip_hide(state.cell_tip);
        return;
    }
    alg_rect cr{};
    if (algui_list_view_cell_rect(self, d, c, &cr) != 1) {
        algui_cell_tip_hide(state.cell_tip);
        return;
    }
    const alg_rect body = alg_widget_get_bounds(self);
    const alg_rect content = list_content_rect(self, state, body);
    const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    const int32_t fc = list_eff_frozen_cols(state);
    if (fc > 0 && c >= fc) {
        std::vector<alg_rect> cols;
        list_column_geometry(state, content, pad, cols);
        const float frozen_right = list_frozen_right_x(state, cols, content);
        if (cr.x < frozen_right) {
            const float cut = frozen_right - cr.x;
            cr.x = frozen_right;
            cr.w = std::max(0.0f, cr.w - cut);
        }
    }
    // 格子实际绘制文字宽度扣除了一个 pad
    cr.w = std::max(0.0f, cr.w - pad);
    if (cr.w <= 2.0f) {
        algui_cell_tip_hide(state.cell_tip);
        return;
    }
    algui_cell_tip_show_if_overflow(state.cell_tip, self, &cr, text.c_str(), 4.0f);
}

int32_t list_activate(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    // 双击单元格进入编辑。
    if (state->cell_mode != 0) {
        int32_t d = -1;
        int32_t c = -1;
        if (algui_list_view_cell_at(self, info->x, info->y, &d, &c) != 1) return 0;
        return list_begin_edit(self, *state, d, c) == 1 ? 1 : 0;
    }
    if (state->on_activate == nullptr) return 0;
    const alg_rect body = alg_widget_get_bounds(self);
    const int32_t d = list_display_at(self, *state, body, info->x, info->y);
    if (d < 0 || list_kind_at(*state, d) != 0) return 0;
    const int32_t id = list_id_at(*state, d);
    if (id < 0) return 0;
    state->on_activate(self, id, state->activate_user);
    return 1;
}

int32_t list_pointer_move(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    if (state->vp.bar(true) || state->vp.bar(false)) alg_widget_invalidate(self);
    const alg_rect body = alg_widget_get_bounds(self);
    // 滚动条的悬停（放大 / AUTO 淡出计时）先维护：两根各查一次再"或"起来
    {
        list_sync_viewport(self, *state, body);
        const bool on_v = state->vp.needs_v() &&
                          state->vp.in_bar_zone(true, list_bar_rect(self, *state, body, true),
                                                info->x, info->y);
        const bool on_h = state->vp.needs_h() &&
                          state->vp.in_bar_zone(false, list_bar_rect(self, *state, body, false),
                                                info->x, info->y);
        if (state->vp.set_hot(on_v || on_h)) {
            alg_widget_request_frame(self, 8.0f);   // 放大/淡出是动画：要帧
            alg_widget_invalidate(self);
        }
    }
    if (state->vp.dragging) {
        state->vp.drag_to(state->vp.dragging == 1,
                          list_bar_rect(self, *state, body, state->vp.dragging == 1),
                          state->vp.dragging == 1 ? info->y : info->x);
        alg_widget_invalidate(self);
        return 1;
    }
    // 根据移动距离选择水平或竖直填充方向。
    if (state->fill_dragging != 0 && state->cell_mode != 0 &&
        state->view_mode == ALG_LIST_VIEW_REPORT) {
        int32_t hr = -1;
        int32_t hc = -1;
        if (list_hit_cell_clamped(self, *state, info->x, info->y, hr, hc)) {
            const CellRange& s = state->fill_src;
            const int32_t dy = hr > s.r1 ? (hr - s.r1) : (hr < s.r0 ? (s.r0 - hr) : 0);
            const int32_t dx = hc > s.c1 ? (hc - s.c1) : (hc < s.c0 ? (s.c0 - hc) : 0);
            CellRange next = s;
            if (dy >= dx && dy > 0) {
                if (hr > s.r1) next.r1 = hr;
                else if (hr < s.r0) next.r0 = hr;
            } else if (dx > 0) {
                if (hc > s.c1) next.c1 = hc;
                else if (hc < s.c0) next.c0 = hc;
            }
            if (next.r0 != state->fill_dst.r0 || next.c0 != state->fill_dst.c0 ||
                next.r1 != state->fill_dst.r1 || next.c1 != state->fill_dst.c1) {
                state->fill_dst = next;
                alg_widget_invalidate(self);
            }
        }
        return 1;
    }
    // 矩形多格框选拖拽（仅单元格模式 + REPORT 视图）
    if (state->cell_dragging != 0 && state->cell_mode != 0 &&
        state->view_mode == ALG_LIST_VIEW_REPORT && !state->cell_ranges.empty()) {
        int32_t hr = -1;
        int32_t hc = -1;
        if (list_hit_cell_clamped(self, *state, info->x, info->y, hr, hc)) {
            const int32_t ar = state->cell_anchor_row >= 0 ? state->cell_anchor_row : hr;
            const int32_t ac = state->cell_anchor_col >= 0 ? state->cell_anchor_col : hc;
            CellRange& cur_rg = state->cell_ranges.back();
            const CellRange next_rg{std::min(ar, hr), std::min(ac, hc),
                                    std::max(ar, hr), std::max(ac, hc)};
            if (cur_rg.r0 != next_rg.r0 || cur_rg.c0 != next_rg.c0 ||
                cur_rg.r1 != next_rg.r1 || cur_rg.c1 != next_rg.c1 ||
                state->sel_display != hr || state->sel_col != hc) {
                cur_rg = next_rg;
                const bool active_changed =
                    (state->sel_display != hr || state->sel_col != hc);
                state->sel_display = hr;
                state->sel_col = hc;
                state->lead_display = hr;
                const int32_t hid = list_id_at(*state, hr);
                if (hid >= 0) {
                    state->lead = hid;
                    state->selected = hid;
                }
                alg_widget_invalidate(self);
                if (active_changed && state->on_cell_select != nullptr) {
                    state->on_cell_select(self, hr, hc, state->cell_select_user);
                }
            }
        }
        return 1;
    }
    // 拖列宽：实时改宽度并夹到下限（表头交互之一）
    if (state->resize_col >= 0 && state->resize_col < static_cast<int32_t>(state->widths.size())) {
        // 移动至少 3 像素后开始拖动，避免将点击误判为调整列宽。
        if (state->resize_moved == 0) {
            if (std::fabs(info->x - state->resize_x0) < 3.0f) return 1;
            state->resize_moved = 1;
            // 弹性列（width <= 0）在这一刻转成固定宽，基准是它的当前有效宽度
            state->widths[static_cast<size_t>(state->resize_col)] = state->resize_w0;
        }
        const float min_w = list_col_min_w(*state, state->resize_col);
        float w = state->resize_w0 + (info->x - state->resize_x0);
        if (w < min_w) w = min_w;
        state->widths[static_cast<size_t>(state->resize_col)] = w;
        // 提示线跟随当前边界。
        state->edge_col = state->resize_col;
        state->edge_x = state->resize_edge0 + (w - state->resize_w0);
        alg_widget_invalidate(self);
        return 1;
    }
    // 表头边界高亮：命中区只有几像素，不给反馈谁也发现不了列宽能拖
    const float edge_header_h = list_header_height(self);
    if (edge_header_h > 0.0f && info->y < edge_header_h) {
        float right_edge = 0.0f;
        float hit_right = 0.0f;
        const int32_t col =
            list_header_col_at(self, *state, body, info->x, &right_edge, &hit_right);
        const float rz_hit = list_resize_hit(self);
        const bool on_edge = col >= 0 && info->x >= right_edge - rz_hit &&
                             info->x <= hit_right + rz_hit;
        const int32_t want =
            (on_edge && (list_col_flags(*state, col) & ALG_LIST_COL_RESIZABLE) != 0) ? col : -1;
        if (want != state->edge_col) {
            state->edge_col = want;
            state->edge_x = on_edge ? right_edge : 0.0f;
            alg_widget_invalidate(self);
        }
        if (on_edge) return 1;      // 停在边界上：不改悬停行高亮
    } else if (state->edge_col != -1) {
        state->edge_col = -1;
        alg_widget_invalidate(self);
    }

    const int32_t d = list_display_at(self, *state, body, info->x, info->y);
    if (d != state->hover) {
        state->hover = d;
        alg_widget_invalidate(self);
    }
    list_update_cell_tip(self, *state, info->x, info->y);
    return 1;
}

int32_t list_pointer_leave(alg_widget self, ListViewState* state, const alg_widget_event_info*) {
    list_hide_cell_tip(*state);
    // 指针跑出窗口时收不到 PointerUp：按住的箭头必须在这里松掉，否则会一直滚
    state->vp.release_bar_press();
    if (state->vp.set_hot(false)) {
        alg_widget_request_frame(self, 8.0f);
        alg_widget_invalidate(self);
    }
    if (state->hover != -1) {
        state->hover = -1;
        alg_widget_invalidate(self);
    }
    return 0;
}

int32_t list_tick(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    const bool moved = state->motion.tick(state->vp, info->delta);
    if (!state->vp.tick(info->delta) && !moved) return 0;
    if (state->vp.arrow_dir != 0) {
        const alg_rect body = alg_widget_get_bounds(self);
        list_clamp(self, *state, body);      // 滚动后修正位置。
    }
    alg_widget_invalidate(self);
    return 1;
}

int32_t list_cursor(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    const alg_rect body = alg_widget_get_bounds(self);
    // 选区右下角自动填充柄：十字准星光标
    {
        alg_rect fh_rc{};
        if (list_fill_handle_rect(self, *state, fh_rc)) {
            const float wx = info->x + body.x;
            const float wy = info->y + body.y;
            if (wx >= fh_rc.x - 3.0f && wx <= fh_rc.x + fh_rc.w + 3.0f &&
                wy >= fh_rc.y - 3.0f && wy <= fh_rc.y + fh_rc.h + 3.0f) {
                return ALG_CURSOR_CROSS;
            }
        }
    }
    const float header_h = list_header_height(self);
    if (header_h > 0.0f && info->y < header_h) {
        float right_edge = 0.0f;
        float hit_right = 0.0f;
        const int32_t col =
            list_header_col_at(self, *state, body, info->x, &right_edge, &hit_right);
        const float rz_hit = list_resize_hit(self);
        if (col >= 0 && (list_col_flags(*state, col) & ALG_LIST_COL_RESIZABLE) != 0 &&
            info->x >= right_edge - rz_hit && info->x <= hit_right + rz_hit) {
            return ALG_CURSOR_SIZE_WE;
        }
    }
    list_clamp(self, *state, body);
    list_sync_viewport(self, *state, body);
    if (state->vp.needs_v() &&
        state->vp.in_bar_zone(true, list_bar_rect(self, *state, body, true), info->x, info->y)) {
        return ALG_CURSOR_HAND;
    }
    if (state->vp.needs_h() &&
        state->vp.in_bar_zone(false, list_bar_rect(self, *state, body, false), info->x, info->y)) {
        return ALG_CURSOR_HAND;
    }
    return -1;
}

int32_t list_pointer_down(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    list_hide_cell_tip(*state);
    const alg_rect body = alg_widget_get_bounds(self);
    // 两条滚动条重叠时优先命中横向滚动条。
    {
        list_sync_viewport(self, *state, body);
        alg_rect thumb{};
        if (state->vp.needs_h()) {
            const int32_t hit = state->vp.hit_bar(false, list_bar_rect(self, *state, body, false),
                                                  info->x, info->y, &thumb);
            if (hit == algui::extras::kVpHitThumb) {
                state->vp.begin_drag(2, info->x);
                return 1;
            }
            if (hit == algui::extras::kVpHitTrack) {
                state->vp.press_track(false, info->x > thumb.x ? 1 : -1);
                alg_widget_invalidate(self);
                return 1;
            }
            if (hit == algui::extras::kVpHitArrowBack || hit == algui::extras::kVpHitArrowFwd) {
                state->vp.press_arrow(false, hit == algui::extras::kVpHitArrowFwd ? 1 : -1);
                state->vp.set_hot(true);
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
                return 1;
            }
        }
        if (state->vp.needs_v()) {
            const int32_t hit = state->vp.hit_bar(true, list_bar_rect(self, *state, body, true),
                                                 info->x, info->y, &thumb);
            if (hit == algui::extras::kVpHitThumb) {
                state->vp.begin_drag(1, info->y);
                return 1;
            }
            if (hit == algui::extras::kVpHitTrack) {
                state->vp.press_track(true, info->y > thumb.y ? 1 : -1);
                alg_widget_invalidate(self);
                return 1;
            }
            if (hit == algui::extras::kVpHitArrowBack || hit == algui::extras::kVpHitArrowFwd) {
                state->vp.press_arrow(true, hit == algui::extras::kVpHitArrowFwd ? 1 : -1);
                state->vp.set_hot(true);
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
                return 1;
            }
        }
    }
    // 选区右下角自动填充柄命中（先于普通单元格点击）
    if (state->cell_mode != 0 && state->fill_handle != 0 &&
        state->view_mode == ALG_LIST_VIEW_REPORT) {
        alg_rect fh_rc{};
        if (list_fill_handle_rect(self, *state, fh_rc)) {
            const float wx = info->x + body.x;
            const float wy = info->y + body.y;
            if (wx >= fh_rc.x - 3.0f && wx <= fh_rc.x + fh_rc.w + 3.0f &&
                wy >= fh_rc.y - 3.0f && wy <= fh_rc.y + fh_rc.h + 3.0f) {
                if (state->edit_active && !list_commit_edit(self, *state)) return 1;
                CellRange src{};
                if (!state->cell_ranges.empty()) {
                    src = state->cell_ranges.back();
                } else {
                    src = CellRange{state->sel_display, state->sel_col,
                                    state->sel_display, state->sel_col};
                }
                state->fill_dragging = 1;
                state->fill_src = src;
                state->fill_dst = src;
                alg_widget_invalidate(self);
                return 1;
            }
        }
    }
    // 表头右侧边界用于调整列宽，其他区域用于排序。
    const float header_h = list_header_height(self);
    if (header_h > 0.0f && info->y < header_h) {
        if (state->edit_active && !list_commit_edit(self, *state)) return 1;
        float right_edge = 0.0f;
        float hit_right = 0.0f;
        const int32_t col =
            list_header_col_at(self, *state, body, info->x, &right_edge, &hit_right);
        if (col >= 0) {
            const int32_t flags = list_col_flags(*state, col);
            const float rz_hit = list_resize_hit(self);
            const bool on_edge =
                info->x >= right_edge - rz_hit && info->x <= hit_right + rz_hit;
            if (on_edge && (flags & ALG_LIST_COL_RESIZABLE) != 0 &&
                col < static_cast<int32_t>(state->widths.size())) {
                float base = 0.0f;
                std::vector<alg_rect> gc;
                list_column_geometry(*state, list_content_rect(self, *state, body),
                                     style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f), gc);
                if (col < static_cast<int32_t>(gc.size())) {
                    base = gc[static_cast<size_t>(col)].w;
                }
                if (base <= 0.0f) return 1;
                state->resize_col = col;
                state->resize_x0 = info->x;
                state->resize_w0 = base;
                state->resize_edge0 = right_edge;      // 提示线跟随边界。
                state->resize_moved = 0;
                return 1;
            }
            if ((flags & ALG_LIST_COL_SORTABLE) != 0 &&
                style_num(self, ALGUI_STYLE_LIST_SORTABLE, 1.0f) > 0.5f) {
                state->sort_asc = (state->sort_col == col) ? (state->sort_asc ? 0 : 1) : 1;
                state->sort_col = col;
                list_apply_sort(self, *state);   // 只重排 order，不动数据
                alg_widget_invalidate(self);
                return 1;
            }
        }
        return 1;   // 表头空白处：吃掉点击，不误选行
    }
    // 点行：先看是不是点在复选框列的小方框上（那是"切换勾选"，不是"选中行"）
    const int32_t d = list_display_at(self, *state, body, info->x, info->y);
    // 点击分组按钮切换折叠状态，其他区域执行行操作。
    if (d >= 0 && list_kind_at(*state, d) == 1) {
        const int32_t g = list_group_at(*state, d);
        bool on_glyph = false;
        alg_rect row{};
        if (algui_list_view_row_rect(self, d, &row) == 1) {
            const alg_rect glyph = list_group_glyph_cell(self, row);
            // 指针位置相对控件，需加上原点才能与窗口坐标下的行矩形比较。
            const float wx = info->x + body.x;
            const float wy = info->y + body.y;
            on_glyph = wx >= glyph.x && wx <= glyph.x + glyph.w && wy >= glyph.y &&
                       wy <= glyph.y + glyph.h;
        }
        if ((on_glyph || state->group_full_toggle != 0) && g >= 0 &&
            g < static_cast<int32_t>(state->group_open.size())) {
            state->visible_rows = -1;
            state->group_open[static_cast<size_t>(g)] =
                state->group_open[static_cast<size_t>(g)] ? 0 : 1;
            list_clamp(self, *state, body);
            list_sync_active_editor(self, *state);
            alg_widget_invalidate(self);
            return 1;
        }
        // 整行 = 选分类行当"当前行"：分类不是数据 ⇒ 条目选中清掉（单一 SELITEM 语义）
        if (state->edit_active && !list_commit_edit(self, *state)) return 1;
        if (state->lead_display != d) {
            list_lead_group_row(*state, d);
            alg_widget_invalidate(self);
        }
        return 1;
    }
    if (state->edit_active && !list_commit_edit(self, *state)) return 1;
    const int32_t id = list_id_at(*state, d);
    if (id >= 0) {
        const float cell_pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
        const float row_h = list_row_height(self);
        const alg_rect content = list_content_rect(self, *state, body);
        std::vector<alg_rect> cols;
        list_column_geometry(*state, content, cell_pad, cols);
        const int32_t fc = list_eff_frozen_cols(*state);
        const float frozen_right_local =
            fc > 0 ? (list_frozen_right_x(*state, cols, content) - body.x) : -1e9f;
        for (int32_t c = 0; c < state->columns && c < static_cast<int32_t>(cols.size()); ++c) {
            if (list_col_kind(*state, c) != ALG_LIST_CELL_CHECKBOX) continue;
            if (list_col_readonly(*state, c)) continue;
            if (state->model.cell_editable != nullptr &&
                state->model.cell_editable(state->model.user, id, c) == 0) {
                continue;
            }
            const float sx = list_col_screen_x(*state, cols, c);
            const alg_rect cell{sx, 0.0f, cols[static_cast<size_t>(c)].w - cell_pad, row_h};
            alg_rect box{};
            list_check_box_rect(cell, row_h, box);
            const float lx = box.x - body.x;      // 命中判定用局部坐标
            if (c >= fc && fc > 0 && info->x < frozen_right_local) continue;
            if (info->x >= lx - 4.0f && info->x <= lx + box.w + 4.0f) {
                if (state->model.set_checked != nullptr) {
                    const bool on = state->model.is_checked != nullptr &&
                                    state->model.is_checked(state->model.user, id) != 0;
                    state->model.set_checked(state->model.user, id, on ? 0 : 1);
                } else if (id >= 0) {
                    if (static_cast<size_t>(id) >= state->simple_checked.size()) {
                        state->simple_checked.resize(static_cast<size_t>(id) + 1, 0);
                    }
                    state->simple_checked[static_cast<size_t>(id)] =
                        state->simple_checked[static_cast<size_t>(id)] ? 0 : 1;
                }
                algui_list_view_notify(self, id, 1);   // 调用方已更新数据，仅刷新受影响行。
                return 1;
            }
        }
    }
    // 单元格模式（默认关）：支持单击 1x1、Shift+点击矩形扩选、Ctrl+点击追加多选区、鼠标框选拖拽
    if (state->cell_mode != 0 && id >= 0) {
        int32_t cell_row = -1;
        int32_t cell_col = -1;
        if (algui_list_view_cell_at(self, info->x, info->y, &cell_row, &cell_col) == 1) {
            if (state->view_mode == ALG_LIST_VIEW_REPORT && info->shift != 0 &&
                state->cell_anchor_row >= 0 && state->cell_anchor_col >= 0) {
                algui_list_view_select_cell_range(self, state->cell_anchor_row,
                                                  state->cell_anchor_col,
                                                  cell_row, cell_col, 0);
                state->cell_dragging = 1;
            } else if (state->view_mode == ALG_LIST_VIEW_REPORT && info->ctrl != 0) {
                algui_list_view_select_cell_range(self, cell_row, cell_col,
                                                  cell_row, cell_col, 1);
                state->cell_dragging = 2;
            } else {
                algui_list_view_select_cell(self, cell_row, cell_col);
                if (state->view_mode == ALG_LIST_VIEW_REPORT) {
                    state->cell_dragging = 1;
                }
            }
        } else {
            // 清除单元格选择，继续处理行选择。
            algui_list_view_select_cell(self, -1, -1);
        }
    }
    state->lead_display = d;
    list_click_row(self, *state, id, info->shift != 0, info->ctrl != 0);
    return 1;
}

int32_t list_pointer_up(alg_widget self, ListViewState* state, const alg_widget_event_info*) {
    state->vp.release_bar_press();      // 按住箭头到这里结束（重复滚动停）
    if (state->vp.dragging) {
        state->vp.dragging = 0;
        return 1;
    }
    if (state->fill_dragging != 0) {
        const CellRange src = state->fill_src;
        const CellRange dst = state->fill_dst;
        state->fill_dragging = 0;
        list_auto_fill_impl(self, *state, src, dst);
        alg_widget_invalidate(self);
        return 1;
    }
    if (state->cell_dragging != 0) {
        state->cell_dragging = 0;
        return 1;
    }
    if (state->resize_col >= 0) {
        state->resize_col = -1;
        state->resize_moved = 0;
        return 1;
    }
    return 0;
}

int32_t list_scroll_input(alg_widget self, ListViewState* state, int32_t event,
                          const alg_widget_event_info* info) {
    list_hide_cell_tip(*state);
    const alg_rect body = alg_widget_get_bounds(self);
    list_clamp(self, *state, body);                    // 先夹一次（顺带把内容高度算出来）
    list_sync_viewport(self, *state, body);
    if (event == ALG_WE_PAN_UPDATE) return state->motion.update(self, state->vp, *info);
    state->vp.poke();                                  // AUTO：滚一下就让它露出来
    // Shift 切换为水平滚动，Alt 将步长放大五倍。
    const bool horizontal = info->shift != 0 && state->vp.needs_h();
    if ((horizontal ? state->vp.max_x() : state->vp.max_y()) <= 0.0f) return 0;
    const float step = style_num(self, ALGUI_STYLE_SCROLL_STEP, 48.0f);
    const float before_x = state->vp.x;
    const float before_y = state->vp.y;
    state->vp.wheel(algui::extras::wheel_delta(info->delta, info->alt, info->ctrl), step, horizontal);
    if (state->vp.x == before_x && state->vp.y == before_y) return 0;   // 到头了就不吞事件
    alg_widget_request_frame(self, 8.0f);      // AUTO 模式下要让滚动条重新露出来
    alg_widget_invalidate(self);
    return 1;
}

int32_t list_key(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    list_refresh_visible(self, *state);
    const int32_t vis = list_visible_count(*state);
    if (vis <= 0) return 0;
    const int32_t last = vis - 1;
    int32_t display = list_display_of_id(*state, state->lead);
    // Group headers have no model id. Resolve data rows after every reorder.
    const int32_t cur = state->lead < 0 && list_kind_at(*state, state->lead_display) == 1
                            ? state->lead_display : display;
    // 单元格模式剪贴板与撤销快捷键：Ctrl+C / Ctrl+X / Ctrl+V / Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z
    if (state->cell_mode != 0 && info->ctrl != 0 && info->alt == 0) {
        const int32_t norm_key = alg_accel_normalize_key_code(info->key_code);
        if (info->shift == 0) {
            if (norm_key == 'C') {
                algui_list_view_copy_cells(self);
                return 1;
            }
            if (norm_key == 'X') {
                algui_list_view_cut_cells(self);
                return 1;
            }
            if (norm_key == 'V') {
                algui_list_view_paste_cells(self);
                return 1;
            }
            if (norm_key == 'Z') {
                algui_list_view_undo(self);
                return 1;
            }
            if (norm_key == 'Y') {
                algui_list_view_redo(self);
                return 1;
            }
        } else if (norm_key == 'Z') {
            algui_list_view_redo(self);
            return 1;
        }
    }
    // Tab / Shift+Tab 单元格游走（多格选区内循环；单格跨行换行并跳过分组头）
    if (info->key == ALG_KEY_TAB && state->cell_mode != 0 && !list_is_grid_mode(*state)) {
        int32_t next_d = -1;
        int32_t next_c = -1;
        bool in_range = false;
        if (list_step_tab_cell(self, *state, info->shift != 0, /*editable_only=*/false,
                               next_d, next_c, in_range)) {
            if (in_range) {
                const bool changed =
                    (state->sel_display != next_d || state->sel_col != next_c);
                state->sel_display = next_d;
                state->sel_col = next_c;
                state->lead_display = next_d;
                const int32_t tid = list_id_at(*state, next_d);
                if (tid >= 0) {
                    state->lead = tid;
                    state->selected = tid;
                }
                alg_widget_invalidate(self);
                if (changed && state->on_cell_select != nullptr) {
                    state->on_cell_select(self, next_d, next_c, state->cell_select_user);
                }
            } else {
                list_select_display(self, *state, next_d);
                state->lead_display = next_d;
                algui_list_view_select_cell(self, next_d, next_c);
            }
            algui_list_view_scroll_to_column(self, next_c);
            list_scroll_to_row(self, *state, next_d);
            return 1;
        }
        return 0;
    }
    if (info->key == ALG_KEY_SPACE) {
        if (state->lead < 0) return 0;
        if (state->sel_mode == ALG_LIST_SEL_SINGLE) return 0;   // 单选模式空格没有意义
        list_sel_set(*state, state->lead, !list_sel_test(*state, state->lead));
        alg_widget_invalidate(self);
        if (state->on_select != nullptr) state->on_select(self, state->lead, state->select_user);
        return 1;
    }
    if (info->key == ALG_KEY_ENTER) {
        // 回车时编辑当前单元格或激活普通条目。
        if (state->cell_mode != 0 && state->sel_display >= 0 && state->sel_col >= 0) {
            return list_begin_edit(self, *state, state->sel_display, state->sel_col) == 1
                       ? 1 : 0;
        }
        if (state->on_activate != nullptr && state->lead >= 0 && state->lead < state->rows) {
            state->on_activate(self, state->lead, state->activate_user);
            return 1;
        }
        return 0;
    }
    if (info->key == ALG_KEY_DOWN || info->key == ALG_KEY_UP) {
        const int32_t dir = (info->key == ALG_KEY_DOWN) ? 1 : -1;
        if (list_is_grid_mode(*state)) {
            const ListGridLayout grid(self, *state, list_grid_avail_w(self, *state));
            display = grid.adjacent_row(cur, dir);
        } else if (dir > 0) {
            const int32_t from = cur;
            display = from < 0 ? 0 : (from + 1 > last ? last : from + 1);
        } else {
            const int32_t from = cur < 0 ? 1 : cur;
            display = from <= 0 ? 0 : from - 1;
        }
    } else if (info->key == ALG_KEY_HOME) {
        display = 0;
    } else if (info->key == ALG_KEY_END) {
        display = last;
    } else if (info->key == ALG_KEY_LEFT || info->key == ALG_KEY_RIGHT) {
        const bool on_group = cur >= 0 && cur < vis && list_kind_at(*state, cur) == 1;
        if (on_group) {
            const int32_t g = list_group_at(*state, cur);
            const bool has_g = g >= 0 && g < static_cast<int32_t>(state->group_open.size());
            const bool open = has_g && state->group_open[static_cast<size_t>(g)] != 0;
            const bool want = (info->key == ALG_KEY_RIGHT);   // true = 展开方向
            if (has_g && want != open) {
                state->visible_rows = -1;
                state->group_open[static_cast<size_t>(g)] = want ? 1 : 0;
                list_clamp(self, *state, alg_widget_get_bounds(self));
                alg_widget_invalidate(self);
                return 1;
            }
            // → 且已展开 ⇒ 走到第一个子行（分类头后面紧跟的就是本组的数据行）
            if (want && cur + 1 <= last && list_kind_at(*state, cur + 1) == 0) {
                list_select_display(self, *state, cur + 1);
                state->lead_display = cur + 1;
                list_scroll_to_row(self, *state, cur + 1);
            }
            return 1;      // ← 且已折叠 ⇒ 不动；空组 ⇒ 不动
        }
        if (list_is_grid_mode(*state)) {
            // 左右键只在当前行内移动，不换行。
            const ListGridLayout grid(self, *state, list_grid_avail_w(self, *state));
            const int32_t cand = cur + (info->key == ALG_KEY_RIGHT ? 1 : -1);
            if (cur >= 0 && cur < grid.count && cand >= 0 && cand < grid.count &&
                list_kind_at(*state, cand) == 0 &&
                std::fabs(grid.at(cand).rect.y - grid.at(cur).rect.y) < 1.0f) {
                display = cand;
            } else {
                return 1;
            }
        } else {
            if (state->cell_mode != 0 && state->columns > 0) {
                // 单元格模式下的 ←→：只动列、不动行（Shift+←→ 扩展矩形选区）
                const int32_t from = state->sel_col >= 0 ? state->sel_col : 0;
                const int32_t to = info->key == ALG_KEY_LEFT
                                       ? (from - 1 < 0 ? from : from - 1)
                                       : (from + 1 > state->columns - 1 ? from : from + 1);
                const int32_t row = state->sel_display >= 0
                                        ? (state->sel_display > last ? last : state->sel_display)
                                        : display;
                if (row < 0) return 0;
                if (info->shift != 0 && state->view_mode == ALG_LIST_VIEW_REPORT) {
                    const int32_t ar = state->cell_anchor_row >= 0 ? state->cell_anchor_row : row;
                    const int32_t ac = state->cell_anchor_col >= 0 ? state->cell_anchor_col : from;
                    algui_list_view_select_cell_range(self, ar, ac, row, to, 0);
                } else {
                    algui_list_view_select_cell(self, row, to);
                }
                algui_list_view_scroll_to_column(self, to);
                list_scroll_to_row(self, *state, row);
                return 1;
            }
            // 数据行按左键跳到父分组，右键不移动。
            if (info->key == ALG_KEY_LEFT) {
                const int32_t g = list_group_at(*state, cur);
                const int32_t hd = list_header_display_of_group(*state, g);
                if (hd >= 0) {
                    list_lead_group_row(*state, hd);
                    list_scroll_to_row(self, *state, hd);
                    alg_widget_invalidate(self);
                }
            }
            return 1;
        }
    } else {
        return 0;
    }
    if (list_kind_at(*state, display) == 1) {
        list_lead_group_row(*state, display);
        list_scroll_to_row(self, *state, display);
        alg_widget_invalidate(self);
        return 1;
    }
    const int32_t id = list_id_at(*state, display);
    if (id < 0) return 0;    // 落在分组头上：分组头不可选，当作没处理（交给别的键）
    if (info->shift != 0 && state->sel_mode == ALG_LIST_SEL_EXTENDED && state->anchor >= 0) {
        list_sel_range(*state, state->anchor, id, /*add=*/false);
        alg_widget_invalidate(self);
        if (state->on_select != nullptr) state->on_select(self, id, state->select_user);
    } else {
        list_select_display(self, *state, display);
    }
    state->lead_display = display;      // 落在数据行上：当前可见行也记下来（← 要按它跳父）
    if (state->cell_mode != 0) {
        if (state->sel_col >= state->columns) state->sel_col = state->columns - 1;
        if (state->sel_col >= 0) {
            if (info->shift != 0 && state->view_mode == ALG_LIST_VIEW_REPORT) {
                const int32_t ar = state->cell_anchor_row >= 0
                                       ? state->cell_anchor_row
                                       : (state->sel_display >= 0 ? state->sel_display : display);
                const int32_t ac = state->cell_anchor_col >= 0 ? state->cell_anchor_col
                                                               : state->sel_col;
                algui_list_view_select_cell_range(self, ar, ac, display, state->sel_col, 0);
            } else {
                state->sel_display = display;
                list_sync_single_cell_range(*state, display, state->sel_col);
                alg_widget_invalidate(self);
                if (state->on_cell_select != nullptr) {
                    state->on_cell_select(self, display, state->sel_col, state->cell_select_user);
                }
            }
            algui_list_view_scroll_to_column(self, state->sel_col);
        }
    }
    list_scroll_to_row(self, *state, display);
    return 1;
}

int32_t list_view_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                       ListViewState* state) {
    if (event == ALG_WE_INIT) {
        list_init_choice_model(*state);
        return 1;
    }

    if (info) state->motion.observe(self, state->vp, event, *info);
    list_ensure_groups(self, *state);

    // Editor children own focus. When focus leaves the active editor, commit
    // before routing the next event, except during the initial focus transfer.
    if (state->edit_active != 0 && state->edit_entering == 0 &&
        alg_window_focused_widget(alg_widget_window(self)) != list_editing_widget(*state)) {
        if (!list_commit_edit(self, *state)) return 0;
    }

    switch (event) {
        case ALG_WE_FOCUS_IN:
            state->clipboard_synced = 1;
            return 0;

        case ALG_WE_FOCUS_OUT:
            state->cell_dragging = 0;
            state->fill_dragging = 0;
            list_hide_cell_tip(*state);
            // edit_entering 过滤因编辑器获得焦点而产生的 FocusOut。
            return 0;
        case ALG_WE_DOUBLE_CLICK: return list_activate(self, state, info);
        case ALG_WE_PAINT: return list_paint(self, state, info);
        case ALG_WE_POINTER_MOVE: return list_pointer_move(self, state, info);
        case ALG_WE_POINTER_LEAVE: return list_pointer_leave(self, state, info);
        case ALG_WE_TICK: return list_tick(self, state, info);
        case ALG_WE_CURSOR_QUERY: return list_cursor(self, state, info);
        case ALG_WE_POINTER_DOWN_RIGHT: {
            const alg_rect body = alg_widget_get_bounds(self);
            list_sync_viewport(self, *state, body);
            const int32_t d = list_display_at(self, *state, body, info->x, info->y);
            if (d >= 0 && list_kind_at(*state, d) == 0) {
                const int32_t id = list_id_at(*state, d);
                if (id >= 0) {
                    list_sel_only(*state, id);
                    state->lead = id;
                    state->selected = id;
                    state->anchor = id;
                    alg_widget_invalidate(self);
                }
            }
            if (state->on_context != nullptr) {
                state->on_context(self, info->x + body.x, info->y + body.y, state->context_user);
            }
            return 1;
        }
        case ALG_WE_POINTER_DOWN: return list_pointer_down(self, state, info);
        case ALG_WE_POINTER_UP: return list_pointer_up(self, state, info);
        case ALG_WE_PAN_UPDATE:
        case ALG_WE_WHEEL: return list_scroll_input(self, state, event, info);
        case ALG_WE_KEY_DOWN: return list_key(self, state, info);
        default:
            return 0;
    }
}

int32_t ALG_CALL list_view_dispatch(alg_widget self, int32_t event,
                                    const alg_widget_event_info* info, void*) {
    return algui::extras::control_proc<ListViewState, kListMagic>(self, event, info, list_view_proc);
}

} // namespace

float list_header_height(alg_widget self) {
    if (const auto* s = static_cast<const ListViewState*>(state_of(self, kListMagic))) {
        if (s->view_mode != ALG_LIST_VIEW_REPORT) return 0.0f;
    }
    return style_num(self, ALGUI_STYLE_LIST_HEADER_HEIGHT, 32.0f);
}

void list_column_geometry(const ListViewState& state, const alg_rect& body, float pad,
                          std::vector<alg_rect>& out) {
    out.clear();
    const int32_t n = state.columns > 0 ? state.columns : 0;
    float fixed = 0.0f;
    int32_t flex = 0;
    for (int32_t i = 0; i < n; ++i) {
        const float w = i < static_cast<int32_t>(state.widths.size()) ? state.widths[static_cast<size_t>(i)] : 0.0f;
        if (w > 0.0f) fixed += w;
        else ++flex;
    }
    const float usable = body.w - pad * 2.0f;
    const float each = flex > 0 ? (usable - fixed) / static_cast<float>(flex) : 0.0f;
    float x = body.x + pad;
    for (int32_t i = 0; i < n; ++i) {
        const float w = i < static_cast<int32_t>(state.widths.size()) ? state.widths[static_cast<size_t>(i)] : 0.0f;
        const float cw = w > 0.0f ? w : (each > 0.0f ? each : 0.0f);
        out.push_back(alg_rect{x, body.y, cw, body.h});
        x += cw;
    }
}

// A callback may replace the model or retire this control. Only the original
// binding may continue a batch or restore focus to the current editor.
bool list_binding_current(alg_widget self, uint64_t binding) {
    auto* current = static_cast<ListViewState*>(algui_attached_instance_data(self));
    return current && current->binding == binding;
}

void list_push_undo(ListViewState& state, UndoEntry&& entry) {
    if (state.undo_enabled == 0 || state.undo_replaying != 0 || entry.cells.empty()) return;
    state.redo_stack.clear();
    constexpr size_t kMaxUndoDepth = 64;
    if (state.undo_stack.size() >= kMaxUndoDepth) {
        state.undo_stack.erase(state.undo_stack.begin());
    }
    state.undo_stack.push_back(std::move(entry));
}

// 绑定外部模型时由模型提供行数。
void list_refresh_rows(ListViewState& s) {
    if (s.model.row_count != nullptr) {
        const int32_t n = s.model.row_count(s.model.user);
        s.rows = n > 0 ? n : 0;
    } else {
        s.rows = s.simple_rows;
    }
}

/// 取 (model_row, col) 的文本。模型走"先问长度再取"的两段协议；简单模型直接拿存的串。
void list_cell_string(ListViewState& s, int32_t model_row, int32_t col, std::string& out) {
    out.clear();
    if (model_row < 0 || col < 0 || col >= s.columns) return;
    if (s.model.row_count != nullptr) {
        if (s.model.cell_text == nullptr) return;
        const int32_t need = s.model.cell_text(s.model.user, model_row, col, nullptr, 0);
        if (need <= 0) return;
        out.resize(static_cast<size_t>(need) + 1);          // 多留 1 字节给 NUL
        s.model.cell_text(s.model.user, model_row, col, &out[0], need + 1);
        out.resize(static_cast<size_t>(need));              // 去掉 NUL 再作为文本用
        return;
    }
    out = list_cell(s, model_row, col);
}

void list_rebuild_visible(ListViewState& s) {
    if (s.group_titles.empty()) return;
    if (s.visible_rows == s.rows) return;
    s.visible.clear();
    s.headers.clear();
    s.grid_columns = 0;
    s.visible_rows = -1;
    s.visible.reserve(static_cast<size_t>(s.rows) + s.group_titles.size());
    std::vector<uint8_t> emitted(s.group_titles.size(), 0);

    const int32_t n = s.rows;
    for (int32_t d = 0; d < n; ++d) {
        const int32_t id = (s.order.empty() || d >= static_cast<int32_t>(s.order.size()))
                               ? (s.order.empty() ? d : -1)
                               : s.order[static_cast<size_t>(d)];
        if (id < 0) break;
        const int32_t g = (id < static_cast<int32_t>(s.row_group.size())) ? s.row_group[static_cast<size_t>(id)] : -1;
        if (g >= 0 && g < static_cast<int32_t>(s.group_titles.size())) {
            if (!emitted[static_cast<size_t>(g)]) {
                emitted[static_cast<size_t>(g)] = 1;
                s.headers.push_back({static_cast<int32_t>(s.visible.size())});
                s.visible.push_back(VisibleRow{1, g, g, 0});          // 分组头
            }
            const bool open = g < static_cast<int32_t>(s.group_open.size())
                                  ? s.group_open[static_cast<size_t>(g)] != 0
                                  : true;
            if (!open) continue;                                   // 折叠：数据行不进可见表
        }
        const int32_t dep = (id >= 0 && id < static_cast<int32_t>(s.row_depth.size()))
                                ? s.row_depth[static_cast<size_t>(id)]
                                : 0;
        s.visible.push_back(VisibleRow{0, id, g, dep > 0 ? dep : 0});
    }
    s.visible_rows = s.rows;
}

/// 某个 id 在可见表里的显示位（分组/排序都会影响它）
int32_t list_display_of_id(const ListViewState& s, int32_t id) {
    if (s.group_titles.empty()) return list_display_of_model_row(s, id);
    for (int32_t d = 0; d < static_cast<int32_t>(s.visible.size()); ++d) {
        const VisibleRow& e = s.visible[static_cast<size_t>(d)];
        if (e.kind == 0 && e.id == id) return d;
    }
    return -1;
}

/// 模型行 → 显示行（键盘导航/滚动定位用）。O(n)，只在按键与滚动时调用。
int32_t list_display_of_model_row(const ListViewState& s, int32_t model_row) {
    if (model_row < 0) return -1;
    if (!s.group_titles.empty()) {
        for (int32_t d = 0; d < static_cast<int32_t>(s.visible.size()); ++d) {
            const VisibleRow& e = s.visible[static_cast<size_t>(d)];
            if (e.kind == 0 && e.id == model_row) return d;
        }
        return -1;                                   // 在折叠的组里 ⇒ 当前不可见
    }
    if (s.order.empty()) return model_row < s.rows ? model_row : -1;
    for (int32_t d = 0; d < static_cast<int32_t>(s.order.size()); ++d) {
        if (s.order[static_cast<size_t>(d)] == model_row) return d;
    }
    return -1;
}

/// 仅更改显示顺序索引，不修改业务数据或选择关联。
void list_apply_sort(alg_widget self, ListViewState& s) {
    list_refresh_rows(s);
    s.visible_rows = -1;
    s.order.clear();
    if (s.sort_col < 0 || s.sort_col >= s.columns || s.rows <= 1) return;
    const int32_t n = s.rows;
    const int32_t col = s.sort_col;
    const bool asc = s.sort_asc != 0;
    s.order.resize(static_cast<size_t>(n));
    for (int32_t i = 0; i < n; ++i) s.order[static_cast<size_t>(i)] = i;

    std::string ta, tb;   // 比较时复用，避免每次分配
    if (s.model.compare != nullptr) {
        const alg_item_model m = s.model;   // 拷贝一份，避免比较期间被改
        std::stable_sort(s.order.begin(), s.order.end(), [&](int32_t a, int32_t b) {
            const int32_t cmp = m.compare(m.user, a, b, col);
            return asc ? cmp < 0 : cmp > 0;
        });
    } else {
        std::stable_sort(s.order.begin(), s.order.end(), [&](int32_t a, int32_t b) {
            list_cell_string(s, a, col, ta);
            list_cell_string(s, b, col, tb);
            const int32_t cmp = ta < tb ? -1 : (ta > tb ? 1 : 0);
            return asc ? cmp < 0 : cmp > 0;
        });
    }
    (void)self;
}

// Prefix height is determined by the number of preceding group headers.
float list_entry_top(alg_widget self, const ListViewState& s, int32_t display) {
    if (list_is_grid_mode(s)) return list_grid_rect(self, s, display).y;
    const float row_h = list_row_height(self);
    if (s.group_titles.empty()) return static_cast<float>(display) * row_h;
    display = std::clamp(display, 0, list_visible_count(s));
    const auto headers = static_cast<int32_t>(s.header_position(display) - s.headers.begin());
    return (display - headers) * row_h + headers * list_group_height(self);
}

float list_content_height(alg_widget self, const ListViewState& s) {
    if (list_is_grid_mode(s)) return ListGridLayout(self, s, list_grid_avail_w(self, s)).height();
    return list_entry_top(self, s, list_visible_count(s));
}

/// 第 display 个可见条目的高度
float list_entry_height(alg_widget self, const ListViewState& s, int32_t display) {
    if (list_is_grid_mode(s)) return list_grid_rect(self, s, display).h;
    if (s.group_titles.empty()) return list_row_height(self);
    if (display < 0 || display >= static_cast<int32_t>(s.visible.size())) return 0.0f;
    return s.visible[static_cast<size_t>(display)].kind == 1 ? list_group_height(self)
                                                             : list_row_height(self);
}

/// 指针局部坐标 → 显示位（不在项上返回 -1）。
int32_t list_display_at(alg_widget self, const ListViewState& state, const alg_rect& body, float x,
                        float y) {
    (void)body;
    const float top = list_header_height(self);
    if (y < top) return -1;
    const float want_y = y - top + state.vp.y;
    if (list_is_grid_mode(state)) {
        return ListGridLayout(self, state, list_grid_avail_w(self, state)).hit(x, want_y);
    }
    const float row_h = list_row_height(self);
    if (row_h <= 0.0f) return -1;
    const int32_t n = list_visible_count(state);
    if (state.group_titles.empty()) {
        const int32_t index = static_cast<int32_t>(want_y / row_h);
        return (index >= 0 && index < n) ? index : -1;
    }
    int32_t lo = 0, hi = n;
    while (lo < hi) {
        const int32_t mid = lo + (hi - lo) / 2;
        if (list_entry_top(self, state, mid + 1) <= want_y) lo = mid + 1;
        else hi = mid;
    }
    return lo < n ? lo : -1;
}

void list_layout(alg_widget self, ListViewState& state, const alg_rect& body) {
    list_sel_resize(state);
    list_rebuild_visible(state);   // 分组/折叠变了要重算可见表（平铺时它是空操作）
    const float view_h = list_viewport_h(self, body);
    if (list_is_grid_mode(state)) {
        // Determine overflow at full width first, then reserve the vertical track.
        state.vp.set_view(body.w, view_h);
        state.vp.content_h = ListGridLayout(self, state, std::max(1.0f, body.w)).height();
        if (state.vp.needs_v())
            state.vp.content_h = list_content_height(self, state);
    } else {
        state.vp.content_h = list_content_height(self, state);
    }
    const float max_offset = state.vp.content_h > view_h ? state.vp.content_h - view_h : 0.0f;
    state.vp.y = clamp_float(state.vp.y, 0.0f, max_offset);
}

void list_clamp(alg_widget self, ListViewState& state, const alg_rect& body) {
    list_refresh_rows(state);
    list_layout(self, state, body);
}

// Group assignments often arrive in a batch. Resolve the display map and its
// scroll bounds together on first use, without re-entering model callbacks.
void list_ensure_groups(alg_widget self, ListViewState& state) {
    if (!state.group_titles.empty() && state.visible_rows != state.rows)
        list_layout(self, state, alg_widget_get_bounds(self));
}

void list_refresh_visible(alg_widget self, ListViewState& state) {
    list_refresh_rows(state);
    list_ensure_groups(self, state);
}

// 同步内容尺寸、视口和滚动范围，再限制滚动偏移。
void list_sync_viewport(alg_widget self, ListViewState& state, const alg_rect& body) {
    vp_style(self, state.vp);
    const float view_h = list_viewport_h(self, body);
    state.vp.set_view(body.w, view_h);
    const float cw = (state.view_mode == ALG_LIST_VIEW_REPORT) ? list_total_columns_w(state) : 0.0f;
    state.vp.set_content(cw, state.vp.content_h);
    state.vp.set_view(list_view_width(self, state, body), view_h);
    state.vp.clamp();
}

/// 选中"显示顺序里的第 display 行"（内部换算成 id 再落地）。
void list_select_display(alg_widget self, ListViewState& state, int32_t display) {
    if (display < 0 || display >= list_visible_count(state)) return;
    const int32_t id = list_model_row_of_display(state, display);
    if (id < 0) return;
    if (state.sel_count == 1 && list_sel_test(state, id)) return;   // 已经是唯一选中
    list_sel_only(state, id);
    state.anchor = id;
    ++state.activations;
    alg_widget_invalidate(self);
    if (state.on_select != nullptr) state.on_select(self, id, state.select_user);
}

/// 把某一行/格滚进可视区（bring-into-view）
int32_t list_scroll_to_row(alg_widget self, ListViewState& state, int32_t index) {
    state.motion.cancel();
    const alg_rect body = alg_widget_get_bounds(self);
    const float view_h = list_viewport_h(self, body);
    const bool grid = list_is_grid_mode(state);
    const auto tile = grid ? list_grid_rect(self, state, index) : alg_rect{};
    const float top = grid ? tile.y : list_entry_top(self, state, index);
    const float h = grid ? tile.h : list_entry_height(self, state, index);
    const float bottom = top + (h > 0.0f ? h : list_row_height(self));
    const float before = state.vp.y;
    if (top < state.vp.y) {
        state.vp.y = top;
    } else if (bottom > state.vp.y + view_h) {
        state.vp.y = bottom - view_h;
    }
    list_clamp(self, state, body);
    if (state.vp.y != before) alg_widget_invalidate(self);
    return state.vp.y != before ? 1 : 0;
}

} // namespace algui::list_view

using namespace algui::list_view;

extern "C" {

// 列表视图：对外 API（改状态 + 重绘）
void ALG_CALL algui_list_view_set_columns(alg_widget widget, const float* widths,
                                          const char* const* titles, int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || widths == nullptr || count < 0) return;
    if (count > kMaxListColumns) count = kMaxListColumns;
    state->widths.assign(widths, widths + count);
    state->aligns.assign(static_cast<size_t>(count), static_cast<int32_t>(ALG_ALIGN_LEFT));
    state->header.assign(static_cast<size_t>(count), std::string());
    if (titles != nullptr) {
        for (int32_t c = 0; c < count; ++c) {
            state->header[static_cast<size_t>(c)] = titles[c] != nullptr ? titles[c] : "";
        }
    }
    state->columns = count;
    // 重建列时同时清空列标志。
    state->col_flags.assign(static_cast<size_t>(count), 0);
    state->col_min_w.assign(static_cast<size_t>(count), 0.0f);
    state->col_kind.assign(static_cast<size_t>(count), ALG_LIST_CELL_TEXT);
    if (state->show_checkbox != 0 && count > 0) {
        state->col_kind[0] = ALG_LIST_CELL_CHECKBOX;
    }
    list_sync_editor_meta(*state);
    if (state->choice_col >= count) state->choice_col = -1;   // 指向的列没了：强制下次重指
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_column_align(alg_widget widget, int32_t column, int32_t align) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (column < 0 || column >= static_cast<int32_t>(state->aligns.size())) return;
    if (align != ALG_ALIGN_LEFT && align != ALG_ALIGN_CENTER && align != ALG_ALIGN_RIGHT) return;
    state->aligns[static_cast<size_t>(column)] = align;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_add_row(alg_widget widget, const char* const* cells,
                                         int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || state->columns <= 0) return -1;
    // 简单模型只负责"存字符串"；外部模型走 set_model，数据不经过库
    const int32_t row = state->simple_rows;
    for (int32_t c = 0; c < state->columns; ++c) {
        state->cells.push_back(c < count && cells != nullptr && cells[c] != nullptr ? cells[c] : "");
        state->cell_colors.push_back(alg_color{0, 0, 0, 0});
    }
    state->simple_rows += 1;
    list_refresh_rows(*state);
    list_sel_resize(*state);
    if (state->sort_col >= 0) list_apply_sort(widget, *state);   // 排序生效时插入也要归位
    const alg_rect body = alg_widget_get_bounds(widget);
    list_clamp(widget, *state, body);
    alg_widget_invalidate(widget);
    return row;
}

void ALG_CALL algui_list_view_clear_rows(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    ++state->binding;
    if (state->edit_active) list_hide_editor(*state, widget);
    state->undo_replaying = 0;
    state->cells.clear();
    state->cell_colors.clear();
    state->model_colors.clear();
    state->row_icons.clear();
    state->simple_checked.clear();
    state->row_group.clear();
    state->row_depth.clear();
    state->visible.clear();
    state->headers.clear();
    state->simple_rows = 0;
    state->rows = state->model.row_count != nullptr ? state->rows : 0;
    state->visible_rows = -1;
    state->order.clear();
    list_sel_clear(*state);
    state->selected = -1;
    state->lead = -1;
    state->lead_display = -1;
    state->anchor = -1;
    state->hover = -1;
    state->sel_display = -1;
    state->sel_col = -1;
    state->cell_ranges.clear();
    state->cell_anchor_row = -1;
    state->cell_anchor_col = -1;
    state->cell_dragging = 0;
    state->fill_dragging = 0;
    state->undo_stack.clear();
    state->redo_stack.clear();
    list_hide_cell_tip(*state);
    state->motion.cancel();
    state->vp.y = 0.0f;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_cell_text(alg_widget widget, int32_t row, int32_t column,
                                            const char* text_utf8) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (row < 0 || row >= state->simple_rows || column < 0 || column >= state->columns) return;
    const size_t index = static_cast<size_t>(row) * static_cast<size_t>(state->columns) +
                         static_cast<size_t>(column);
    if (index >= state->cells.size()) return;
    state->cells[index] = text_utf8 != nullptr ? text_utf8 : "";
    list_refresh_rows(*state);
    if (state->sort_col >= 0) list_apply_sort(widget, *state);
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_cell_color(alg_widget widget, int32_t row, int32_t column,
                                             alg_color color) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (row < 0 || row >= state->rows || column < 0 || column >= state->columns) return;
    const size_t index = static_cast<size_t>(row) * static_cast<size_t>(state->columns) +
                         static_cast<size_t>(column);
    if (state->model.row_count) {
        if (color.a) state->model_colors[index] = color;
        else if (!state->model_colors.erase(index)) return;
    } else {
        if (index >= state->cell_colors.size()) return;
        state->cell_colors[index] = color;
    }
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_row_count(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    list_refresh_rows(*state);      // 通知前查询模型的最新行数
    return state->rows;
}

int32_t ALG_CALL algui_list_view_selected(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->selected : -1;
}

void ALG_CALL algui_list_view_set_selected(alg_widget widget, int32_t index) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    list_refresh_rows(*state);
    list_sel_resize(*state);
    if (index < 0) {                        // -1 = 清空选中（老语义）
        list_sel_clear(*state);
        state->selected = -1;
        state->lead = -1;
        state->anchor = -1;
        alg_widget_invalidate(widget);
        return;
    }
    if (index >= state->rows) return;
    // 程序化选择时不触发用户选择回调。
    if (state->sel_count == 1 && list_sel_test(*state, index)) return;
    list_sel_only(*state, index);
    state->anchor = index;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_scroll_to_row(alg_widget widget, int32_t index) {
    auto* state = list_layout_state(widget);
    if (state == nullptr) return;
    if (index < 0 || index >= state->rows) return;
    list_scroll_to_row(widget, *state, index);
}

float ALG_CALL algui_list_view_scroll(alg_widget widget) {
    const auto* state = list_layout_state(widget);
    return state != nullptr ? state->vp.y : 0.0f;
}

void ALG_CALL algui_list_view_set_scroll(alg_widget widget, float offset) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->motion.cancel();
    state->vp.y = offset;
    list_clamp(widget, *state, alg_widget_get_bounds(widget));
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_list_view_scroll_x(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->vp.x : 0.0f;
}

void ALG_CALL algui_list_view_set_scroll_x(alg_widget widget, float offset) {
    auto* state = list_layout_state(widget);
    if (state == nullptr) return;
    const alg_rect body = alg_widget_get_bounds(widget);
    list_sync_viewport(widget, *state, body);
    state->motion.cancel();
    state->vp.x = offset;
    state->vp.clamp();
    alg_widget_invalidate(widget);
}

int ALG_CALL algui_scrollbar_state(alg_widget widget, int vertical, alg_scrollbar_state* out) {
    if (widget == 0 || out == 0) return 0;
    if (out->struct_size < sizeof(alg_scrollbar_state)) return 0;

    const alg_rect body = alg_widget_get_bounds(widget);
    algui::extras::Viewport* vp = nullptr;
    alg_rect bar_body = body;      // 条自身的矩形：列表要扣掉表头（和横条），滚动区就是整个控件
    bool needs = false;
    algui::extras::Viewport console_vp{};   // 控制台：原地算一份（不改控件状态）
    bool console_needs_v = false;
    bool console_needs_h = false;
    // 控制台的"条区" = 日志区（扣掉内嵌输入行；输入行是真控件，条不能伸进去）
    alg_rect console_bar_body_log = body;
    if (alg_widget in = algui_console_input(widget)) {
        const alg_rect ir = alg_widget_get_bounds(in);
        if (ir.h > 0.0f && ir.y > console_bar_body_log.y) {
            console_bar_body_log.h = ir.y - console_bar_body_log.y;
        }
    }

    if (auto* s = static_cast<ListViewState*>(state_of(widget, kListMagic))) {
        list_clamp(widget, *s, body);
        list_sync_viewport(widget, *s, body);
        vp = &s->vp;
        bar_body = vertical != 0 ? list_vbar_rect(widget, *s, body)
                                 : list_hbar_rect(widget, *s, body);
        needs = vertical != 0 ? s->vp.needs_v() : s->vp.needs_h();
    } else if (auto* sv = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic))) {
        scroll_view_settle(widget, sv);
        vp_style(widget, sv->vp);
        vp = &sv->vp;
        needs = vertical != 0 ? sv->vp.needs_v() : sv->vp.needs_h();
    } else if (algui_roll_menu_viewport_info(widget, &console_vp, &console_bar_body_log,
                                             &console_needs_v)) {
        vp = &console_vp;
        needs = vertical != 0 ? console_needs_v : false;
        bar_body = console_bar_body_log;
    } else if (console_viewport(widget, &console_vp, &console_bar_body_log, &console_needs_v,
                               &console_needs_h)) {
        // 控制台和列表共享视口的滚动条实现。
        vp = &console_vp;
        needs = vertical != 0 ? console_needs_v : console_needs_h;
        bar_body = console_bar_body_log;
    }
    if (vp == nullptr) return 0;

    out->thickness = vp->thickness(vertical != 0);
    out->alpha = vp->alpha(vertical != 0);
    out->arrows = vp->arrows_fit(vertical != 0, bar_body) ? 1 : 0;
    out->visible = (vp->visible(vertical != 0) && needs && out->alpha > 0.02f) ? 1 : 0;
    if (needs) {
        vp->bar_geometry(vertical != 0, bar_body, &out->track, &out->thumb);
    } else {
        out->track = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
        out->thumb = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
    }
    return 1;
}

void ALG_CALL algui_list_view_on_context_menu(alg_widget widget,
                                            algui_list_view_context_menu_fn fn, void* user) {
    auto* s = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (s == nullptr) return;
    s->on_context = fn;
    s->context_user = user;
}

void ALG_CALL algui_list_view_on_select(alg_widget widget, algui_list_select_fn fn, void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->on_select = fn;
    state->select_user = user;
}

void ALG_CALL algui_list_view_on_activate(alg_widget widget, algui_list_select_fn fn, void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->on_activate = fn;
    state->activate_user = user;
}

// 数据源、列定义与排序。
void ALG_CALL algui_list_view_set_model(alg_widget widget, const alg_item_model* model) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    ++state->binding;
    if (state->edit_active) list_hide_editor(*state, widget);
    state->undo_stack.clear();
    state->redo_stack.clear();
    state->undo_replaying = 0;
    state->lead_display = -1;
    state->sel_display = state->sel_col = -1;
    list_sync_single_cell_range(*state, -1, -1);
    state->model_colors.clear();
    state->model = algui::extras::copy_item_model(model);
    state->visible_rows = -1;
    state->order.clear();
    list_sel_clear(*state);
    state->lead = -1;
    state->selected = -1;
    state->anchor = -1;
    state->hover = -1;
    state->motion.cancel();
    state->vp.y = 0.0f;
    list_refresh_rows(*state);
    list_sel_resize(*state);
    if (state->sort_col >= 0) list_apply_sort(widget, *state);
    list_clamp(widget, *state, alg_widget_get_bounds(widget));
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_notify(alg_widget widget, int32_t first, int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    const int32_t before = state->rows;
    list_refresh_rows(*state);
    if (count < 0) count = 0;
    if (state->sort_col >= 0 && (state->rows != before || count > 0)) {
        list_apply_sort(widget, *state);            // 数据变了：排序必须重算
    }
    list_clamp(widget, *state, alg_widget_get_bounds(widget));

    // 只重绘受影响的那些行（局部坐标）：行号区间换算到显示位置。
    const alg_rect body = alg_widget_get_bounds(widget);
    const float row_h = list_row_height(widget);
    const float top = list_header_height(widget);
    const int32_t d0 = list_display_of_model_row(*state, first);
    const int32_t d1 = list_display_of_model_row(*state, first + count - 1);
    if (d0 >= 0 && d1 >= d0 && count > 0) {
        const float y0 = top + static_cast<float>(d0) * row_h - state->vp.y;
        const float y1 = top + static_cast<float>(d1 + 1) * row_h - state->vp.y;
        const alg_rect band{0.0f, y0, body.w, y1 - y0};
        alg_rect clipped = band;
        if (clipped.y < top) {
            clipped.h -= (top - clipped.y);
            clipped.y = top;
        }
        if (clipped.h > 0.0f) {
            alg_widget_invalidate_rect(widget, &clipped);
        } else {
            alg_widget_invalidate(widget);
        }
    } else {
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_list_view_set_column_defs(alg_widget widget, const alg_list_column* columns,
                                              int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || columns == nullptr || count <= 0) return;
    const int32_t n = count > kMaxListColumns ? kMaxListColumns : count;
    state->columns = n;
    state->widths.assign(static_cast<size_t>(n), 0.0f);
    state->aligns.assign(static_cast<size_t>(n), static_cast<int32_t>(ALG_ALIGN_LEFT));
    state->col_flags.assign(static_cast<size_t>(n), 0);
    state->col_min_w.assign(static_cast<size_t>(n), 0.0f);
    state->col_kind.assign(static_cast<size_t>(n), ALG_LIST_CELL_TEXT);
    state->header.clear();
    for (int32_t i = 0; i < n; ++i) {
        const alg_list_column& c = columns[i];
        state->widths[static_cast<size_t>(i)] = c.width;
        state->aligns[static_cast<size_t>(i)] =
            c.align != 0 ? c.align : static_cast<int32_t>(ALG_ALIGN_LEFT);
        state->col_flags[static_cast<size_t>(i)] = c.flags;
        state->col_min_w[static_cast<size_t>(i)] = c.min_width;
        state->col_kind[static_cast<size_t>(i)] = c.kind;
        state->header.push_back(c.title_utf8 != nullptr ? c.title_utf8 : "");
    }
    if (state->sort_col >= state->columns) {
        state->sort_col = -1;
        state->visible_rows = -1;
        state->order.clear();
    }
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_sort(alg_widget widget, int32_t col, int32_t ascending) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->sort_col = (col >= 0 && col < state->columns) ? col : -1;
    state->sort_asc = ascending ? 1 : 0;
    list_apply_sort(widget, *state);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_sort_column(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->sort_col : -1;
}

int32_t ALG_CALL algui_list_view_sort_ascending(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->sort_asc : 1;
}

int32_t ALG_CALL algui_list_view_model_row(alg_widget widget, int32_t display) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return -1;
    list_refresh_visible(widget, *state);
    return list_id_at(*state, display);
}

void* ALG_CALL algui_list_view_row_data(alg_widget widget, int32_t model_row) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || state->model.row_data == nullptr) return nullptr;
    if (model_row < 0) return nullptr;
    return state->model.row_data(state->model.user, model_row);
}

int32_t ALG_CALL algui_list_view_row_rect(alg_widget widget, int32_t display,
                                          alg_rect* out_rect) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || out_rect == nullptr) return 0;
    list_refresh_visible(widget, *state);
    if (display < 0 || display >= list_visible_count(*state)) return 0;
    const alg_rect body = alg_widget_get_bounds(widget);
    const float top = list_header_height(widget);
    if (list_is_grid_mode(*state)) {
        const auto r = list_grid_rect(widget, *state, display);
        *out_rect = alg_rect{body.x + r.x, body.y + top + r.y - state->vp.y, r.w, r.h};
        return 1;
    }
    out_rect->x = body.x;
    out_rect->y = body.y + top + list_entry_top(widget, *state, display) - state->vp.y;
    out_rect->w = body.w;
    out_rect->h = list_entry_height(widget, *state, display);
    return 1;
}

float ALG_CALL algui_list_view_column_width(alg_widget widget, int32_t column) {
    alg_rect r{};
    return algui_list_view_column_rect(widget, column, &r) == 1 ? r.w : 0.0f;
}

int32_t ALG_CALL algui_list_view_cell_rect(alg_widget widget, int32_t display, int32_t column,
                                           alg_rect* out_rect) {
    if (out_rect == nullptr) return 0;
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    alg_rect row{};
    alg_rect col{};
    if (algui_list_view_row_rect(widget, display, &row) != 1) return 0;
    if (algui_list_view_column_rect(widget, column, &col) != 1) return 0;
    // 冻结列不减去 vp.x；滚动列减去横向滚动量，与绘制保持同一份几何
    const int32_t fc = list_eff_frozen_cols(*state);
    const float sx = (column < fc) ? col.x : (col.x - state->vp.x);
    *out_rect = alg_rect{sx, row.y, col.w, row.h};
    return 1;
}

int32_t ALG_CALL algui_list_view_cell_at(alg_widget widget, float x, float y,
                                         int32_t* out_display, int32_t* out_column) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    list_refresh_visible(widget, *state);
    const alg_rect body = alg_widget_get_bounds(widget);
    const float wx = x + body.x;
    const float wy = y + body.y;
    const alg_rect rows = list_rows_rect(widget, body);
    if (wy < rows.y || wy > rows.y + rows.h) return 0;          // 表头 / 视口外
    if (state->rows <= 0) return 0;
    const int32_t display = list_display_at(widget, *state, body, x, y);
    if (display < 0) return 0;
    if (list_kind_at(*state, display) == 1) return 0;
    const float pad = style_num(widget, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    const alg_rect content = list_content_rect(widget, *state, body);
    std::vector<alg_rect> cols;
    list_column_geometry(*state, content, pad, cols);
    const int32_t fc = list_eff_frozen_cols(*state);
    const float frozen_right = list_frozen_right_x(*state, cols, content);
    int32_t hit_col = -1;
    // 先命中冻结列（不受 vp.x 影响）
    for (int32_t c = 0; c < fc && c < static_cast<int32_t>(cols.size()); ++c) {
        const alg_rect& r = cols[static_cast<size_t>(c)];
        if (wx >= r.x && wx <= r.x + r.w) {
            hit_col = c;
            break;
        }
    }
    // 再在冻结区右侧命中滚动列
    if (hit_col < 0 && (fc <= 0 || wx >= frozen_right)) {
        const float content_x = wx + state->vp.x;
        for (int32_t c = fc; c < static_cast<int32_t>(cols.size()); ++c) {
            const alg_rect& r = cols[static_cast<size_t>(c)];
            if (content_x >= r.x && content_x <= r.x + r.w) {
                hit_col = c;
                break;
            }
        }
    }
    if (hit_col < 0) return 0;                                   // 横向滚出内容区 / 在排水沟里
    if (out_display != nullptr) *out_display = display;
    if (out_column != nullptr) *out_column = hit_col;
    return 1;
}

void ALG_CALL algui_list_view_set_cell_mode(alg_widget widget, int32_t on) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    const int32_t want = on != 0 ? 1 : 0;
    if (state->cell_mode == want) return;
    state->cell_mode = want;
    if (want == 0) {                 // 关闭单元格模式时清除当前单元格选择。
        state->sel_display = -1;
        state->sel_col = -1;
        state->cell_ranges.clear();
        state->cell_anchor_row = -1;
        state->cell_anchor_col = -1;
        state->cell_dragging = 0;
    }
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_cell_mode(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->cell_mode : 0;
}

int32_t ALG_CALL algui_list_view_select_cell(alg_widget widget, int32_t display,
                                             int32_t column) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    list_refresh_visible(widget, *state);
    const bool valid = display >= 0 && display < list_visible_count(*state) && column >= 0 &&
                       column < state->columns;
    if (!valid) {                    // 越界 = 清空
        const bool had = state->sel_display >= 0 || state->sel_col >= 0 ||
                         !state->cell_ranges.empty();
        state->sel_display = -1;
        state->sel_col = -1;
        state->cell_ranges.clear();
        state->cell_anchor_row = -1;
        state->cell_anchor_col = -1;
        if (had) alg_widget_invalidate(widget);
        return 0;
    }
    const bool active_same = (state->sel_display == display && state->sel_col == column);
    const bool range_already_single =
        state->cell_ranges.size() == 1 &&
        state->cell_ranges[0].r0 == display && state->cell_ranges[0].r1 == display &&
        state->cell_ranges[0].c0 == column && state->cell_ranges[0].c1 == column;
    if (active_same && range_already_single) return 1;
    state->sel_display = display;
    state->sel_col = column;
    list_sync_single_cell_range(*state, display, column);
    alg_widget_invalidate(widget);
    if (!active_same && state->on_cell_select != nullptr) {
        state->on_cell_select(widget, display, column, state->cell_select_user);
    }
    return 1;
}

int32_t ALG_CALL algui_list_view_selected_cell(alg_widget widget, int32_t* out_display,
                                               int32_t* out_column) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || state->sel_display < 0 || state->sel_col < 0) return 0;
    if (out_display != nullptr) *out_display = state->sel_display;
    if (out_column != nullptr) *out_column = state->sel_col;
    return 1;
}

void ALG_CALL algui_list_view_on_cell_select(alg_widget widget,
                                             algui_list_view_cell_select_fn fn, void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->on_cell_select = fn;
    state->cell_select_user = user;
}

// 就地编辑公开 API
void ALG_CALL algui_list_view_on_cell_edit(alg_widget widget, algui_list_edit_fn fn, void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->on_cell_edit = fn;
    state->edit_user = user;
}

int32_t ALG_CALL algui_list_view_edit_cell(alg_widget widget, int32_t display, int32_t column) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    return list_begin_edit(widget, *state, display, column);
}

int32_t ALG_CALL algui_list_view_edit_active(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->edit_active : 0;
}

// 类型化编辑器：按列指定种类 + 候选项
void ALG_CALL algui_list_view_set_column_editor(alg_widget widget, int32_t column, int32_t kind) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (column < 0 || column >= state->columns) return;
    list_sync_editor_meta(*state);
    if (kind < ALG_LIST_EDIT_NONE || kind > ALG_LIST_EDIT_COLOR) kind = ALG_LIST_EDIT_NONE;
    state->col_editor[static_cast<size_t>(column)] = kind;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_column_editor(alg_widget widget, int32_t column) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || column < 0 || column >= state->columns) return ALG_LIST_EDIT_NONE;
    // id 为 -1 时只查列定义。
    return list_editor_kind_of(*state, -1, column);
}

int32_t ALG_CALL algui_list_view_cell_editor(alg_widget widget, int32_t display, int32_t column) {
    const auto* state = list_layout_state(widget);
    if (state == nullptr || column < 0 || column >= state->columns) return ALG_LIST_EDIT_NONE;
    const int32_t id = list_id_at(*state, display);
    return list_editor_kind_of(*state, id, column);
}

void ALG_CALL algui_list_view_set_column_choices(alg_widget widget, int32_t column,
                                                 const char* const* items, int32_t count) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (column < 0 || column >= state->columns) return;
    list_sync_editor_meta(*state);
    std::vector<std::string>& dst = state->col_choices[static_cast<size_t>(column)];
    dst.clear();
    for (int32_t i = 0; i < count; ++i) {
        dst.push_back(items != nullptr && items[i] != nullptr ? items[i] : "");
    }
    if (state->edit_combo != 0) {
        if (state->choice_col == column) {
            algui_combo_box_set_model(state->edit_combo, &state->choice_model);
        } else {
            state->choice_col = -1;      // 强制下次进入编辑时重指
        }
    }
}

int32_t ALG_CALL algui_list_view_column_choice_count(alg_widget widget, int32_t column) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || column < 0 || column >= state->columns) return 0;
    const size_t ci = static_cast<size_t>(column);
    if (ci >= state->col_choices.size()) return 0;
    return static_cast<int32_t>(state->col_choices[ci].size());
}

alg_widget ALG_CALL algui_list_view_editing_widget(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == 0 || state->edit_active == 0) return 0;
    return list_editing_widget(*state);
}

int32_t ALG_CALL algui_list_view_column_rect(alg_widget widget, int32_t column,
                                             alg_rect* out_rect) {
    auto* state = list_layout_state(widget);
    if (state == nullptr || out_rect == nullptr) return 0;
    if (column < 0 || column >= state->columns) return 0;
    const float pad = style_num(widget, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    std::vector<alg_rect> cols;
    const alg_rect body = alg_widget_get_bounds(widget);
    list_column_geometry(*state, list_content_rect(widget, *state, body), pad, cols);
    if (column >= static_cast<int32_t>(cols.size())) return 0;
    // 列宽按内容区计算，列高保持控件全高，避免受水平滚动条影响。
    *out_rect = alg_rect{cols[static_cast<size_t>(column)].x, body.y,
                         cols[static_cast<size_t>(column)].w, body.h};
    return 1;
}

int32_t ALG_CALL algui_list_view_scroll_to_column(alg_widget widget, int32_t column) {
    auto* state = list_layout_state(widget);
    if (state == nullptr) return 0;
    const alg_rect body = alg_widget_get_bounds(widget);
    const alg_rect content = list_content_rect(widget, *state, body);   // 与绘制同一套列几何
    const float pad = style_num(widget, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    std::vector<alg_rect> cols;
    list_column_geometry(*state, content, pad, cols);
    if (column < 0 || column >= static_cast<int32_t>(cols.size())) return 0;
    const int32_t fc = list_eff_frozen_cols(*state);
    if (column < fc) return 0; // 冻结列始终常驻可视区，无需横向滚动
    const float left_limit = (fc > 0) ? list_frozen_right_x(*state, cols, content) : content.x;
    const float right_limit = content.x + content.w;
    const alg_rect& target = cols[static_cast<size_t>(column)];
    state->motion.cancel();
    const float before = state->vp.x;
    const float target_left = (column == fc && fc == 0) ? (target.x - pad) : target.x;
    if (target_left - state->vp.x < left_limit) {
        state->vp.x = target_left - left_limit;
    } else if (target.x + target.w - state->vp.x > right_limit) {
        state->vp.x = target.x + target.w - right_limit;
    }
    list_clamp(widget, *state, body);
    list_sync_viewport(widget, *state, body);
    if (state->vp.x != before) alg_widget_invalidate(widget);
    return state->vp.x != before ? 1 : 0;
}

// 选择模型。
void ALG_CALL algui_list_view_set_selection_mode(alg_widget widget, int32_t mode) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->sel_mode = (mode == ALG_LIST_SEL_MULTI || mode == ALG_LIST_SEL_EXTENDED)
                          ? mode
                          : ALG_LIST_SEL_SINGLE;
    if (state->sel_mode == ALG_LIST_SEL_SINGLE && state->sel_count > 1) {
        // 切回单选时仅保留当前行。
        const int32_t keep = state->lead;
        list_sel_clear(*state);
        if (keep >= 0) list_sel_set(*state, keep, true);
    }
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_selection_mode(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->sel_mode : ALG_LIST_SEL_SINGLE;
}

int32_t ALG_CALL algui_list_view_selected_count(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    list_refresh_rows(*state);
    list_sel_resize(*state);
    return state->sel_count;
}

int32_t ALG_CALL algui_list_view_is_selected(alg_widget widget, int32_t id) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    return list_sel_test(*state, id) ? 1 : 0;
}

int32_t ALG_CALL algui_list_view_selected_at(alg_widget widget, int32_t nth) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || nth < 0) return -1;
    list_refresh_visible(widget, *state);
    int32_t seen = 0;
    const int32_t visible = list_visible_count(*state);
    for (int32_t d = 0; d < visible; ++d) {
        const int32_t id = list_model_row_of_display(*state, d);
        if (id >= 0 && list_sel_test(*state, id)) {
            if (seen == nth) return id;
            ++seen;
        }
    }
    return -1;
}

void ALG_CALL algui_list_view_select_all(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    list_refresh_rows(*state);
    list_sel_resize(*state);
    for (uint64_t& w : state->sel_bits) w = ~0ull;   // 全选 O(n/64)
    state->sel_count = state->rows;
    // 末尾那些"越界的位"要清掉，否则计数会虚高
    for (int32_t id = state->rows; id < static_cast<int32_t>(state->sel_bits.size() * 64); ++id) {
        list_sel_set(*state, id, false);
    }
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_clear_selection(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    list_sel_clear(*state);
    state->lead = -1;
    state->selected = -1;
    state->anchor = -1;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_toggle_selected(alg_widget widget, int32_t id) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    list_refresh_rows(*state);
    if (id < 0 || id >= state->rows) return;
    if (state->sel_mode == ALG_LIST_SEL_SINGLE) {
        list_sel_only(*state, id);
        state->anchor = id;
    } else {
        list_sel_set(*state, id, !list_sel_test(*state, id));
        state->lead = id;
        state->selected = id;
    }
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_selection_anchor(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->anchor : -1;
}

// 分组。
int32_t ALG_CALL algui_list_view_add_group(alg_widget widget, const char* title_utf8) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return -1;
    state->group_titles.push_back(title_utf8 != nullptr ? title_utf8 : "");
    state->visible_rows = -1;
    state->group_open.push_back(1);          // 默认展开
    alg_widget_invalidate(widget);
    return static_cast<int32_t>(state->group_titles.size()) - 1;
}

void ALG_CALL algui_list_view_set_row_group(alg_widget widget, int32_t id, int32_t group) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    list_refresh_rows(*state);
    if (id < 0 || id >= state->rows) return;
    if (static_cast<int32_t>(state->row_group.size()) < state->rows) {
        state->row_group.resize(static_cast<size_t>(state->rows), -1);
    }
    state->visible_rows = -1;
    state->row_group[static_cast<size_t>(id)] = group;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_row_depth(alg_widget widget, int32_t id, int32_t depth) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    list_refresh_rows(*state);
    if (id < 0 || id >= state->rows) return;
    if (static_cast<int32_t>(state->row_depth.size()) < state->rows) {
        state->row_depth.resize(static_cast<size_t>(state->rows), 0);
    }
    state->visible_rows = -1;
    state->row_depth[static_cast<size_t>(id)] = depth > 0 ? depth : 0;
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_list_view_row_indent(alg_widget widget, int32_t display) {
    const auto* state = list_layout_state(widget);
    if (state == nullptr) return 0.0f;
    const ListViewState& s = *state;
    int32_t depth = 0;
    if (s.group_titles.empty()) {
        if (display < 0 || display >= s.rows) return 0.0f;
        const int32_t id = list_model_row_of_display(s, display);
        if (id >= 0 && id < static_cast<int32_t>(s.row_depth.size())) {
            depth = s.row_depth[static_cast<size_t>(id)];
        }
    } else {
        if (display < 0 || display >= static_cast<int32_t>(s.visible.size())) return 0.0f;
        depth = s.visible[static_cast<size_t>(display)].depth;
    }
    return depth > 0 ? static_cast<float>(depth) * style_num(widget, ALGUI_STYLE_LIST_INDENT, 18.0f)
                     : 0.0f;
}

int32_t ALG_CALL algui_list_view_lead_is_group(alg_widget widget) {
    const auto* state = list_layout_state(widget);
    if (state == nullptr) return 0;
    const ListViewState& s = *state;
    if (s.group_titles.empty() || s.lead_display < 0 ||
        s.lead_display >= static_cast<int32_t>(s.visible.size())) {
        return 0;
    }
    return s.visible[static_cast<size_t>(s.lead_display)].kind == 1 ? 1 : 0;
}

/// 拖动列宽时提示线的横坐标，相对控件原点。
int32_t ALG_CALL algui_list_view_resize_hint(alg_widget widget, float* out_x) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || state->edge_col < 0) return 0;
    if (out_x != nullptr) *out_x = state->edge_x;
    return 1;
}

void ALG_CALL algui_list_view_set_group_expanded(alg_widget widget, int32_t group, int32_t on) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (group < 0 || group >= static_cast<int32_t>(state->group_titles.size())) return;
    state->visible_rows = -1;
    state->group_open[static_cast<size_t>(group)] = on ? 1 : 0;
    list_clamp(widget, *state, alg_widget_get_bounds(widget));
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_is_group_expanded(alg_widget widget, int32_t group) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || group < 0 || group >= static_cast<int32_t>(state->group_open.size())) {
        return 0;
    }
    return state->group_open[static_cast<size_t>(group)] != 0 ? 1 : 0;
}

int32_t ALG_CALL algui_list_view_group_count(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? static_cast<int32_t>(state->group_titles.size()) : 0;
}

int32_t ALG_CALL algui_list_view_visible_count(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    list_refresh_visible(widget, *state);
    return list_visible_count(*state);
}

// 自定义绘制。
void ALG_CALL algui_list_view_on_draw_row(alg_widget widget, algui_list_draw_row_fn fn,
                                          void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->draw_row = fn;
    state->draw_row_user = user;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_on_draw_cell(alg_widget widget, algui_list_draw_cell_fn fn,
                                           void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->draw_cell = fn;
    state->draw_cell_user = user;
    alg_widget_invalidate(widget);
}

// 视图模式。
void ALG_CALL algui_list_view_set_view_mode(alg_widget widget, int32_t mode) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    const int32_t clamped = (mode >= ALG_LIST_VIEW_REPORT && mode <= ALG_LIST_VIEW_TILE)
                                ? mode
                                : ALG_LIST_VIEW_REPORT;
    if (state->view_mode == clamped) return;
    if (state->edit_active && !list_commit_edit(widget, *state)) return;
    state->view_mode = clamped;
    state->hover = -1;
    state->motion.cancel();
    state->vp.x = 0.0f;
    const alg_rect body = alg_widget_get_bounds(widget);
    list_clamp(widget, *state, body);
    list_sync_viewport(widget, *state, body);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_view_mode(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->view_mode : ALG_LIST_VIEW_REPORT;
}

void ALG_CALL algui_list_view_set_row_icon(alg_widget widget, int32_t row, alg_image icon) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || row < 0) return;
    if (static_cast<size_t>(row) >= state->row_icons.size()) {
        state->row_icons.resize(static_cast<size_t>(row) + 1u, 0);
    }
    state->row_icons[static_cast<size_t>(row)] = icon;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_group_header_full_toggle(alg_widget widget, int32_t enable) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->group_full_toggle = enable ? 1 : 0;
}

// 网格增强公开 API
int32_t ALG_CALL algui_list_view_select_cell_range(alg_widget widget,
                                                   int32_t r0, int32_t c0,
                                                   int32_t r1, int32_t c1,
                                                   int32_t additive) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    list_refresh_visible(widget, *state);
    const int32_t vis = list_visible_count(*state);
    if (vis <= 0 || state->columns <= 0) return 0;
    r0 = std::clamp(r0, 0, vis - 1);
    r1 = std::clamp(r1, 0, vis - 1);
    c0 = std::clamp(c0, 0, state->columns - 1);
    c1 = std::clamp(c1, 0, state->columns - 1);
    const CellRange nr{std::min(r0, r1), std::min(c0, c1), std::max(r0, r1), std::max(c0, c1)};
    if (additive == 0) {
        state->cell_ranges.assign(1u, nr);
    } else {
        state->cell_ranges.push_back(nr);
    }
    const bool active_changed = (state->sel_display != r1 || state->sel_col != c1);
    state->cell_anchor_row = r0;
    state->cell_anchor_col = c0;
    state->sel_display = r1;
    state->sel_col = c1;
    state->lead_display = r1;
    const int32_t id = list_id_at(*state, r1);
    if (id >= 0) {
        state->lead = id;
        state->selected = id;
    }
    alg_widget_invalidate(widget);
    if (active_changed && state->on_cell_select != nullptr) {
        state->on_cell_select(widget, r1, c1, state->cell_select_user);
    }
    return 1;
}

int32_t ALG_CALL algui_list_view_cell_range_count(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? static_cast<int32_t>(state->cell_ranges.size()) : 0;
}

int32_t ALG_CALL algui_list_view_cell_range_at(alg_widget widget, int32_t index,
                                               algui_cell_range* out_range) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || out_range == nullptr) return 0;
    if (index < 0 || index >= static_cast<int32_t>(state->cell_ranges.size())) return 0;
    const CellRange& rg = state->cell_ranges[static_cast<size_t>(index)];
    out_range->row_begin = rg.r0;
    out_range->col_begin = rg.c0;
    out_range->row_end = rg.r1;
    out_range->col_end = rg.c1;
    return 1;
}

int32_t ALG_CALL algui_list_view_is_cell_selected(alg_widget widget,
                                                  int32_t display, int32_t column) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || state->cell_mode == 0) return 0;
    if (list_cell_in_ranges(*state, display, column)) return 1;
    return (state->sel_display == display && state->sel_col == column &&
            display >= 0 && column >= 0)
               ? 1
               : 0;
}

void ALG_CALL algui_list_view_clear_cell_ranges(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (state->cell_ranges.empty() && state->sel_display < 0 && state->sel_col < 0) return;
    state->cell_ranges.clear();
    state->sel_display = -1;
    state->sel_col = -1;
    state->cell_anchor_row = -1;
    state->cell_anchor_col = -1;
    state->cell_dragging = 0;
    alg_widget_invalidate(widget);
}

void ALG_CALL algui_list_view_set_tab_enter_edit(alg_widget widget, int32_t on) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->tab_enter_edit = on != 0 ? 1 : 0;
}

int32_t ALG_CALL algui_list_view_tab_enter_edit(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->tab_enter_edit : 0;
}

void ALG_CALL algui_list_view_on_cells_paste(alg_widget widget,
                                             algui_list_cells_paste_fn fn, void* user) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->on_cells_paste = fn;
    state->cells_paste_user = user;
}

int32_t ALG_CALL algui_list_view_export_tsv(alg_widget widget, char* buf, int32_t cap) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    std::string tsv;
    if (list_export_tsv_string(widget, *state, tsv) <= 0) return 0;
    const int32_t len = static_cast<int32_t>(tsv.size());
    if (buf == nullptr || cap <= 0) return len;
    const int32_t copy_n = std::min(len, cap - 1);
    if (copy_n > 0) std::memcpy(buf, tsv.data(), static_cast<size_t>(copy_n));
    buf[copy_n] = '\0';
    return copy_n;
}

int32_t ALG_CALL algui_list_view_copy_cells(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    std::string tsv;
    const int32_t cells = list_export_tsv_string(widget, *state, tsv);
    if (cells <= 0) return 0;
    state->clipboard_fallback = tsv;
    int32_t ok = 0;
    if (alg_window win = alg_widget_window(widget)) {
        ok = alg_clipboard_set_text(win, tsv.c_str());
    }
    state->clipboard_synced = ok != 0 ? 1 : 0;
    return cells;
}

int32_t ALG_CALL algui_list_view_cut_cells(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    const int32_t copied = algui_list_view_copy_cells(widget);
    if (copied <= 0) return 0;
    CellRange rg{};
    if (!list_active_copy_range(widget, *state, rg)) return copied;
    const int32_t n_rows = rg.r1 - rg.r0 + 1;
    const int32_t n_cols = rg.c1 - rg.c0 + 1;
    const size_t total = static_cast<size_t>(n_rows) * static_cast<size_t>(n_cols);
    std::vector<std::string> storage(total);
    std::vector<const char*> ptrs(total, nullptr);
    for (int32_t dr = 0; dr < n_rows; ++dr) {
        const int32_t d = rg.r0 + dr;
        if (list_kind_at(*state, d) != 0) continue;
        for (int32_t dc = 0; dc < n_cols; ++dc) {
            const int32_t c = rg.c0 + dc;
            if (!list_cell_editable(*state, d, c)) continue;
            const size_t idx = static_cast<size_t>(dr) * static_cast<size_t>(n_cols) +
                               static_cast<size_t>(dc);
            storage[idx].clear();
            ptrs[idx] = storage[idx].c_str();
        }
    }
    list_apply_cells_batch(widget, *state, rg.r0, rg.c0, n_rows, n_cols, storage, ptrs, true);
    return copied;
}

int32_t ALG_CALL algui_list_view_paste_tsv(alg_widget widget, const char* tsv_utf8) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    return list_paste_tsv_impl(widget, *state, tsv_utf8);
}

int32_t ALG_CALL algui_list_view_paste_cells(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    if (state->clipboard_synced != 0) {
        if (alg_window win = alg_widget_window(widget)) {
            const int32_t need = alg_clipboard_get_text(win, nullptr, 0);
            if (need > 0) {
                std::string buf(static_cast<size_t>(need) + 1u, '\0');
                const int32_t got = alg_clipboard_get_text(win, buf.data(), need + 1);
                if (got > 0) {
                    buf.resize(static_cast<size_t>(got));
                    return list_paste_tsv_impl(widget, *state, buf.c_str());
                }
            }
        }
    }
    if (!state->clipboard_fallback.empty()) {
        return list_paste_tsv_impl(widget, *state, state->clipboard_fallback.c_str());
    }
    return 0;
}

void ALG_CALL algui_list_view_set_frozen_columns(alg_widget widget, int32_t count) {
    auto* state = list_layout_state(widget);
    if (state == nullptr) return;
    const int32_t clamped = count > 0 ? count : 0;
    if (state->frozen_cols == clamped) return;
    state->frozen_cols = clamped;
    list_hide_cell_tip(*state);
    list_sync_active_editor(widget, *state);
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_frozen_columns(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? list_eff_frozen_cols(*state) : 0;
}

void ALG_CALL algui_list_view_set_cell_tip(alg_widget widget, alg_widget cell_tip) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    if (state->cell_tip != 0 && state->cell_tip != cell_tip) {
        algui_cell_tip_hide(state->cell_tip);
    }
    state->cell_tip = cell_tip;
    state->tip_hover_row = -1;
    state->tip_hover_col = -1;
}

void ALG_CALL algui_list_view_set_fill_handle(alg_widget widget, int32_t on) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    const int32_t want = on != 0 ? 1 : 0;
    if (state->fill_handle == want) return;
    state->fill_handle = want;
    if (want == 0) state->fill_dragging = 0;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_fill_handle(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->fill_handle : 0;
}

int32_t ALG_CALL algui_list_view_auto_fill(alg_widget widget,
                                           int32_t target_r0, int32_t target_c0,
                                           int32_t target_r1, int32_t target_c1) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    CellRange src{};
    if (!list_active_copy_range(widget, *state, src)) return 0;
    const CellRange dst{std::min(target_r0, target_r1), std::min(target_c0, target_c1),
                        std::max(target_r0, target_r1), std::max(target_c0, target_c1)};
    return list_auto_fill_impl(widget, *state, src, dst);
}

void ALG_CALL algui_list_view_set_undo_enabled(alg_widget widget, int32_t on) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->undo_enabled = on != 0 ? 1 : 0;
    if (state->undo_enabled == 0) {
        state->undo_stack.clear();
        state->redo_stack.clear();
    }
}

int32_t ALG_CALL algui_list_view_undo_enabled(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->undo_enabled : 0;
}

int32_t ALG_CALL algui_list_view_undo(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    return list_replay_undo(widget, *state, /*is_redo=*/false);
}

int32_t ALG_CALL algui_list_view_redo(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return 0;
    return list_replay_undo(widget, *state, /*is_redo=*/true);
}

int32_t ALG_CALL algui_list_view_can_undo(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return (state != nullptr && !state->undo_stack.empty()) ? 1 : 0;
}

int32_t ALG_CALL algui_list_view_can_redo(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return (state != nullptr && !state->redo_stack.empty()) ? 1 : 0;
}

void ALG_CALL algui_list_view_clear_undo(alg_widget widget) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->undo_stack.clear();
    state->redo_stack.clear();
}

void ALG_CALL algui_list_view_set_checkboxes(alg_widget widget, int32_t enable) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr) return;
    state->show_checkbox = enable != 0 ? 1 : 0;
    if (!state->col_kind.empty()) {
        state->col_kind[0] = state->show_checkbox ? ALG_LIST_CELL_CHECKBOX : ALG_LIST_CELL_TEXT;
    }
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_list_view_checkboxes(alg_widget widget) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    return state != nullptr ? state->show_checkbox : 0;
}

void ALG_CALL algui_list_view_set_row_checked(alg_widget widget, int32_t row, int32_t checked) {
    auto* state = static_cast<ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || row < 0) return;
    if (static_cast<size_t>(row) >= state->simple_checked.size()) {
        state->simple_checked.resize(static_cast<size_t>(row) + 1, 0);
    }
    state->simple_checked[static_cast<size_t>(row)] = checked != 0 ? 1 : 0;
    algui_list_view_notify(widget, row, 1);
}

int32_t ALG_CALL algui_list_view_row_checked(alg_widget widget, int32_t row) {
    const auto* state = static_cast<const ListViewState*>(state_of(widget, kListMagic));
    if (state == nullptr || row < 0) return 0;
    if (state->model.is_checked != nullptr) {
        return state->model.is_checked(state->model.user, row) != 0 ? 1 : 0;
    }
    if (static_cast<size_t>(row) >= state->simple_checked.size()) return 0;
    return state->simple_checked[static_cast<size_t>(row)] != 0 ? 1 : 0;
}

} // extern "C"

int32_t algui_list_view_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_LIST_VIEW;
    cls.user_data_size = static_cast<uint32_t>(sizeof(ListViewState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &list_view_dispatch;
    cls.user = nullptr;
    return algui_register_scroll_host(engine, &cls, &make_list_bar) ? 1 : 0;
}

alg_widget make_list_bar(alg_widget host, bool vertical) {
    auto* state = static_cast<ListViewState*>(state_of(host, kListMagic));
    return state ? algui::extras::bind_scrollbar(host, state->vp, vertical) : 0;
}
