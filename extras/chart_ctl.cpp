#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// 一、环形进度

static constexpr uint32_t kCircleMagic = 0x43505221u;   // 'CPR!'

struct CircleProgressState {
    uint32_t magic = 0;
    float value = 0.0f;          ///< 当前值（与 range 一起决定角度）
    float range = 100.0f;        ///< 满值（<=0 视为 1）
    // 默认环厚为短边的八分之一。
    algui_circle_progress_value_fn on_change = nullptr;
    void* change_user = nullptr;
};

static CircleProgressState* circle_of(alg_widget widget) {
    return static_cast<CircleProgressState*>(state_of(widget, kCircleMagic));
}

/// 归一化进度（0..1）。range <= 0 视为 1（避免除零）。
static float circle_frac(const CircleProgressState& s) {
    const float r = s.range > 0.0f ? s.range : 1.0f;
    float f = s.value / r;
    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    return f;
}

static int32_t ALG_CALL circle_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                           void* /*user*/) {
    // 初始化前还没有可校验的实例标记。
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    auto* s = static_cast<CircleProgressState*>(raw);
    if (event != ALG_WE_INIT && s->magic != kCircleMagic) return 0;

    switch (event) {
        case ALG_WE_INIT:
            s->magic = kCircleMagic;
            s->value = 0.0f;
            s->range = 100.0f;
            s->on_change = nullptr;
            s->change_user = nullptr;
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect b = alg_widget_get_bounds(self);
            const float half = std::fmin(b.w, b.h) * 0.5f;
            if (half <= 1.0f) return 0;
            float th = style_num(self, ALGUI_STYLE_CIRCLE_THICKNESS, half * 0.25f);
            if (th < 1.0f) th = 1.0f;
            if (th > half - 1.0f) th = half - 1.0f;
            const float cx = b.x + b.w * 0.5f;
            const float cy = b.y + b.h * 0.5f;
            const alg_color track = alg_widget_style_color(self, ALGUI_STYLE_CIRCLE_TRACK,
                                                           alg_color{226, 230, 236, 255},
                                                           ALG_STYLE_ANY_STATE);
            const alg_color fill = alg_widget_style_color(self, ALGUI_STYLE_CIRCLE_FILL,
                                                          alg_color{58, 123, 213, 255},
                                                          ALG_STYLE_ANY_STATE);
            const float r_out = half;
            const float r_in = half - th;
            const alg_rect ring_rect{cx - r_out, cy - r_out, r_out * 2.0f, r_out * 2.0f};
            // 从十二点方向顺时针绘制。
            const float start = -90.0f;
            const float frac = circle_frac(*s);
            // 轨道：单路径整圈真圆弧（零接缝）
            if (track.a > 0) {
                alg_canvas_fill_ring_sector(canvas, &ring_rect, r_in, start, 360.0f, track);
            }
            if (fill.a > 0 && frac > 0.0f) {
                alg_canvas_fill_ring_sector(canvas, &ring_rect, r_in, start, 360.0f * frac, fill);
            }
            {
                // 先确定字号，再根据实际文字尺寸居中。
                const float fsize = style_num(self, ALGUI_STYLE_CIRCLE_TEXT_SIZE, 13.0f);
                const alg_color tc = alg_widget_style_color(self, ALGUI_STYLE_CIRCLE_TEXT,
                                                            alg_color{48, 54, 62, 255},
                                                            ALG_STYLE_ANY_STATE);
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%d%%",
                              static_cast<int32_t>(frac * 100.0f + 0.5f));
                const alg_rect tr{b.x, b.y, b.w, b.h};
                alg_canvas_draw_text_sized(canvas, self, buf, &tr, tc, ALG_ALIGN_CENTER,
                                           ALG_VALIGN_MIDDLE, fsize);
            }
            return 1;
        }

        default:
            return 0;
    }
}

// 二、折线图

static constexpr uint32_t kLineMagic = 0x4C434821u;   // 'LCH!'
static constexpr int32_t kLineMaxPoints = 256;

struct LineChartState {
    uint32_t magic = 0;
    float values[kLineMaxPoints] = {};   ///< 数据（POD 数组：状态块是裸内存，构造不跑）
    int32_t count = 0;
    float vmin = 0.0f;
    float vmax = 100.0f;
    int32_t show_points = 1;             ///< 1 = 每个数据点画一个小方块
    algui_line_chart_change_fn on_change = nullptr;
    void* change_user = nullptr;
};

static LineChartState* line_of(alg_widget widget) {
    return static_cast<LineChartState*>(state_of(widget, kLineMagic));
}

static int32_t ALG_CALL line_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                         void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    auto* s = static_cast<LineChartState*>(raw);
    if (event != ALG_WE_INIT && s->magic != kLineMagic) return 0;

    switch (event) {
        case ALG_WE_INIT:
            s->magic = kLineMagic;
            s->count = 0;
            s->vmin = 0.0f;
            s->vmax = 100.0f;
            s->show_points = 1;
            s->on_change = nullptr;
            s->change_user = nullptr;
            // 数据数组不逐个清零：count = 0 已经表示"没有数据"（裸内存本来是 0）
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect b = alg_widget_get_bounds(self);
            if (b.w <= 2.0f || b.h <= 2.0f) return 0;
            const alg_color grid = alg_widget_style_color(self, ALGUI_STYLE_LINE_GRID,
                                                          alg_color{218, 224, 232, 255},
                                                          ALG_STYLE_ANY_STATE);
            const alg_color line_c = alg_widget_style_color(self, ALGUI_STYLE_LINE_COLOR,
                                                            alg_color{58, 123, 213, 255},
                                                            ALG_STYLE_ANY_STATE);
            const alg_color fill_c = alg_widget_style_color(self, ALGUI_STYLE_LINE_FILL,
                                                            alg_color{58, 123, 213, 40},
                                                            ALG_STYLE_ANY_STATE);
            const float pad = 4.0f;
            if (grid.a > 0 && b.h > pad * 2.0f) {
                const float plot_h = b.h - pad * 2.0f;
                for (int32_t i = 0; i <= 4; ++i) {
                    const float y =
                        std::floor(b.y + pad + plot_h * static_cast<float>(i) / 4.0f + 0.5f);
                    const alg_rect gr{b.x, y, b.w, 1.0f};
                    alg_canvas_fill_rect(canvas, &gr, grid);
                }
            }
            if (s->count < 2) return 1;          // 少于两个点画不出折线
            // 绘制和查询使用同一套坐标变换。
            auto px = [&](int32_t i) {
                float x = 0.0f, y = 0.0f;
                algui_line_chart_point_xy(self, i, &x, &y);
                return x;
            };
            auto py = [&](float /*v*/) {
                return 0.0f;   // 占位：下面一律用 point_of(i) 取 (x,y) 成对，避免 x/y 各自算
            };
            auto point_of = [&](int32_t i) {
                float x = 0.0f, y = 0.0f;
                algui_line_chart_point_xy(self, i, &x, &y);
                return alg_point{x, y};
            };
            (void)py;
            // 填充面积（折线 + 底边闭合）
            if (fill_c.a > 0) {
                std::vector<alg_point> area;
                area.reserve(static_cast<size_t>(s->count) + 2);
                for (int32_t i = 0; i < s->count; ++i) {
                    area.push_back(point_of(i));
                }
                area.push_back(alg_point{px(s->count - 1), b.y + b.h - pad});
                area.push_back(alg_point{px(0), b.y + b.h - pad});
                alg_canvas_fill_polygon(canvas, area.data(), static_cast<int32_t>(area.size()),
                                        fill_c);
            }
            // 折线：没有线段原语 ⇒ 每段用一条"细长多边形"近似
            // 宽度由 line-width 指定。
            float lw = style_num(self, ALGUI_STYLE_LINE_WIDTH, 2.0f);
            if (lw < 1.0f) lw = 1.0f;
            for (int32_t i = 0; i + 1 < s->count; ++i) {
                const alg_point p0 = point_of(i);
                const alg_point p1 = point_of(i + 1);
                const float x0 = p0.x, y0 = p0.y;
                const float x1 = p1.x, y1 = p1.y;
                const float dx = x1 - x0, dy = y1 - y0;
                const float len = std::sqrt(dx * dx + dy * dy);
                if (len <= 0.0001f) continue;
                // 法向偏移半个线宽 ⇒ 四点多边形
                const float nx = -dy / len * (lw * 0.5f);
                const float ny = dx / len * (lw * 0.5f);
                const alg_point quad[4] = {alg_point{x0 + nx, y0 + ny}, alg_point{x1 + nx, y1 + ny},
                                           alg_point{x1 - nx, y1 - ny}, alg_point{x0 - nx, y0 - ny}};
                alg_canvas_fill_polygon(canvas, quad, 4, line_c);
            }
            // 隐藏数据点时使用圆角连接线段，避免锐角处出现缺口。
            if (s->show_points == 0 && line_c.a > 0 && lw > 1.0f) {
                for (int32_t i = 1; i + 1 < s->count; ++i) {
                    const alg_point pp = point_of(i);
                    const alg_rect jr{pp.x - lw * 0.5f, pp.y - lw * 0.5f, lw, lw};
                    alg_canvas_fill_ellipse(canvas, &jr, line_c);
                }
            }
            // 数据点：小方块（fill_rect 就够，不必再用多边形）
            if (s->show_points != 0 && line_c.a > 0) {
                const float ps = lw + 2.0f;
                for (int32_t i = 0; i < s->count; ++i) {
                    const alg_point pp = point_of(i);
                    const alg_rect pr{pp.x - ps * 0.5f, pp.y - ps * 0.5f, ps, ps};
                    alg_canvas_fill_rect(canvas, &pr, line_c);
                }
            }
            return 1;
        }

        default:
            return 0;
    }
}

alg_widget ALG_CALL algui_circle_progress_create(alg_widget parent, const alg_rect* rect) {
    if (parent == 0 || rect == 0) return 0;
    return alg_widget_create_ex(parent, ALGUI_CLASS_CIRCLE_PROGRESS, rect);
}

void ALG_CALL algui_circle_progress_set(alg_widget widget, float value) {
    CircleProgressState* s = circle_of(widget);
    if (s == nullptr) return;
    const float before = s->value;
    s->value = value;
    alg_widget_invalidate(widget);
    if (s->value != before && s->on_change != nullptr) {
        s->on_change(widget, s->value, s->change_user);
    }
}

float ALG_CALL algui_circle_progress_value(alg_widget widget) {
    CircleProgressState* s = circle_of(widget);
    return s == nullptr ? 0.0f : s->value;
}

void ALG_CALL algui_circle_progress_set_range(alg_widget widget, float range) {
    CircleProgressState* s = circle_of(widget);
    if (s == nullptr) return;
    s->range = range;
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_circle_progress_range(alg_widget widget) {
    CircleProgressState* s = circle_of(widget);
    return s == nullptr ? 0.0f : s->range;
}

void ALG_CALL algui_circle_progress_on_change(alg_widget widget,
                                              algui_circle_progress_value_fn fn, void* user) {
    CircleProgressState* s = circle_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

alg_widget ALG_CALL algui_line_chart_create(alg_widget parent, const alg_rect* rect) {
    if (parent == 0 || rect == 0) return 0;
    return alg_widget_create_ex(parent, ALGUI_CLASS_LINE_CHART, rect);
}

int32_t ALG_CALL algui_line_chart_set_values(alg_widget widget, const float* values, int32_t n) {
    LineChartState* s = line_of(widget);
    if (s == nullptr) return 0;
    if (values == nullptr || n <= 0) {
        s->count = 0;
        alg_widget_invalidate(widget);
        return 0;
    }
    if (n > kLineMaxPoints) n = kLineMaxPoints;      // 上限就是状态块里的数组大小
    for (int32_t i = 0; i < n; ++i) s->values[i] = values[i];
    s->count = n;
    alg_widget_invalidate(widget);
    if (s->on_change != nullptr) s->on_change(widget, n, s->change_user);
    return n;
}

int32_t ALG_CALL algui_line_chart_count(alg_widget widget) {
    LineChartState* s = line_of(widget);
    return s == nullptr ? 0 : s->count;
}

float ALG_CALL algui_line_chart_at(alg_widget widget, int32_t index) {
    LineChartState* s = line_of(widget);
    if (s == nullptr || index < 0 || index >= s->count) return 0.0f;
    return s->values[index];
}

void ALG_CALL algui_line_chart_set_range(alg_widget widget, float vmin, float vmax) {
    LineChartState* s = line_of(widget);
    if (s == nullptr) return;
    s->vmin = vmin;
    s->vmax = vmax;
    alg_widget_invalidate(widget);
}

float ALG_CALL algui_line_chart_min(alg_widget widget) {
    LineChartState* s = line_of(widget);
    return s == nullptr ? 0.0f : s->vmin;
}

float ALG_CALL algui_line_chart_max(alg_widget widget) {
    LineChartState* s = line_of(widget);
    return s == nullptr ? 0.0f : s->vmax;
}

void ALG_CALL algui_line_chart_set_show_points(alg_widget widget, int32_t show) {
    LineChartState* s = line_of(widget);
    if (s == nullptr) return;
    s->show_points = show != 0 ? 1 : 0;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_line_chart_show_points(alg_widget widget) {
    LineChartState* s = line_of(widget);
    return s == nullptr ? 0 : s->show_points;
}

// 查询数据点在窗口中的位置。
int32_t ALG_CALL algui_line_chart_point_xy(alg_widget widget, int32_t index, float* out_x,
                                           float* out_y) {
    LineChartState* s = line_of(widget);
    if (s == nullptr || index < 0 || index >= s->count || out_x == nullptr || out_y == nullptr) {
        return 0;
    }
    const alg_rect b = alg_widget_get_bounds(widget);
    const float vspan = (s->vmax - s->vmin) != 0.0f ? (s->vmax - s->vmin) : 1.0f;
    const float pad = 4.0f;
    const float w = b.w - pad * 2.0f;
    const float h = b.h - pad * 2.0f;
    *out_x = b.x + pad + w * static_cast<float>(index) / static_cast<float>(s->count - 1);
    float t = (s->values[index] - s->vmin) / vspan;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    *out_y = b.y + pad + (1.0f - t) * h;
    return 1;
}

void ALG_CALL algui_line_chart_on_change(alg_widget widget, algui_line_chart_change_fn fn,
                                         void* user) {
    LineChartState* s = line_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

// 注册入口
int32_t algui_circle_progress_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_CIRCLE_PROGRESS;
    cls.user_data_size = static_cast<uint32_t>(sizeof(CircleProgressState));
    // 纯展示：不参与命中、不聚焦（与进度条/分组框同一处置）
    cls.flags = 0;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &circle_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

int32_t algui_line_chart_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_LINE_CHART;
    cls.user_data_size = static_cast<uint32_t>(sizeof(LineChartState));
    cls.flags = 0;                       // 纯展示
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &line_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
