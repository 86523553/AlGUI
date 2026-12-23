// 列表视图就地编辑、TSV 剪贴板、批量写入、撤销/重做与自动填充。
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "list_view_state.h"
#include "../shared/extras_util.h"
#include "../shared/surface_color.h"
#include "../shared/widget_access.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace algui::list_view {
namespace {

/// 以文本形式读取编辑值，供提交和快照比较使用。
std::string list_editor_value(const ListViewState& state) {
    char buf[256];
    switch (state.edit_kind) {
        case ALG_LIST_EDIT_COLOR: {
            const alg_color chosen = algui_color_picker_color(state.edit_color);
            alg_color original{};
            if (algui_color_parse(state.edit_snapshot.c_str(), &original) &&
                original.r == chosen.r && original.g == chosen.g &&
                original.b == chosen.b && original.a == chosen.a) return state.edit_snapshot;
            algui_color_format(chosen, buf, sizeof(buf));
            return buf;
        }
        case ALG_LIST_EDIT_CHOICE:
            if (state.edit_combo != 0) {
                const int32_t n = algui_combo_box_selected_text(state.edit_combo, nullptr, 0);
                if (n > 0) {
                    std::string text(static_cast<size_t>(n) + 1, '\0');
                    algui_combo_box_selected_text(state.edit_combo, text.data(), n + 1);
                    text.resize(static_cast<size_t>(n));
                    return text;
                }
            }
            return {};
        case ALG_LIST_EDIT_DATE:
            if (state.edit_date != 0) {
                const int32_t n = algui_date_box_text(state.edit_date, buf, sizeof(buf));
                if (n > 0) return std::string(buf, static_cast<size_t>(n));
            }
            return {};
        case ALG_LIST_EDIT_TEXT:
        default:
            if (state.edit_widget != 0) {
                const char* text = alg_widget_get_text(state.edit_widget);
                return text != nullptr ? std::string(text) : std::string{};
            }
            return {};
    }
}

bool list_edit_key(alg_widget self, ListViewState& state, int32_t key, int32_t shift) {
    if (state.edit_active == 0) return false;
    const bool popup_open =
        (state.edit_kind == ALG_LIST_EDIT_CHOICE && state.edit_combo != 0 &&
         algui_combo_box_is_open(state.edit_combo) != 0) ||
        (state.edit_kind == ALG_LIST_EDIT_DATE && state.edit_date != 0 &&
         algui_date_box_is_open(state.edit_date) != 0);
    if (popup_open && key != ALG_KEY_ESCAPE && key != ALG_KEY_TAB) return false;
    if (key == ALG_KEY_ENTER) {
        list_commit_edit(self, state);
        return true;
    }
    if (key == ALG_KEY_ESCAPE) {
        list_cancel_edit(self, state);
        return true;
    }
    if (key == ALG_KEY_TAB) {
        if (!list_commit_edit(self, state)) return true;
        int32_t next_d = -1;
        int32_t next_c = -1;
        bool in_range = false;
        const bool want_edit = state.tab_enter_edit != 0;
        if (list_step_tab_cell(self, state, shift != 0, want_edit, next_d, next_c, in_range)) {
            if (in_range) {
                const bool changed = (state.sel_display != next_d || state.sel_col != next_c);
                state.sel_display = next_d;
                state.sel_col = next_c;
                state.lead_display = next_d;
                const int32_t id = list_id_at(state, next_d);
                if (id >= 0) {
                    state.lead = id;
                    state.selected = id;
                }
                alg_widget_invalidate(self);
                if (changed && state.on_cell_select != nullptr) {
                    state.on_cell_select(self, next_d, next_c, state.cell_select_user);
                }
            } else {
                list_select_display(self, state, next_d);
                state.lead_display = next_d;
                algui_list_view_select_cell(self, next_d, next_c);
            }
            algui_list_view_scroll_to_column(self, next_c);
            list_scroll_to_row(self, state, next_d);
            if (want_edit) {
                list_begin_edit(self, state, next_d, next_c);
            }
        }
        return true;
    }
    return false;
}

bool list_parse_date(const char* text, int32_t* y, int32_t* m, int32_t* d) {
    if (text == nullptr || text[0] == '\0') return false;
    const char* p = text;
    int32_t v[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        char* end = nullptr;
        const long value = std::strtol(p, &end, 10);
        if (end == p) return false;                        // 这一节没有数字
        v[i] = static_cast<int32_t>(value);
        p = end;
        while (*p != '\0' && (*p < '0' || *p > '9')) ++p;  // 跳过非数字（年月日/斜杠/点都行）
    }
    const int32_t a = v[0];
    const int32_t b = v[1];
    const int32_t c = v[2];
    if (a < 1 || b < 1 || b > 12 || c < 1) return false;
    const int32_t dim = algui_date_days_in_month(a, b);
    if (dim == 0 || c > dim) return false;
    if (y != nullptr) *y = a;
    if (m != nullptr) *m = b;
    if (d != nullptr) *d = c;
    return true;
}

const char* list_choice_text(const ListViewState& state, int32_t index, int32_t& count) {
    count = 0;
    const int32_t col = state.choice_col;
    if (col < 0 || col >= static_cast<int32_t>(state.col_choices.size())) return nullptr;
    if (state.model.cell_choices && state.edit_id >= 0) {
        if (const auto* items = state.model.cell_choices(state.model.user, state.edit_id, col, &count)) {
            count = std::max(0, count);
            return index >= 0 && index < count ? (items[index] ? items[index] : "") : nullptr;
        }
    }
    const auto& items = state.col_choices[static_cast<size_t>(col)];
    count = static_cast<int32_t>(items.size());
    return index >= 0 && index < count ? items[static_cast<size_t>(index)].c_str() : nullptr;
}

void list_choose_in_combo(ListViewState& state, const std::string& text) {
    if (!state.edit_combo) return;
    algui_combo_box_set_selected(state.edit_combo, -1);
    int32_t count = 0;
    list_choice_text(state, -1, count);
    for (int32_t i = 0; i < count; ++i) {
        const char* item = list_choice_text(state, i, count);
        if (item && text == item) {
            algui_combo_box_set_selected(state.edit_combo, i);
            return;
        }
    }
}

/// 日期列：把一段文本设进日期框（解析不出日期就退到今天）。
void list_set_editor_date(ListViewState& state, const std::string& text) {
    if (state.edit_date == 0) return;
    int32_t y = 0, m = 0, d = 0;
    if (!list_parse_date(text.c_str(), &y, &m, &d)) {
        algui_date_today(&y, &m, &d);
    }
    algui_date_box_set_date(state.edit_date, y, m, d);
}

// 各类编辑器共用提交和取消逻辑。
void list_attach_editor_hooks(alg_widget e, alg_widget list) {
    if (e == 0 || list == 0) return;
    alg_widget_on_key(e, [](alg_widget w, int32_t key, int32_t shift, int32_t, int32_t, void* user) {
        (void)w;
        auto lv = alg_widget_from_user(user);
        auto* st = static_cast<ListViewState*>(alg_widget_user_data(lv));
        if (st == nullptr || st->magic != kListMagic) return 0;
        return list_edit_key(lv, *st, key, shift) ? 1 : 0;
    }, alg_widget_to_user(list));
    alg_widget_on_focus(e, [](alg_widget w, int32_t focused, void* user) {
        auto lv = alg_widget_from_user(user);
        auto* st = static_cast<ListViewState*>(alg_widget_user_data(lv));
        if (st == nullptr || st->magic != kListMagic) return;
        if (focused != 0) return;                 // 拿到焦点：不用管
        if (st->edit_entering != 0) return;        // 忽略切换到编辑器时产生的 FocusOut。
        // edit_active == 0 说明提交/取消已经做完（藏编辑器会再触发一条 FocusOut，靠它挡递归）；
        // w != 正在编辑的那个 说明这是上一类编辑器迟到的 FocusOut（切换种类时会遇到）
        if (st->edit_active == 0 || list_editing_widget(*st) != w) return;
        list_commit_edit(lv, *st, false);
    }, alg_widget_to_user(list));
}

/// 三类编辑器共用的外观（随表格浅/暗色自适应底色与文本色）
void list_style_editor(alg_widget self, alg_widget e) {
    const alg_color list_bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                     alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
    const algui::extras::SemanticColors colors = algui::extras::semantic_colors(self, list_bg);
    const alg_color list_fg = alg_widget_style_color(self, ALGUI_STYLE_LIST_TEXT_COLOR,
        alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, colors.text, ALG_STATE_NORMAL),
                                                     ALG_STYLE_ANY_STATE);
    const bool dark = algui::extras::is_dark_surface(colors.surface) ||
                      algui::extras::color_luma(list_fg) > 160;
    if (dark) {
        alg_widget_set_style_color_all(e, ALG_STYLE_BACKGROUND, alg_color{45, 45, 48, 255});
        alg_widget_set_style_color_all(e, ALG_STYLE_TEXT_COLOR, list_fg);
        alg_widget_set_style_color_all(e, ALG_STYLE_BORDER_COLOR, alg_color{145, 132, 238, 255});
    } else {
        alg_widget_set_style_color_all(e, ALG_STYLE_BACKGROUND, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(e, ALG_STYLE_BORDER_COLOR, alg_color{79, 70, 229, 255});
    }
    alg_widget_set_style_number(e, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
}

// 首次编辑时创建常驻子控件，后续编辑复用。
alg_widget list_ensure_styled_editor(alg_widget self, alg_widget& slot, const char* class_name) {
    if (slot != 0) return slot;
    const alg_rect r{0.0f, 0.0f, 10.0f, 10.0f};
    alg_widget w = alg_widget_create_ex(self, class_name, &r);
    if (w == 0) return 0;
    alg_widget_set_visible(w, 0);
    list_style_editor(self, w);
    list_attach_editor_hooks(w, self);
    slot = w;
    return w;
}

alg_widget list_ensure_editor(alg_widget self, ListViewState& state) {
    return list_ensure_styled_editor(self, state.edit_widget, ALGUI_CLASS_EDIT_BOX);
}

alg_widget list_ensure_combo(alg_widget self, ListViewState& state) {
    const bool existed = state.edit_combo != 0;
    alg_widget c = list_ensure_styled_editor(self, state.edit_combo, ALGUI_CLASS_COMBO_BOX);
    if (!existed && c != 0) {
        // 首次创建时绑定候选行模型（具体列由 choice_col 决定）。
        algui_combo_box_set_model(c, &state.choice_model);
    }
    return c;
}

alg_widget list_ensure_date_box(alg_widget self, ListViewState& state) {
    return list_ensure_styled_editor(self, state.edit_date, ALGUI_CLASS_DATE_BOX);
}

alg_widget list_ensure_color_picker(alg_widget self, ListViewState& state) {
    if (state.edit_color) return state.edit_color;
    const alg_rect rect{};
    auto picker = algui_color_picker_create(self, &rect);
    if (!picker) return 0;
    alg_widget_set_visible(picker, 0);
    list_attach_editor_hooks(picker, self);
    algui_color_picker_on_commit(picker, [](alg_widget, alg_color, void* user) {
        auto list = alg_widget_from_user(user);
        auto* st = static_cast<ListViewState*>(alg_widget_user_data(list));
        if (st->edit_active && st->edit_kind == ALG_LIST_EDIT_COLOR) list_commit_edit(list, *st);
    }, alg_widget_to_user(self));
    state.edit_color = picker;
    return picker;
}

/// 把 combo 的行模型指到"第 col 列的候选"（只在列变了才重指 —— 换模型会清掉选中）。
void list_bind_choice_model(ListViewState& state, int32_t col) {
    if (state.choice_col == col && !state.model.cell_choices) return;
    if (state.edit_combo == 0) return;
    state.choice_col = col;
    algui_combo_box_set_model(state.edit_combo, col >= 0 ? &state.choice_model : nullptr);
}

bool list_editor_bounds(alg_widget self, const ListViewState& state, int32_t display,
                        int32_t col, alg_rect& bounds) {
    alg_rect cell{};
    if (!algui_list_view_cell_rect(self, display, col, &cell)) return false;
    const alg_rect body = alg_widget_get_bounds(self);
    alg_rect view = list_content_rect(self, state, body);
    view.h = list_vbar_rect(self, state, body).h;
    float min_x = view.x;
    float max_x = view.x + view.w;
    const int32_t fc = list_eff_frozen_cols(state);
    if (fc > 0) {
        const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
        std::vector<alg_rect> cols;
        list_column_geometry(state, view, pad, cols);
        const float frozen_right = list_frozen_right_x(state, cols, view);
        if (col >= fc) {
            min_x = std::max(min_x, frozen_right);
        } else {
            max_x = std::min(max_x, frozen_right);
        }
    }
    const float x = std::max(cell.x, min_x);
    const float right = std::min(cell.x + cell.w, max_x);
    const float top = std::max(cell.y + 3.0f, view.y + 1.0f);
    const float bottom = std::min(cell.y + cell.h - 3.0f, view.y + view.h - 1.0f);
    bounds = {x, top, right - x, bottom - top};
    return bounds.w >= 8.0f && bounds.h >= 8.0f;
}

/// 进入编辑的主体（调用方必须已经置好 edit_entering）。
int32_t list_begin_edit_core(alg_widget self, ListViewState& state, int32_t display,
                             int32_t col) {
    if (state.cell_mode == 0) return 0;                  // 编辑是"单元格模式"下的能力
    list_refresh_visible(self, state);
    list_sync_editor_meta(state);
    if (display < 0 || display >= list_visible_count(state)) return 0;
    if (col < 0 || col >= state.columns) return 0;
    if (list_kind_at(state, display) != 0) return 0;     // 分组头不是数据行，不给编辑
    if (!list_cell_editable(state, display, col)) return 0;   // 列只读 / 模型说不许
    // 逐格种类要先拿到 id（模型侧 cell_editor(id, col) 按 id 表态）
    const int32_t id = list_id_at(state, display);
    if (id < 0) return 0;                                // 分组头没有 id（上面已挡，双保险）
    const int32_t kind = list_editor_kind_of(state, id, col);
    if (kind == ALG_LIST_EDIT_CHECK) return 0;           // 复选框不进编辑宿主：点一下即翻
    // 开始新编辑前提交原单元格。
    if (state.edit_active != 0 && !list_commit_edit(self, state)) return 0;
    list_hide_cell_tip(state);
    list_cell_string(state, id, col, state.edit_snapshot);
    alg_color initial_color{};
    if (kind == ALG_LIST_EDIT_COLOR && !algui_color_parse(state.edit_snapshot.c_str(), &initial_color)) return 0;
    alg_widget e = kind == ALG_LIST_EDIT_CHOICE  ? list_ensure_combo(self, state)
                    : kind == ALG_LIST_EDIT_DATE  ? list_ensure_date_box(self, state)
                    : kind == ALG_LIST_EDIT_COLOR ? list_ensure_color_picker(self, state)
                                                  : list_ensure_editor(self, state);
    if (e == 0) return 0;
    alg_rect want{};
    if (!list_editor_bounds(self, state, display, col, want)) return 0;
    // 编辑初值用于回滚和变更检测。
    state.edit_kind = kind;
    state.edit_active = 1;                               // 先置：演示式动作里"当前格"要跟着走
    algui_list_keep_editor_focus(self, true);
    state.edit_id = id;
    state.edit_display = display;
    state.edit_col = col;
    // 按类型初始化编辑器的值。
    switch (kind) {
        case ALG_LIST_EDIT_COLOR:
            algui_color_picker_set_color(e, initial_color);
            break;
        case ALG_LIST_EDIT_CHOICE:
            // 候选项按列绑定（列换了才重指模型 —— 换模型会清选中），再把当前值选上
            list_bind_choice_model(state, col);
            list_choose_in_combo(state, state.edit_snapshot);
            break;
        case ALG_LIST_EDIT_DATE:
            list_set_editor_date(state, state.edit_snapshot);
            break;
        case ALG_LIST_EDIT_TEXT:
        default:
            alg_widget_set_text(e, state.edit_snapshot.c_str());
            break;
    }
    alg_widget_set_bounds(e, &want);
    alg_widget_set_visible(e, 1);
    const auto binding = state.binding;
    // 选中态也跟着走：若正在多格选区内连续录入，保留既有矩形选区，只推进当前焦点格
    if (list_has_multi_cell_selection(state) && list_cell_in_ranges(state, display, col)) {
        const bool changed = (state.sel_display != display || state.sel_col != col);
        state.sel_display = display;
        state.sel_col = col;
        if (changed && state.on_cell_select != nullptr) {
            state.on_cell_select(self, display, col, state.cell_select_user);
        }
    } else {
        algui_list_view_select_cell(self, display, col);
    }
    if (!list_binding_current(self, binding) || !state.edit_active) return 0;
    // 编辑器可见后才能获取焦点。
    alg_widget_set_focus(e);
    if (kind == ALG_LIST_EDIT_COLOR && !algui_color_picker_open(e)) {
        list_cancel_edit(self, state);
        return 0;
    }
    if (kind == ALG_LIST_EDIT_TEXT) {
        algui_edit_box_set_caret(e, algui_edit_box_length(e));   // 光标停在末尾
    }
    alg_widget_invalidate(self);
    return 1;
}

void list_tsv_append_escaped(std::string& out, const std::string& cell) {
    bool need_quote = false;
    for (char ch : cell) {
        if (ch == '\t' || ch == '\n' || ch == '\r' || ch == '"') {
            need_quote = true;
            break;
        }
    }
    if (!need_quote) {
        out.append(cell);
        return;
    }
    out.push_back('"');
    for (char ch : cell) {
        if (ch == '"') out.push_back('"');
        out.push_back(ch);
    }
    out.push_back('"');
}

void list_parse_tsv(const char* src, std::vector<std::vector<std::string>>& rows_out,
                    int32_t& max_cols_out) {
    rows_out.clear();
    max_cols_out = 0;
    if (src == nullptr || src[0] == '\0') return;

    const char* p = src;
    while (*p != '\0') {
        std::vector<std::string> row;
        for (;;) {
            std::string cell;
            if (*p == '"') {
                ++p;
                while (*p != '\0') {
                    if (*p == '"') {
                        if (p[1] == '"') {
                            cell.push_back('"');
                            p += 2;
                        } else {
                            ++p;
                            break;
                        }
                    } else {
                        cell.push_back(*p++);
                    }
                }
                while (*p != '\0' && *p != '\t' && *p != '\n' && *p != '\r') {
                    cell.push_back(*p++);
                }
            } else {
                while (*p != '\0' && *p != '\t' && *p != '\n' && *p != '\r') {
                    cell.push_back(*p++);
                }
            }
            row.push_back(std::move(cell));
            if (*p == '\t') {
                ++p;
                continue;
            }
            if (*p == '\r') {
                ++p;
                if (*p == '\n') ++p;
                break;
            }
            if (*p == '\n') {
                ++p;
                break;
            }
            break;
        }
        if (static_cast<int32_t>(row.size()) > max_cols_out) {
            max_cols_out = static_cast<int32_t>(row.size());
        }
        rows_out.push_back(std::move(row));
        // Excel/Calc 复制时末尾常带一个换行：已到 NUL 就自然结束，不会多出一空行
    }
}

bool list_parse_number_strict(const std::string& s, double& out_val, int& out_decimals) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) --b;
    if (a >= b) return false;
    const std::string trimmed = s.substr(a, b - a);
    char* end = nullptr;
    const double v = std::strtod(trimmed.c_str(), &end);
    if (end == trimmed.c_str() || *end != '\0' || !std::isfinite(v)) return false;
    out_val = v;
    const size_t dot = trimmed.find('.');
    out_decimals = (dot == std::string::npos) ? 0 : static_cast<int>(trimmed.size() - dot - 1);
    return true;
}

bool list_split_prefix_int(const std::string& s, std::string& prefix, int64_t& num, int& pad_w) {
    if (s.empty()) return false;
    size_t end = s.size();
    size_t start = end;
    while (start > 0 && s[start - 1] >= '0' && s[start - 1] <= '9') --start;
    if (start == end || start == 0) return false; // 必须既有非数字前缀又有末尾数字
    prefix = s.substr(0, start);
    pad_w = static_cast<int>(end - start);
    char* p_end = nullptr;
    const long long v = std::strtoll(s.c_str() + start, &p_end, 10);
    if (p_end != s.c_str() + end) return false;
    num = static_cast<int64_t>(v);
    return true;
}

std::string list_infer_fill_value(const std::vector<std::string>& src, int32_t offset_from_end) {
    const size_t k = src.size();
    if (k == 0) return {};
    // 1. 纯数字等差序列（>=2 格：自动线性外推，保留原小数位数）
    if (k >= 2) {
        std::vector<double> nums(k);
        int max_dec = 0;
        bool all_num = true;
        for (size_t i = 0; i < k; ++i) {
            int d = 0;
            if (!list_parse_number_strict(src[i], nums[i], d)) {
                all_num = false;
                break;
            }
            if (d > max_dec) max_dec = d;
        }
        if (all_num) {
            const double delta = nums[1] - nums[0];
            bool linear = true;
            for (size_t i = 2; i < k; ++i) {
                if (std::fabs((nums[i] - nums[i - 1]) - delta) > 1e-6) {
                    linear = false;
                    break;
                }
            }
            if (linear) {
                const double target =
                    offset_from_end >= 0
                        ? (nums[k - 1] + delta * static_cast<double>(offset_from_end + 1))
                        : (nums[0] + delta * static_cast<double>(offset_from_end));
                char buf[64]{};
                if (max_dec <= 0) {
                    std::snprintf(buf, sizeof(buf), "%lld",
                                  static_cast<long long>(std::llround(target)));
                } else {
                    std::snprintf(buf, sizeof(buf), "%.*f", std::min(max_dec, 6), target);
                }
                return std::string(buf);
            }
        }
        // 2. 同前缀 + 末尾递增编号（如 "SO-2026-001", "SO-2026-002" -> "SO-2026-003"，保留补零宽度）
        std::string p0;
        int64_t n0 = 0;
        int w0 = 0;
        if (list_split_prefix_int(src[0], p0, n0, w0)) {
            std::vector<int64_t> ints(k);
            ints[0] = n0;
            int pad_w = w0;
            bool all_pref = true;
            for (size_t i = 1; i < k; ++i) {
                std::string pi;
                int64_t ni = 0;
                int wi = 0;
                if (!list_split_prefix_int(src[i], pi, ni, wi) || pi != p0) {
                    all_pref = false;
                    break;
                }
                ints[i] = ni;
                if (wi > pad_w) pad_w = wi;
            }
            if (all_pref) {
                const int64_t delta = ints[1] - ints[0];
                bool linear = true;
                for (size_t i = 2; i < k; ++i) {
                    if (ints[i] - ints[i - 1] != delta) {
                        linear = false;
                        break;
                    }
                }
                if (linear) {
                    const int64_t target =
                        offset_from_end >= 0
                            ? (ints[k - 1] + delta * static_cast<int64_t>(offset_from_end + 1))
                            : (ints[0] + delta * static_cast<int64_t>(offset_from_end));
                    char nb[64]{};
                    if (target >= 0 && pad_w > 1) {
                        std::snprintf(nb, sizeof(nb), "%0*lld", std::min(pad_w, 16),
                                      static_cast<long long>(target));
                    } else {
                        std::snprintf(nb, sizeof(nb), "%lld", static_cast<long long>(target));
                    }
                    return p0 + nb;
                }
            }
        }
    }
    // 3. 通用回退：按源序列循环复制
    const int32_t ik = static_cast<int32_t>(k);
    const int32_t idx = ((offset_from_end % ik) + ik) % ik;
    return src[static_cast<size_t>(idx)];
}

} // namespace

void list_hide_editor(ListViewState& state, alg_widget self) {
    state.edit_active = 0;
    algui_list_keep_editor_focus(self, false);
    state.edit_id = -1;
    state.edit_display = -1;
    state.edit_col = -1;
    if (state.edit_widget != 0) alg_widget_set_visible(state.edit_widget, 0);
    if (state.edit_combo != 0) {
        algui_combo_box_close(state.edit_combo);          // 下拉弹层也一起收（否则它悬在那儿）
        alg_widget_set_visible(state.edit_combo, 0);
    }
    if (state.edit_date != 0) {
        algui_date_box_set_open(state.edit_date, 0);
        alg_widget_set_visible(state.edit_date, 0);
    }
    if (state.edit_color) {
        algui_color_picker_close(state.edit_color, 1);
        alg_widget_set_visible(state.edit_color, 0);
    }
    if (self != 0) alg_widget_invalidate(self);
}

/// 当前正在编辑的那个控件（提交/回滚时要判断焦点、要摆几何）
alg_widget list_editing_widget(const ListViewState& state) {
    switch (state.edit_kind) {
        case ALG_LIST_EDIT_COLOR:  return state.edit_color;
        case ALG_LIST_EDIT_CHOICE: return state.edit_combo;
        case ALG_LIST_EDIT_DATE:   return state.edit_date;
        case ALG_LIST_EDIT_TEXT:
        default:                   return state.edit_widget;
    }
}

/// 提交后隐藏编辑器，值改变时才触发回调。
bool list_commit_edit(alg_widget self, ListViewState& state, bool restore_focus) {
    const auto binding = state.binding;
    list_ensure_groups(self, state);
    const int32_t model_id = state.edit_id;
    const int32_t display = list_display_of_id(state, model_id);
    const int32_t col = state.edit_col;
    const std::string now = list_editor_value(state);
    // 藏之前先看"焦点是不是就在编辑器上"：是的话藏完要把焦点交回列表，
    // 否则键盘会停在一个已隐藏的控件上（↑↓/←→ 就失灵了）。
    // 失焦提交时保留新焦点。
    alg_widget editing = list_editing_widget(state);
    const bool had_focus = restore_focus && editing != 0 &&
                           alg_window_focused_widget(alg_widget_window(self)) == editing;
    list_hide_editor(state, self);
    if (display < 0 || col < 0) return true;
    if (now != state.edit_snapshot) {
        if (model_id >= 0) {
            UndoEntry ue{};
            ue.cells.push_back(UndoCellDelta{model_id, col, state.edit_snapshot, now});
            list_push_undo(state, std::move(ue));
        }
        if (state.on_cell_edit != nullptr) {
            state.on_cell_edit(self, display, col, now.c_str(), state.edit_user);
            if (!list_binding_current(self, binding) || state.edit_active) return false;
        } else if (state.model.row_count == nullptr && model_id >= 0 &&
                   model_id < state.simple_rows) {
            const size_t ci = static_cast<size_t>(model_id) *
                                  static_cast<size_t>(state.columns) +
                              static_cast<size_t>(col);
            if (ci < state.cells.size()) {
                state.cells[ci] = now;
                alg_widget_invalidate(self);
            }
        }
    }
    // 焦点交回列表（键盘继续走 ↑↓/←→）。放在回调之后：回调里可能改了行数/列数。
    if (had_focus) alg_widget_set_focus(self);
    return list_binding_current(self, binding);
}

/// 取消时恢复快照，不触发回调。
void list_cancel_edit(alg_widget self, ListViewState& state) {
    if (state.edit_display >= 0) {
        // 文本框直接写回，组合框和日期框重新解析快照文本。
        switch (state.edit_kind) {
            case ALG_LIST_EDIT_COLOR: break; // list_hide_editor cancels the palette snapshot.
            case ALG_LIST_EDIT_CHOICE: list_choose_in_combo(state, state.edit_snapshot); break;
            case ALG_LIST_EDIT_DATE:   list_set_editor_date(state, state.edit_snapshot); break;
            case ALG_LIST_EDIT_TEXT:
            default:
                if (state.edit_widget != 0) {
                    alg_widget_set_text(state.edit_widget, state.edit_snapshot.c_str());
                }
                break;
        }
    }
    list_hide_editor(state, self);
    alg_widget_set_focus(self);
}

// 显式配置的列编辑器优先于按内容类型选取的默认值。
int32_t list_editor_kind_of(const ListViewState& state, int32_t id, int32_t col) {
    if (id >= 0 && state.model.cell_editor != nullptr) {
        const int32_t per_cell = state.model.cell_editor(state.model.user, id, col);
        if (per_cell != ALG_LIST_EDIT_NONE) return per_cell;   // 模型表态了：听它的
    }
    const int32_t explicit_kind =
        (col >= 0 && col < static_cast<int32_t>(state.col_editor.size()))
            ? state.col_editor[static_cast<size_t>(col)]
            : ALG_LIST_EDIT_NONE;
    if (explicit_kind == ALG_LIST_EDIT_NONE) {
        return list_col_kind(state, col) == ALG_LIST_CELL_CHECKBOX ? ALG_LIST_EDIT_CHECK
                                                                 : ALG_LIST_EDIT_TEXT;
    }
    return explicit_kind;
}

/// 把每列的两个附加数组补齐到列数（编辑器种类 / 候选项）。只在改列的地方调。
void list_sync_editor_meta(ListViewState& state) {
    const size_t n = static_cast<size_t>(state.columns > 0 ? state.columns : 0);
    if (state.col_editor.size() < n) state.col_editor.resize(n, ALG_LIST_EDIT_NONE);
    if (state.col_choices.size() < n) state.col_choices.resize(n);
}

/// 列只读？（ALG_LIST_COL_READONLY）
bool list_col_readonly(const ListViewState& state, int32_t col) {
    return (list_col_flags(state, col) & ALG_LIST_COL_READONLY) != 0;
}

/// 这一格许不许编辑：列不 readonly 且 模型（给了 cell_editable 的话）说可以。
bool list_cell_editable(const ListViewState& state, int32_t display, int32_t col) {
    if (col < 0 || col >= state.columns) return false;
    if (list_col_readonly(state, col)) return false;
    const int32_t id = list_id_at(state, display);
    if (id < 0) return false;
    if (state.model.cell_editable != nullptr &&
        state.model.cell_editable(state.model.user, id, col) == 0) {
        return false;
    }
    return true;
}

/// 候选项模型的回调（user = ListViewState*）。读的就是 col_choices[choice_col]。
void list_init_choice_model(ListViewState& state) {
    state.choice_model = alg_item_model{};
    state.choice_model.struct_size = sizeof(alg_item_model);
    state.choice_model.user = &state;
    state.choice_model.row_count = [](void* user) {
        int32_t count = 0;
        list_choice_text(*static_cast<ListViewState*>(user), -1, count);
        return count;
    };
    state.choice_model.cell_text = [](void* user, int32_t id, int32_t, char* buf, int32_t cap) {
        int32_t count = 0;
        const char* text = list_choice_text(*static_cast<ListViewState*>(user), id, count);
        if (!text) return int32_t{0};
        const auto n = static_cast<int32_t>(std::strlen(text));
        if (buf && cap > n) std::memcpy(buf, text, static_cast<size_t>(n) + 1);
        return n;
    };
}

int32_t list_begin_edit(alg_widget self, ListViewState& state, int32_t display, int32_t col) {
    const int32_t was_entering = state.edit_entering;
    state.edit_entering = 1;
    const int32_t rc = list_begin_edit_core(self, state, display, col);
    if (!algui_attached_instance_data(self)) return 0;
    state.edit_entering = was_entering;
    return rc;
}

/// 滚出去 / 行数变了：把编辑器藏起来（不提交 —— 值没落地就不该当用户确认过）
void list_sync_active_editor(alg_widget self, ListViewState& state) {
    if (state.edit_active == 0) return;
    state.edit_display = list_display_of_id(state, state.edit_id);
    alg_rect want{};
    if (state.edit_display < 0 || !list_editor_bounds(self, state, state.edit_display, state.edit_col, want)) {
        list_cancel_edit(self, state);
        return;
    }
    auto editor = list_editing_widget(state);
    const alg_rect old = alg_widget_get_bounds(editor);
    if (want.x == old.x && want.y == old.y && want.w == old.w && want.h == old.h) return;
    if (state.edit_kind == ALG_LIST_EDIT_CHOICE) algui_combo_box_close(editor);
    if (state.edit_kind == ALG_LIST_EDIT_DATE) algui_date_box_set_open(editor, 0);
    if (state.edit_kind == ALG_LIST_EDIT_COLOR) {
        // The palette is anchored to this cell. It must not stay at its old position.
        list_cancel_edit(self, state);
        return;
    }
    alg_widget_set_bounds(editor, &want);
}

bool list_step_tab_cell(alg_widget self, ListViewState& state, bool reverse, bool editable_only,
                        int32_t& out_display, int32_t& out_col, bool& out_in_range) {
    out_display = -1;
    out_col = -1;
    out_in_range = false;
    list_refresh_visible(self, state);
    const int32_t vis = list_visible_count(state);
    if (state.cell_mode == 0 || vis <= 0 || state.columns <= 0) return false;

    auto cell_ok = [&](int32_t d, int32_t c) -> bool {
        if (d < 0 || d >= vis || c < 0 || c >= state.columns) return false;
        if (list_kind_at(state, d) != 0) return false;
        if (editable_only && !list_cell_editable(state, d, c)) return false;
        return true;
    };

    // 若存在多格矩形选区，在主选区内部循环游走（Excel 语义：保持选区不塌缩）
    if (!state.cell_ranges.empty()) {
        const CellRange& rg = state.cell_ranges.back();
        if (rg.r1 > rg.r0 || rg.c1 > rg.c0) {
            const int32_t r0 = std::clamp(rg.r0, 0, vis - 1);
            const int32_t r1 = std::clamp(rg.r1, 0, vis - 1);
            const int32_t c0 = std::clamp(rg.c0, 0, state.columns - 1);
            const int32_t c1 = std::clamp(rg.c1, 0, state.columns - 1);
            const int32_t rows = r1 - r0 + 1;
            const int32_t cols = c1 - c0 + 1;
            const int32_t total = rows * cols;
            int32_t cur_r = (state.sel_display >= r0 && state.sel_display <= r1) ? state.sel_display : r0;
            int32_t cur_c = (state.sel_col >= c0 && state.sel_col <= c1) ? state.sel_col : c0;
            int32_t idx = (cur_r - r0) * cols + (cur_c - c0);
            const int32_t step = reverse ? -1 : 1;
            for (int32_t k = 1; k <= total; ++k) {
                const int32_t ni = (idx + k * step % total + total) % total;
                const int32_t nr = r0 + ni / cols;
                const int32_t nc = c0 + ni % cols;
                if (cell_ok(nr, nc)) {
                    out_display = nr;
                    out_col = nc;
                    out_in_range = true;
                    return true;
                }
            }
            return false;
        }
    }

    // 单格 / 无选区：在全表可见数据行内按行主序前进或后退，自动换行并跳过分组头
    int32_t cur_r = state.sel_display;
    int32_t cur_c = state.sel_col;
    if (cur_r < 0 || cur_r >= vis || cur_c < 0 || cur_c >= state.columns) {
        const int32_t r_start = reverse ? (vis - 1) : 0;
        const int32_t c_start = reverse ? (state.columns - 1) : 0;
        if (cell_ok(r_start, c_start)) {
            out_display = r_start;
            out_col = c_start;
            return true;
        }
        cur_r = r_start;
        cur_c = c_start;
    }
    const int32_t total = vis * state.columns;
    int32_t idx = cur_r * state.columns + cur_c;
    const int32_t step = reverse ? -1 : 1;
    for (int32_t ni = idx + step; ni >= 0 && ni < total; ni += step) {
        const int32_t nr = ni / state.columns;
        const int32_t nc = ni % state.columns;
        if (cell_ok(nr, nc)) {
            out_display = nr;
            out_col = nc;
            return true;
        }
    }
    return false;
}

bool list_active_copy_range(alg_widget self, ListViewState& state, CellRange& out_rg) {
    list_refresh_visible(self, state);
    const int32_t vis = list_visible_count(state);
    if (vis <= 0 || state.columns <= 0) return false;
    if (!state.cell_ranges.empty()) {
        out_rg = state.cell_ranges.back();
    } else if (state.sel_display >= 0 && state.sel_col >= 0) {
        out_rg = CellRange{state.sel_display, state.sel_col, state.sel_display, state.sel_col};
    } else {
        return false;
    }
    out_rg.r0 = std::clamp(out_rg.r0, 0, vis - 1);
    out_rg.r1 = std::clamp(out_rg.r1, 0, vis - 1);
    out_rg.c0 = std::clamp(out_rg.c0, 0, state.columns - 1);
    out_rg.c1 = std::clamp(out_rg.c1, 0, state.columns - 1);
    if (out_rg.r0 > out_rg.r1) std::swap(out_rg.r0, out_rg.r1);
    if (out_rg.c0 > out_rg.c1) std::swap(out_rg.c0, out_rg.c1);
    return true;
}

int32_t list_export_tsv_string(alg_widget self, ListViewState& state, std::string& out_tsv) {
    out_tsv.clear();
    CellRange rg{};
    if (!list_active_copy_range(self, state, rg)) return 0;
    int32_t exported_cells = 0;
    bool first_row = true;
    std::string text;
    for (int32_t d = rg.r0; d <= rg.r1; ++d) {
        if (list_kind_at(state, d) != 0) continue;
        const int32_t id = list_id_at(state, d);
        if (id < 0) continue;
        if (!first_row) out_tsv.push_back('\n');
        first_row = false;
        for (int32_t c = rg.c0; c <= rg.c1; ++c) {
            if (c > rg.c0) out_tsv.push_back('\t');
            list_cell_string(state, id, c, text);
            list_tsv_append_escaped(out_tsv, text);
            ++exported_cells;
        }
    }
    return exported_cells;
}

int32_t list_apply_cells_batch(alg_widget self, ListViewState& state, int32_t start_d,
                               int32_t start_c, int32_t n_rows, int32_t n_cols,
                               const std::vector<std::string>& storage,
                               const std::vector<const char*>& ptrs, bool is_cut_clear,
                               bool record_undo) {
    if (n_rows <= 0 || n_cols <= 0) return 0;
    int32_t writable = 0;
    for (const char* p : ptrs) {
        if (p != nullptr) ++writable;
    }
    if (writable == 0) return 0;

    // 按 model_id 记录修改，确保排序后仍能撤销到原行。
    UndoEntry undo_entry{};
    if (record_undo && state.undo_enabled != 0 && state.undo_replaying == 0) {
        undo_entry.cells.reserve(static_cast<size_t>(writable));
        std::string cur_val;
        for (int32_t dr = 0; dr < n_rows; ++dr) {
            const int32_t d = start_d + dr;
            const int32_t id = list_id_at(state, d);
            if (id < 0) continue;
            for (int32_t dc = 0; dc < n_cols; ++dc) {
                const size_t idx = static_cast<size_t>(dr) * static_cast<size_t>(n_cols) +
                                   static_cast<size_t>(dc);
                if (ptrs[idx] == nullptr) continue;
                const int32_t c = start_c + dc;
                list_cell_string(state, id, c, cur_val);
                if (cur_val != storage[idx]) {
                    undo_entry.cells.push_back(UndoCellDelta{id, c, cur_val, storage[idx]});
                }
            }
        }
    }

    const auto binding = state.binding;
    // 1. 优先走外部模型原子批量事务回调
    if (state.on_cells_paste != nullptr) {
        const int32_t handled = state.on_cells_paste(
            self, start_d, start_c, n_rows, n_cols, ptrs.data(),
            is_cut_clear ? 1 : 0, state.cells_paste_user);
        if (!list_binding_current(self, binding)) return handled ? writable : 0;
        if (handled != 0) {
            if (!undo_entry.cells.empty()) list_push_undo(state, std::move(undo_entry));
            if (!is_cut_clear) {
                algui_list_view_select_cell_range(self, start_d, start_c,
                                                  start_d + n_rows - 1, start_c + n_cols - 1, 0);
            }
            alg_widget_invalidate(self);
            return writable;
        }
    }

    // 2. 回退：内置简单模型直接更新 cells，并逐格派发 on_cell_edit（排序延迟到批次末尾）
    const bool simple_mode = (state.model.row_count == nullptr);
    struct EditNote { int32_t d; int32_t c; size_t idx; };
    std::vector<EditNote> notes;
    notes.reserve(static_cast<size_t>(writable));

    for (int32_t dr = 0; dr < n_rows; ++dr) {
        const int32_t d = start_d + dr;
        const int32_t id = list_id_at(state, d);
        if (id < 0) continue;
        for (int32_t dc = 0; dc < n_cols; ++dc) {
            const size_t idx = static_cast<size_t>(dr) * static_cast<size_t>(n_cols) +
                               static_cast<size_t>(dc);
            if (ptrs[idx] == nullptr) continue;
            const int32_t c = start_c + dc;
            if (simple_mode && id < state.simple_rows) {
                const size_t ci = static_cast<size_t>(id) * static_cast<size_t>(state.columns) +
                                  static_cast<size_t>(c);
                if (ci < state.cells.size()) state.cells[ci] = storage[idx];
            }
            notes.push_back(EditNote{d, c, idx});
        }
    }

    if (state.on_cell_edit != nullptr) {
        int32_t delivered = 0;
        for (const EditNote& n : notes) {
            if (!state.on_cell_edit) break;
            state.on_cell_edit(self, n.d, n.c, storage[n.idx].c_str(), state.edit_user);
            ++delivered;
            if (!list_binding_current(self, binding)) return delivered;
        }
    }
    if (!undo_entry.cells.empty()) list_push_undo(state, std::move(undo_entry));
    if (simple_mode && state.sort_col >= 0) {
        list_apply_sort(self, state);
    }
    if (!is_cut_clear) {
        algui_list_view_select_cell_range(self, start_d, start_c,
                                          start_d + n_rows - 1, start_c + n_cols - 1, 0);
    }
    alg_widget_invalidate(self);
    return writable;
}

// 撤销和重做根据模型标识重新定位，避免受排序和分组变化影响。
int32_t list_replay_undo(alg_widget self, ListViewState& state, bool is_redo) {
    auto& src_stack = is_redo ? state.redo_stack : state.undo_stack;
    auto& dst_stack = is_redo ? state.undo_stack : state.redo_stack;
    if (src_stack.empty()) return 0;
    if (state.edit_active != 0 && !list_commit_edit(self, state)) return 0;
    if (src_stack.empty()) return 0;

    list_refresh_visible(self, state);
    const int32_t vis = list_visible_count(state);
    if (vis <= 0 || state.columns <= 0) return 0;

    UndoEntry entry = std::move(src_stack.back());
    src_stack.pop_back();

    int32_t min_d = vis;
    int32_t max_d = -1;
    int32_t min_c = state.columns;
    int32_t max_c = -1;
    struct Resolved { int32_t d; int32_t c; const std::string* val; };
    std::vector<Resolved> items;
    items.reserve(entry.cells.size());
    for (const UndoCellDelta& delta : entry.cells) {
        const int32_t d = list_display_of_id(state, delta.model_id);
        if (d < 0 || d >= vis || delta.col < 0 || delta.col >= state.columns) continue;
        if (!list_cell_editable(state, d, delta.col)) continue;
        if (d < min_d) min_d = d;
        if (d > max_d) max_d = d;
        if (delta.col < min_c) min_c = delta.col;
        if (delta.col > max_c) max_c = delta.col;
        items.push_back(Resolved{d, delta.col, is_redo ? &delta.after : &delta.before});
    }
    if (items.empty()) return 0;

    const int32_t n_rows = max_d - min_d + 1;
    const int32_t n_cols = max_c - min_c + 1;
    const size_t total = static_cast<size_t>(n_rows) * static_cast<size_t>(n_cols);
    std::vector<std::string> storage(total);
    std::vector<const char*> ptrs(total, nullptr);
    for (const Resolved& r : items) {
        const size_t idx = static_cast<size_t>(r.d - min_d) * static_cast<size_t>(n_cols) +
                           static_cast<size_t>(r.c - min_c);
        storage[idx] = *r.val;
        ptrs[idx] = storage[idx].c_str();
    }

    const auto binding = state.binding;
    state.undo_replaying = 1;
    const int32_t applied = list_apply_cells_batch(
        self, state, min_d, min_c, n_rows, n_cols, storage, ptrs,
        /*is_cut_clear=*/false, /*record_undo=*/false);
    if (!list_binding_current(self, binding)) return applied;
    state.undo_replaying = 0;
    dst_stack.push_back(std::move(entry));
    return applied;
}

int32_t list_auto_fill_impl(alg_widget self, ListViewState& state,
                            const CellRange& src, const CellRange& dst) {
    list_refresh_visible(self, state);
    const int32_t vis = list_visible_count(state);
    if (vis <= 0 || state.columns <= 0) return 0;

    CellRange s{std::clamp(std::min(src.r0, src.r1), 0, vis - 1),
                std::clamp(std::min(src.c0, src.c1), 0, state.columns - 1),
                std::clamp(std::max(src.r0, src.r1), 0, vis - 1),
                std::clamp(std::max(src.c0, src.c1), 0, state.columns - 1)};
    CellRange d{std::clamp(std::min(dst.r0, dst.r1), 0, vis - 1),
                std::clamp(std::min(dst.c0, dst.c1), 0, state.columns - 1),
                std::clamp(std::max(dst.r0, dst.r1), 0, vis - 1),
                std::clamp(std::max(dst.c0, dst.c1), 0, state.columns - 1)};

    const bool vertical_ext = (d.r0 < s.r0 || d.r1 > s.r1);
    const bool horiz_ext = (d.c0 < s.c0 || d.c1 > s.c1);
    if (!vertical_ext && !horiz_ext) return 0;

    const int32_t n_rows = d.r1 - d.r0 + 1;
    const int32_t n_cols = d.c1 - d.c0 + 1;
    const size_t total = static_cast<size_t>(n_rows) * static_cast<size_t>(n_cols);
    std::vector<std::string> storage(total);
    std::vector<const char*> ptrs(total, nullptr);

    if (vertical_ext) {
        // 按每列提取源行序列，向下或向上填充新行
        for (int32_t c = s.c0; c <= s.c1; ++c) {
            std::vector<std::string> col_vals;
            for (int32_t r = s.r0; r <= s.r1; ++r) {
                if (list_kind_at(state, r) != 0) continue;
                const int32_t id = list_id_at(state, r);
                if (id < 0) continue;
                std::string txt;
                list_cell_string(state, id, c, txt);
                col_vals.push_back(std::move(txt));
            }
            if (col_vals.empty()) continue;
            int32_t down_step = 0;
            for (int32_t r = s.r1 + 1; r <= d.r1; ++r) {
                if (list_kind_at(state, r) != 0) continue;
                if (!list_cell_editable(state, r, c)) {
                    ++down_step;
                    continue;
                }
                const size_t idx = static_cast<size_t>(r - d.r0) * static_cast<size_t>(n_cols) +
                                   static_cast<size_t>(c - d.c0);
                storage[idx] = list_infer_fill_value(col_vals, down_step++);
                ptrs[idx] = storage[idx].c_str();
            }
            int32_t up_step = -1;
            for (int32_t r = s.r0 - 1; r >= d.r0; --r) {
                if (list_kind_at(state, r) != 0) continue;
                if (!list_cell_editable(state, r, c)) {
                    --up_step;
                    continue;
                }
                const size_t idx = static_cast<size_t>(r - d.r0) * static_cast<size_t>(n_cols) +
                                   static_cast<size_t>(c - d.c0);
                storage[idx] = list_infer_fill_value(col_vals, up_step--);
                ptrs[idx] = storage[idx].c_str();
            }
        }
    } else {
        // 按每行提取源列序列，向右或向左填充新列
        for (int32_t r = s.r0; r <= s.r1; ++r) {
            if (list_kind_at(state, r) != 0) continue;
            const int32_t id = list_id_at(state, r);
            if (id < 0) continue;
            std::vector<std::string> row_vals;
            for (int32_t c = s.c0; c <= s.c1; ++c) {
                std::string txt;
                list_cell_string(state, id, c, txt);
                row_vals.push_back(std::move(txt));
            }
            if (row_vals.empty()) continue;
            int32_t right_step = 0;
            for (int32_t c = s.c1 + 1; c <= d.c1; ++c) {
                if (!list_cell_editable(state, r, c)) {
                    ++right_step;
                    continue;
                }
                const size_t idx = static_cast<size_t>(r - d.r0) * static_cast<size_t>(n_cols) +
                                   static_cast<size_t>(c - d.c0);
                storage[idx] = list_infer_fill_value(row_vals, right_step++);
                ptrs[idx] = storage[idx].c_str();
            }
            int32_t left_step = -1;
            for (int32_t c = s.c0 - 1; c >= d.c0; --c) {
                if (!list_cell_editable(state, r, c)) {
                    --left_step;
                    continue;
                }
                const size_t idx = static_cast<size_t>(r - d.r0) * static_cast<size_t>(n_cols) +
                                   static_cast<size_t>(c - d.c0);
                storage[idx] = list_infer_fill_value(row_vals, left_step--);
                ptrs[idx] = storage[idx].c_str();
            }
        }
    }

    return list_apply_cells_batch(self, state, d.r0, d.c0, n_rows, n_cols,
                                  storage, ptrs, /*is_cut_clear=*/false, /*record_undo=*/true);
}

/// 计算当前主选区右下角 7x7 自动填充柄的窗口坐标矩形；不可见或未启用时返回 false
bool list_fill_handle_rect(alg_widget self, const ListViewState& state, alg_rect& out_rect) {
    if (state.cell_mode == 0 || state.fill_handle == 0 ||
        state.view_mode != ALG_LIST_VIEW_REPORT || state.edit_active != 0) {
        return false;
    }
    const int32_t count = list_visible_count(state);
    if (count <= 0 || state.columns <= 0) return false;
    CellRange rg{};
    if (!state.cell_ranges.empty()) {
        rg = state.cell_ranges.back();
    } else if (state.sel_display >= 0 && state.sel_col >= 0) {
        rg = CellRange{state.sel_display, state.sel_col, state.sel_display, state.sel_col};
    } else {
        return false;
    }
    const int32_t r1 = std::clamp(rg.r1, 0, count - 1);
    const int32_t c1 = std::clamp(rg.c1, 0, state.columns - 1);
    const alg_rect body = alg_widget_get_bounds(self);
    const alg_rect view{body.x, list_body_top(self, body), body.w, list_viewport_h(self, body)};
    const alg_rect content = list_content_rect(self, state, body);
    const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    std::vector<alg_rect> cols;
    list_column_geometry(state, content, pad, cols);
    if (c1 >= static_cast<int32_t>(cols.size())) return false;
    const int32_t fc = list_eff_frozen_cols(state);
    const float frozen_right = list_frozen_right_x(state, cols, content);
    const float shift = std::min(4.0f, pad * 0.4f);
    const float sx = list_col_screen_x(state, cols, c1);
    const float cw = cols[static_cast<size_t>(c1)].w;
    const float rx = (fc > 0 && c1 == fc - 1) ? (sx + cw) : (sx + cw - shift);
    const float bot_y = view.y + list_entry_top(self, state, r1) +
                        list_entry_height(self, state, r1) - state.vp.y;
    if (bot_y < view.y || bot_y > view.y + view.h + 2.0f) return false;
    if (c1 >= fc && fc > 0 && rx < frozen_right) return false;
    if (rx < view.x || rx > view.x + view.w + 2.0f) return false;
    out_rect = alg_rect{rx - 4.0f, bot_y - 4.0f, 7.0f, 7.0f};
    return true;
}

int32_t list_paste_tsv_impl(alg_widget self, ListViewState& state, const char* tsv_utf8) {
    if (tsv_utf8 == nullptr || tsv_utf8[0] == '\0') return 0;
    list_refresh_visible(self, state);
    const int32_t vis = list_visible_count(state);
    if (vis <= 0 || state.columns <= 0) return 0;

    int32_t start_d = -1;
    int32_t start_c = -1;
    CellRange target_rg{};
    bool has_multi_target = false;
    if (!state.cell_ranges.empty()) {
        target_rg = state.cell_ranges.back();
        start_d = target_rg.r0;
        start_c = target_rg.c0;
        has_multi_target = (target_rg.r1 > target_rg.r0 || target_rg.c1 > target_rg.c0);
    } else if (state.sel_display >= 0 && state.sel_col >= 0) {
        start_d = state.sel_display;
        start_c = state.sel_col;
    } else {
        return 0;
    }
    if (start_d < 0 || start_d >= vis || start_c < 0 || start_c >= state.columns) return 0;

    std::vector<std::vector<std::string>> parsed;
    int32_t src_cols = 0;
    list_parse_tsv(tsv_utf8, parsed, src_cols);
    const int32_t src_rows = static_cast<int32_t>(parsed.size());
    if (src_rows <= 0 || src_cols <= 0) return 0;

    // 单格来源 + 多格选区 => Excel 广播填充整个选区
    const bool broadcast = (src_rows == 1 && src_cols == 1 && has_multi_target);
    const int32_t want_rows = broadcast ? (target_rg.r1 - target_rg.r0 + 1) : src_rows;
    const int32_t want_cols = broadcast ? (target_rg.c1 - target_rg.c0 + 1) : src_cols;
    const int32_t n_rows = std::min(want_rows, vis - start_d);
    const int32_t n_cols = std::min(want_cols, state.columns - start_c);
    if (n_rows <= 0 || n_cols <= 0) return 0;

    const size_t total = static_cast<size_t>(n_rows) * static_cast<size_t>(n_cols);
    std::vector<std::string> storage(total);
    std::vector<const char*> ptrs(total, nullptr);
    for (int32_t dr = 0; dr < n_rows; ++dr) {
        const int32_t d = start_d + dr;
        if (list_kind_at(state, d) != 0) continue;
        for (int32_t dc = 0; dc < n_cols; ++dc) {
            const int32_t c = start_c + dc;
            if (!list_cell_editable(state, d, c)) continue;
            const size_t idx = static_cast<size_t>(dr) * static_cast<size_t>(n_cols) +
                               static_cast<size_t>(dc);
            if (broadcast) {
                storage[idx] = parsed[0][0];
            } else {
                const auto& row_vec = parsed[static_cast<size_t>(dr)];
                if (dc < static_cast<int32_t>(row_vec.size())) {
                    storage[idx] = row_vec[static_cast<size_t>(dc)];
                }
            }
            ptrs[idx] = storage[idx].c_str();
        }
    }
    return list_apply_cells_batch(self, state, start_d, start_c, n_rows, n_cols,
                                  storage, ptrs, false);
}

} // namespace algui::list_view
