// 列表视图绘制实现（平铺/报表/图标/瓷砖视图、多格选区、表头与冻结列）。
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "list_view_state.h"
#include "../shared/extras_draw.h"
#include "../shared/extras_util.h"
#include "../shared/surface_color.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace algui::list_view {
namespace {

// All paint passes use the same column geometry and style snapshot. The object
// lives for one event only. A later paint re-reads theme, bounds and scroll state.
struct ListPainter {
    alg_widget self;
    ListViewState* state;
    alg_canvas* canvas;
    alg_rect body;
    alg_color list_bg;

    std::vector<alg_rect> columns() const {
        std::vector<alg_rect> result;
        list_column_geometry(*state, content_rect, pad, result);
        return result;
    }

    const float row_h = list_row_height(self);
    const float header_h = list_header_height(self);
    const float pad = style_num(self, ALGUI_STYLE_LIST_CELL_PAD, 12.0f);
    const int32_t slot = alg_widget_get_state(self);
    const int32_t index = (slot >= 0 && slot < ALG_STATE_COUNT) ? slot : ALG_STATE_NORMAL;

    const alg_rect content_rect = list_content_rect(self, *state, body);
    const std::vector<alg_rect> cols = columns();
    const int32_t col_count = std::min(state->columns, static_cast<int32_t>(cols.size()));
    const int32_t eff_frozen = list_eff_frozen_cols(*state);
    const float frozen_right_x = list_frozen_right_x(*state, cols, content_rect);
    const algui::extras::SemanticColors colors = algui::extras::semantic_colors(self, list_bg);
    const bool dark_theme = algui::extras::is_dark_surface(colors.surface);

    const alg_color base_text = alg_widget_style_color(
        self, ALGUI_STYLE_LIST_TEXT_COLOR,
        alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, index == ALG_STATE_DISABLED ? colors.disabled : colors.text, index), index);
    const alg_color header_text = alg_widget_style_color(
        self, ALGUI_STYLE_LIST_HEADER_TEXT_COLOR, dark_theme ? colors.secondary : kListHeaderText, index);
    const alg_color header_bg = alg_widget_style_color(self, ALGUI_STYLE_LIST_HEADER_COLOR,
                                                      alg_color{0, 0, 0, 0}, index);
    const alg_color stripe = alg_widget_style_color(self, ALGUI_STYLE_LIST_STRIPE,
                                                   alg_color{0, 0, 0, 0}, index);
    const alg_color hover_c = alg_widget_style_color(self, ALGUI_STYLE_LIST_HOVER_COLOR,
                                                    kListHover, index);
    const alg_color select_c = alg_widget_style_color(self, ALGUI_STYLE_LIST_SELECT_COLOR,
                                                     colors.selected, index);
    const alg_color line = alg_widget_style_color(self, ALGUI_STYLE_LIST_LINE_COLOR,
                                                 alg_color{0, 0, 0, 0}, index);
    const alg_color col_line = alg_widget_style_color(self, ALGUI_STYLE_LIST_COL_LINE_COLOR,
                                                      alg_color{0, 0, 0, 0}, index);

    // 行区域：先从表头下面开始裁 —— 行滚上去的时候不许画到表头上
    const alg_rect view{body.x, list_body_top(self, body), body.w,
                        list_viewport_h(self, body)};

    void cell_box_x(int32_t c, float& bx0, float& bx1) const {
        const float sx = list_col_screen_x(*state, cols, c);
        const float cw = cols[static_cast<size_t>(c)].w;
        const float shift = std::min(4.0f, pad * 0.4f);
        bx0 = (eff_frozen > 0 && c == eff_frozen) ? sx : (sx - shift);
        bx1 = (eff_frozen > 0 && c == eff_frozen - 1) ? (sx + cw) : (sx + cw - shift);
        if (bx1 < bx0) bx1 = bx0;
    }

    template <typename Fn>
    void for_each_column_pane(float top, float height, bool clip_unfrozen, Fn&& fn) const {
        if (eff_frozen > 0 && eff_frozen < col_count) {
            const float scroll_w = std::max(0.0f, body.x + body.w - frozen_right_x);
            if (scroll_w > 0.0f && height > 0.0f) {
                const alg_rect scroll_clip{frozen_right_x, top, scroll_w, height};
                alg_canvas_push_clip_rect(canvas, &scroll_clip);
                fn(eff_frozen, col_count);
                alg_canvas_pop_clip(canvas);
            }
            const float frozen_w = std::max(0.0f, frozen_right_x - body.x);
            if (frozen_w > 0.0f && height > 0.0f) {
                const alg_rect frozen_clip{body.x, top, frozen_w, height};
                alg_canvas_push_clip_rect(canvas, &frozen_clip);
                fn(0, eff_frozen);
                alg_canvas_pop_clip(canvas);
            }
        } else if (clip_unfrozen) {
            if (body.w > 0.0f && height > 0.0f) {
                const alg_rect full_clip{body.x, top, body.w, height};
                alg_canvas_push_clip_rect(canvas, &full_clip);
                fn(0, col_count);
                alg_canvas_pop_clip(canvas);
            }
        } else {
            fn(0, col_count);
        }
    }

    void paint_group_header(const alg_rect& head_rect, int32_t d) {
        const int32_t g = list_group_at(*state, d);
        const alg_color gbg = alg_widget_style_color(self, ALGUI_STYLE_LIST_GROUP_BG,
                                                     kListGroupBg, ALG_STYLE_ANY_STATE);
        alg_canvas_fill_rect(canvas, &head_rect, gbg);
        if (state->lead_display == d || (state->group_full_toggle != 0 && state->hover == d)) {
            alg_canvas_fill_rect(canvas, &head_rect, hover_c);
        }
        const bool open = g >= 0 &&
                          g < static_cast<int32_t>(state->group_open.size()) &&
                          state->group_open[static_cast<size_t>(g)] != 0;
        const alg_rect glyph = list_group_glyph_cell(self, head_rect);
        const float cx = glyph.x + glyph.w * 0.5f;
        const float cy = head_rect.y + head_rect.h * 0.5f;
        draw_fluent_chevron(canvas, cx, cy, open ? 3 : 1, 3.8f, 1.3f, header_text);
        const std::string& gtitle =
            (g >= 0 && g < static_cast<int32_t>(state->group_titles.size()))
                ? state->group_titles[static_cast<size_t>(g)]
                : std::string();
        const float title_x = glyph.x + glyph.w + 6.0f;
        const alg_rect title_rect{title_x, head_rect.y,
                                  std::max(0.0f, head_rect.x + head_rect.w - title_x),
                                  std::max(0.0f, head_rect.h - 1.0f)};
        const alg_color group_text = alg_widget_style_color(
            self, ALGUI_STYLE_LIST_GROUP_TEXT_COLOR, header_text, index);
        alg_canvas_draw_text_weighted(canvas, self, gtitle.c_str(), &title_rect,
                                      group_text, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 600);
        const alg_rect sep{head_rect.x, head_rect.y + head_rect.h - 1.0f,
                           head_rect.w, 1.0f};
        const bool dark_group = algui::extras::is_dark_surface(gbg);
        const alg_color def_gline = dark_group
            ? alg_color{static_cast<uint8_t>(std::min(255, static_cast<int>(gbg.r) + 16)),
                        static_cast<uint8_t>(std::min(255, static_cast<int>(gbg.g) + 16)),
                        static_cast<uint8_t>(std::min(255, static_cast<int>(gbg.b) + 16)),
                        255}
            : kListGroupLine;
        const alg_color gline =
            (gbg.r == kListGroupBg.r && gbg.g == kListGroupBg.g &&
             gbg.b == kListGroupBg.b)
                ? kListGroupLine
                : alg_widget_style_color(self, ALGUI_STYLE_LIST_LINE_COLOR,
                                         def_gline, ALG_STYLE_ANY_STATE);
        alg_canvas_fill_rect(canvas, &sep, gline);
    }

    void paint_tiles() {
        std::string text;
        const bool is_icon = (state->view_mode == ALG_LIST_VIEW_ICON);
        const float icon_sz = std::max(
            12.0f, style_num(self, ALGUI_STYLE_LIST_ICON_SIZE, is_icon ? 24.0f : 16.0f));
        const ListGridLayout grid(self, *state, list_grid_avail_w(self, *state));
        for (int32_t d = grid.first(state->vp.y); d < grid.count; ++d) {
            const auto e = grid.at(d);
            const alg_rect r{body.x + e.rect.x, view.y + e.rect.y - state->vp.y,
                             e.rect.w, e.rect.h};
            if (r.y + r.h < view.y) continue;
            if (r.y > view.y + view.h) break;
            if (e.kind == 1) {
                paint_group_header(r, e.display);
                continue;
            }
            const int32_t id = list_id_at(*state, e.display);
            if (id < 0) continue;
            const bool is_sel = list_sel_test(*state, id);
            const bool is_hot = (e.display == state->hover);
            alg_color bg{0, 0, 0, 0};
            if (is_sel) bg = select_c;
            else if (is_hot) bg = hover_c;
            if (bg.a > 0) alg_canvas_fill_round_rect(canvas, &r, 4.0f, bg);
            if ((is_sel || is_hot) && r.w > 2.0f && r.h > 2.0f) {
                const alg_rect br{r.x + 0.5f, r.y + 0.5f, r.w - 1.0f, r.h - 1.0f};
                const alg_color bc{base_text.r, base_text.g, base_text.b,
                                   is_sel ? uint8_t{92} : uint8_t{38}};
                alg_canvas_stroke_round_rect(canvas, &br, 3.5f, bc, 1.0f);
            }
            const bool row_done = state->draw_row != nullptr &&
                                  state->draw_row(self, canvas, id, &r,
                                                  state->draw_row_user) != 0;
            if (row_done) continue;
            alg_image icon = list_row_icon(*state, id, 0);
            list_cell_string(*state, id, 0, text);
            const size_t ci = static_cast<size_t>(id) *
                              static_cast<size_t>(std::max(1, state->columns));
            const alg_color own = state->cell_color(ci);
            const alg_color fg = own.a > 0 ? own : base_text;
            if (is_icon) {
                const float side = std::min({icon_sz, r.w - 8.0f, std::max(12.0f, r.h - 22.0f)});
                float label_top = r.y + 4.0f;
                if (icon != 0 && side >= 8.0f) {
                    const alg_rect ir{std::floor(r.x + (r.w - side) * 0.5f),
                                      std::floor(r.y + 6.0f), side, side};
                    alg_canvas_draw_image_rect(canvas, icon, &ir, nullptr, 255);
                    label_top = ir.y + ir.h + 4.0f;
                }
                const alg_rect tr{r.x + 3.0f, label_top, std::max(0.0f, r.w - 6.0f),
                                  std::max(0.0f, r.y + r.h - label_top - 2.0f)};
                if (tr.w > 0.0f && tr.h > 0.0f && !text.empty()) {
                    alg_canvas_push_clip_rect(canvas, &tr);
                    alg_canvas_draw_text(canvas, self, text.c_str(), &tr, fg,
                                         ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
                    alg_canvas_pop_clip(canvas);
                }
            } else {
                // TILE：左图标 + 右单行标签
                float tx = r.x + 6.0f;
                const float side = std::min(icon_sz, std::max(12.0f, r.h - 8.0f));
                if (icon != 0 && side >= 8.0f) {
                    const alg_rect ir{std::floor(tx),
                                      std::floor(r.y + (r.h - side) * 0.5f), side, side};
                    alg_canvas_draw_image_rect(canvas, icon, &ir, nullptr, 255);
                    tx += side + 6.0f;
                }
                const alg_rect tr{tx, r.y, std::max(0.0f, r.x + r.w - 6.0f - tx), r.h};
                if (tr.w > 0.0f && !text.empty()) {
                    alg_canvas_push_clip_rect(canvas, &tr);
                    alg_canvas_draw_text(canvas, self, text.c_str(), &tr, fg,
                                         ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                    alg_canvas_pop_clip(canvas);
                }
            }
        }
    }

    void paint_rows() {
        std::string text;
        const int32_t count = list_visible_count(*state);
        const int32_t hit = list_display_at(self, *state, body, 0.0f, header_h);
        const int32_t first = hit < 0 ? count : hit;
        float y = view.y - state->vp.y + list_entry_top(self, *state, first);
        for (int32_t d = first; d < count; ++d) {
            const float entry_h = list_entry_height(self, *state, d);
            if (entry_h <= 0.0f) break;
            if (y > view.y + view.h) break;      // 到底了：平铺时这就是"只画可见行"的全部代价
            if (list_kind_at(*state, d) == 1) {
                const alg_rect head_rect{body.x, y, body.w, entry_h};
                paint_group_header(head_rect, d);
                y += entry_h;
                continue;
            }
            const int32_t id = list_id_at(*state, d);
            if (id < 0) {
                y += entry_h;
                continue;
            }
            const alg_rect row_rect{body.x, y, body.w, entry_h};
            // 三档底色：选中（圆角内缩胶囊，兼顾下拉框圆角裁边）> 悬停（圆角内缩胶囊）> 斑马纹
            const bool is_sel = list_sel_test(*state, id);
            const bool is_hot = (!is_sel && d == state->hover);
            const alg_color pill_c = (is_sel && select_c.a > 0) ? select_c
                                   : (is_hot && hover_c.a > 0)  ? hover_c
                                                                : alg_color{0, 0, 0, 0};
            if (pill_c.a > 0) {
                const alg_rect pill{body.x + 3.0f, y + 1.0f,
                                    std::max(0.0f, body.w - 6.0f),
                                    std::max(0.0f, entry_h - 2.0f)};
                alg_canvas_fill_round_rect(canvas, &pill, 4.0f, pill_c);
            } else if ((d % 2) == 1 && stripe.a > 0) {
                alg_canvas_fill_rect(canvas, &row_rect, stripe);
            }

            // 自绘行（命令式逃生口）：返回非 0 = 这一行我画完了，跳过默认格子绘制
            const bool row_done = state->draw_row != nullptr &&
                                  state->draw_row(self, canvas, id, &row_rect,
                                                  state->draw_row_user) != 0;
            if (state->view_mode == ALG_LIST_VIEW_LIST && !row_done) {
                const float icon_sz = std::min(
                    std::max(12.0f, style_num(self, ALGUI_STYLE_LIST_ICON_SIZE, 16.0f)),
                    std::max(12.0f, entry_h - 6.0f));
                float tx = body.x + pad + algui_list_view_row_indent(self, d);
                if (alg_image icon = list_row_icon(*state, id, 0)) {
                    const alg_rect ir{std::floor(tx),
                                      std::floor(y + (entry_h - icon_sz) * 0.5f),
                                      icon_sz, icon_sz};
                    alg_canvas_draw_image_rect(canvas, icon, &ir, nullptr, 255);
                    tx += icon_sz + 8.0f;
                }
                list_cell_string(*state, id, 0, text);
                const size_t ci = static_cast<size_t>(id) *
                                  static_cast<size_t>(std::max(1, state->columns));
                const alg_color own = state->cell_color(ci);
                const float right_x = body.x + list_grid_avail_w(self, *state) - pad;
                const alg_rect tr{tx, y, std::max(0.0f, right_x - tx), entry_h};
                if (tr.w > 0.0f && !text.empty()) {
                    alg_canvas_push_clip_rect(canvas, &tr);
                    alg_canvas_draw_text(canvas, self, text.c_str(), &tr,
                                         own.a > 0 ? own : base_text, ALG_ALIGN_LEFT,
                                         ALG_VALIGN_MIDDLE);
                    alg_canvas_pop_clip(canvas);
                }
                if (line.a > 0) {
                    const alg_rect sep{body.x, y + entry_h - 1.0f, body.w, 1.0f};
                    alg_canvas_fill_rect(canvas, &sep, line);
                }
                y += entry_h;
                continue;
            }
            // 单元格选中高亮与格内容：支持单格旧观感、多格矩形选区与冻结列双通道裁剪
            const bool multi_cell_sel =
                (state->cell_mode != 0 && list_has_multi_cell_selection(*state));
            const alg_color cell_sel = alg_widget_style_color(
                self, ALGUI_STYLE_LIST_CELL_SELECT_COLOR,
                dark_theme ? alg_color{48, 82, 138, 255} : kListCellSelect, index);
            const alg_color range_fill =
                dark_theme ? alg_color{36, 58, 96, 255} : alg_color{224, 238, 255, 255};
            const alg_color active_in_range_fill =
                dark_theme ? alg_color{50, 84, 142, 255} : alg_color{246, 250, 255, 255};

            auto paint_cell_range_pass = [&](int32_t c_begin, int32_t c_end) {
                if (state->cell_mode == 0) return;
                if (multi_cell_sel) {
                    for (int32_t c = c_begin; c < c_end; ++c) {
                        if (!list_cell_in_ranges(*state, d, c)) continue;
                        float bx0 = 0.0f, bx1 = 0.0f;
                        cell_box_x(c, bx0, bx1);
                        const alg_rect full_cell{bx0, y, bx1 - bx0, entry_h};
                        const bool is_active = (state->sel_display == d && state->sel_col == c);
                        alg_canvas_fill_rect(canvas, &full_cell,
                                             is_active ? active_in_range_fill : range_fill);
                    }
                } else if (state->sel_display == d && state->sel_col >= c_begin &&
                           state->sel_col < c_end && cell_sel.a > 0) {
                    const float sx = list_col_screen_x(*state, cols, state->sel_col);
                    const alg_rect cell{sx, y,
                                        cols[static_cast<size_t>(state->sel_col)].w - pad,
                                        row_h};
                    alg_canvas_fill_round_rect(canvas, &cell, 4.0f, cell_sel);
                }
            };

            auto paint_cells_pass = [&](int32_t c_begin, int32_t c_end) {
                if (row_done) return;
                for (int32_t c = c_begin; c < c_end; ++c) {
                    const float sx = list_col_screen_x(*state, cols, c);
                    const alg_rect cell{sx, y, cols[static_cast<size_t>(c)].w - pad, row_h};
                    // 自绘单元格：返回非 0 = 这一格我画完了（替代默认的文本/图标/复选框）
                    if (state->draw_cell != nullptr &&
                        state->draw_cell(self, canvas, id, c, &cell,
                                         state->draw_cell_user) != 0) {
                        continue;
                    }
                    const size_t ci = static_cast<size_t>(id) *
                                          static_cast<size_t>(state->columns) +
                                      static_cast<size_t>(c);
                    const alg_color own = state->cell_color(ci);
                    const alg_halign h = static_cast<alg_halign>(
                        c < static_cast<int32_t>(state->aligns.size())
                            ? state->aligns[static_cast<size_t>(c)]
                            : static_cast<int32_t>(ALG_ALIGN_LEFT));
                    float text_x = cell.x;
                    if (c == 0) text_x += algui_list_view_row_indent(self, d);
                    const int32_t kind = list_col_kind(*state, c);
                    if (kind == ALG_LIST_CELL_ICON) {
                        if (alg_image icon = list_row_icon(*state, id, c)) {
                            const float side = row_h - 10.0f;
                            const alg_rect ir{cell.x, y + 5.0f, side, side};
                            alg_canvas_draw_image_rect(canvas, icon, &ir, nullptr, 255);
                            text_x += side + 6.0f;
                        }
                    } else if (kind == ALG_LIST_CELL_CHECKBOX) {
                        alg_rect box{};
                        list_check_box_rect(cell, row_h, box);
                        const bool on = state->model.is_checked != nullptr
                            ? (state->model.is_checked(state->model.user, id) != 0)
                            : (id >= 0 && static_cast<size_t>(id) < state->simple_checked.size() &&
                               state->simple_checked[static_cast<size_t>(id)] != 0);
                        if (on) {
                            alg_canvas_fill_round_rect(canvas, &box, 3.0f, kListCheckOn);
                            draw_fluent_tick(canvas, box, alg_color{255, 255, 255, 255}, 0.14f);
                        } else {
                            alg_canvas_stroke_round_rect(canvas, &box, 3.0f, kListCheckOff, 1.5f);
                        }
                        text_x += box.w + 8.0f;
                    }
                    list_cell_string(*state, id, c, text);
                    if (list_editor_kind_of(*state, id, c) == ALG_LIST_EDIT_COLOR) {
                        alg_color swatch{};
                        const float size = std::min({18.0f, cell.h - 6, cell.x + cell.w - text_x - 2});
                        if (size > 2 && algui_color_parse(text.c_str(), &swatch)) {
                            const alg_rect sample{text_x + 1, cell.y + (cell.h - size) * .5f, size, size};
                            alg_canvas_fill_rect(canvas, &sample, swatch);
                            alg_canvas_stroke_rect(canvas, &sample, kListCheckOff, 1);
                            text_x += size + 6;
                        }
                    }
                    const alg_rect text_cell =
                        text_x > cell.x ? alg_rect{text_x, cell.y, cell.x + cell.w - text_x, cell.h}
                                        : cell;
                    if (text_x <= cell.x || text_cell.w > 0.0f) {
                        alg_canvas_push_clip_rect(canvas, &text_cell);
                        alg_canvas_draw_text(canvas, self, text.c_str(), &text_cell,
                                             own.a > 0 ? own : base_text, h, ALG_VALIGN_MIDDLE);
                        alg_canvas_pop_clip(canvas);
                    }
                }
            };

            for_each_column_pane(y, entry_h, /*clip_unfrozen=*/false,
                                 [&](int32_t c_begin, int32_t c_end) {
                paint_cell_range_pass(c_begin, c_end);
                paint_cells_pass(c_begin, c_end);
                if (col_line.a > 0) {
                    for (int32_t c = c_begin; c + 1 < c_end; ++c) {
                        float bx0 = 0.0f, bx1 = 0.0f;
                        cell_box_x(c, bx0, bx1);
                        const alg_rect vsep{std::floor(bx1) - 1.0f, y, 1.0f, entry_h};
                        alg_canvas_fill_rect(canvas, &vsep, col_line);
                    }
                }
            });
            if (line.a > 0) {
                const alg_rect sep{body.x, y + entry_h - 1.0f, body.w, 1.0f};
                alg_canvas_fill_rect(canvas, &sep, line);
            }
            y += entry_h;      // 推进到下一条可见条目（漏了这句 = 每帧遍历全表）
        }
    }

    void paint_selection() {
        const int32_t count = list_visible_count(*state);
        // 多格矩形选区外框 + 活动焦点格强调框 + 自动填充柄与拖拽预览框
        const bool show_range_overlay =
            state->cell_mode != 0 && state->view_mode == ALG_LIST_VIEW_REPORT &&
            col_count > 0 && count > 0 &&
            (list_has_multi_cell_selection(*state) ||
             (state->fill_handle != 0 &&
              (!state->cell_ranges.empty() || (state->sel_display >= 0 && state->sel_col >= 0))));
        if (show_range_overlay) {
            const alg_color accent =
                dark_theme ? alg_color{96, 165, 250, 255} : alg_color{37, 99, 235, 255};
            const alg_color focus_ring =
                dark_theme ? alg_color{147, 197, 253, 255} : alg_color{29, 78, 216, 255};
            const alg_color preview_c =
                dark_theme ? alg_color{52, 211, 153, 255} : alg_color{16, 163, 127, 255};
            for_each_column_pane(view.y, view.h, /*clip_unfrozen=*/true,
                                 [&](int32_t p_begin, int32_t p_end) {
                for (size_t ri = 0; ri < state->cell_ranges.size(); ++ri) {
                    const CellRange& rg = state->cell_ranges[ri];
                    const int32_t r0 = std::clamp(rg.r0, 0, count - 1);
                    const int32_t r1 = std::clamp(rg.r1, 0, count - 1);
                    const int32_t c0 = std::max(std::clamp(rg.c0, 0, col_count - 1), p_begin);
                    const int32_t c1 = std::min(std::clamp(rg.c1, 0, col_count - 1), p_end - 1);
                    if (c0 > c1 || r0 > r1) continue;
                    const float top_y = view.y + list_entry_top(self, *state, r0) - state->vp.y;
                    const float bot_y = view.y + list_entry_top(self, *state, r1) +
                                        list_entry_height(self, *state, r1) - state->vp.y;
                    if (bot_y < view.y || top_y > view.y + view.h) continue;
                    float lx = 0.0f, tmp_r = 0.0f, tmp_l = 0.0f, rx = 0.0f;
                    cell_box_x(c0, lx, tmp_r);
                    cell_box_x(c1, tmp_l, rx);
                    const float bw = 1.5f;
                    const alg_rect top_e{lx, top_y, rx - lx, bw};
                    const alg_rect bot_e{lx, bot_y - bw, rx - lx, bw};
                    alg_canvas_fill_rect(canvas, &top_e, accent);
                    alg_canvas_fill_rect(canvas, &bot_e, accent);
                    if (rg.c0 >= p_begin) {
                        const alg_rect left_e{lx, top_y, bw, bot_y - top_y};
                        alg_canvas_fill_rect(canvas, &left_e, accent);
                    }
                    if (rg.c1 < p_end) {
                        const alg_rect right_e{rx - bw, top_y, bw, bot_y - top_y};
                        alg_canvas_fill_rect(canvas, &right_e, accent);
                    }
                }
                // 填充柄拖拽预览外框
                if (state->fill_dragging != 0) {
                    const int32_t r0 = std::clamp(state->fill_dst.r0, 0, count - 1);
                    const int32_t r1 = std::clamp(state->fill_dst.r1, 0, count - 1);
                    const int32_t c0 = std::max(std::clamp(state->fill_dst.c0, 0, col_count - 1), p_begin);
                    const int32_t c1 = std::min(std::clamp(state->fill_dst.c1, 0, col_count - 1), p_end - 1);
                    if (c0 <= c1 && r0 <= r1) {
                        const float top_y = view.y + list_entry_top(self, *state, r0) - state->vp.y;
                        const float bot_y = view.y + list_entry_top(self, *state, r1) +
                                            list_entry_height(self, *state, r1) - state->vp.y;
                        float lx = 0.0f, tr = 0.0f, tl = 0.0f, rx = 0.0f;
                        cell_box_x(c0, lx, tr);
                        cell_box_x(c1, tl, rx);
                        const alg_rect pr{lx + 0.5f, top_y + 0.5f,
                                          std::max(0.0f, rx - lx - 1.0f),
                                          std::max(0.0f, bot_y - top_y - 1.0f)};
                        if (pr.w > 2.0f && pr.h > 2.0f) {
                            alg_canvas_stroke_rect(canvas, &pr, preview_c, 2.0f);
                        }
                    }
                }
                // 主焦点格内描边（多格选区内一眼区分当前录入位置）
                if (list_has_multi_cell_selection(*state) &&
                    state->sel_display >= 0 && state->sel_display < count &&
                    state->sel_col >= p_begin && state->sel_col < p_end) {
                    float fx0 = 0.0f, fx1 = 0.0f;
                    cell_box_x(state->sel_col, fx0, fx1);
                    const float fy = view.y + list_entry_top(self, *state, state->sel_display) -
                                     state->vp.y;
                    const float fh = list_entry_height(self, *state, state->sel_display);
                    const alg_rect fr{fx0 + 1.0f, fy + 1.0f,
                                      std::max(0.0f, (fx1 - fx0) - 2.0f),
                                      std::max(0.0f, fh - 2.0f)};
                    if (fr.w > 2.0f && fr.h > 2.0f) {
                        alg_canvas_stroke_rect(canvas, &fr, focus_ring, 1.5f);
                    }
                }
            });
            // 在选区右下角绘制 7px 的填充柄和 1px 白色边框。
            alg_rect fh_rc{};
            if (list_fill_handle_rect(self, *state, fh_rc)) {
                const alg_rect halo{fh_rc.x - 1.0f, fh_rc.y - 1.0f,
                                    fh_rc.w + 2.0f, fh_rc.h + 2.0f};
                alg_canvas_fill_rect(canvas, &halo,
                                     dark_theme ? alg_color{30, 32, 38, 255}
                                                : alg_color{255, 255, 255, 255});
                alg_canvas_fill_rect(canvas, &fh_rc, accent);
            }
        }
    }

    void paint_header() {
        // 表头最后画：它永远盖在行上面（列标题 + 排序指示箭头 + 冻结列双通道）
        if (header_h > 0.0f) {
            const alg_rect head{body.x, body.y, body.w, header_h};
            if (header_bg.a > 0) alg_canvas_fill_rect(canvas, &head, header_bg);
            for_each_column_pane(body.y, header_h, /*clip_unfrozen=*/false,
                                 [&](int32_t c_begin, int32_t c_end) {
                const float arrow_s = style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_SIZE, 5.0f);
                const float arrow_gap = style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_GAP, 12.0f);
                const float as = arrow_s > 1.0f ? arrow_s : 1.0f;
                const float ag = arrow_gap > 1.0f ? arrow_gap : 1.0f;
                const float air = style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_AIR, 8.0f);
                const float arrow_reserve = ag + as + air;
                const float aspect = style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_ASPECT, 0.8f);
                const float seam = style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_SEAM, 2.0f);
                for (int32_t c = c_begin; c < c_end; ++c) {
                    const float col_left = list_col_screen_x(*state, cols, c);
                    const float col_w = cols[static_cast<size_t>(c)].w;
                    const std::string& title =
                        c < static_cast<int32_t>(state->header.size())
                            ? state->header[static_cast<size_t>(c)]
                            : std::string();
                    const alg_size title_sz = alg_canvas_measure_text(canvas, self, title.c_str(), 0.0f);
                    const float title_room = col_w - pad * 2.0f;
                    const bool show_arrow = (c == state->sort_col) &&
                                            (title_sz.w + arrow_reserve) <= title_room;
                    const float indicator_w = show_arrow ? arrow_reserve : 0.0f;
                    alg_rect cell{col_left, body.y, col_w - pad - indicator_w, header_h};
                    if (cell.w < 0.0f) cell.w = 0.0f;
                    const alg_halign h = static_cast<alg_halign>(
                        c < static_cast<int32_t>(state->aligns.size())
                            ? state->aligns[static_cast<size_t>(c)]
                            : static_cast<int32_t>(ALG_ALIGN_LEFT));
                    alg_canvas_push_clip_rect(canvas, &cell);
                    alg_canvas_draw_text(canvas, self, title.c_str(), &cell, header_text, h,
                                         ALG_VALIGN_MIDDLE);
                    alg_canvas_pop_clip(canvas);
                    if (c + 1 < state->columns && line.a > 0 && header_h > 10.0f) {
                        const float vx = std::floor(col_left + col_w) - 1.0f;
                        const alg_rect vsep{vx, body.y + 5.0f, 1.0f, header_h - 10.0f};
                        alg_canvas_fill_rect(canvas, &vsep,
                                             alg_color{line.r, line.g, line.b,
                                                       static_cast<uint8_t>((static_cast<int>(line.a) * 75) / 100)});
                    }
                    if (show_arrow) {
                        const int32_t arrow_mode = static_cast<int32_t>(
                            style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_MODE, 1.0f));
                        const alg_color arrow_c = alg_widget_style_color(
                            self, ALGUI_STYLE_LIST_SORT_ARROW_COLOR, header_text, index);
                        const float dim = style_num(self, ALGUI_STYLE_LIST_SORT_ARROW_DIM, 0.28f);
                        const bool room = col_w >= as * 2.0f + 2.0f;
                        float cx = col_left + col_w - pad - ag;
                        const float cx_min = col_left + as + 1.0f;
                        if (cx < cx_min) cx = cx_min;
                        const float cy = body.y + header_h * 0.5f;
                        if (room) {
                            const alg_rect arrow_clip{col_left, body.y, col_w, header_h};
                            alg_canvas_push_clip_rect(canvas, &arrow_clip);
                        }
                        if (arrow_mode == 2) {
                            draw_fluent_chevron(canvas, cx, cy, state->sort_asc != 0 ? 2 : 3,
                                                std::clamp(as * 0.82f, 3.0f, 4.5f), 1.3f, arrow_c);
                        } else if (arrow_mode == 0) {
                            alg_point tri[3];
                            if (state->sort_asc != 0) {
                                tri[0] = alg_point{cx - as, cy + as * 0.7f};
                                tri[1] = alg_point{cx + as, cy + as * 0.7f};
                                tri[2] = alg_point{cx, cy - as * 0.9f};
                            } else {
                                tri[0] = alg_point{cx - as, cy - as * 0.7f};
                                tri[1] = alg_point{cx + as, cy - as * 0.7f};
                                tri[2] = alg_point{cx, cy + as * 0.9f};
                            }
                            alg_canvas_fill_polygon(canvas, tri, 3, arrow_c);
                        } else {
                            const float th = as * aspect;
                            const float gap_v = seam;
                            const float up_cy = cy - (th + gap_v) * 0.5f;
                            const float dn_cy = cy + (th + gap_v) * 0.5f;
                            const bool asc = state->sort_asc != 0;
                            const alg_color dim_c = blend_color(header_bg, arrow_c, dim);
                            const alg_point up[3] = {{cx - as, up_cy + th * 0.5f},
                                                     {cx + as, up_cy + th * 0.5f},
                                                     {cx, up_cy - th * 0.5f}};
                            const alg_point dn[3] = {{cx - as, dn_cy - th * 0.5f},
                                                     {cx + as, dn_cy - th * 0.5f},
                                                     {cx, dn_cy + th * 0.5f}};
                            alg_canvas_fill_polygon(canvas, up, 3, asc ? arrow_c : dim_c);
                            alg_canvas_fill_polygon(canvas, dn, 3, asc ? dim_c : arrow_c);
                        }
                        if (room) alg_canvas_pop_clip(canvas);
                    }
                }
            });
            if (line.a > 0) {
                const alg_rect sep{body.x, body.y + header_h - 1.0f, body.w, 1.0f};
                alg_canvas_fill_rect(canvas, &sep, line);
            }
        }
    }

    void paint_decorations() {
        // 冻结列分界线与横向滚动阴影（贯穿表头与行区，明确区分冻结与滚动区域）
        if (eff_frozen > 0 && eff_frozen < col_count &&
            frozen_right_x > body.x && frozen_right_x < body.x + body.w) {
            const float seam_x = std::floor(frozen_right_x) - 1.0f;
            const float seam_h = header_h + std::max(0.0f, view.h);
            const alg_color seam_c =
                dark_theme ? alg_color{82, 92, 112, 255} : alg_color{182, 196, 218, 255};
            const alg_rect seam_r{seam_x, body.y, 1.5f, seam_h};
            alg_canvas_fill_rect(canvas, &seam_r, seam_c);
            if (state->vp.x > 0.5f) {
                const uint8_t alphas[5] = {30, 20, 12, 6, 2};
                for (int s = 0; s < 5; ++s) {
                    const float sx = seam_x + 1.5f + static_cast<float>(s);
                    if (sx >= body.x + body.w) break;
                    const alg_rect sh{sx, body.y, 1.0f, seam_h};
                    alg_canvas_fill_rect(canvas, &sh,
                                         alg_color{15, 23, 42, alphas[s]});
                }
            }
        }

        if (state->vp.visible(true) || state->vp.visible(false)) {
            const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_SCROLLBAR_COLOR,
                                                          kListScrollBar, ALG_STYLE_ANY_STATE);
            const float view_h = list_viewport_h(self, body);
            if (state->vp.needs_v() && view_h > 0.0f) {
                state->vp.paint_bar(canvas, true, list_vbar_rect(self, *state, body), color);
            }
            if (state->vp.needs_h()) {
                state->vp.paint_bar(canvas, false, list_hbar_rect(self, *state, body), color);
            }
        }
        // 可拖边界的提示线（画在最后，所以盖在表头上）。
        // 拖动和悬停共用控件局部坐标 edge_x。
        if (state->edge_col >= 0) {
            // list-resize-hint-mode：0 = 不画、1 = 悬停就画（默认）、2 = 只在拖拽中画。
            // 只影响"画不画"；指针形状与命中区不受影响（光标才是主要提示）。
            const int32_t hint_mode =
                static_cast<int32_t>(style_num(self, ALGUI_STYLE_LIST_RESIZE_HINT_MODE, 1.0f));
            const bool hint_on = hint_mode == 1 || (hint_mode == 2 && state->resize_col >= 0);
            if (!hint_on) return;
            const float hint_w = style_num(self, ALGUI_STYLE_LIST_RESIZE_HINT_WIDTH, 2.0f);
            const float hw = hint_w > 0.5f ? hint_w : 0.5f;
            const alg_color hint_c = alg_widget_style_color(self, ALGUI_STYLE_LIST_RESIZE_HINT_COLOR,
                                                            kListEdgeHint, index);
            // 提示线以边界为中心。
            const alg_rect hl{body.x + state->edge_x - hw * 0.5f, body.y, hw,
                              list_header_height(self)};
            alg_canvas_fill_rect(canvas, &hl, hint_c);
        }
    }

    void paint() {
        if (view.h > 0.0f) {
            alg_canvas_push_clip_rect(canvas, &view);
            if (list_is_grid_mode(*state)) {
                paint_tiles();
            } else {
                paint_rows();
                paint_selection();
            }
            alg_canvas_pop_clip(canvas);
        }
        paint_header();
        paint_decorations();
    }
};

} // namespace

int32_t list_paint(alg_widget self, ListViewState* state, const alg_widget_event_info* info) {
    alg_canvas* canvas = info->canvas;
    if (canvas == nullptr) return 0;
    const alg_rect body = alg_widget_get_bounds(self);
    const alg_color list_bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND,
                                                     alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
    if (list_bg.a > 0) {
        const float bg_r = style_num(self, ALG_STYLE_BORDER_RADIUS, 0.0f);
        if (bg_r > 0.0f) {
            alg_canvas_fill_round_rect(canvas, &body, bg_r, list_bg);
        } else {
            alg_canvas_fill_rect(canvas, &body, list_bg);
        }
    }
    state->vp.set_view(body.w, list_viewport_h(self, body));   // 先按全宽判断"要不要竖条"
    list_clamp(self, *state, body);
    list_sync_viewport(self, *state, body);   // 内容/可视尺寸与滚动条参数一次同步
    // 单元格不可见或被删除时关闭编辑器，不提交修改。
    list_sync_active_editor(self, *state);
    ListPainter{self, state, canvas, body, list_bg}.paint();
    return 1;
}

} // namespace algui::list_view
