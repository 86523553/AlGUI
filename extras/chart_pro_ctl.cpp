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

constexpr float    kPi            = 3.14159265358979323846f;
constexpr uint32_t kPieChartMagic = 0x50494543u; // 'PIEC'
constexpr uint32_t kBarChartMagic = 0x42415243u; // 'BARC'

alg_color shade_color(alg_color c, float factor) {
    return alg_color{
        static_cast<uint8_t>(std::clamp(static_cast<float>(c.r) * factor, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(static_cast<float>(c.g) * factor, 0.0f, 255.0f)),
        static_cast<uint8_t>(std::clamp(static_cast<float>(c.b) * factor, 0.0f, 255.0f)),
        c.a,
    };
}

/// CAxis 风格自动“友好”刻度上限与步长（1-2-5 序列）
void compute_nice_axis(float raw_max, int32_t target_ticks, float& nice_max, float& step) {
    const float v = raw_max > 0.0f ? raw_max : 10.0f;
    const float raw_step = v / static_cast<float>(std::max(2, target_ticks));
    const float exp10 = std::pow(10.0f, std::floor(std::log10(raw_step)));
    const float norm = raw_step / exp10;
    float mult = 1.0f;
    if (norm <= 1.0f) mult = 1.0f;
    else if (norm <= 2.0f) mult = 2.0f;
    else if (norm <= 5.0f) mult = 5.0f;
    else mult = 10.0f;
    step = mult * exp10;
    nice_max = std::ceil(v / step) * step;
}

// 一、2D / 3D 饼图与环形图 (algui.pie_chart)
struct PieSlice {
    std::string label;
    float       value = 0.0f;
    alg_color   color{58, 123, 213, 255};
};

struct PieChartState {
    uint32_t              magic       = 0;
    std::vector<PieSlice> slices;
    float                 donut_ratio = 0.0f;
    float                 depth_3d    = 0.0f;
    int32_t               explode_idx = -1;
    float                 explode_px  = 0.0f;
    int32_t               label_mode  = ALGUI_PIE_LABEL_PERCENT;
    bool                  show_legend = true;
};

PieChartState* pie_of(alg_widget w) {
    return static_cast<PieChartState*>(state_of(w, kPieChartMagic));
}

int32_t ALG_CALL pie_chart_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) PieChartState{};
        s->magic = kPieChartMagic;
        return 1;
    }
    auto* s = static_cast<PieChartState*>(raw);
    if (s->magic != kPieChartMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~PieChartState();
        return 1;
    }

    if (event == ALG_WE_PAINT) {
        alg_canvas* cv = info->canvas;
        if (cv == nullptr) return 0;
        const alg_rect b = alg_widget_get_bounds(self);
        alg_canvas_fill_round_rect(cv, &b, 6.0f, alg_color{255, 255, 255, 255});
        alg_canvas_stroke_round_rect(cv, &b, 6.0f, alg_color{218, 224, 234, 255}, 1.0f);

        float total = 0.0f;
        for (const auto& sl : s->slices) {
            if (sl.value > 0.0f) total += sl.value;
        }
        if (total <= 0.0f) return 1;

        const float legend_w = s->show_legend ? std::min(78.0f, b.w * 0.28f) : 0.0f;
        const float side_pad = (s->label_mode == ALGUI_PIE_LABEL_VALUE_PERCENT)
                                   ? 48.0f
                                   : ((s->label_mode != ALGUI_PIE_LABEL_NONE) ? 34.0f : 10.0f);
        const float plot_w = std::max(36.0f, b.w - legend_w - side_pad * 2.0f);
        const float plot_h = std::max(36.0f, b.h - 28.0f - s->depth_3d);
        const float rx = std::min(plot_w * 0.44f, plot_h * 0.35f);
        const float ry = (s->depth_3d > 0.5f) ? (rx * 0.72f) : rx; // 3D 透视压扁纵轴
        const float cx = b.x + side_pad + plot_w * 0.5f;
        const float cy = b.y + 14.0f + plot_h * 0.5f;
        const float r_in = std::min(rx, ry) * std::clamp(s->donut_ratio, 0.0f, 0.82f);

        auto draw_layer = [&](float dy, float shade) {
            float deg = -90.0f;
            for (int32_t i = 0; i < static_cast<int32_t>(s->slices.size()); ++i) {
                const PieSlice& sl = s->slices[static_cast<size_t>(i)];
                if (sl.value <= 0.0f) continue;
                const float sweep = 360.0f * (sl.value / total);
                const float mid = (deg + sweep * 0.5f) * (kPi / 180.0f);
                const float ex = (i == s->explode_idx) ? (std::cos(mid) * s->explode_px) : 0.0f;
                const float ey = (i == s->explode_idx) ? (std::sin(mid) * s->explode_px) : 0.0f;
                const alg_rect rr{cx + ex - rx, cy + ey + dy - ry, rx * 2.0f, ry * 2.0f};
                alg_canvas_fill_ring_sector(cv, &rr, r_in, deg, sweep, shade_color(sl.color, shade));
                deg += sweep;
            }
        };

        // 从下向上绘制图表侧壁。
        if (s->depth_3d > 0.5f) {
            const int32_t layers = std::clamp(static_cast<int32_t>(std::ceil(s->depth_3d)), 1, 24);
            for (int32_t k = layers; k >= 1; --k) {
                const float t = static_cast<float>(k) / static_cast<float>(layers);
                draw_layer(static_cast<float>(k), 0.62f + 0.16f * (1.0f - t));
            }
        }
        // 2. 顶面扇区
        draw_layer(0.0f, 1.0f);

        // 3. 扇区间 1px 洁净分隔白线 + 数据引出标签
        float deg = -90.0f;
        for (int32_t i = 0; i < static_cast<int32_t>(s->slices.size()); ++i) {
            const PieSlice& sl = s->slices[static_cast<size_t>(i)];
            if (sl.value <= 0.0f) continue;
            const float sweep = 360.0f * (sl.value / total);
            const float mid_rad = (deg + sweep * 0.5f) * (kPi / 180.0f);
            const float ex = (i == s->explode_idx) ? (std::cos(mid_rad) * s->explode_px) : 0.0f;
            const float ey = (i == s->explode_idx) ? (std::sin(mid_rad) * s->explode_px) : 0.0f;

            // 外引线标签
            if (s->label_mode != ALGUI_PIE_LABEL_NONE && sweep >= 14.0f) {
                const float p0x = cx + ex + std::cos(mid_rad) * (rx * 0.90f);
                const float p0y = cy + ey + std::sin(mid_rad) * (ry * 0.90f);
                const float p1x = cx + ex + std::cos(mid_rad) * (rx + 9.0f);
                const float p1y = cy + ey + std::sin(mid_rad) * (ry + 8.0f);
                const bool right_side = (std::cos(mid_rad) >= 0.0f);
                const float label_guard = side_pad + 4.0f;
                const float p2x = std::clamp(p1x + (right_side ? 8.0f : -8.0f),
                                             b.x + label_guard, b.x + b.w - legend_w - label_guard);
                draw_fluent_segment(cv, p0x, p0y, p1x, p1y, 1.0f, alg_color{130, 142, 160, 220});
                draw_fluent_segment(cv, p1x, p1y, p2x, p1y, 1.0f, alg_color{130, 142, 160, 220});

                char lbuf[64];
                const float pct = (sl.value / total) * 100.0f;
                if (s->label_mode == ALGUI_PIE_LABEL_VALUE) {
                    std::snprintf(lbuf, sizeof(lbuf), "%.0f", sl.value);
                } else if (s->label_mode == ALGUI_PIE_LABEL_PERCENT) {
                    std::snprintf(lbuf, sizeof(lbuf), "%.0f%%", pct);
                } else {
                    std::snprintf(lbuf, sizeof(lbuf), "%.0f(%.0f%%)", sl.value, pct);
                }
                const alg_rect lr = right_side
                    ? alg_rect{p2x + 2.0f, p1y - 8.0f, std::max(24.0f, (b.x + b.w - legend_w) - p2x - 2.0f), 16.0f}
                    : alg_rect{b.x + 4.0f, p1y - 8.0f, std::max(24.0f, p2x - b.x - 6.0f), 16.0f};
                alg_canvas_draw_text_sized(cv, self, lbuf, &lr, alg_color{44, 52, 68, 255},
                                           right_side ? ALG_ALIGN_LEFT : ALG_ALIGN_RIGHT,
                                           ALG_VALIGN_MIDDLE, 10.0f);
            }
            deg += sweep;
        }

        // 4. 右侧图例
        if (s->show_legend) {
            const float lx = b.x + b.w - legend_w + 4.0f;
            float ly = b.y + 18.0f;
            for (const auto& sl : s->slices) {
                if (ly + 16.0f > b.y + b.h - 6.0f) break;
                const alg_rect dot{lx, ly + 3.0f, 10.0f, 10.0f};
                alg_canvas_fill_round_rect(cv, &dot, 2.5f, sl.color);
                const alg_rect tr{lx + 15.0f, ly, legend_w - 22.0f, 16.0f};
                alg_canvas_draw_text_sized(cv, self, sl.label.c_str(), &tr,
                                           alg_color{54, 62, 78, 255}, ALG_ALIGN_LEFT,
                                           ALG_VALIGN_MIDDLE, 10.5f);
                ly += 20.0f;
            }
        }
        return 1;
    }
    return 0;
}

// 二、多系列柱状图（含 CAxis 自动刻度 + 可选 3D 背景墙 DrawBackWall）
struct BarSeries {
    std::string        name;
    std::vector<float> values;
    alg_color          color{58, 123, 213, 255};
};

struct BarChartState {
    uint32_t                 magic       = 0;
    std::vector<std::string> categories;
    std::vector<BarSeries>   series;
    bool                     stacked     = false;
    float                    depth_3d    = 0.0f;
    bool                     show_values = true;
    bool                     show_legend = true;
};

BarChartState* bar_of(alg_widget w) {
    return static_cast<BarChartState*>(state_of(w, kBarChartMagic));
}

int32_t ALG_CALL bar_chart_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) BarChartState{};
        s->magic = kBarChartMagic;
        return 1;
    }
    auto* s = static_cast<BarChartState*>(raw);
    if (s->magic != kBarChartMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~BarChartState();
        return 1;
    }

    if (event == ALG_WE_PAINT) {
        alg_canvas* cv = info->canvas;
        if (cv == nullptr) return 0;
        const alg_rect b = alg_widget_get_bounds(self);
        alg_canvas_fill_round_rect(cv, &b, 6.0f, alg_color{255, 255, 255, 255});
        alg_canvas_stroke_round_rect(cv, &b, 6.0f, alg_color{218, 224, 234, 255}, 1.0f);

        const int32_t n_cat = static_cast<int32_t>(s->categories.size());
        const int32_t n_ser = static_cast<int32_t>(s->series.size());
        if (n_cat <= 0 || n_ser <= 0) return 1;

        float raw_max = 0.0f;
        for (int32_t c = 0; c < n_cat; ++c) {
            if (s->stacked) {
                float sum = 0.0f;
                for (const auto& ser : s->series) {
                    if (c < static_cast<int32_t>(ser.values.size())) sum += std::max(0.0f, ser.values[static_cast<size_t>(c)]);
                }
                raw_max = std::max(raw_max, sum);
            } else {
                for (const auto& ser : s->series) {
                    if (c < static_cast<int32_t>(ser.values.size())) raw_max = std::max(raw_max, ser.values[static_cast<size_t>(c)]);
                }
            }
        }
        float nice_max = 100.0f, step = 20.0f;
        compute_nice_axis(raw_max, 5, nice_max, step);

        const float d3 = std::clamp(s->depth_3d, 0.0f, 16.0f);
        const float dx3 = d3 * 0.72f;
        const float dy3 = -d3 * 0.58f;
        const float top_pad = s->show_legend ? 28.0f : 14.0f;
        const float left_pad = 42.0f;
        const float right_pad = 16.0f + dx3;
        const float bot_pad = 26.0f;
        const alg_rect plot{b.x + left_pad, b.y + top_pad - dy3,
                            std::max(30.0f, b.w - left_pad - right_pad),
                            std::max(30.0f, b.h - top_pad - bot_pad + dy3)};

        if (d3 > 0.5f) {
            const alg_point back_wall[4] = {
                {plot.x + dx3,          plot.y + dy3},
                {plot.x + plot.w + dx3, plot.y + dy3},
                {plot.x + plot.w + dx3, plot.y + plot.h + dy3},
                {plot.x + dx3,          plot.y + plot.h + dy3},
            };
            alg_canvas_fill_polygon(cv, back_wall, 4, alg_color{244, 247, 252, 255});
            const alg_point side_wall[4] = {
                {plot.x,       plot.y},
                {plot.x + dx3, plot.y + dy3},
                {plot.x + dx3, plot.y + plot.h + dy3},
                {plot.x,       plot.y + plot.h},
            };
            alg_canvas_fill_polygon(cv, side_wall, 4, alg_color{228, 234, 244, 255});
            const alg_point floor_wall[4] = {
                {plot.x,                plot.y + plot.h},
                {plot.x + dx3,          plot.y + plot.h + dy3},
                {plot.x + plot.w + dx3, plot.y + plot.h + dy3},
                {plot.x + plot.w,       plot.y + plot.h},
            };
            alg_canvas_fill_polygon(cv, floor_wall, 4, alg_color{218, 226, 238, 255});
        }

        // 2. Y 轴自动刻度与水平网格线
        const int32_t ticks = static_cast<int32_t>(std::round(nice_max / step));
        for (int32_t t = 0; t <= ticks; ++t) {
            const float val = step * static_cast<float>(t);
            const float frac = val / nice_max;
            const float y = plot.y + plot.h * (1.0f - frac);
            if (d3 > 0.5f) {
                draw_fluent_segment(cv, plot.x, y, plot.x + dx3, y + dy3, 1.0f,
                                    alg_color{208, 216, 228, 255});
                draw_fluent_segment(cv, plot.x + dx3, y + dy3, plot.x + plot.w + dx3, y + dy3, 1.0f,
                                    alg_color{216, 222, 234, 255});
            } else {
                draw_fluent_segment(cv, plot.x, y, plot.x + plot.w, y, 1.0f,
                                    t == 0 ? alg_color{150, 162, 180, 255}
                                           : alg_color{230, 236, 244, 255});
            }
            char tbuf[24];
            std::snprintf(tbuf, sizeof(tbuf), "%.0f", val);
            const alg_rect tr{b.x + 4.0f, y - 7.0f, left_pad - 9.0f, 14.0f};
            alg_canvas_draw_text_sized(cv, self, tbuf, &tr, alg_color{96, 106, 122, 255},
                                       ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE, 9.5f);
        }
        draw_fluent_segment(cv, plot.x, plot.y, plot.x, plot.y + plot.h, 1.2f,
                            alg_color{140, 152, 170, 255});
        draw_fluent_segment(cv, plot.x, plot.y + plot.h, plot.x + plot.w, plot.y + plot.h, 1.2f,
                            alg_color{140, 152, 170, 255});

        // 3. 柱体绘制（分组或堆叠 + 可选 3D 顶面与右侧面）
        const float group_w = plot.w / static_cast<float>(n_cat);
        for (int32_t c = 0; c < n_cat; ++c) {
            const float gx = plot.x + group_w * static_cast<float>(c);
            const float pad_g = group_w * 0.16f;
            const float inner_w = std::max(6.0f, group_w - pad_g * 2.0f);

            float stack_y = plot.y + plot.h;
            for (int32_t si = 0; si < n_ser; ++si) {
                const BarSeries& ser = s->series[static_cast<size_t>(si)];
                const float val = (c < static_cast<int32_t>(ser.values.size()))
                                      ? std::max(0.0f, ser.values[static_cast<size_t>(c)])
                                      : 0.0f;
                const float bh = (val / nice_max) * plot.h;
                float bx = gx + pad_g;
                float bw = inner_w;
                float by = plot.y + plot.h - bh;
                if (s->stacked) {
                    by = stack_y - bh;
                    stack_y = by;
                } else {
                    const float gap_b = n_ser > 1 ? 3.0f : 0.0f;
                    bw = std::max(4.0f, (inner_w - gap_b * static_cast<float>(n_ser - 1)) /
                                            static_cast<float>(n_ser));
                    bx = gx + pad_g + static_cast<float>(si) * (bw + gap_b);
                }

                if (bh > 0.5f) {
                    const alg_rect br{bx, by, bw, bh};
                    if (d3 > 0.5f) {
                        const float bdx = dx3 * 0.65f;
                        const float bdy = dy3 * 0.65f;
                        alg_canvas_fill_rect(cv, &br, ser.color);
                        const alg_point top_f[4] = {
                            {bx,           by},
                            {bx + bdx,     by + bdy},
                            {bx + bw + bdx, by + bdy},
                            {bx + bw,      by},
                        };
                        alg_canvas_fill_polygon(cv, top_f, 4, shade_color(ser.color, 1.18f));
                        const alg_point side_f[4] = {
                            {bx + bw,       by},
                            {bx + bw + bdx, by + bdy},
                            {bx + bw + bdx, by + bh + bdy},
                            {bx + bw,       by + bh},
                        };
                        alg_canvas_fill_polygon(cv, side_f, 4, shade_color(ser.color, 0.74f));
                    } else {
                        alg_canvas_fill_round_rect(cv, &br, 3.0f, ser.color);
                    }
                    if (s->show_values && !s->stacked && bh > 8.0f) {
                        char vbuf[20];
                        std::snprintf(vbuf, sizeof(vbuf), "%.0f", val);
                        const alg_rect vr{bx - 6.0f, by - 16.0f + (d3 > 0.5f ? dy3 * 0.6f : 0.0f),
                                          bw + 12.0f, 14.0f};
                        alg_canvas_draw_text_sized(cv, self, vbuf, &vr,
                                                   alg_color{54, 64, 82, 255}, ALG_ALIGN_CENTER,
                                                   ALG_VALIGN_BOTTOM, 9.5f);
                    }
                }
            }

            // X 轴类目名称
            const alg_rect cr{gx, plot.y + plot.h + 4.0f, group_w, 18.0f};
            alg_canvas_draw_text_sized(cv, self, s->categories[static_cast<size_t>(c)].c_str(),
                                       &cr, alg_color{66, 76, 92, 255}, ALG_ALIGN_CENTER,
                                       ALG_VALIGN_MIDDLE, 10.5f);
        }

        // 4. 顶部水平图例
        if (s->show_legend) {
            float lx = plot.x;
            const float ly = b.y + 8.0f;
            for (const auto& ser : s->series) {
                const alg_rect dot{lx, ly + 2.5f, 10.0f, 10.0f};
                alg_canvas_fill_round_rect(cv, &dot, 2.5f, ser.color);
                const alg_rect tr{lx + 14.0f, ly, 68.0f, 15.0f};
                alg_canvas_draw_text_sized(cv, self, ser.name.c_str(), &tr,
                                           alg_color{54, 62, 78, 255}, ALG_ALIGN_LEFT,
                                           ALG_VALIGN_MIDDLE, 10.5f);
                lx += 78.0f;
            }
        }
        return 1;
    }
    return 0;
}

} // namespace

int32_t algui_pie_chart_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_PIE_CHART;
    cls.user_data_size = sizeof(PieChartState);
    cls.flags = 0;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &pie_chart_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

int32_t algui_bar_chart_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_BAR_CHART;
    cls.user_data_size = sizeof(BarChartState);
    cls.flags = 0;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &bar_chart_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_pie_chart_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_PIE_CHART, rect);
}
void ALG_CALL algui_pie_chart_clear(alg_widget w) {
    if (auto* s = pie_of(w)) { s->slices.clear(); alg_widget_invalidate(w); }
}
int32_t ALG_CALL algui_pie_chart_add_slice(alg_widget w, const char* label_utf8, float value,
                                           alg_color color) {
    auto* s = pie_of(w);
    if (s == nullptr) return -1;
    s->slices.push_back(PieSlice{label_utf8 ? label_utf8 : "", value, color});
    alg_widget_invalidate(w);
    return static_cast<int32_t>(s->slices.size()) - 1;
}
void ALG_CALL algui_pie_chart_set_donut_ratio(alg_widget w, float ratio) {
    if (auto* s = pie_of(w)) { s->donut_ratio = ratio; alg_widget_invalidate(w); }
}
void ALG_CALL algui_pie_chart_set_depth_3d(alg_widget w, float depth_px) {
    if (auto* s = pie_of(w)) { s->depth_3d = std::max(0.0f, depth_px); alg_widget_invalidate(w); }
}
void ALG_CALL algui_pie_chart_set_explode(alg_widget w, int32_t slice_index, float offset_px) {
    if (auto* s = pie_of(w)) { s->explode_idx = slice_index; s->explode_px = offset_px; alg_widget_invalidate(w); }
}
void ALG_CALL algui_pie_chart_set_label_mode(alg_widget w, int32_t mode) {
    if (auto* s = pie_of(w)) { s->label_mode = mode; alg_widget_invalidate(w); }
}
void ALG_CALL algui_pie_chart_set_show_legend(alg_widget w, int32_t show) {
    if (auto* s = pie_of(w)) { s->show_legend = (show != 0); alg_widget_invalidate(w); }
}

alg_widget ALG_CALL algui_bar_chart_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_BAR_CHART, rect);
}
void ALG_CALL algui_bar_chart_clear(alg_widget w) {
    if (auto* s = bar_of(w)) { s->categories.clear(); s->series.clear(); alg_widget_invalidate(w); }
}
void ALG_CALL algui_bar_chart_set_categories(alg_widget w, const char* const* labels_utf8,
                                             int32_t count) {
    auto* s = bar_of(w);
    if (s == nullptr) return;
    s->categories.clear();
    if (labels_utf8 && count > 0) {
        for (int32_t i = 0; i < count; ++i) s->categories.emplace_back(labels_utf8[i] ? labels_utf8[i] : "");
    }
    alg_widget_invalidate(w);
}
int32_t ALG_CALL algui_bar_chart_add_series(alg_widget w, const char* name_utf8,
                                            const float* values, int32_t count, alg_color color) {
    auto* s = bar_of(w);
    if (s == nullptr) return -1;
    BarSeries ser{};
    ser.name = name_utf8 ? name_utf8 : "";
    ser.color = color;
    if (values && count > 0) ser.values.assign(values, values + count);
    s->series.push_back(std::move(ser));
    alg_widget_invalidate(w);
    return static_cast<int32_t>(s->series.size()) - 1;
}
void ALG_CALL algui_bar_chart_set_stacked(alg_widget w, int32_t stacked) {
    if (auto* s = bar_of(w)) { s->stacked = (stacked != 0); alg_widget_invalidate(w); }
}
void ALG_CALL algui_bar_chart_set_depth_3d(alg_widget w, float depth_px) {
    if (auto* s = bar_of(w)) { s->depth_3d = std::max(0.0f, depth_px); alg_widget_invalidate(w); }
}
void ALG_CALL algui_bar_chart_set_show_values(alg_widget w, int32_t show) {
    if (auto* s = bar_of(w)) { s->show_values = (show != 0); alg_widget_invalidate(w); }
}
void ALG_CALL algui_bar_chart_set_show_legend(alg_widget w, int32_t show) {
    if (auto* s = bar_of(w)) { s->show_legend = (show != 0); alg_widget_invalidate(w); }
}

} // extern "C"
