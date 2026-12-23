#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "../extras_components.h"
#include "../shared/control_proc.h"
#include "../shared/extras_draw.h"
#include "../shared/extras_util.h"
#include "../shared/popup_layer.h"
#include "../shared/scroll_layer.h"
#include "../shared/utf8.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr float kUnbounded = 1e9f;

struct BoxEdges {
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
    float left = 0.0f;
};

struct LayoutSpec {
    float gap = 8.0f;
    float row_gap = 8.0f;
    float col_gap = 8.0f;
    bool  fill_parent = false;
    float fill_margin = 0.0f;
};

std::string_view trim_sv(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool eq_ci(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

// Only opt in when requested. Omitted dimensions keep the original bounds-based sizing.
bool content_size(alg_widget widget, const char* property) {
    const char* value = alg_widget_style_string(widget, property, nullptr, ALG_STYLE_ANY_STATE);
    return value && (eq_ci(trim_sv(value), "auto") || eq_ci(trim_sv(value), "fit-content"));
}

/// 解析 px 数字或 "%" 字符串长度；未设或为 "auto"/"none" 时 has_value = false。
float parse_length(alg_widget widget, const char* prop, float ref_size, bool& has_value) {
    has_value = false;
    if (widget == 0 || prop == 0) return 0.0f;
    if (alg_widget_style_has(widget, prop, ALG_STYLE_ANY_STATE) == 0) return 0.0f;

    const char* raw = alg_widget_style_string(widget, prop, nullptr, ALG_STYLE_ANY_STATE);
    if (raw != nullptr && raw[0] != '\0') {
        const std::string_view sv = trim_sv(raw);
        if (sv.empty() || eq_ci(sv, "auto") || eq_ci(sv, "none")) return 0.0f;
        std::string copy(sv);
        char* end = nullptr;
        const double v = std::strtod(copy.c_str(), &end);
        if (end != copy.c_str()) {
            const std::string_view unit = trim_sv(
                std::string_view(end, copy.size() - static_cast<size_t>(end - copy.c_str())));
            if (unit == "%") {
                has_value = true;
                return static_cast<float>(v * 0.01 * static_cast<double>(ref_size));
            }
            if (unit.empty() || eq_ci(unit, "px")) {
                has_value = true;
                return static_cast<float>(v);
            }
        }
        return 0.0f;
    }

    has_value = true;
    return alg_widget_style_number(widget, prop, 0.0f, ALG_STYLE_ANY_STATE);
}

float parse_edge_value(alg_widget widget, const char* side_prop, const char* base_prop,
                       const char* fallback_prop, float ref_size, float def_val) {
    bool has = false;
    float v = parse_length(widget, side_prop, ref_size, has);
    if (has) return v;
    v = parse_length(widget, base_prop, ref_size, has);
    if (has) return v;
    if (fallback_prop != nullptr) {
        v = parse_length(widget, fallback_prop, ref_size, has);
        if (has) return v;
    }
    return def_val;
}

BoxEdges read_padding(alg_widget widget, float ref_w, float ref_h, float default_pad) {
    BoxEdges e;
    e.top    = parse_edge_value(widget, ALGUI_STYLE_PADDING_TOP,    ALGUI_STYLE_PADDING, ALGUI_STYLE_GRID_PADDING, ref_h, default_pad);
    e.right  = parse_edge_value(widget, ALGUI_STYLE_PADDING_RIGHT,  ALGUI_STYLE_PADDING, ALGUI_STYLE_GRID_PADDING, ref_w, default_pad);
    e.bottom = parse_edge_value(widget, ALGUI_STYLE_PADDING_BOTTOM, ALGUI_STYLE_PADDING, ALGUI_STYLE_GRID_PADDING, ref_h, default_pad);
    e.left   = parse_edge_value(widget, ALGUI_STYLE_PADDING_LEFT,   ALGUI_STYLE_PADDING, ALGUI_STYLE_GRID_PADDING, ref_w, default_pad);
    return e;
}

BoxEdges read_margin(alg_widget widget, float ref_w, float ref_h) {
    BoxEdges e;
    e.top    = parse_edge_value(widget, ALGUI_STYLE_MARGIN_TOP,    ALGUI_STYLE_MARGIN, nullptr, ref_h, 0.0f);
    e.right  = parse_edge_value(widget, ALGUI_STYLE_MARGIN_RIGHT,  ALGUI_STYLE_MARGIN, nullptr, ref_w, 0.0f);
    e.bottom = parse_edge_value(widget, ALGUI_STYLE_MARGIN_BOTTOM, ALGUI_STYLE_MARGIN, nullptr, ref_h, 0.0f);
    e.left   = parse_edge_value(widget, ALGUI_STYLE_MARGIN_LEFT,   ALGUI_STYLE_MARGIN, nullptr, ref_w, 0.0f);
    return e;
}

bool is_display_none(alg_widget widget) {
    if (alg_widget_style_has(widget, ALGUI_STYLE_DISPLAY, ALG_STYLE_ANY_STATE) == 0) return false;
    const char* raw = alg_widget_style_string(widget, ALGUI_STYLE_DISPLAY, nullptr, ALG_STYLE_ANY_STATE);
    return raw != nullptr && eq_ci(trim_sv(raw), "none");
}

bool child_participates(alg_widget child) {
    return child != 0 && alg_widget_is_visible(child) != 0 && !is_display_none(child);
}

int32_t read_direction(alg_widget widget, int32_t default_dir) {
    if (alg_widget_style_has(widget, ALGUI_STYLE_FLEX_DIRECTION, ALG_STYLE_ANY_STATE) == 0) {
        return default_dir;
    }
    const char* raw = alg_widget_style_string(widget, ALGUI_STYLE_FLEX_DIRECTION, nullptr, ALG_STYLE_ANY_STATE);
    if (raw != nullptr && raw[0] != '\0') {
        const std::string_view sv = trim_sv(raw);
        if (eq_ci(sv, "row")) return ALGUI_FLEX_ROW;
        if (eq_ci(sv, "column")) return ALGUI_FLEX_COLUMN;
        if (eq_ci(sv, "row-reverse")) return ALGUI_FLEX_ROW_REVERSE;
        if (eq_ci(sv, "column-reverse")) return ALGUI_FLEX_COLUMN_REVERSE;
        return default_dir;
    }
    const int32_t v = static_cast<int32_t>(std::lround(
        alg_widget_style_number(widget, ALGUI_STYLE_FLEX_DIRECTION, static_cast<float>(default_dir),
                                ALG_STYLE_ANY_STATE)));
    return (v >= ALGUI_FLEX_ROW && v <= ALGUI_FLEX_COLUMN_REVERSE) ? v : default_dir;
}

int32_t read_justify(alg_widget widget) {
    if (alg_widget_style_has(widget, ALGUI_STYLE_JUSTIFY_CONTENT, ALG_STYLE_ANY_STATE) == 0) {
        return ALGUI_JUSTIFY_START;
    }
    const char* raw = alg_widget_style_string(widget, ALGUI_STYLE_JUSTIFY_CONTENT, nullptr, ALG_STYLE_ANY_STATE);
    if (raw != nullptr && raw[0] != '\0') {
        const std::string_view sv = trim_sv(raw);
        if (eq_ci(sv, "start") || eq_ci(sv, "flex-start")) return ALGUI_JUSTIFY_START;
        if (eq_ci(sv, "center")) return ALGUI_JUSTIFY_CENTER;
        if (eq_ci(sv, "end") || eq_ci(sv, "flex-end")) return ALGUI_JUSTIFY_END;
        if (eq_ci(sv, "space-between")) return ALGUI_JUSTIFY_SPACE_BETWEEN;
        if (eq_ci(sv, "space-around")) return ALGUI_JUSTIFY_SPACE_AROUND;
        if (eq_ci(sv, "space-evenly")) return ALGUI_JUSTIFY_SPACE_EVENLY;
        return ALGUI_JUSTIFY_START;
    }
    const int32_t v = static_cast<int32_t>(std::lround(
        alg_widget_style_number(widget, ALGUI_STYLE_JUSTIFY_CONTENT, 0.0f, ALG_STYLE_ANY_STATE)));
    return (v >= ALGUI_JUSTIFY_START && v <= ALGUI_JUSTIFY_SPACE_EVENLY) ? v : ALGUI_JUSTIFY_START;
}

int32_t read_align(alg_widget widget, const char* prop, int32_t fallback) {
    if (alg_widget_style_has(widget, prop, ALG_STYLE_ANY_STATE) == 0) return fallback;
    const char* raw = alg_widget_style_string(widget, prop, nullptr, ALG_STYLE_ANY_STATE);
    if (raw != nullptr && raw[0] != '\0') {
        const std::string_view sv = trim_sv(raw);
        if (eq_ci(sv, "auto")) return ALGUI_ALIGN_AUTO;
        if (eq_ci(sv, "stretch")) return ALGUI_ALIGN_STRETCH;
        if (eq_ci(sv, "start") || eq_ci(sv, "flex-start")) return ALGUI_ALIGN_START;
        if (eq_ci(sv, "center")) return ALGUI_ALIGN_CENTER;
        if (eq_ci(sv, "end") || eq_ci(sv, "flex-end")) return ALGUI_ALIGN_END;
        return fallback;
    }
    const int32_t v = static_cast<int32_t>(std::lround(
        alg_widget_style_number(widget, prop, static_cast<float>(fallback), ALG_STYLE_ANY_STATE)));
    return (v >= ALGUI_ALIGN_AUTO && v <= ALGUI_ALIGN_END) ? v : fallback;
}

int32_t read_wrap(alg_widget widget) {
    if (alg_widget_style_has(widget, ALGUI_STYLE_FLEX_WRAP, ALG_STYLE_ANY_STATE) == 0) {
        return ALGUI_WRAP_NONE;
    }
    const char* raw = alg_widget_style_string(widget, ALGUI_STYLE_FLEX_WRAP, nullptr, ALG_STYLE_ANY_STATE);
    if (raw != nullptr && raw[0] != '\0') {
        const std::string_view sv = trim_sv(raw);
        if (eq_ci(sv, "wrap")) return ALGUI_WRAP_WRAP;
        return ALGUI_WRAP_NONE;
    }
    return style_num(widget, ALGUI_STYLE_FLEX_WRAP, 0.0f) != 0.0f ? ALGUI_WRAP_WRAP : ALGUI_WRAP_NONE;
}

LayoutSpec layout_spec_of(alg_widget widget, float default_gap) {
    LayoutSpec spec;
    spec.gap = style_num(widget, ALGUI_STYLE_GAP, default_gap);
    spec.row_gap = style_num(widget, ALGUI_STYLE_ROW_GAP, spec.gap);
    spec.col_gap = style_num(widget, ALGUI_STYLE_COLUMN_GAP, spec.gap);
    spec.fill_parent = style_num(widget, ALGUI_STYLE_FILL_PARENT, 0.0f) != 0.0f;
    spec.fill_margin = style_num(widget, ALGUI_STYLE_FILL_MARGIN, 0.0f);
    return spec;
}

bool set_bounds_if_changed(alg_widget widget, const alg_rect& want) {
    const alg_rect now = alg_widget_get_bounds(widget);
    if (std::fabs(now.x - want.x) <= 1e-4f && std::fabs(now.y - want.y) <= 1e-4f &&
        std::fabs(now.w - want.w) <= 1e-4f && std::fabs(now.h - want.h) <= 1e-4f) {
        return false;
    }
    alg_widget_set_bounds(widget, &want);
    return true;
}

/// "撑满父控件"：把容器自己的矩形对齐到父矩形（减掉留白，尺寸夹取 >= 0）。
void apply_fill_parent(alg_widget widget, const LayoutSpec& spec) {
    if (!spec.fill_parent) return;
    alg_widget parent = alg_widget_parent(widget);
    if (parent == 0) return;
    const alg_rect p = alg_widget_get_bounds(parent);
    const float m = spec.fill_margin;
    const alg_rect want{p.x + m, p.y + m, std::max(0.0f, p.w - m * 2.0f),
                        std::max(0.0f, p.h - m * 2.0f)};
    set_bounds_if_changed(widget, want);
}

/// 容器底板绘制：支持 background-color + border-radius + border-width / border-color。
/// 均未设置时完全透明，不产生多余绘制。
void paint_container_background(alg_widget self, alg_canvas* canvas) {
    if (canvas == nullptr) return;
    const int32_t slot = alg_widget_get_state(self);
    const int32_t index = (slot >= 0 && slot < ALG_STATE_COUNT) ? slot : ALG_STATE_NORMAL;
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0},
                                                index);
    const alg_color bd = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR, alg_color{0, 0, 0, 0},
                                                index);
    const float bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 0.0f);
    if (bg.a == 0 && (bw <= 0.0f || bd.a == 0)) return;

    const alg_rect body = alg_widget_get_bounds(self);
    const float rad = style_num(self, ALG_STYLE_BORDER_RADIUS, 0.0f);
    if (bg.a > 0) {
        if (rad > 0.5f) alg_canvas_fill_round_rect(canvas, &body, rad, bg);
        else alg_canvas_fill_rect(canvas, &body, bg);
    }
    if (bw > 0.0f && bd.a > 0 && body.w > bw && body.h > bw) {
        const float half = bw * 0.5f;
        const alg_rect sr{body.x + half, body.y + half, body.w - bw, body.h - bw};
        if (rad > 0.5f) alg_canvas_stroke_round_rect(canvas, &sr, rad, bd, bw);
        else alg_canvas_stroke_rect(canvas, &sr, bd, bw);
    }
}

// 弹性行 / 列容器（Flexbox）
struct FlexItem {
    alg_widget widget =  0;
    int32_t order = 0;
    size_t  dom_index = 0;
    BoxEdges margin{};
    float grow = 0.0f;
    float shrink = 0.0f;
    float min_main = 0.0f;
    float max_main = kUnbounded;
    float min_cross = 0.0f;
    float max_cross = kUnbounded;
    float base_main = 0.0f;
    float main_size = 0.0f;
    float base_cross = 0.0f;
    bool  has_exp_cross = false;
    bool  measure_height = false;
    float measured_width = -1.0f;
    int32_t align = ALGUI_ALIGN_STRETCH;
};

struct FlexLine {
    size_t begin = 0;
    size_t end = 0;
    float  cross_size = 0.0f;
};

bool flow_layout(alg_widget widget, int32_t default_dir, alg_size* measure = nullptr) {
    const LayoutSpec spec = layout_spec_of(widget, 8.0f);
    if (!measure) apply_fill_parent(widget, spec);
    const alg_rect body = measure ? alg_rect{0, 0, measure->w, 0} : alg_widget_get_bounds(widget);
    const BoxEdges pad = read_padding(widget, body.w, body.h, 0.0f);

    const float inner_x = body.x + pad.left;
    const float inner_y = body.y + pad.top;
    const float inner_w = std::max(0.0f, body.w - pad.left - pad.right);
    const float inner_h = std::max(0.0f, body.h - pad.top - pad.bottom);

    const int32_t dir = read_direction(widget, default_dir);
    const bool is_row = (dir == ALGUI_FLEX_ROW || dir == ALGUI_FLEX_ROW_REVERSE);
    const bool reverse = (dir == ALGUI_FLEX_ROW_REVERSE || dir == ALGUI_FLEX_COLUMN_REVERSE);
    const int32_t justify = read_justify(widget);
    const int32_t container_align = read_align(widget, ALGUI_STYLE_ALIGN_ITEMS, ALGUI_ALIGN_STRETCH);
    const int32_t wrap = read_wrap(widget);

    const float main_gap = is_row ? spec.col_gap : spec.row_gap;
    const float cross_gap = is_row ? spec.row_gap : spec.col_gap;
    const float avail_main = is_row ? inner_w : inner_h;
    const float avail_cross = is_row ? inner_h : inner_w;

    const int32_t child_count = alg_widget_child_count(widget);
    std::vector<FlexItem> items;
    items.reserve(static_cast<size_t>(std::max(0, child_count)));

    for (int32_t i = 0; i < child_count; ++i) {
        alg_widget child = alg_widget_child_at(widget, i);
        if (!child_participates(child)) continue;

        const alg_rect cur = alg_widget_get_bounds(child);
        const BoxEdges m = read_margin(child, inner_w, inner_h);

        bool has_w = false, has_h = false, has_basis = false;
        bool has_min_w = false, has_max_w = false, has_min_h = false, has_max_h = false;
        const float exp_w = parse_length(child, ALGUI_STYLE_WIDTH, inner_w, has_w);
        const float exp_h = parse_length(child, ALGUI_STYLE_HEIGHT, inner_h, has_h);
        const float basis = parse_length(child, ALGUI_STYLE_FLEX_BASIS, avail_main, has_basis);
        const float min_w = parse_length(child, ALGUI_STYLE_MIN_WIDTH, inner_w, has_min_w);
        const float max_w = parse_length(child, ALGUI_STYLE_MAX_WIDTH, inner_w, has_max_w);
        const float min_h = parse_length(child, ALGUI_STYLE_MIN_HEIGHT, inner_h, has_min_h);
        const float max_h = parse_length(child, ALGUI_STYLE_MAX_HEIGHT, inner_h, has_max_h);

        FlexItem it;
        const int32_t self_align = read_align(child, ALGUI_STYLE_ALIGN_SELF, ALGUI_ALIGN_AUTO);
        it.align = (self_align == ALGUI_ALIGN_AUTO) ? container_align : self_align;
        float width = exp_w;
        float height = exp_h;
        const float available = std::max(1.0f, inner_w - m.left - m.right);
        const bool measure_width = !has_w && content_size(child, ALGUI_STYLE_WIDTH);
        if (measure_width) {
            const auto hint = alg_widget_measure(child, available);
            width = hint.w;
            if (!has_h) height = hint.h;
            has_w = true;
        }
        if (!has_h && content_size(child, ALGUI_STYLE_HEIGHT)) {
            if (is_row) {
                // Flex grow/shrink determines the final text wrapping width below.
                it.measure_height = true;
                if (measure_width) it.measured_width = available;
            } else {
                float limit = has_w ? width : (it.align == ALGUI_ALIGN_STRETCH ? available : cur.w);
                if (has_max_w) limit = std::min(limit, max_w);
                if (has_min_w) limit = std::max(limit, min_w);
                limit = std::max(1.0f, limit);
                if (!measure_width || limit != available) {
                    const auto hint = alg_widget_measure(child, limit);
                    height = hint.h;
                    if (measure && !has_w && it.align == ALGUI_ALIGN_STRETCH) {
                        width = hint.w;
                        has_w = true;
                    }
                }
            }
            has_h = true;
        }
        it.widget = child;
        it.order = static_cast<int32_t>(std::lround(style_num(child, ALGUI_STYLE_FLEX_ORDER, 0.0f)));
        it.dom_index = static_cast<size_t>(i);
        it.margin = m;
        it.grow = std::max(0.0f, style_num(child, ALGUI_STYLE_FLEX_GROW, 0.0f));
        it.shrink = std::max(0.0f, style_num(child, ALGUI_STYLE_FLEX_SHRINK, 0.0f));

        it.min_main = std::max(0.0f, is_row ? (has_min_w ? min_w : 0.0f) : (has_min_h ? min_h : 0.0f));
        it.max_main = is_row ? (has_max_w ? max_w : kUnbounded) : (has_max_h ? max_h : kUnbounded);
        if (it.max_main < it.min_main) it.max_main = it.min_main;

        it.min_cross = std::max(0.0f, is_row ? (has_min_h ? min_h : 0.0f) : (has_min_w ? min_w : 0.0f));
        it.max_cross = is_row ? (has_max_h ? max_h : kUnbounded) : (has_max_w ? max_w : kUnbounded);
        if (it.max_cross < it.min_cross) it.max_cross = it.min_cross;

        const bool has_exp_main = is_row ? has_w : has_h;
        const float exp_main = is_row ? width : height;
        if (has_basis) {
            it.base_main = basis;
        } else if (has_exp_main) {
            it.base_main = exp_main;
        } else if (it.grow > 0.0f) {
            // 无显式 basis/主轴尺寸的 flex-grow 子项以 0 为基准（类似 CSS flex: 1），
            // 确保窗口最大化后还原能幂等缩回，不会被上一帧拉伸后的 bounds 卡死。
            it.base_main = 0.0f;
        } else {
            it.base_main = is_row ? cur.w : cur.h;
        }
        it.base_main = clamp_float(it.base_main, it.min_main, it.max_main);
        it.main_size = it.base_main;

        it.has_exp_cross = is_row ? has_h : has_w;
        const float exp_cross = is_row ? height : width;
        it.base_cross = clamp_float(it.has_exp_cross ? exp_cross : (is_row ? cur.h : cur.w),
                                    it.min_cross, it.max_cross);

        items.push_back(it);
    }

    if (items.empty()) {
        if (measure) *measure = {pad.left + pad.right, pad.top + pad.bottom};
        return true;
    }

    std::stable_sort(items.begin(), items.end(), [](const FlexItem& a, const FlexItem& b) {
        return a.order < b.order;
    });

    auto m_main_start = [is_row](const FlexItem& it) { return is_row ? it.margin.left : it.margin.top; };
    auto m_main_end   = [is_row](const FlexItem& it) { return is_row ? it.margin.right : it.margin.bottom; };
    auto m_cross_start = [is_row](const FlexItem& it) { return is_row ? it.margin.top : it.margin.left; };
    auto m_cross_end   = [is_row](const FlexItem& it) { return is_row ? it.margin.bottom : it.margin.right; };

    // 1) 折行划分
    std::vector<FlexLine> lines;
    if (wrap == ALGUI_WRAP_NONE) {
        lines.push_back({0, items.size(), avail_cross});
    } else {
        size_t line_start = 0;
        float line_used = 0.0f;
        for (size_t i = 0; i < items.size(); ++i) {
            const float outer_main = items[i].base_main + m_main_start(items[i]) + m_main_end(items[i]);
            const float add = (i == line_start) ? outer_main : (main_gap + outer_main);
            if (i > line_start && line_used + add > avail_main + 0.01f) {
                lines.push_back({line_start, i, 0.0f});
                line_start = i;
                line_used = outer_main;
            } else {
                line_used += add;
            }
        }
        lines.push_back({line_start, items.size(), 0.0f});
    }

    // 2) 每行主轴弹性求解（冻结-再分配循环，精确满足 min/max 约束）
    for (FlexLine& line : lines) {
        const size_t n = line.end - line.begin;
        if (n == 0) continue;

        const float gaps = main_gap * static_cast<float>(n - 1);
        float margin_sum = 0.0f;
        float base_sum = 0.0f;
        for (size_t i = line.begin; i < line.end; ++i) {
            margin_sum += m_main_start(items[i]) + m_main_end(items[i]);
            base_sum += items[i].base_main;
            items[i].main_size = items[i].base_main;
        }
        const bool unbounded = measure && (!is_row || body.w == kUnbounded);
        const float initial_free = unbounded ? 0 : avail_main - gaps - margin_sum - base_sum;

        std::vector<uint8_t> frozen(n, 0);
        if (initial_free > 0.01f) {
            for (size_t k = 0; k < n; ++k) {
                if (items[line.begin + k].grow <= 0.0f) frozen[k] = 1;
            }
            for (size_t iter = 0; iter < n; ++iter) {
                float total_grow = 0.0f;
                float frozen_sum = 0.0f;
                float unfrozen_base = 0.0f;
                for (size_t k = 0; k < n; ++k) {
                    const FlexItem& it = items[line.begin + k];
                    if (frozen[k]) {
                        frozen_sum += it.main_size;
                    } else {
                        total_grow += it.grow;
                        unfrozen_base += it.base_main;
                    }
                }
                if (total_grow <= 0.0f) break;
                const float remaining = avail_main - gaps - margin_sum - frozen_sum - unfrozen_base;
                if (remaining <= 0.01f) break;

                bool clamped_any = false;
                for (size_t k = 0; k < n; ++k) {
                    if (frozen[k]) continue;
                    FlexItem& it = items[line.begin + k];
                    const float target = it.base_main + remaining * (it.grow / total_grow);
                    if (target > it.max_main) {
                        it.main_size = it.max_main;
                        frozen[k] = 1;
                        clamped_any = true;
                    } else if (target < it.min_main) {
                        it.main_size = it.min_main;
                        frozen[k] = 1;
                        clamped_any = true;
                    } else {
                        it.main_size = target;
                    }
                }
                if (!clamped_any) break;
            }
        } else if (initial_free < -0.01f) {
            for (size_t k = 0; k < n; ++k) {
                if (items[line.begin + k].shrink <= 0.0f) frozen[k] = 1;
            }
            for (size_t iter = 0; iter < n; ++iter) {
                float total_scaled = 0.0f;
                float frozen_sum = 0.0f;
                float unfrozen_base = 0.0f;
                for (size_t k = 0; k < n; ++k) {
                    const FlexItem& it = items[line.begin + k];
                    if (frozen[k]) {
                        frozen_sum += it.main_size;
                    } else {
                        total_scaled += it.shrink * std::max(1.0f, it.base_main);
                        unfrozen_base += it.base_main;
                    }
                }
                if (total_scaled <= 0.0f) break;
                const float deficit = frozen_sum + unfrozen_base + margin_sum + gaps - avail_main;
                if (deficit <= 0.01f) break;

                bool clamped_any = false;
                for (size_t k = 0; k < n; ++k) {
                    if (frozen[k]) continue;
                    FlexItem& it = items[line.begin + k];
                    const float weight = it.shrink * std::max(1.0f, it.base_main);
                    const float target = it.base_main - deficit * (weight / total_scaled);
                    if (target < it.min_main) {
                        it.main_size = it.min_main;
                        frozen[k] = 1;
                        clamped_any = true;
                    } else if (target > it.max_main) {
                        it.main_size = it.max_main;
                        frozen[k] = 1;
                        clamped_any = true;
                    } else {
                        it.main_size = target;
                    }
                }
                if (!clamped_any) break;
            }
        }

        // 多行模式下本行副轴高度 = 本行孩子最大外框尺寸；单行模式直接用容器副轴可用尺寸
        for (size_t i = line.begin; i < line.end; ++i) {
            auto& item = items[i];
            if (item.measure_height && item.measured_width != item.main_size) {
                const auto hint = alg_widget_measure(item.widget, std::max(1.0f, item.main_size));
                item.base_cross = clamp_float(hint.h, item.min_cross, item.max_cross);
            }
        }
        if (wrap == ALGUI_WRAP_WRAP || measure) {
            float max_c = 0.0f;
            for (size_t i = line.begin; i < line.end; ++i) {
                const float outer_c = items[i].base_cross + m_cross_start(items[i]) + m_cross_end(items[i]);
                if (outer_c > max_c) max_c = outer_c;
            }
            line.cross_size = max_c;
        }
    }

    if (measure) {
        float main = 0;
        float cross = cross_gap * static_cast<float>(lines.size() - 1);
        for (const auto& line : lines) {
            float used = main_gap * static_cast<float>(line.end - line.begin - 1);
            for (size_t i = line.begin; i < line.end; ++i)
                used += items[i].main_size + m_main_start(items[i]) + m_main_end(items[i]);
            main = std::max(main, used);
            cross += line.cross_size;
        }
        measure->w = (is_row ? main : cross) + pad.left + pad.right;
        measure->h = (is_row ? cross : main) + pad.top + pad.bottom;
        return true;
    }

    // 3) 逐行落位（justify-content + align-items/align-self + reverse）
    float cross_cursor = is_row ? inner_y : inner_x;
    const float main_origin = is_row ? inner_x : inner_y;

    for (const FlexLine& line : lines) {
        const size_t n = line.end - line.begin;
        if (n == 0) continue;

        float used_main = main_gap * static_cast<float>(n - 1);
        for (size_t i = line.begin; i < line.end; ++i) {
            used_main += items[i].main_size + m_main_start(items[i]) + m_main_end(items[i]);
        }
        const float extra = avail_main - used_main;

        float lead = 0.0f;
        float step_gap = main_gap;
        switch (justify) {
            case ALGUI_JUSTIFY_CENTER:
                lead = extra * 0.5f;
                break;
            case ALGUI_JUSTIFY_END:
                lead = extra;
                break;
            case ALGUI_JUSTIFY_SPACE_BETWEEN:
                if (n > 1 && extra > 0.0f) step_gap = main_gap + extra / static_cast<float>(n - 1);
                break;
            case ALGUI_JUSTIFY_SPACE_AROUND:
                if (extra > 0.0f) {
                    const float half = extra / static_cast<float>(n * 2);
                    lead = half;
                    step_gap = main_gap + half * 2.0f;
                }
                break;
            case ALGUI_JUSTIFY_SPACE_EVENLY:
                if (extra > 0.0f) {
                    const float slot = extra / static_cast<float>(n + 1);
                    lead = slot;
                    step_gap = main_gap + slot;
                }
                break;
            case ALGUI_JUSTIFY_START:
            default:
                break;
        }

        float main_cursor = reverse ? (main_origin + avail_main - lead) : (main_origin + lead);
        for (size_t i = line.begin; i < line.end; ++i) {
            const FlexItem& it = items[i];
            const float ms = m_main_start(it);
            const float me = m_main_end(it);
            const float cs = m_cross_start(it);
            const float ce = m_cross_end(it);

            float main_pos = 0.0f;
            if (!reverse) {
                main_cursor += ms;
                main_pos = main_cursor;
                main_cursor += it.main_size + me + step_gap;
            } else {
                main_cursor -= (me + it.main_size);
                main_pos = main_cursor;
                main_cursor -= (ms + step_gap);
            }

            const float avail_item_cross = std::max(0.0f, line.cross_size - cs - ce);
            float cross_size = it.base_cross;
            float cross_pos = cross_cursor + cs;
            if (it.align == ALGUI_ALIGN_STRETCH && !it.has_exp_cross) {
                cross_size = clamp_float(avail_item_cross, it.min_cross, it.max_cross);
                cross_pos = cross_cursor + cs;
            } else if (it.align == ALGUI_ALIGN_CENTER) {
                cross_pos = cross_cursor + cs + (avail_item_cross - cross_size) * 0.5f;
            } else if (it.align == ALGUI_ALIGN_END) {
                cross_pos = cross_cursor + line.cross_size - ce - cross_size;
            }

            const alg_rect want = is_row ? alg_rect{main_pos, cross_pos, it.main_size, cross_size}
                                         : alg_rect{cross_pos, main_pos, cross_size, it.main_size};
            set_bounds_if_changed(it.widget, want);
        }

        cross_cursor += line.cross_size + cross_gap;
    }

    return true;
}

/// 布局容器的状态魔数：algui_layout_apply 靠它按类分派。
struct LayoutState { uint32_t magic = 0; };
constexpr uint32_t kColumnMagic = 0x434F4C4Du;   // 'COLM'
constexpr uint32_t kRowMagic    = 0x524F5721u;   // 'ROW!'
constexpr uint32_t kGridMagic   = 0x47524421u;   // 'GRD!'
constexpr uint32_t kAnchorMagic = 0x414E4348u;   // 'ANCH'

alg_size ALG_CALL measure_flow(alg_widget widget, float width, void*) {
    const auto* state = static_cast<const LayoutState*>(alg_widget_user_data(widget));
    alg_size size{width > 0 ? width : kUnbounded, 0};
    flow_layout(widget, state->magic == kRowMagic ? ALGUI_FLEX_ROW : ALGUI_FLEX_COLUMN, &size);
    return size;
}

int32_t ALG_CALL column_proc(alg_widget self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kColumnMagic;
            alg_widget_on_measure(self, measure_flow, nullptr);
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_RESIZE:
            return flow_layout(self, ALGUI_FLEX_COLUMN) ? 1 : 0;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return flow_layout(self, ALGUI_FLEX_COLUMN) ? 1 : 0;
        case ALG_WE_TICK:
            // 非动画布局容器不请求下一帧。
            return 0;
        default:
            (void)info;
            return 0;
    }
}

int32_t ALG_CALL row_proc(alg_widget self, int32_t event,
                          const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kRowMagic;
            alg_widget_on_measure(self, measure_flow, nullptr);
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_RESIZE:
            return flow_layout(self, ALGUI_FLEX_ROW) ? 1 : 0;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return flow_layout(self, ALGUI_FLEX_ROW) ? 1 : 0;
        case ALG_WE_TICK:
            return 0;
        default:
            (void)info;
            return 0;
    }
}

// 网格容器（Bento 网格）
// 支持四边 padding、row-gap / column-gap、隐藏子控件跳过、跨行安全边界与子项 margin。
bool grid_layout(alg_widget widget, alg_size* measure = nullptr) {
    const LayoutSpec spec = layout_spec_of(widget, 8.0f);
    if (!measure) apply_fill_parent(widget, spec);
    alg_rect body = alg_widget_get_bounds(widget);
    if (measure && measure->w > 0) body.w = measure->w;
    const BoxEdges pad = read_padding(widget, body.w, body.h, 0.0f);

    int32_t columns = static_cast<int32_t>(style_num(widget, ALGUI_STYLE_GRID_COLUMNS, 12.0f) + 0.5f);
    if (columns < 1) columns = 1;
    const float row_height_fixed = style_num(widget, ALGUI_STYLE_GRID_ROW_HEIGHT, 0.0f);
    const float inner_w = std::max(0.0f, body.w - pad.left - pad.right);
    const float inner_h = std::max(0.0f, body.h - pad.top - pad.bottom);
    const float col_w = std::max(0.0f, (inner_w - spec.col_gap * static_cast<float>(columns - 1)) /
                                       static_cast<float>(columns));

    const int32_t count = alg_widget_child_count(widget);

    // 第一遍：量每一行行高（确保跨行子项也把 row_heights 扩到 row + span，避免越界）
    std::vector<float> row_heights;
    std::vector<float> content_heights(static_cast<size_t>(count), -1.0f);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget child = alg_widget_child_at(widget, i);
        if (!child_participates(child)) continue;
        const int32_t col = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_COL, 0.0f) + 0.5f);
        const int32_t row = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW, 0.0f) + 0.5f);
        int32_t span = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW_SPAN, 1.0f) + 0.5f);
        if (span < 1) span = 1;
        if (row < 0 || col < 0 || col >= columns) continue;

        const size_t need_rows = static_cast<size_t>(row + span);
        if (need_rows > row_heights.size()) row_heights.resize(need_rows, 0.0f);

        if (row_height_fixed > 0.0f) {
            for (int32_t s = 0; s < span; ++s) {
                row_heights[static_cast<size_t>(row + s)] = row_height_fixed;
            }
            continue;
        }
        const BoxEdges m = read_margin(child, inner_w, inner_h);
        bool has_h = false;
        const float exp_h = parse_length(child, ALGUI_STYLE_HEIGHT, inner_h, has_h);
        float height = has_h ? exp_h : alg_widget_get_bounds(child).h;
        if (!has_h && content_size(child, ALGUI_STYLE_HEIGHT)) {
            const int cols = std::clamp(static_cast<int>(style_num(child, ALGUI_STYLE_GRID_COL_SPAN, 1.0f)
                                                         + 0.5f), 1, columns - col);
            const float width = col_w * cols + spec.col_gap * (cols - 1) - m.left - m.right;
            height = alg_widget_measure(child, std::max(1.0f, width)).h;
            bool has_min, has_max;
            const float low = parse_length(child, ALGUI_STYLE_MIN_HEIGHT, inner_h, has_min);
            const float high = parse_length(child, ALGUI_STYLE_MAX_HEIGHT, inner_h, has_max);
            height = std::max(low, std::min(height, has_max ? high : kUnbounded));
            content_heights[i] = height;
        }
        const float h = height + m.top + m.bottom;
        if (span == 1) {
            if (h > row_heights[static_cast<size_t>(row)]) row_heights[static_cast<size_t>(row)] = h;
        } else {
            // 跨多行且无固定行高时，把所需高度均摊为每行保底高度，不撑爆首行也不留零高尾行
            const float per_row = std::max(0.0f, (h - spec.row_gap * static_cast<float>(span - 1)) /
                                                 static_cast<float>(span));
            for (int32_t s = 0; s < span; ++s) {
                if (per_row > row_heights[static_cast<size_t>(row + s)]) {
                    row_heights[static_cast<size_t>(row + s)] = per_row;
                }
            }
        }
    }

    std::vector<float> row_top(row_heights.size() + 1, 0.0f);
    for (size_t r = 0; r < row_heights.size(); ++r) {
        row_top[r + 1] = row_top[r] + row_heights[r] + spec.row_gap;
    }

    if (measure) {
        measure->w = body.w;
        measure->h = pad.top + pad.bottom + (row_heights.empty() ? 0 : row_top.back() - spec.row_gap);
        return true;
    }

    // 第二遍：安全落位
    for (int32_t i = 0; i < count; ++i) {
        alg_widget child = alg_widget_child_at(widget, i);
        if (!child_participates(child)) continue;
        const int32_t col = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_COL, 0.0f) + 0.5f);
        const int32_t row = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW, 0.0f) + 0.5f);
        int32_t col_span = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_COL_SPAN, 1.0f) + 0.5f);
        int32_t row_span = static_cast<int32_t>(style_num(child, ALGUI_STYLE_GRID_ROW_SPAN, 1.0f) + 0.5f);
        if (col_span < 1) col_span = 1;
        if (row_span < 1) row_span = 1;
        if (row < 0 || col < 0 || col >= columns) continue;
        if (static_cast<size_t>(row) >= row_heights.size()) continue;
        if (col + col_span > columns) col_span = columns - col;

        const BoxEdges m = read_margin(child, inner_w, inner_h);
        alg_rect r = alg_widget_get_bounds(child);
        const float cell_x = body.x + pad.left + static_cast<float>(col) * (col_w + spec.col_gap);
        const float cell_w = col_w * static_cast<float>(col_span) +
                             spec.col_gap * static_cast<float>(col_span - 1);
        r.x = cell_x + m.left;
        r.w = std::max(0.0f, cell_w - m.left - m.right);
        r.y = body.y + pad.top + row_top[static_cast<size_t>(row)] + m.top;
        if (row_height_fixed > 0.0f) {
            const float cell_h = row_height_fixed * static_cast<float>(row_span) +
                                 spec.row_gap * static_cast<float>(row_span - 1);
            r.h = std::max(0.0f, cell_h - m.top - m.bottom);
        } else if (content_heights[i] >= 0) {
            r.h = content_heights[i];
        } else if (row_span > 1 && static_cast<size_t>(row + row_span) < row_top.size()) {
            const float cell_h = row_top[static_cast<size_t>(row + row_span)] -
                                 row_top[static_cast<size_t>(row)] - spec.row_gap;
            r.h = std::max(0.0f, cell_h - m.top - m.bottom);
        } else {
            bool has_h = false;
            const float exp_h = parse_length(child, ALGUI_STYLE_HEIGHT, inner_h, has_h);
            if (has_h) r.h = std::max(0.0f, exp_h);
        }
        set_bounds_if_changed(child, r);
    }
    return true;
}

alg_size ALG_CALL measure_grid(alg_widget widget, float width, void*) {
    alg_size size{width, 0};
    grid_layout(widget, &size);
    return size;
}

int32_t ALG_CALL grid_proc(alg_widget self, int32_t event,
                           const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kGridMagic;
            alg_widget_on_measure(self, measure_grid, nullptr);
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_RESIZE:
            return grid_layout(self) ? 1 : 0;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return grid_layout(self) ? 1 : 0;
        case ALG_WE_TICK:
            return 0;
        default:
            (void)info;
            return 0;
    }
}

bool anchor_layout(alg_widget widget) {
    const LayoutSpec spec = layout_spec_of(widget, 0.0f);
    apply_fill_parent(widget, spec);
    const alg_rect body = alg_widget_get_bounds(widget);
    const BoxEdges pad = read_padding(widget, body.w, body.h, 0.0f);

    const float inner_x = body.x + pad.left;
    const float inner_y = body.y + pad.top;
    const float inner_w = std::max(0.0f, body.w - pad.left - pad.right);
    const float inner_h = std::max(0.0f, body.h - pad.top - pad.bottom);

    const int32_t count = alg_widget_child_count(widget);
    for (int32_t i = 0; i < count; ++i) {
        alg_widget child = alg_widget_child_at(widget, i);
        if (!child_participates(child)) continue;

        const alg_rect cur = alg_widget_get_bounds(child);
        const BoxEdges m = read_margin(child, inner_w, inner_h);

        bool has_l = false, has_t = false, has_r = false, has_b = false;
        bool has_w = false, has_h = false;
        bool has_min_w = false, has_max_w = false, has_min_h = false, has_max_h = false;
        bool has_ax = false, has_ay = false;

        const float left   = parse_length(child, ALGUI_STYLE_LEFT, inner_w, has_l);
        const float right  = parse_length(child, ALGUI_STYLE_RIGHT, inner_w, has_r);
        const float top    = parse_length(child, ALGUI_STYLE_TOP, inner_h, has_t);
        const float bottom = parse_length(child, ALGUI_STYLE_BOTTOM, inner_h, has_b);
        const float exp_w  = parse_length(child, ALGUI_STYLE_WIDTH, inner_w, has_w);
        const float exp_h  = parse_length(child, ALGUI_STYLE_HEIGHT, inner_h, has_h);
        const float min_w  = std::max(0.0f, parse_length(child, ALGUI_STYLE_MIN_WIDTH, inner_w, has_min_w));
        float max_w        = parse_length(child, ALGUI_STYLE_MAX_WIDTH, inner_w, has_max_w);
        if (!has_max_w) max_w = kUnbounded;
        if (max_w < min_w) max_w = min_w;
        const float min_h  = std::max(0.0f, parse_length(child, ALGUI_STYLE_MIN_HEIGHT, inner_h, has_min_h));
        float max_h        = parse_length(child, ALGUI_STYLE_MAX_HEIGHT, inner_h, has_max_h);
        if (!has_max_h) max_h = kUnbounded;
        if (max_h < min_h) max_h = min_h;

        // anchor-x / anchor-y：ref_size = 1.0 → 数值 0.5 与百分比 "50%" 均精确解析为 0.5f
        const float ax = parse_length(child, ALGUI_STYLE_ANCHOR_X, 1.0f, has_ax);
        const float ay = parse_length(child, ALGUI_STYLE_ANCHOR_Y, 1.0f, has_ay);

        float x = inner_x + m.left;
        float w = clamp_float(has_w ? exp_w : cur.w, min_w, max_w);
        if (!has_w && !(has_l && has_r) && content_size(child, ALGUI_STYLE_WIDTH))
            w = clamp_float(alg_widget_measure(child, inner_w).w, min_w, max_w);
        if (has_l && has_r && !has_w) {
            w = clamp_float(std::max(0.0f, inner_w - left - right - m.left - m.right), min_w, max_w);
            x = inner_x + left + m.left;
        } else if (has_l) {
            x = inner_x + left + m.left - (has_ax ? w * ax : 0.0f);
        } else if (has_r) {
            x = inner_x + inner_w - right - m.right - (has_ax ? w * (1.0f - ax) : w);
        } else if (has_ax) {
            x = inner_x + (inner_w - w) * ax + m.left - m.right;
        }

        float y = inner_y + m.top;
        float h = clamp_float(has_h ? exp_h : cur.h, min_h, max_h);
        if (!has_h && !(has_t && has_b) && content_size(child, ALGUI_STYLE_HEIGHT))
            h = clamp_float(alg_widget_measure(child, w).h, min_h, max_h);
        if (has_t && has_b && !has_h) {
            h = clamp_float(std::max(0.0f, inner_h - top - bottom - m.top - m.bottom), min_h, max_h);
            y = inner_y + top + m.top;
        } else if (has_t) {
            y = inner_y + top + m.top - (has_ay ? h * ay : 0.0f);
        } else if (has_b) {
            y = inner_y + inner_h - bottom - m.bottom - (has_ay ? h * (1.0f - ay) : h);
        } else if (has_ay) {
            y = inner_y + (inner_h - h) * ay + m.top - m.bottom;
        }

        const alg_rect want{x, y, w, h};
        set_bounds_if_changed(child, want);
    }
    return true;
}

int32_t ALG_CALL anchor_proc(alg_widget self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    switch (event) {
        case ALG_WE_INIT:
            if (auto* st = static_cast<LayoutState*>(alg_widget_user_data(self))) st->magic = kAnchorMagic;
            alg_widget_set_clip_children(self, 1);
            return 1;
        case ALG_WE_RESIZE:
            return anchor_layout(self) ? 1 : 0;
        case ALG_WE_PAINT:
            paint_container_background(self, info->canvas);
            return anchor_layout(self) ? 1 : 0;
        case ALG_WE_TICK:
            return 0;
        default:
            (void)info;
            return 0;
    }
}

// 滚动区

int32_t scroll_view_handle(alg_widget self, int32_t event,
                           const alg_widget_event_info* info, ScrollViewState* state) {
    if (info) state->motion.observe(self, state->vp, event, *info);
    switch (event) {
        case ALG_WE_INIT:
            alg_widget_set_clip_children(self, 1);      // 内容必须裁在视口里
            return 1;

        case ALG_WE_RESIZE:
            apply_fill_parent(self, layout_spec_of(self, 0.0f));
            scroll_view_settle(self, state);
            return 1;

        case ALG_WE_PAN_UPDATE: {
            scroll_view_settle(self, state);
            const bool consumed = state->motion.update(self, state->vp, *info);
            if (state->vp.y != state->applied) scroll_view_settle(self, state);
            return consumed;
        }

        case ALG_WE_WHEEL: {
            scroll_view_settle(self, state);
            const float max_offset = state->vp.max_y();
            if (max_offset <= 0.0f) return 0;           // 无法滚动时将事件交给父控件。
            const float step = style_num(self, ALGUI_STYLE_SCROLL_STEP, 48.0f);
            const float want = state->vp.y - algui::extras::wheel_delta(info->delta, info->alt, info->ctrl) * step;
            const float clamped = clamp_float(want, 0.0f, max_offset);
            if (clamped == state->vp.y) return 0;     // 已经到头还继续滚 → 也交给父级
            state->vp.y = clamped;
            state->vp.poke();                          // AUTO 模式：滚一下就让条露出来
            scroll_view_settle(self, state);
            alg_widget_request_frame(self, 8.0f);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            const alg_rect body = alg_widget_get_bounds(self);
            const alg_rect local{0.0f, 0.0f, body.w, body.h};
            scroll_view_settle(self, state);
            vp_style(self, state->vp);
            if (!state->vp.needs_v()) return 0;
            alg_rect thumb{};
            const int32_t hit = state->vp.hit_bar(true, local, info->x, info->y, &thumb);
            if (hit == algui::extras::kVpHitThumb) {
                state->vp.begin_drag(1, info->y);
                return 1;
            }
            if (hit == algui::extras::kVpHitTrack) {
                state->vp.press_track(true, info->y > thumb.y ? 1 : -1);
                scroll_view_settle(self, state);
                alg_widget_invalidate(self);
                return 1;
            }
            if (hit == algui::extras::kVpHitArrowBack || hit == algui::extras::kVpHitArrowFwd) {
                state->vp.press_arrow(true, hit == algui::extras::kVpHitArrowFwd ? 1 : -1);
                state->vp.set_hot(true);
                scroll_view_settle(self, state);
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }

        case ALG_WE_POINTER_MOVE: {
            if (state->vp.bar(true) || state->vp.bar(false)) alg_widget_invalidate(self);
            const alg_rect body = alg_widget_get_bounds(self);
            const alg_rect local{0.0f, 0.0f, body.w, body.h};
            scroll_view_settle(self, state);
            if (state->vp.set_hot(state->vp.needs_v() &&
                                  state->vp.in_bar_zone(true, local, info->x, info->y))) {
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
            }
            if (!state->vp.dragging) return 0;
            state->vp.drag_to(true, local, info->y);
            scroll_view_settle(self, state);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            state->vp.release_bar_press();
            if (state->vp.set_hot(false)) {
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_UP:
            state->vp.release_bar_press();
            if (state->vp.dragging) {
                state->vp.dragging = 0;
                return 1;
            }
            return 0;

        case ALG_WE_TICK: {
            const bool moved = state->motion.tick(state->vp, info->delta);
            if (!state->vp.tick(info->delta) && !moved) return 0;
            scroll_view_settle(self, state);
            alg_widget_invalidate(self);
            return 1;
        }

        case ALG_WE_CURSOR_QUERY: {
            const alg_rect body = alg_widget_get_bounds(self);
            const alg_rect local{0.0f, 0.0f, body.w, body.h};
            scroll_view_settle(self, state);
            vp_style(self, state->vp);
            if (state->vp.needs_v() && state->vp.in_bar_zone(true, local, info->x, info->y)) {
                return ALG_CURSOR_HAND;
            }
            return -1;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            apply_fill_parent(self, layout_spec_of(self, 0.0f));
            paint_container_background(self, canvas);
            scroll_view_settle(self, state);
            const alg_rect body = alg_widget_get_bounds(self);
            vp_style(self, state->vp);
            if (state->vp.needs_v()) {
                const alg_color color = alg_widget_style_color(self, ALGUI_STYLE_SCROLLBAR_COLOR,
                                                              kScrollBar, ALG_STYLE_ANY_STATE);
                state->vp.paint_bar(canvas, true, body, color);
            }
            return 1;
        }

        default:
            return 0;
    }
}

int32_t ALG_CALL scroll_view_proc(alg_widget self, int32_t event,
                                  const alg_widget_event_info* info, void*) {
    return algui::extras::control_proc<ScrollViewState, kScrollMagic>(
        self, event, info, scroll_view_handle);
}

} // namespace

float ALG_CALL algui_scroll_view_offset(alg_widget widget) {
    const auto* state = static_cast<const ScrollViewState*>(state_of(widget, kScrollMagic));
    return state != nullptr ? state->vp.y : 0.0f;
}

void ALG_CALL algui_scroll_view_set_offset(alg_widget widget, float offset) {
    auto* state = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic));
    if (state == nullptr) return;
    state->motion.cancel();
    state->vp.y = offset;
    scroll_view_settle(widget, state);
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_scroll_view_content_height(alg_widget widget) {
    auto* state = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic));
    if (state == nullptr) return 0.0f;
    scroll_view_settle(widget, state);
    return state->vp.content_h;
}

int ALG_CALL algui_scroll_view_scroll_to(alg_widget widget, alg_widget child) {
    if (algui::extras::is_hosted_scrollbar(child)) return 0;
    auto* state = static_cast<ScrollViewState*>(state_of(widget, kScrollMagic));
    if (state == 0 || child == 0) return 0;
    state->motion.cancel();
    scroll_view_settle(widget, state);
    const alg_rect body = alg_widget_get_bounds(widget);
    const alg_rect target = alg_widget_get_bounds(child);
    const float top = target.y - body.y;
    const float bottom = top + target.h;
    float want = state->vp.y;
    if (top < 0.0f) want += top;
    else if (bottom > body.h) want += bottom - body.h;
    if (want == state->vp.y) return 0;
    state->vp.y = want;
    scroll_view_settle(widget, state);
    alg_widget_invalidate(widget);
    return 1;
}

int32_t algui_layout_ctl_register_self_0(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SCROLL_VIEW;
    cls.user_data_size = static_cast<uint32_t>(sizeof(ScrollViewState));
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &scroll_view_proc;
    cls.user = nullptr;
    return algui_register_scroll_host(engine, &cls, &make_scrollview_bar) ? 1 : 0;
}

int32_t algui_layout_ctl_register_self_1(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_COLUMN;
    cls.user_data_size = static_cast<uint32_t>(sizeof(LayoutState));
    cls.flags = 0u;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &column_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

int32_t algui_layout_ctl_register_self_2(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_ROW;
    cls.user_data_size = static_cast<uint32_t>(sizeof(LayoutState));
    cls.flags = 0u;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &row_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

int32_t algui_layout_ctl_register_self_3(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_GRID;
    cls.user_data_size = static_cast<uint32_t>(sizeof(LayoutState));
    cls.flags = 0u;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &grid_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

// 注册入口5/5：四边锚定 / 百分比 / 枢轴定位容器（algui.anchor）
int32_t algui_layout_ctl_register_self_4(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_ANCHOR;
    cls.user_data_size = static_cast<uint32_t>(sizeof(LayoutState));
    cls.flags = 0u;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &anchor_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

// 布局落定入口（给 extras 主文件里的 algui_layout_apply 用）：
int32_t algui_layout_settle_self(alg_widget widget) {
    auto* state = static_cast<LayoutState*>(alg_widget_user_data(widget));
    if (state == nullptr) return 0;
    switch (state->magic) {
        case kColumnMagic: flow_layout(widget, ALGUI_FLEX_COLUMN); return 1;
        case kRowMagic:    flow_layout(widget, ALGUI_FLEX_ROW); return 1;
        case kGridMagic:   grid_layout(widget); return 1;
        case kAnchorMagic: anchor_layout(widget); return 1;
        case kScrollMagic:
            apply_fill_parent(widget, layout_spec_of(widget, 0.0f));
            scroll_view_settle(widget, reinterpret_cast<ScrollViewState*>(state));
            return 1;
        default: return 0;
    }
}

alg_widget make_scrollview_bar(alg_widget host, bool vertical) {
    auto* state = static_cast<ScrollViewState*>(state_of(host, kScrollMagic));
    return state && vertical ? algui::extras::bind_scrollbar(host, state->vp, vertical) : 0;
}
