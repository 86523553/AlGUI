#include "access.h"
#include "core/image.h"
#include "core/widget.h"
#include "core/window.h"
#include <cstring>
#include <vector>

using namespace algui::abi;

extern "C" {

void ALG_CALL alg_canvas_clear(alg_canvas* canvas, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas)) c->clear(to_color(color));
}

void ALG_CALL alg_canvas_fill_rect(alg_canvas* canvas, const alg_rect* rect, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_rect(to_rect(*rect), to_color(color));
    }
}

void ALG_CALL alg_canvas_fill_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius,
                                        alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_round_rect(to_rect(*rect), radius, to_color(color));
    }
}

void ALG_CALL alg_canvas_stroke_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius,
                                          alg_color color, float width) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->stroke_round_rect(to_rect(*rect), radius, to_color(color), width);
    }
}

void ALG_CALL alg_canvas_stroke_rect(alg_canvas* canvas, const alg_rect* rect, alg_color color,
                                    float width) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->stroke_rect(to_rect(*rect), to_color(color), width);
    }
}

void ALG_CALL alg_canvas_fill_round_rect_gradient(alg_canvas* canvas, const alg_rect* rect,
                                                 float radius, alg_color begin, alg_color end,
                                                 int32_t horizontal) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_round_rect_gradient(to_rect(*rect), radius, to_color(begin), to_color(end),
                                    horizontal != 0);
    }
}

void ALG_CALL alg_canvas_fill_round_rect_gradient_stops(alg_canvas* canvas, const alg_rect* rect,
                                                        float radius, const float* positions,
                                                        const alg_color* colors, int32_t n_stops,
                                                        float x0, float y0, float x1, float y1,
                                                        int32_t extend_wrap) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || rect == nullptr || positions == nullptr || colors == nullptr) return;
    if (n_stops < 2) return;                 // 契约：不做"降级成单色"这种猜测
    try {
        alg::Color stack_buf[16];
        std::vector<alg::Color> heap_buf;
        alg::Color* dst = stack_buf;
        if (n_stops > 16) {
            heap_buf.resize(static_cast<size_t>(n_stops));
            dst = heap_buf.data();
        }
        for (int32_t i = 0; i < n_stops; ++i) dst[i] = to_color(colors[i]);
        c->fill_round_rect_gradient_stops(to_rect(*rect), radius, positions, dst, n_stops,
                                          x0, y0, x1, y1, extend_wrap != 0);
    } catch (...) {
        set_global_error("alg_canvas_fill_round_rect_gradient_stops 异常");
    }
}

void ALG_CALL alg_canvas_stroke_round_rect_gradient(alg_canvas* canvas, const alg_rect* rect,
                                                    float radius, float width,
                                                    const float* positions, const alg_color* colors,
                                                    int32_t n_stops, float angle_deg,
                                                    float glow_sigma) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || rect == nullptr || colors == nullptr || n_stops < 2) return;
    try {
        alg::Color stack_buf[16];
        std::vector<alg::Color> heap_buf;
        alg::Color* dst = stack_buf;
        if (n_stops > 16) {
            heap_buf.resize(static_cast<size_t>(n_stops));
            dst = heap_buf.data();
        }
        for (int32_t i = 0; i < n_stops; ++i) dst[i] = to_color(colors[i]);
        c->stroke_round_rect_gradient(to_rect(*rect), radius, width, positions, dst, n_stops,
                                      angle_deg, glow_sigma);
    } catch (...) {
        set_global_error("alg_canvas_stroke_round_rect_gradient 异常");
    }
}

void ALG_CALL alg_canvas_stroke_round_rect_sweep(alg_canvas* canvas, const alg_rect* rect,
                                                 float radius, float width, const float* positions,
                                                 const alg_color* colors, int32_t n_stops,
                                                 float angle_deg, float glow_sigma) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || rect == nullptr || colors == nullptr || n_stops < 2) return;
    try {
        alg::Color stack_buf[16];
        std::vector<alg::Color> heap_buf;
        alg::Color* dst = stack_buf;
        if (n_stops > 16) {
            heap_buf.resize(static_cast<size_t>(n_stops));
            dst = heap_buf.data();
        }
        for (int32_t i = 0; i < n_stops; ++i) dst[i] = to_color(colors[i]);
        c->stroke_round_rect_sweep(to_rect(*rect), radius, width, positions, dst, n_stops,
                                   angle_deg, glow_sigma);
    } catch (...) {
        set_global_error("alg_canvas_stroke_round_rect_sweep 异常");
    }
}

void ALG_CALL alg_canvas_fill_ellipse(alg_canvas* canvas, const alg_rect* rect, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_ellipse(to_rect(*rect), to_color(color));
    }
}

void ALG_CALL alg_canvas_fill_ellipse_gradient(alg_canvas* canvas, const alg_rect* rect,
                                              alg_color inner, alg_color outer) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_ellipse_gradient(to_rect(*rect), to_color(inner), to_color(outer));
    }
}

void ALG_CALL alg_canvas_fill_ring_sector(alg_canvas* canvas, const alg_rect* rect, float r_in,
                                          float start_deg, float sweep_deg, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_ring_sector(to_rect(*rect), r_in, start_deg, sweep_deg, to_color(color));
    }
}

void ALG_CALL alg_canvas_fill_polygon(alg_canvas* canvas, const alg_point* points, int32_t count,
                                      alg_color color) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || points == nullptr || count < 3) return;
    try {
        alg::PointF stack_buf[32];
        std::vector<alg::PointF> heap_buf;
        alg::PointF* dst = stack_buf;
        if (count > 32) {
            heap_buf.resize(static_cast<size_t>(count));
            dst = heap_buf.data();
        }
        for (int32_t i = 0; i < count; ++i) dst[i] = alg::PointF{points[i].x, points[i].y};
        c->fill_polygon(dst, count, to_color(color));
    } catch (...) {
        set_global_error("alg_canvas_fill_polygon 异常");
    }
}

void ALG_CALL alg_canvas_push_clip_rect(alg_canvas* canvas, const alg_rect* rect) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->push_clip_rect(to_rect(*rect));
    }
}

void ALG_CALL alg_canvas_push_clip_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->push_clip_round_rect(to_rect(*rect), radius);
    }
}

void ALG_CALL alg_canvas_pop_clip(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_clip();
}

void ALG_CALL alg_canvas_fill_path(alg_canvas* canvas, const alg_path_cmd* cmds, int32_t count,
                                   alg_color color, int32_t fill_rule) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || cmds == nullptr || count <= 0) return;
    const alg::FillRule rule =
        fill_rule == ALG_FILL_EVEN_ODD ? alg::FillRule::EvenOdd : alg::FillRule::Winding;
    c->fill_path(reinterpret_cast<const alg::PathCmd*>(cmds), count, to_color(color), rule);
}

void ALG_CALL alg_canvas_stroke_path(alg_canvas* canvas, const alg_path_cmd* cmds, int32_t count,
                                     alg_color color, const alg_path_stroke_desc* desc) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || cmds == nullptr || count <= 0) return;
    alg::PathStrokeStyle st{};
    if (desc != nullptr) {
        if (desc->struct_size != 0 && desc->struct_size < sizeof(alg_path_stroke_desc)) {
            set_global_error("alg_canvas_stroke_path: struct_size 过小");
            return;
        }
        st.width = desc->width > 0.0f ? desc->width : 1.0f;
        st.cap = desc->cap == ALG_CAP_ROUND    ? alg::StrokeCap::Round
                 : desc->cap == ALG_CAP_SQUARE ? alg::StrokeCap::Square
                                               : alg::StrokeCap::Butt;
        st.join = desc->join == ALG_JOIN_ROUND   ? alg::StrokeJoin::Round
                  : desc->join == ALG_JOIN_BEVEL ? alg::StrokeJoin::Bevel
                                                 : alg::StrokeJoin::Miter;
        st.miter_limit = desc->miter_limit > 0.0f ? desc->miter_limit : 4.0f;
        st.trim_enable = desc->trim_enable != 0;
        st.trim_start = desc->trim_start;
        st.trim_end = desc->trim_end;
        st.trim_inverted = desc->trim_inverted != 0;
        st.dash_intervals = desc->dash_intervals;
        st.dash_count = desc->dash_count;
        st.dash_phase = desc->dash_phase;
        st.glow_sigma = desc->glow_sigma > 0.0f ? desc->glow_sigma : 0.0f;
    }
    c->stroke_path(reinterpret_cast<const alg::PathCmd*>(cmds), count, to_color(color), st);
}

void ALG_CALL alg_canvas_push_clip_path(alg_canvas* canvas, const alg_path_cmd* cmds, int32_t count,
                                        int32_t fill_rule) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || cmds == nullptr || count <= 0) return;
    const alg::FillRule rule =
        fill_rule == ALG_FILL_EVEN_ODD ? alg::FillRule::EvenOdd : alg::FillRule::Winding;
    c->push_clip_path(reinterpret_cast<const alg::PathCmd*>(cmds), count, rule);
}

void ALG_CALL alg_canvas_push_translation(alg_canvas* canvas, float dx, float dy) {
    if (alg::Canvas* c = as_canvas(canvas)) c->push_translation(dx, dy);
}

void ALG_CALL alg_canvas_pop_translation(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_translation();
}

void ALG_CALL alg_canvas_push_rotation(alg_canvas* canvas, float angle_deg, float cx, float cy) {
    if (alg::Canvas* c = as_canvas(canvas)) c->push_rotation(angle_deg, cx, cy);
}

void ALG_CALL alg_canvas_pop_rotation(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_rotation();
}

void ALG_CALL alg_canvas_push_scale(alg_canvas* canvas, float sx, float sy, float cx, float cy) {
    if (alg::Canvas* c = as_canvas(canvas)) c->push_scale(sx, sy, cx, cy);
}

void ALG_CALL alg_canvas_pop_scale(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_scale();
}

void ALG_CALL alg_canvas_push_skew(alg_canvas* canvas, float skew_x, float skew_y, float cx,
                                   float cy) {
    if (alg::Canvas* c = as_canvas(canvas)) c->push_skew(skew_x, skew_y, cx, cy);
}

void ALG_CALL alg_canvas_pop_skew(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_skew();
}

void ALG_CALL alg_canvas_push_perspective_3d(alg_canvas* canvas, const alg_transform_3d* desc) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || desc == nullptr) return;
    if (desc->struct_size != 0 && desc->struct_size < sizeof(alg_transform_3d)) {
        set_global_error("alg_canvas_push_perspective_3d: struct_size 过小");
        return;
    }
    alg::Transform3D t{};
    t.cx = desc->cx;
    t.cy = desc->cy;
    t.perspective = desc->perspective;
    t.rotate_x_deg = desc->rotate_x_deg;
    t.rotate_y_deg = desc->rotate_y_deg;
    t.rotate_z_deg = desc->rotate_z_deg;
    t.translate_x = desc->translate_x;
    t.translate_y = desc->translate_y;
    t.translate_z = desc->translate_z;
    c->push_perspective_3d(t);
}

void ALG_CALL alg_canvas_push_matrix_44(alg_canvas* canvas, const float row_major_16[16]) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || row_major_16 == nullptr) return;
    c->push_matrix_44(row_major_16);
}

void ALG_CALL alg_canvas_pop_transform(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_transform();
}

void ALG_CALL alg_canvas_push_opacity(alg_canvas* canvas, float alpha, const alg_rect* bounds) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr) return;
    if (bounds != nullptr) {
        const alg::RectF r = to_rect(*bounds);
        c->push_opacity(alpha, &r);
    } else {
        c->push_opacity(alpha, nullptr);
    }
}

void ALG_CALL alg_canvas_push_filter_layer(alg_canvas* canvas, const alg_rect* bounds,
                                           const alg_layer_filter_desc* desc) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || desc == nullptr) return;
    if (desc->struct_size != 0 && desc->struct_size < sizeof(alg_layer_filter_desc)) {
        set_global_error("alg_canvas_push_filter_layer: struct_size 过小");
        return;
    }
    alg::LayerFilterStyle f{};
    f.flags = desc->flags;
    f.opacity = (desc->flags & ALG_FILTER_OPACITY) != 0 ? desc->opacity : 1.0f;
    f.blur_sigma_x = desc->blur_sigma_x;
    f.blur_sigma_y = desc->blur_sigma_y;
    f.shadow_dx = desc->shadow_dx;
    f.shadow_dy = desc->shadow_dy;
    f.shadow_sigma_x = desc->shadow_sigma_x;
    f.shadow_sigma_y = desc->shadow_sigma_y;
    f.shadow_color = to_color(desc->shadow_color);
    std::memcpy(f.color_matrix, desc->color_matrix, sizeof(f.color_matrix));
    if (bounds != nullptr) {
        const alg::RectF r = to_rect(*bounds);
        c->push_filter_layer(&r, f);
    } else {
        c->push_filter_layer(nullptr, f);
    }
}

void ALG_CALL alg_canvas_pop_layer(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_layer();
}

void ALG_CALL alg_canvas_draw_round_rect_shadow(alg_canvas* canvas, const alg_rect* rect,
                                                float radius, float dx, float dy, float blur_sigma,
                                                float spread, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->draw_round_rect_shadow(to_rect(*rect), radius, dx, dy, blur_sigma, spread,
                                  to_color(color));
    }
}

void ALG_CALL alg_canvas_draw_text(alg_canvas* canvas, alg_widget owner, const char* text_utf8,
                                  const alg_rect* rect, alg_color color, alg_halign h,
                                  alg_valign v) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr || rect == nullptr) return;

    // 临时 TextStore：字体族/字号/字重/斜体取自 owner 控件的样式
    w->sync_typography();      // 样式表可能刚改过排版：测量前先落进 TextStyle
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    c->draw_text(run, to_rect(*rect), to_color(color), to_halign(h), to_valign(v));
}

int32_t ALG_CALL alg_canvas_draw_text_sized(alg_canvas* canvas, alg_widget owner,
                                           const char* text_utf8, const alg_rect* rect,
                                           alg_color color, alg_halign h, alg_valign v,
                                           float size_pt) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    // 与 alg_canvas_draw_text 逐条同样的前置条件；`size_pt <= 0` 不当成错误，
    // 而是"按 owner 字号画"（默认实现就是这么做的，返回值区分两者）。
    if (c == nullptr || w == nullptr || text_utf8 == nullptr || rect == nullptr) return 0;

    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    return c->draw_text_sized(run, to_rect(*rect), to_color(color), to_halign(h), to_valign(v),
                              size_pt)
               ? 1
               : 0;
}

int32_t ALG_CALL alg_canvas_draw_text_weighted(alg_canvas* canvas, alg_widget owner,
                                               const char* text_utf8, const alg_rect* rect,
                                               alg_color color, alg_halign h, alg_valign v,
                                               int32_t weight) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr || rect == nullptr) return 0;

    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    return c->draw_text_weighted(run, to_rect(*rect), to_color(color), to_halign(h), to_valign(v),
                                 weight)
               ? 1
               : 0;
}

int32_t ALG_CALL alg_canvas_draw_text_effect(alg_canvas* canvas, alg_widget owner,
                                             const char* text_utf8, const alg_rect* rect,
                                             alg_halign h, alg_valign v,
                                             const alg_text_effect_desc* desc) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr || rect == nullptr || desc == nullptr) {
        return 0;
    }

    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    alg::TextEffectStyle fx{};
    fx.kind               = desc->kind;
    fx.size_pt            = desc->size_pt;
    fx.weight             = desc->weight;
    fx.italic             = desc->italic != 0;
    fx.fill               = to_color(desc->fill);
    fx.fill_end           = to_color(desc->fill_end);
    fx.stroke             = to_color(desc->stroke);
    fx.stroke_width       = desc->stroke_width;
    fx.shadow             = to_color(desc->shadow);
    fx.shadow_dx          = desc->shadow_dx;
    fx.shadow_dy          = desc->shadow_dy;
    fx.extrude_steps      = desc->extrude_steps;
    fx.gradient_angle_deg = desc->gradient_angle_deg;
    return c->draw_text_effect(run, to_rect(*rect), to_halign(h), to_valign(v), fx) ? 1 : 0;
}

alg_size ALG_CALL alg_canvas_measure_text(alg_canvas* canvas, alg_widget owner,
                                         const char* text_utf8, float max_width) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr) return alg_size{0.0f, 0.0f};

    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    const alg::SizeF size = c->measure_text(run, max_width);
    return alg_size{size.w, size.h};
}

int32_t ALG_CALL alg_canvas_measure_text_lines(alg_canvas* canvas, alg_widget owner,
                                              const char* text_utf8, float max_width,
                                              int32_t* out_lines, float* out_widest) {
    if (out_lines != nullptr) *out_lines = 0;
    if (out_widest != nullptr) *out_widest = 0.0f;
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr) return 0;
    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    const alg::TextLineMetrics m = c->measure_text_lines(run, max_width);
    if (out_lines != nullptr) *out_lines = m.lines;
    if (out_widest != nullptr) *out_widest = m.widest;
    return m.lines > 0 ? 1 : 0;
}

int32_t ALG_CALL alg_canvas_text_line_starts(alg_canvas* canvas, alg_widget owner,
                                            const char* text_utf8, float max_width,
                                            int32_t* out_offsets, int32_t cap) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr) return 0;
    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    const std::vector<int32_t> starts = c->text_line_starts(run, max_width);
    if (starts.empty()) return 0;
    const int32_t n = static_cast<int32_t>(starts.size());
    if (out_offsets != nullptr && cap > 0) {
        const int32_t m = n < cap ? n : cap;
        for (int32_t i = 0; i < m; ++i) out_offsets[i] = starts[static_cast<size_t>(i)];
    }
    return n;
}

void ALG_CALL alg_canvas_draw_image(alg_canvas* canvas, alg_image image, const alg_rect* dst,
                                   uint8_t opacity) {
    alg::Canvas* c = as_canvas(canvas);
    alg::ImageResource* res = as_image(image);
    if (c == nullptr || res == nullptr || dst == nullptr) return;
    c->draw_image(*res->backend_image(), to_rect(*dst), opacity);
}

void ALG_CALL alg_canvas_draw_image_rect(alg_canvas* canvas, alg_image image, const alg_rect* dst,
                                        const alg_rect* src, uint8_t opacity) {
    alg::Canvas* c = as_canvas(canvas);
    alg::ImageResource* res = as_image(image);
    if (c == nullptr || res == nullptr || dst == nullptr) return;
    const alg::Image* backend_image = res->backend_image();
    // src 为空时使用整张图，与普通图像和九宫格绘制一致。
    const alg::RectF base = src != nullptr
                                ? to_rect(*src)
                                : alg::RectF{0.0f, 0.0f, backend_image->size().w,
                                             backend_image->size().h};
    c->draw_image_rect(*backend_image, to_rect(*dst), base, opacity);
}

/// 九宫格：把源图按 margin 切成 9 块，四角 1:1、四边单向拉伸、中心双向拉伸。
/// 放在核外层实现 —— 后端只需要会"画一块图"，不必各自实现九宫格。
void ALG_CALL alg_canvas_draw_image_nine(alg_canvas* canvas, alg_image image, const alg_rect* dst,
                                        const alg_rect* src, float margin_left, float margin_top,
                                        float margin_right, float margin_bottom, uint8_t opacity) {
    alg::Canvas* c = as_canvas(canvas);
    alg::ImageResource* res = as_image(image);
    if (c == nullptr || res == nullptr || dst == nullptr) return;

    const alg::Image* backend_image = res->backend_image();
    // 源矩形：默认整张图；给了 src 就只在那一格里切九宫格（精灵图/状态图用）
    const alg::RectF base = src != nullptr ? to_rect(*src)
                                           : alg::RectF{0.0f, 0.0f, backend_image->size().w,
                                                        backend_image->size().h};
    if (empty(base) || dst->w <= 0.0f || dst->h <= 0.0f) return;

    auto clamp_margin = [](float value, float limit) {
        if (value < 0.0f) return 0.0f;
        return value > limit ? limit : value;
    };
    const float ml = clamp_margin(margin_left, base.w - 1.0f);
    const float mt = clamp_margin(margin_top, base.h - 1.0f);
    const float mr = clamp_margin(margin_right, base.w - ml - 1.0f);
    const float mb = clamp_margin(margin_bottom, base.h - mt - 1.0f);

    // 源/目标在 x、y 方向各切两刀 → 各 4 条边界
    const float sx[4] = {base.x, base.x + ml, base.x + base.w - mr, base.x + base.w};
    const float dx[4] = {dst->x, dst->x + ml, dst->x + dst->w - mr, dst->x + dst->w};
    const float sy[4] = {base.y, base.y + mt, base.y + base.h - mb, base.y + base.h};
    const float dy[4] = {dst->y, dst->y + mt, dst->y + dst->h - mb, dst->y + dst->h};

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            const alg::RectF src_rect{sx[col], sy[row], sx[col + 1] - sx[col],
                                      sy[row + 1] - sy[row]};
            const alg::RectF dst_rect{dx[col], dy[row], dx[col + 1] - dx[col],
                                      dy[row + 1] - dy[row]};
            if (empty(src_rect) || empty(dst_rect)) continue;
            c->draw_image_rect(*backend_image, dst_rect, src_rect, opacity);
        }
    }
}

} // extern "C"
