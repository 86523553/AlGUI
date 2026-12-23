// ============================================================================
//  AlGUI 180 DawnUI Micro-Interactions Demo — Set 1 (ids 0..29)
//  开关与动作按钮 (Switches, Toggles & Action Buttons)
// ============================================================================

#include "micro_common.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace micro {
namespace {

inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float deg2rad(float d) { return d * (kPi / 180.0f); }

inline alg_rect rect_c(float cx, float cy, float w, float h) {
    return alg_rect{cx - w * 0.5f, cy - h * 0.5f, w, h};
}

inline alg_rect circle_r(float cx, float cy, float r) {
    return alg_rect{cx - r, cy - r, r * 2.0f, r * 2.0f};
}

inline algui::PathBuilder make_circle_path(float cx, float cy, float r) {
    const float k = r * 0.55228475f;
    algui::PathBuilder p;
    p.move_to(cx, cy - r)
     .cubic_to(cx + k, cy - r, cx + r, cy - k, cx + r, cy)
     .cubic_to(cx + r, cy + k, cx + k, cy + r, cx, cy + r)
     .cubic_to(cx - k, cy + r, cx - r, cy + k, cx - r, cy)
     .cubic_to(cx - r, cy - k, cx - k, cy - r, cx, cy - r)
     .close();
    return p;
}

inline algui::PathBuilder make_heart_path(float cx, float cy, float s) {
    algui::PathBuilder p;
    p.move_to(cx, cy + 0.85f * s)
     .cubic_to(cx - 1.15f * s, cy + 0.15f * s, cx - 1.18f * s, cy - 0.78f * s, cx - 0.52f * s, cy - 0.82f * s)
     .cubic_to(cx - 0.18f * s, cy - 0.84f * s, cx - 0.02f * s, cy - 0.55f * s, cx, cy - 0.42f * s)
     .cubic_to(cx + 0.02f * s, cy - 0.55f * s, cx + 0.18f * s, cy - 0.84f * s, cx + 0.52f * s, cy - 0.82f * s)
     .cubic_to(cx + 1.18f * s, cy - 0.78f * s, cx + 1.15f * s, cy + 0.15f * s, cx, cy + 0.85f * s)
     .close();
    return p;
}

void draw_star(alg_canvas* cv, float cx, float cy, float ro, float ri, int n, float rot_deg, alg_color col) {
    alg_point pts[24];
    const int total = (n > 12 ? 12 : n) * 2;
    for (int i = 0; i < total; ++i) {
        const float r = (i & 1) ? ri : ro;
        const float a = deg2rad(rot_deg - 90.0f + static_cast<float>(i) * (360.0f / static_cast<float>(total)));
        pts[i] = alg_point{cx + std::cos(a) * r, cy + std::sin(a) * r};
    }
    alg_canvas_fill_polygon(cv, pts, total, col);
}

void draw_burst_dots(alg_canvas* cv, float cx, float cy, float p, float r0, float r1,
                     int count, float dot_r, const alg_color* pal, int pal_n, float a_off = 0.0f) {
    if (p <= 0.01f || p >= 0.99f) return;
    const float ease = 1.0f - (1.0f - p) * (1.0f - p);
    const float alpha = 1.0f - p;
    const float rad = lerpf(r0, r1, ease);
    const float dr = dot_r * (1.0f - 0.65f * p);
    for (int i = 0; i < count; ++i) {
        const float a = deg2rad(a_off + static_cast<float>(i) * (360.0f / static_cast<float>(count)));
        const float px = cx + std::cos(a) * rad;
        const float py = cy + std::sin(a) * rad;
        const alg_rect rr = circle_r(px, py, dr);
        alg_canvas_fill_ellipse(cv, &rr, with_alpha(pal[i % pal_n], alpha));
    }
}

void draw_badge_pill(alg_canvas* cv, alg_widget owner, float cx, float cy, const char* txt,
                     alg_color bg, alg_color fg, float w = 44.0f, float h = 18.0f, float pt = 10.0f) {
    const alg_rect r = rect_c(cx, cy, w, h);
    alg_canvas_fill_round_rect(cv, &r, h * 0.5f, bg);
    alg_canvas_draw_text_sized(cv, owner, txt, &r, fg, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, pt);
}

void init_std(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.65f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.50f);
    alg_spring_init(&c.s3, 0.0f, 0.36f, 0.70f);
    alg_spring_init(&c.s4, 0.0f, 0.30f, 0.65f);
    c.mx = 0.5f;
    c.my = 0.5f;
}

void click_toggle(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, 4.5f);
    c.f1 = 0.001f;
}

void tick_decay_f1(Card& c, float dt_ms, float) {
    if (c.f1 > 0.0f && c.f1 < 1.0f) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.0017f);
    }
}

// ============================================================================
//  00 日夜切换 Day Night
// ============================================================================
void paint_00_day_night(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect track = rect_c(cx, cy, 94.0f, 44.0f);

    alg_canvas_draw_round_rect_shadow(cv, &track, 22.0f, 0.0f, 4.0f, 8.0f, 0.0f,
                                      th.dark ? rgba(0, 0, 0, 95) : rgba(0, 0, 0, 38));
    const alg_color sky_a = lerp_color(rgba(56, 178, 250), rgba(18, 25, 58), t);
    const alg_color sky_b = lerp_color(rgba(135, 214, 255), rgba(49, 46, 129), t);
    alg_canvas_fill_round_rect_gradient(cv, &track, 22.0f, sky_a, sky_b, 0);

    alg_canvas_push_clip_round_rect(cv, &track, 22.0f);
    // Day clouds drift out downward as night rises
    const float cloud_dy = t * 34.0f + std::sin(time_s * 1.4f) * 1.5f;
    const alg_color c_col = with_alpha(rgba(255, 255, 255, 230), 1.0f - t);
    const alg_rect c1 = circle_r(cx + 22.0f, cy + 16.0f + cloud_dy, 13.0f);
    const alg_rect c2 = circle_r(cx + 35.0f, cy + 19.0f + cloud_dy, 10.0f);
    const alg_rect c3 = circle_r(cx + 8.0f,  cy + 20.0f + cloud_dy, 11.0f);
    alg_canvas_fill_ellipse(cv, &c1, c_col);
    alg_canvas_fill_ellipse(cv, &c2, c_col);
    alg_canvas_fill_ellipse(cv, &c3, c_col);

    // Night stars twinkle in from above
    if (t > 0.05f) {
        const float star_dy = (1.0f - t) * -24.0f;
        const float sx[4] = {-24.0f, -12.0f, -30.0f, -4.0f};
        const float sy[4] = {-9.0f,   7.0f,   5.0f, -11.0f};
        const float sr[4] = {3.8f, 2.8f, 2.2f, 3.0f};
        for (int i = 0; i < 4; ++i) {
            const float tw = 0.65f + 0.35f * std::sin(time_s * (3.0f + static_cast<float>(i)) + static_cast<float>(i));
            draw_star(cv, cx + sx[i], cy + sy[i] + star_dy, sr[i] * tw, sr[i] * 0.38f * tw,
                      4, 0.0f, with_alpha(rgba(254, 249, 195), t));
        }
    }
    alg_canvas_pop_clip(cv);

    // Knob: sun -> cratered moon
    const float kx = lerpf(cx - 24.0f, cx + 24.0f, c.s1.value);
    const alg_rect glow = circle_r(kx, cy, 22.0f);
    alg_canvas_fill_ellipse_gradient(cv, &glow,
                                     lerp_color(rgba(253, 224, 71, 110), rgba(199, 210, 254, 95), t),
                                     rgba(255, 255, 255, 0));
    const alg_rect knob = circle_r(kx, cy, 16.0f);
    const alg_color k_col = lerp_color(rgba(251, 191, 36), rgba(226, 232, 240), t);
    alg_canvas_fill_ellipse(cv, &knob, k_col);
    if (t > 0.1f) {
        const alg_color cr = with_alpha(rgba(148, 163, 184, 155), t);
        const alg_rect m1 = circle_r(kx - 4.0f, cy - 3.0f, 3.6f);
        const alg_rect m2 = circle_r(kx + 5.0f, cy + 4.0f, 2.7f);
        const alg_rect m3 = circle_r(kx + 3.0f, cy - 6.0f, 1.9f);
        alg_canvas_fill_ellipse(cv, &m1, cr);
        alg_canvas_fill_ellipse(cv, &m2, cr);
        alg_canvas_fill_ellipse(cv, &m3, cr);
    }
    alg_canvas_stroke_round_rect(cv, &track, 22.0f, with_alpha(rgba(255, 255, 255), th.dark ? 0.16f : 0.35f), 1.2f);
}

// ============================================================================
//  01 液态开关 Gooey Toggle
// ============================================================================
void init_01(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.62f);
    alg_spring_init(&c.s2, 0.0f, 0.56f, 0.72f);
}
void click_01(Card& c, float, float) {
    c.toggled = !c.toggled;
    const float tgt = c.toggled ? 1.0f : 0.0f;
    alg_spring_set_target(&c.s1, tgt);
    alg_spring_set_target(&c.s2, tgt);
}
void paint_01_gooey(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect track = rect_c(cx, cy, 98.0f, 44.0f);

    alg_canvas_fill_round_rect(cv, &track, 22.0f, lerp_color(th.surface, rgba(16, 185, 129, 36), t));
    alg_canvas_stroke_round_rect(cv, &track, 22.0f,
                                 lerp_color(th.card_border, rgba(16, 185, 129, 190), t), 1.6f);

    const float x_lead = lerpf(cx - 26.0f, cx + 26.0f, c.s1.value);
    const float x_lag  = lerpf(cx - 26.0f, cx + 26.0f, c.s2.value);
    const float stretch = minf(1.0f, std::fabs(x_lead - x_lag) * 0.06f);
    const alg_color blob = lerp_color(rgba(100, 116, 139), rgba(16, 185, 129), t);

    const alg_layer_filter_desc gf = make_gooey_filter(5.5f);
    alg_canvas_push_filter_layer(cv, &stage, &gf);
    {
        const alg_rect d_left  = circle_r(cx - 26.0f, cy, 8.5f + (1.0f - t) * 4.5f);
        const alg_rect d_right = circle_r(cx + 26.0f, cy, 8.5f + t * 4.5f);
        const alg_rect d_lead  = circle_r(x_lead, cy, 14.5f - stretch * 1.5f);
        const alg_rect d_lag   = circle_r(x_lag, cy, 11.5f + stretch * 2.0f);
        const float mid_x = (x_lead + x_lag) * 0.5f;
        const alg_rect d_mid   = circle_r(mid_x, cy, 9.0f + std::sin(time_s * 3.0f) * 0.6f);
        alg_canvas_fill_ellipse(cv, &d_left, blob);
        alg_canvas_fill_ellipse(cv, &d_right, blob);
        alg_canvas_fill_ellipse(cv, &d_lead, blob);
        alg_canvas_fill_ellipse(cv, &d_lag, blob);
        alg_canvas_fill_ellipse(cv, &d_mid, blob);
    }
    alg_canvas_pop_layer(cv);

    // Specular glint on leading liquid sphere
    const alg_rect spec = circle_r(x_lead - 4.0f, cy - 4.5f, 3.2f);
    alg_canvas_fill_ellipse(cv, &spec, rgba(255, 255, 255, 165));
}

// ============================================================================
//  02 弹性点赞 Heart Burst
// ============================================================================
void init_02(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.42f);
    alg_spring_init(&c.s2, 0.0f, 0.25f, 0.55f);
}
void click_02(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    if (c.toggled) {
        ++c.counter;
        c.f1 = 0.001f;
        alg_spring_impulse(&c.s1, 6.0f);
    }
}
void paint_02_heart(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f - (c.counter > 0 ? 5.0f : 0.0f);
    const float t = clampf(c.s1.value, 0.0f, 1.0f);

    if (t > 0.05f) {
        const alg_rect glow = circle_r(cx, cy, 34.0f * (0.85f + 0.15f * t));
        alg_canvas_fill_ellipse_gradient(cv, &glow, with_alpha(rgba(244, 63, 94), 0.30f * t), rgba(244, 63, 94, 0));
    }
    // Expanding burst ring & particles
    if (c.toggled && c.f1 > 0.01f && c.f1 < 0.99f) {
        const float r = lerpf(12.0f, 38.0f, c.f1);
        const algui::PathBuilder ring = make_circle_path(cx, cy, r);
        stroke_path_ex(cv, ring, with_alpha(rgba(251, 113, 133), 1.0f - c.f1), 2.2f * (1.0f - c.f1));
        const alg_color pal[4] = {rgba(244, 63, 94), rgba(251, 191, 36), rgba(168, 85, 247), rgba(56, 189, 248)};
        draw_burst_dots(cv, cx, cy, c.f1, 14.0f, 44.0f, 8, 3.6f, pal, 4, 22.5f);
    }

    const float idle = 1.0f + 0.03f * std::sin(time_s * 3.2f);
    const float sc = idle * (1.0f + 0.16f * (c.s1.value - t) + (c.hovered ? 0.07f : 0.0f));
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const algui::PathBuilder hp = make_heart_path(cx, cy + 2.0f, 22.0f);
    if (t > 0.02f) {
        hp.fill(cv, with_alpha(rgba(244, 63, 94), t));
    }
    stroke_path_ex(cv, hp, lerp_color(th.muted, rgba(244, 63, 94), t), 2.4f);
    alg_canvas_pop_scale(cv);

    if (c.counter > 0) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "+%d", c.counter);
        draw_badge_pill(cv, owner, cx, cy + 31.0f, buf,
                        with_alpha(rgba(244, 63, 94), c.toggled ? 0.22f : 0.12f),
                        c.toggled ? rgba(251, 113, 133) : th.subtext, 40.0f, 16.0f, 10.0f);
    }
}

// ============================================================================
//  03 勾选生长 Check Morph
// ============================================================================
void paint_03_check(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const float r = 26.0f;

    const algui::PathBuilder ring = make_circle_path(cx, cy, r);
    stroke_path_ex(cv, ring, th.card_border, 2.2f);

    if (t > 0.01f) {
        const float fill_sc = clampf((t - 0.12f) / 0.88f, 0.0f, 1.0f);
        const alg_rect fill_r = circle_r(cx, cy, r * (0.2f + 0.8f * fill_sc));
        alg_canvas_fill_ellipse(cv, &fill_r, with_alpha(rgba(16, 185, 129), fill_sc * 0.95f));
        stroke_path_ex(cv, ring, rgba(52, 211, 153), 2.8f, 0.0f, clampf(t * 1.3f, 0.0f, 1.0f), 3.0f * t);
    }

    algui::PathBuilder chk;
    chk.move_to(cx - 10.5f, cy + 0.5f)
       .line_to(cx - 3.0f, cy + 8.5f)
       .line_to(cx + 11.5f, cy - 8.0f);

    if (t < 0.08f && c.hovered) {
        stroke_path_ex(cv, chk, with_alpha(th.muted, 0.5f), 2.8f);
    }
    if (t > 0.08f) {
        const float ct = clampf((t - 0.15f) / 0.85f, 0.0f, 1.0f);
        stroke_path_ex(cv, chk, rgba(255, 255, 255), 3.4f, 0.0f, ct, 2.5f * ct);
    }
}

// ============================================================================
//  04 垃圾桶掀盖 Trash Shake
// ============================================================================
void init_04(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.24f, 0.28f); // shake deg
    alg_spring_init(&c.s2, 0.0f, 0.26f, 0.52f); // lid deg
}
void hover_04(Card& c, bool enter, float, float) {
    if (c.f1 <= 0.0f || c.f1 >= 1.0f) {
        alg_spring_set_target(&c.s2, enter ? 14.0f : 0.0f);
    }
}
void click_04(Card& c, float, float) {
    ++c.counter;
    c.f1 = 0.001f;
    alg_spring_set_target(&c.s2, 52.0f);
    alg_spring_impulse(&c.s1, 210.0f);
}
void tick_04(Card& c, float dt_ms, float) {
    if (c.f1 > 0.0f && c.f1 < 1.0f) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.0014f);
        if (c.f1 >= 0.72f) {
            alg_spring_set_target(&c.s2, c.hovered ? 14.0f : 0.0f);
        }
    }
}
void paint_04_trash(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f + 4.0f;
    const bool active = (c.f1 > 0.01f && c.f1 < 0.99f);
    const alg_color col = active ? rgba(239, 68, 68) : (c.hovered ? rgba(248, 113, 113) : th.subtext);

    // Falling paper scrap into bin on click
    if (active && c.f1 < 0.65f) {
        const float p = c.f1 / 0.65f;
        const float py = lerpf(cy - 40.0f, cy - 2.0f, p * p);
        const alg_rect dot = circle_r(cx - 2.0f, py, 4.5f * (1.0f - 0.3f * p));
        alg_canvas_fill_ellipse(cv, &dot, with_alpha(rgba(251, 191, 36), 1.0f - 0.5f * p));
    }

    alg_canvas_push_rotation(cv, c.s1.value, cx, cy + 16.0f);
    // Bin body
    algui::PathBuilder body;
    body.move_to(cx - 15.0f, cy - 11.0f)
        .line_to(cx + 15.0f, cy - 11.0f)
        .line_to(cx + 12.0f, cy + 21.0f)
        .line_to(cx - 12.0f, cy + 21.0f)
        .close();
    body.fill(cv, with_alpha(col, 0.16f));
    stroke_path_ex(cv, body, col, 2.2f);

    // Three ribs
    for (int i = -1; i <= 1; ++i) {
        algui::PathBuilder rib;
        const float rx = cx + static_cast<float>(i) * 6.0f;
        rib.move_to(rx, cy - 5.0f).line_to(rx * 0.96f + cx * 0.04f, cy + 15.0f);
        stroke_path_ex(cv, rib, with_alpha(col, 0.8f), 1.8f);
    }

    // Hinged lid pivoting at top-right corner
    alg_canvas_push_rotation(cv, c.s2.value, cx + 17.0f, cy - 15.0f);
    algui::PathBuilder lid;
    lid.move_to(cx - 18.0f, cy - 15.0f).line_to(cx + 18.0f, cy - 15.0f);
    stroke_path_ex(cv, lid, col, 2.6f);
    algui::PathBuilder hdl;
    hdl.move_to(cx - 6.0f, cy - 15.0f).line_to(cx - 5.0f, cy - 21.0f)
       .line_to(cx + 5.0f, cy - 21.0f).line_to(cx + 6.0f, cy - 15.0f);
    stroke_path_ex(cv, hdl, col, 2.2f);
    alg_canvas_pop_rotation(cv);

    alg_canvas_pop_rotation(cv);

    if (c.counter > 0) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d", c.counter);
        draw_badge_pill(cv, owner, cx + 26.0f, cy - 22.0f, buf,
                        rgba(239, 68, 68, 220), rgba(255, 255, 255), 22.0f, 16.0f, 10.0f);
    }
}

// ============================================================================
//  05 下载进度 Download Arrow
// ============================================================================
void init_05(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.55f);
    c.seg = 0;
    c.f1 = 0.0f;
}
void click_05(Card& c, float, float) {
    if (c.seg == 0) {
        c.seg = 1;
        c.f1 = 0.0f;
        alg_spring_set_target(&c.s1, 0.0f);
    } else if (c.seg == 2) {
        c.seg = 0;
        c.f1 = 0.0f;
        alg_spring_set_target(&c.s1, 0.0f);
    }
}
void tick_05(Card& c, float dt_ms, float) {
    if (c.seg == 1) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.00085f);
        if (c.f1 >= 1.0f) {
            c.seg = 2;
            alg_spring_set_target(&c.s1, 1.0f);
            alg_spring_impulse(&c.s1, 4.5f);
        }
    }
}
void paint_05_download(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f - 4.0f;
    const float r = 25.0f;
    const float done_t = clampf(c.s1.value, 0.0f, 1.0f);

    const alg_rect bg_c = circle_r(cx, cy, r);
    alg_canvas_fill_ellipse(cv, &bg_c, lerp_color(th.surface, rgba(16, 185, 129, 42), done_t));

    const algui::PathBuilder ring = make_circle_path(cx, cy, r);
    stroke_path_ex(cv, ring, th.card_border, 2.4f);

    if (c.seg >= 1) {
        const alg_color arc_c = c.seg == 2 ? rgba(16, 185, 129) : rgba(56, 189, 248);
        stroke_path_ex(cv, ring, arc_c, 3.0f, 0.0f, c.seg == 2 ? 1.0f : maxf(0.03f, c.f1), 3.0f);
    }

    if (c.seg == 2) {
        algui::PathBuilder chk;
        chk.move_to(cx - 9.0f, cy + 1.0f).line_to(cx - 2.0f, cy + 8.0f).line_to(cx + 10.0f, cy - 7.0f);
        stroke_path_ex(cv, chk, rgba(52, 211, 153), 3.2f, 0.0f, done_t, 2.0f);
    } else {
        const float bob = (c.seg == 1) ? std::sin(time_s * 12.0f) * 3.0f : (c.hovered ? std::sin(time_s * 5.0f) * 2.0f : 0.0f);
        const alg_color ac = (c.seg == 1) ? rgba(56, 189, 248) : th.text;
        algui::PathBuilder arr;
        arr.move_to(cx, cy - 11.0f + bob).line_to(cx, cy + 5.0f + bob);
        stroke_path_ex(cv, arr, ac, 2.6f);
        algui::PathBuilder tip;
        tip.move_to(cx - 6.5f, cy - 1.0f + bob).line_to(cx, cy + 6.0f + bob).line_to(cx + 6.5f, cy - 1.0f + bob);
        stroke_path_ex(cv, tip, ac, 2.6f);
        algui::PathBuilder tray;
        tray.move_to(cx - 10.0f, cy + 10.5f).line_to(cx + 10.0f, cy + 10.5f);
        stroke_path_ex(cv, tray, with_alpha(ac, 0.75f), 2.2f);
    }

    char lbl[16];
    if (c.seg == 1) std::snprintf(lbl, sizeof(lbl), "%d%%", static_cast<int>(c.f1 * 100.0f));
    else if (c.seg == 2) std::snprintf(lbl, sizeof(lbl), "Done");
    else std::snprintf(lbl, sizeof(lbl), "Get");
    const alg_rect tr = rect_c(cx, cy + 34.0f, 70.0f, 16.0f);
    alg_canvas_draw_text_sized(cv, owner, lbl, &tr,
                               c.seg == 2 ? rgba(52, 211, 153) : (c.seg == 1 ? rgba(56, 189, 248) : th.subtext),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.5f);
}

// ============================================================================
//  06 复制成功 Copy Check
// ============================================================================
void click_06(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    c.f1 = c.toggled ? 0.001f : 0.0f;
}
void tick_06(Card& c, float dt_ms, float) {
    if (c.toggled && c.f1 > 0.0f) {
        c.f1 += dt_ms * 0.00045f;
        if (c.f1 >= 1.0f) {
            c.toggled = false;
            c.f1 = 0.0f;
            alg_spring_set_target(&c.s1, 0.0f);
        }
    }
}
void paint_06_copy(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect pill = rect_c(cx, cy, 112.0f, 40.0f);

    const alg_color bg = lerp_color(th.surface, rgba(16, 185, 129, 36), t);
    const alg_color bd = lerp_color(c.hovered ? th.accent : th.card_border, rgba(16, 185, 129, 220), t);
    alg_canvas_fill_round_rect(cv, &pill, 12.0f, bg);
    alg_canvas_stroke_round_rect(cv, &pill, 12.0f, bd, 1.6f);

    const float ix = cx - 28.0f;
    if (t < 0.5f) {
        const float a = 1.0f - t * 2.0f;
        const float sep = c.hovered ? 2.5f : 1.0f;
        const alg_rect back = rect_c(ix - sep, cy - sep, 12.0f, 14.0f);
        const alg_rect front = rect_c(ix + sep, cy + sep, 12.0f, 14.0f);
        alg_canvas_stroke_round_rect(cv, &back, 2.5f, with_alpha(th.muted, a), 1.6f);
        alg_canvas_fill_round_rect(cv, &front, 2.5f, bg);
        alg_canvas_stroke_round_rect(cv, &front, 2.5f, with_alpha(th.text, a), 1.8f);
    } else {
        const float ct = clampf((t - 0.5f) * 2.0f, 0.0f, 1.0f);
        algui::PathBuilder chk;
        chk.move_to(ix - 6.5f, cy + 0.5f).line_to(ix - 1.5f, cy + 5.5f).line_to(ix + 7.5f, cy - 5.5f);
        stroke_path_ex(cv, chk, rgba(52, 211, 153), 2.6f, 0.0f, ct, 2.0f * ct);
    }

    const alg_rect tr = alg_rect{cx - 12.0f, cy - 12.0f, 60.0f, 24.0f};
    alg_canvas_draw_text_sized(cv, owner, t > 0.5f ? "Copied!" : "Copy", &tr,
                               lerp_color(th.text, rgba(52, 211, 153), t),
                               ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 12.0f);
}

// ============================================================================
//  07 收藏书签 Bookmark Ribbon
// ============================================================================
void paint_07_bookmark(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const float bounce = c.s2.value * 0.08f;

    if (t > 0.05f) {
        const alg_rect g = circle_r(cx, cy, 34.0f);
        alg_canvas_fill_ellipse_gradient(cv, &g, with_alpha(rgba(245, 158, 11), 0.28f * t), rgba(245, 158, 11, 0));
    }

    alg_canvas_push_scale(cv, 1.0f - bounce * 0.4f, 1.0f + bounce + 0.06f * t, cx, cy - 16.0f);
    algui::PathBuilder bm;
    bm.move_to(cx - 15.0f, cy - 22.0f)
      .line_to(cx + 15.0f, cy - 22.0f)
      .line_to(cx + 15.0f, cy + 23.0f)
      .line_to(cx, cy + 12.0f)
      .line_to(cx - 15.0f, cy + 23.0f)
      .close();
    if (t > 0.02f) {
        bm.fill(cv, with_alpha(rgba(245, 158, 11), t));
    }
    stroke_path_ex(cv, bm, lerp_color(th.subtext, rgba(251, 191, 36), t), 2.4f, -1.0f, 1.0f, 2.5f * t);
    alg_canvas_pop_scale(cv);

    if (c.toggled && c.f1 > 0.01f && c.f1 < 0.99f) {
        const float p = c.f1;
        const float sp[3] = {-18.0f, 0.0f, 18.0f};
        for (int i = 0; i < 3; ++i) {
            draw_star(cv, cx + sp[i] * (0.7f + 0.5f * p), cy - 28.0f - p * 10.0f,
                      4.5f * (1.0f - p), 1.8f * (1.0f - p), 4, 0.0f,
                      with_alpha(rgba(253, 224, 71), 1.0f - p));
        }
    }
}

// ============================================================================
//  08 分享扩散 Share Burst
// ============================================================================
void paint_08_share(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const float spread = 1.0f + 0.16f * t + (c.hovered ? 0.06f : 0.0f);

    const float x0 = cx - 18.0f * spread, y0 = cy;
    const float x1 = cx + 17.0f * spread, y1 = cy - 17.0f * spread;
    const float x2 = cx + 17.0f * spread, y2 = cy + 17.0f * spread;
    const alg_color col = lerp_color(th.subtext, rgba(99, 102, 241), t);

    algui::PathBuilder e1;
    e1.move_to(x0, y0).line_to(x1, y1);
    algui::PathBuilder e2;
    e2.move_to(x0, y0).line_to(x2, y2);
    stroke_path_ex(cv, e1, with_alpha(col, 0.85f), 2.4f);
    stroke_path_ex(cv, e2, with_alpha(col, 0.85f), 2.4f);

    // Signal pulses flying outward along links
    if (c.f1 > 0.01f && c.f1 < 0.99f) {
        const float p = c.f1;
        const alg_rect p1 = circle_r(lerpf(x0, x1, p), lerpf(y0, y1, p), 3.8f);
        const alg_rect p2 = circle_r(lerpf(x0, x2, p), lerpf(y0, y2, p), 3.8f);
        alg_canvas_fill_ellipse(cv, &p1, with_alpha(rgba(165, 180, 252), 1.0f - p * 0.6f));
        alg_canvas_fill_ellipse(cv, &p2, with_alpha(rgba(165, 180, 252), 1.0f - p * 0.6f));
        const algui::PathBuilder r1 = make_circle_path(x1, y1, lerpf(6.0f, 20.0f, p));
        const algui::PathBuilder r2 = make_circle_path(x2, y2, lerpf(6.0f, 20.0f, p));
        stroke_path_ex(cv, r1, with_alpha(rgba(129, 140, 248), 1.0f - p), 1.6f);
        stroke_path_ex(cv, r2, with_alpha(rgba(129, 140, 248), 1.0f - p), 1.6f);
    }

    const float pulse = c.toggled ? (1.0f + 0.08f * std::sin(time_s * 4.5f)) : 1.0f;
    const float nx[3] = {x0, x1, x2};
    const float ny[3] = {y0, y1, y2};
    for (int i = 0; i < 3; ++i) {
        const float nr = (i == 0 ? 7.5f : 6.8f) * pulse;
        const alg_rect r = circle_r(nx[i], ny[i], nr);
        alg_canvas_fill_ellipse(cv, &r, c.toggled ? rgba(99, 102, 241) : th.surface);
        const algui::PathBuilder nc = make_circle_path(nx[i], ny[i], nr);
        stroke_path_ex(cv, nc, col, 2.2f, -1.0f, 1.0f, c.toggled ? 2.5f : 0.0f);
    }
}

// ============================================================================
//  09 静音划斜 Mute Cross
// ============================================================================
void paint_09_mute(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const float shake = std::sin(c.s2.value * 4.0f) * minf(3.0f, std::fabs(c.s2.value));
    const alg_color sp_col = lerp_color(th.accent, rgba(239, 68, 68), t);

    alg_canvas_push_translation(cv, shake, 0.0f);
    // Speaker body
    algui::PathBuilder sp;
    sp.move_to(cx - 22.0f, cy - 7.0f)
      .line_to(cx - 13.0f, cy - 7.0f)
      .line_to(cx - 2.0f,  cy - 17.0f)
      .line_to(cx - 2.0f,  cy + 17.0f)
      .line_to(cx - 13.0f, cy + 7.0f)
      .line_to(cx - 22.0f, cy + 7.0f)
      .close();
    sp.fill(cv, with_alpha(sp_col, 0.25f));
    stroke_path_ex(cv, sp, sp_col, 2.3f);

    // 3 curved sound wave arcs (fade out when muted)
    if (t < 0.95f) {
        for (int i = 0; i < 3; ++i) {
            const float r = 10.0f + static_cast<float>(i) * 7.0f;
            const float wave = 0.55f + 0.45f * std::sin(time_s * 5.0f - static_cast<float>(i) * 0.9f);
            algui::PathBuilder arc;
            arc.arc_to(circle_r(cx - 2.0f, cy, r), -48.0f, 96.0f);
            stroke_path_ex(cv, arc, with_alpha(rgba(56, 189, 248), (1.0f - t) * wave), 2.3f);
        }
    }

    // Diagonal mute slash drawn with trim
    if (t > 0.02f) {
        algui::PathBuilder slash;
        slash.move_to(cx - 22.0f, cy - 20.0f).line_to(cx + 22.0f, cy + 20.0f);
        stroke_path_ex(cv, slash, th.card_bg, 6.0f, 0.0f, t);
        stroke_path_ex(cv, slash, rgba(239, 68, 68), 3.0f, 0.0f, t, 2.5f * t);
    }
    alg_canvas_pop_translation(cv);
}

// ============================================================================
//  10 播放暂停 Play Pause Morph
// ============================================================================
void paint_10_play_pause(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect btn = rect_c(cx, cy, 56.0f, 56.0f);

    const alg_color bg = lerp_color(th.surface, rgba(59, 130, 246, 40), t);
    alg_canvas_fill_round_rect(cv, &btn, 28.0f, bg);

    if (t > 0.05f) {
        const alg_color sweep[4] = {rgba(56, 189, 248), rgba(129, 140, 248), rgba(236, 72, 153), rgba(56, 189, 248)};
        alg_canvas_stroke_round_rect_sweep(cv, &btn, 28.0f, 2.4f, nullptr, sweep, 4,
                                           std::fmod(time_s * 110.0f, 360.0f), 3.0f * t);
    } else {
        alg_canvas_stroke_round_rect(cv, &btn, 28.0f, c.hovered ? th.accent : th.card_border, 1.8f);
    }

    // Morph 2 quads from Play triangle halves -> two vertical Pause bars
    alg_canvas_push_rotation(cv, 90.0f * t, cx, cy);
    const alg_color ic = lerp_color(th.text, rgba(96, 165, 250), t);
    const alg_point p1[4] = {
        {cx + lerpf(-8.0f, -11.0f, t), cy + lerpf(-12.0f, -10.0f, t)},
        {cx + lerpf( 3.0f,  11.0f, t), cy + lerpf( -6.0f, -10.0f, t)},
        {cx + lerpf( 3.0f,  11.0f, t), cy + lerpf(  6.0f,  -3.0f, t)},
        {cx + lerpf(-8.0f, -11.0f, t), cy + lerpf( 12.0f,  -3.0f, t)}
    };
    const alg_point p2[4] = {
        {cx + lerpf( 3.0f, -11.0f, t), cy + lerpf( -6.0f,  3.0f, t)},
        {cx + lerpf(14.0f,  11.0f, t), cy + lerpf(  0.0f,  3.0f, t)},
        {cx + lerpf(14.0f,  11.0f, t), cy + lerpf(  0.0f, 10.0f, t)},
        {cx + lerpf( 3.0f, -11.0f, t), cy + lerpf(  6.0f, 10.0f, t)}
    };
    alg_canvas_fill_polygon(cv, p1, 4, ic);
    alg_canvas_fill_polygon(cv, p2, 4, ic);
    alg_canvas_pop_rotation(cv);
}

// ============================================================================
//  11 电源发光 Power Glow
// ============================================================================
void paint_11_power(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const float breath = 0.85f + 0.15f * std::sin(time_s * 3.0f);

    if (t > 0.03f) {
        const alg_rect halo = circle_r(cx, cy, 42.0f);
        alg_canvas_fill_ellipse_gradient(cv, &halo, with_alpha(rgba(16, 185, 129), 0.38f * t * breath),
                                         rgba(16, 185, 129, 0));
    }

    const alg_rect btn = circle_r(cx, cy, 27.0f);
    alg_canvas_draw_round_rect_shadow(cv, &btn, 27.0f, 0.0f, 3.0f, 7.0f, 0.0f,
                                      th.dark ? rgba(0, 0, 0, 110) : rgba(0, 0, 0, 38));
    alg_canvas_fill_ellipse(cv, &btn, lerp_color(th.surface, rgba(6, 78, 59), t * (th.dark ? 0.85f : 0.25f)));
    alg_canvas_stroke_round_rect(cv, &btn, 27.0f,
                                 lerp_color(th.card_border, rgba(52, 211, 153), t), 1.8f);

    const alg_color sym = lerp_color(th.muted, rgba(52, 211, 153), t);
    algui::PathBuilder arc;
    arc.arc_to(circle_r(cx, cy + 1.0f, 12.5f), -52.0f, 284.0f);
    stroke_path_ex(cv, arc, sym, 3.0f, -1.0f, 1.0f, 5.5f * t * breath);

    algui::PathBuilder stem;
    stem.move_to(cx, cy - 15.0f).line_to(cx, cy - 2.0f);
    stroke_path_ex(cv, stem, sym, 3.0f, -1.0f, 1.0f, 5.5f * t * breath);
}

// ============================================================================
//  12 星星弹出 Star Pop
// ============================================================================
void init_12(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.38f);
    alg_spring_init(&c.s2, 0.0f, 0.42f, 0.60f);
}
void click_12(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_set_target(&c.s2, c.toggled ? 72.0f : 0.0f);
    if (c.toggled) {
        c.f1 = 0.001f;
        alg_spring_impulse(&c.s1, 5.0f);
    }
}
void paint_12_star(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);

    if (t > 0.05f) {
        const alg_rect halo = circle_r(cx, cy, 36.0f);
        alg_canvas_fill_ellipse_gradient(cv, &halo, with_alpha(rgba(250, 204, 21), 0.32f * t), rgba(250, 204, 21, 0));
    }
    if (c.toggled && c.f1 > 0.01f && c.f1 < 0.99f) {
        const alg_color pal[3] = {rgba(250, 204, 21), rgba(251, 146, 60), rgba(254, 240, 138)};
        draw_burst_dots(cv, cx, cy, c.f1, 16.0f, 44.0f, 5, 3.8f, pal, 3, -90.0f);
    }

    const float sc = 1.0f + 0.14f * (c.s1.value - t) + (c.hovered ? 0.07f : 0.0f);
    const float wobble = c.toggled ? std::sin(time_s * 3.0f) * 3.0f : 0.0f;
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    alg_canvas_push_rotation(cv, c.s2.value + wobble, cx, cy);
    draw_star(cv, cx, cy, 24.0f, 10.5f, 5, 0.0f, lerp_color(th.card_border, rgba(250, 204, 21), t));
    if (t < 0.95f) {
        draw_star(cv, cx, cy, 19.5f, 8.2f, 5, 0.0f, with_alpha(th.card_bg, 1.0f - t));
    }
    alg_canvas_pop_rotation(cv);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  13 解锁弹跳 Lock Unlock
// ============================================================================
void paint_13_lock(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f + 7.0f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const float hop = -std::fabs(c.s2.value) * 1.4f;
    const alg_color col = lerp_color(rgba(245, 158, 11), rgba(16, 185, 129), t);

    alg_canvas_push_translation(cv, 0.0f, hop);
    // Shackle lifts & swings open around right leg
    alg_canvas_push_translation(cv, 0.0f, -7.0f * t);
    alg_canvas_push_rotation(cv, 28.0f * t, cx + 10.0f, cy - 11.0f);
    algui::PathBuilder sh;
    sh.move_to(cx - 10.0f, cy - 8.0f)
      .line_to(cx - 10.0f, cy - 18.0f)
      .cubic_to(cx - 10.0f, cy - 31.3f, cx + 10.0f, cy - 31.3f, cx + 10.0f, cy - 18.0f)
      .line_to(cx + 10.0f, cy - 8.0f);
    stroke_path_ex(cv, sh, col, 3.6f);
    alg_canvas_pop_rotation(cv);
    alg_canvas_pop_translation(cv);

    // Padlock body
    const alg_rect body = rect_c(cx, cy + 4.0f, 36.0f, 28.0f);
    alg_canvas_fill_round_rect(cv, &body, 7.0f, lerp_color(th.surface, with_alpha(col, 0.25f), t));
    alg_canvas_stroke_round_rect(cv, &body, 7.0f, col, 2.4f);

    // Keyhole
    const alg_rect kh = circle_r(cx, cy + 1.0f, 3.6f);
    alg_canvas_fill_ellipse(cv, &kh, col);
    algui::PathBuilder ks;
    ks.move_to(cx, cy + 3.0f).line_to(cx, cy + 10.0f);
    stroke_path_ex(cv, ks, col, 2.8f);
    alg_canvas_pop_translation(cv);
}

// ============================================================================
//  14 通知铃铛 Bell Ring
// ============================================================================
void init_14(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.34f, 0.18f);
    alg_spring_init(&c.s2, 0.0f, 0.40f, 0.20f);
}
void click_14(Card& c, float, float) {
    ++c.counter;
    c.f1 = 0.001f;
    alg_spring_impulse(&c.s1, 280.0f);
    alg_spring_impulse(&c.s2, -340.0f);
}
void paint_14_bell(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float ang = clampf(c.s1.value, -32.0f, 32.0f) + (c.hovered ? std::sin(time_s * 10.0f) * 4.0f : 0.0f);
    const float clap = clampf(c.s2.value * 0.15f, -7.0f, 7.0f);
    const bool ringing = (std::fabs(c.s1.value) > 1.5f || (c.f1 > 0.01f && c.f1 < 0.85f));
    const alg_color col = ringing ? rgba(251, 191, 36) : th.subtext;

    // Sound arcs on both sides while ringing
    if (c.f1 > 0.01f && c.f1 < 0.92f) {
        const float a = 1.0f - c.f1;
        for (int side = -1; side <= 1; side += 2) {
            algui::PathBuilder w1;
            w1.arc_to(circle_r(cx, cy - 2.0f, 25.0f + c.f1 * 8.0f), side > 0 ? -35.0f : 145.0f, 70.0f);
            stroke_path_ex(cv, w1, with_alpha(rgba(251, 191, 36), a), 2.0f);
        }
    }

    alg_canvas_push_rotation(cv, ang, cx, cy - 22.0f);
    // Clapper ball
    const alg_rect cl = circle_r(cx + clap, cy + 17.0f, 4.5f);
    alg_canvas_fill_ellipse(cv, &cl, col);

    // Bell dome
    algui::PathBuilder bell;
    bell.move_to(cx - 18.0f, cy + 13.0f)
        .quad_to(cx - 14.0f, cy + 8.0f, cx - 13.0f, cy - 4.0f)
        .cubic_to(cx - 13.0f, cy - 18.0f, cx + 13.0f, cy - 18.0f, cx + 13.0f, cy - 4.0f)
        .quad_to(cx + 14.0f, cy + 8.0f, cx + 18.0f, cy + 13.0f)
        .close();
    bell.fill(cv, with_alpha(col, 0.22f));
    stroke_path_ex(cv, bell, col, 2.4f);

    const alg_rect top_dot = circle_r(cx, cy - 19.0f, 2.8f);
    alg_canvas_fill_ellipse(cv, &top_dot, col);

    // Unread notification red dot
    const alg_rect badge = circle_r(cx + 12.0f, cy - 13.0f, 5.0f);
    alg_canvas_fill_ellipse(cv, &badge, rgba(239, 68, 68));
    alg_canvas_pop_rotation(cv);
}

// ============================================================================
//  15 图钉落下 Pin Drop
// ============================================================================
void paint_15_pin(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f + 16.0f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);

    // Target pad + contact shadow
    const alg_rect pad = rect_c(cx, cy + 4.0f, lerpf(22.0f, 14.0f, t), lerpf(7.0f, 4.5f, t));
    alg_canvas_fill_ellipse(cv, &pad, with_alpha(rgba(0, 0, 0), lerpf(0.14f, 0.38f, t)));

    // Impact ripple when pinned
    if (c.toggled && c.f1 > 0.01f && c.f1 < 0.99f) {
        const alg_rect rip = rect_c(cx, cy + 4.0f, lerpf(10.0f, 58.0f, c.f1), lerpf(4.0f, 18.0f, c.f1));
        alg_canvas_stroke_round_rect(cv, &rip, rip.h * 0.5f,
                                     with_alpha(rgba(244, 63, 94), 1.0f - c.f1), 1.8f);
    }

    const float lift = lerpf(-12.0f, 0.0f, t);
    const float tilt = lerpf(32.0f, 0.0f, t);
    const alg_color col = lerp_color(th.subtext, rgba(244, 63, 94), t);

    alg_canvas_push_translation(cv, 0.0f, lift);
    alg_canvas_push_rotation(cv, tilt, cx, cy + 2.0f);
    // Needle
    algui::PathBuilder ndl;
    ndl.move_to(cx, cy + 3.0f).line_to(cx, cy - 11.0f);
    stroke_path_ex(cv, ndl, th.muted, 2.4f);

    // Pushpin head
    algui::PathBuilder head;
    head.move_to(cx - 12.0f, cy - 11.0f)
        .line_to(cx + 12.0f, cy - 11.0f)
        .line_to(cx + 7.5f,  cy - 20.0f)
        .line_to(cx + 10.0f, cy - 28.0f)
        .line_to(cx - 10.0f, cy - 28.0f)
        .line_to(cx - 7.5f,  cy - 20.0f)
        .close();
    head.fill(cv, with_alpha(col, 0.30f + 0.65f * t));
    stroke_path_ex(cv, head, col, 2.0f);
    alg_canvas_pop_rotation(cv);
    alg_canvas_pop_translation(cv);
}

// ============================================================================
//  16 密码眨眼 Eye Peek
// ============================================================================
void hover_16(Card& c, bool enter, float nx, float ny) {
    if (enter) {
        c.mx = clampf(nx, 0.0f, 1.0f);
        c.my = clampf(ny, 0.0f, 1.0f);
    } else {
        c.mx = 0.5f;
        c.my = 0.5f;
    }
}
void paint_16_eye(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f); // 1 = revealed/open
    const alg_rect box = rect_c(cx, cy, 130.0f, 38.0f);

    alg_canvas_fill_round_rect(cv, &box, 10.0f, th.surface);
    alg_canvas_stroke_round_rect(cv, &box, 10.0f, c.hovered ? th.accent : th.card_border, 1.5f);

    // Password text or dots on left
    const alg_rect txt_r = alg_rect{box.x + 12.0f, box.y, 74.0f, box.h};
    if (t > 0.5f) {
        alg_canvas_draw_text_sized(cv, owner, "A9#k2X", &txt_r, th.text,
                                   ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 13.0f);
    } else {
        for (int i = 0; i < 6; ++i) {
            const alg_rect d = circle_r(box.x + 18.0f + static_cast<float>(i) * 10.5f, cy, 3.0f);
            alg_canvas_fill_ellipse(cv, &d, th.subtext);
        }
    }

    // Periodic subtle blink when open
    const float cyc = std::fmod(time_s, 3.6f);
    const float blink = (cyc > 3.44f) ? std::sin((cyc - 3.44f) / 0.16f * kPi) : 0.0f;
    const float open = maxf(0.06f, t * (1.0f - 0.92f * blink));

    const float ex = box.x + box.w - 22.0f;
    const float ew = 12.5f;
    const float eh = 9.5f * open;

    algui::PathBuilder eye;
    eye.move_to(ex - ew, cy)
       .quad_to(ex, cy - eh * 1.65f, ex + ew, cy)
       .quad_to(ex, cy + eh * 1.65f, ex - ew, cy)
       .close();
    stroke_path_ex(cv, eye, t > 0.5f ? th.accent : th.subtext, 2.0f);

    // Pupil tracks mouse slightly
    if (open > 0.22f) {
        const float px = ex + (c.mx - 0.5f) * 5.0f;
        const float py = cy + (c.my - 0.5f) * 3.0f;
        const alg_rect pup = circle_r(px, py, 3.6f * minf(1.0f, open * 1.3f));
        alg_canvas_fill_ellipse(cv, &pup, th.accent);
    }

    // Closed slash when hidden
    if (t < 0.92f) {
        algui::PathBuilder sl;
        sl.move_to(ex - 9.0f, cy - 8.5f).line_to(ex + 9.0f, cy + 8.5f);
        stroke_path_ex(cv, sl, th.muted, 2.0f, 0.0f, 1.0f - t);
    }
}

// ============================================================================
//  17 纸飞机发送 Send Plane
// ============================================================================
void click_17(Card& c, float, float) {
    if (c.f1 <= 0.0f || c.f1 >= 1.0f) {
        c.f1 = 0.001f;
        c.toggled = true;
        alg_spring_set_target(&c.s1, 1.0f);
    }
}
void tick_17(Card& c, float dt_ms, float) {
    if (c.f1 > 0.0f && c.f1 < 1.0f) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.00065f);
        if (c.f1 >= 1.0f) {
            c.toggled = false;
            c.f1 = 0.0f;
            alg_spring_set_target(&c.s1, 0.0f);
        }
    }
}
void paint_17_send(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float p = c.f1;
    const bool sent = (p > 0.45f && p < 0.96f);
    const alg_rect btn = rect_c(cx, cy, 114.0f, 40.0f);

    const alg_color bg_a = sent ? rgba(16, 185, 129) : rgba(59, 130, 246);
    const alg_color bg_b = sent ? rgba(5, 150, 105)  : rgba(99, 102, 241);
    alg_canvas_draw_round_rect_shadow(cv, &btn, 20.0f, 0.0f, 4.0f, 9.0f, 0.0f,
                                      with_alpha(bg_a, th.dark ? 0.35f : 0.25f));
    alg_canvas_fill_round_rect_gradient(cv, &btn, 20.0f, bg_a, bg_b, 1);

    const alg_rect tr = alg_rect{btn.x + 12.0f, btn.y, 64.0f, btn.h};
    alg_canvas_draw_text_sized(cv, owner, sent ? "Sent!" : "Send", &tr, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);

    // Vapor trail during flight
    float px = cx + 27.0f;
    float py = cy;
    float rot = c.hovered ? -8.0f : 0.0f;
    float alpha = 1.0f;

    if (p > 0.01f && p < 0.65f) {
        const float f = p / 0.65f;
        algui::PathBuilder trail;
        trail.move_to(cx + 22.0f, cy + 2.0f)
             .quad_to(cx + 42.0f, cy - 8.0f, cx + 62.0f, cy - 30.0f);
        const float dash[2] = {4.0f, 4.0f};
        stroke_path_ex(cv, trail, with_alpha(rgba(255, 255, 255), 1.0f - f), 1.8f,
                       maxf(0.0f, f - 0.45f), minf(1.0f, f), 0.0f, dash, 2, 0.0f);
        px = cx + 27.0f + f * 48.0f;
        py = cy - f * f * 34.0f;
        rot = -28.0f * f;
        alpha = 1.0f - clampf((f - 0.55f) / 0.45f, 0.0f, 1.0f);
    } else if (p >= 0.65f) {
        const float b = (p - 0.65f) / 0.35f;
        px = lerpf(cx + 12.0f, cx + 27.0f, b);
        alpha = b;
    }

    alg_canvas_push_rotation(cv, rot, px, py);
    algui::PathBuilder pl;
    pl.move_to(px - 9.0f, py - 6.0f)
      .line_to(px + 10.0f, py)
      .line_to(px - 9.0f, py + 7.0f)
      .line_to(px - 5.5f, py)
      .close();
    pl.fill(cv, with_alpha(rgba(255, 255, 255), alpha));
    alg_canvas_pop_rotation(cv);
}

// ============================================================================
//  18 长按确认 Hold Confirm
// ============================================================================
void click_18(Card& c, float, float) {
    if (c.toggled) {
        c.toggled = false;
        c.f1 = 0.0f;
        alg_spring_set_target(&c.s1, 0.0f);
    } else {
        c.f1 = minf(1.0f, c.f1 + 0.35f);
        if (c.f1 >= 0.99f) {
            c.toggled = true;
            alg_spring_set_target(&c.s1, 1.0f);
            alg_spring_impulse(&c.s2, 5.0f);
        }
    }
}
void tick_18(Card& c, float dt_ms, float) {
    if (c.pressed && !c.toggled) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.00125f);
        if (c.f1 >= 1.0f) {
            c.toggled = true;
            alg_spring_set_target(&c.s1, 1.0f);
            alg_spring_impulse(&c.s2, 5.5f);
        }
    } else if (!c.pressed && !c.toggled && c.f1 > 0.0f) {
        c.f1 = maxf(0.0f, c.f1 - dt_ms * 0.00055f);
    }
}
void paint_18_hold(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float prog = c.toggled ? 1.0f : c.f1;
    const float done = clampf(c.s1.value, 0.0f, 1.0f);
    const float jit = (c.pressed && !c.toggled && prog > 0.1f) ? std::sin(time_s * 55.0f) * prog * 1.8f : 0.0f;

    const alg_rect btn = rect_c(cx + jit, cy, 118.0f, 42.0f);
    alg_canvas_fill_round_rect(cv, &btn, 21.0f, th.surface);

    // Clipped progress fill bar
    if (prog > 0.005f) {
        alg_canvas_push_clip_round_rect(cv, &btn, 21.0f);
        const alg_rect fill_r = alg_rect{btn.x, btn.y, btn.w * prog, btn.h};
        alg_canvas_fill_rect(cv, &fill_r, lerp_color(rgba(249, 115, 22, 170), rgba(16, 185, 129, 215), done));
        alg_canvas_pop_clip(cv);
    }
    alg_canvas_stroke_round_rect(cv, &btn, 21.0f,
                                 lerp_color(rgba(249, 115, 22, 180), rgba(52, 211, 153), done), 1.8f);

    // Mini ring on left
    const float rx = btn.x + 22.0f;
    const algui::PathBuilder cr = make_circle_path(rx, cy, 10.0f);
    stroke_path_ex(cv, cr, with_alpha(rgba(255, 255, 255), 0.35f), 2.0f);
    if (prog > 0.01f) {
        stroke_path_ex(cv, cr, rgba(255, 255, 255), 2.4f, 0.0f, prog);
    }
    if (done > 0.3f) {
        algui::PathBuilder chk;
        chk.move_to(rx - 4.0f, cy + 0.5f).line_to(rx - 1.0f, cy + 3.5f).line_to(rx + 4.5f, cy - 3.0f);
        stroke_path_ex(cv, chk, rgba(255, 255, 255), 2.2f);
    }

    const alg_rect tr = alg_rect{btn.x + 36.0f, btn.y, btn.w - 44.0f, btn.h};
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "Confirmed" : "Hold OK", &tr,
                               prog > 0.55f ? rgba(255, 255, 255) : th.text,
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
}

// ============================================================================
//  19 彩带庆祝 Confetti Pop
// ============================================================================
void init_19(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.25f, 0.42f);
    c.f1 = 0.0f;
}
void click_19(Card& c, float, float) {
    ++c.counter;
    c.f1 = 0.001f;
    alg_spring_impulse(&c.s1, -5.5f);
}
void tick_19(Card& c, float dt_ms, float) {
    if (c.f1 > 0.0f && c.f1 < 1.0f) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.0010f);
    }
}
void paint_19_confetti(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float ox = cx - 22.0f;
    const float oy = cy + 20.0f;
    const float recoil = clampf(c.s1.value, -0.35f, 0.35f);

    // Ballistic confetti pieces (show gentle preview if never clicked yet)
    const float t = (c.f1 > 0.001f) ? c.f1 : (0.28f + 0.06f * std::sin(time_s * 2.4f));
    const float fade = (c.f1 > 0.001f) ? clampf(1.0f - maxf(0.0f, (t - 0.65f) / 0.35f), 0.0f, 1.0f) : 0.85f;
    const alg_color pal[6] = {
        rgba(244, 63, 94), rgba(250, 204, 21), rgba(52, 211, 153),
        rgba(56, 189, 248), rgba(168, 85, 247), rgba(251, 146, 60)
    };
    for (int i = 0; i < 14; ++i) {
        const float seed = static_cast<float>(i + (c.counter % 5) * 3);
        const float ang = deg2rad(-72.0f + static_cast<float>(i) * 5.2f);
        const float spd = 62.0f + static_cast<float>((i * 19) % 42);
        const float px = (ox + 16.0f) + std::cos(ang) * spd * t;
        const float py = (oy - 14.0f) + std::sin(ang) * spd * t + 52.0f * t * t;
        const float rot = seed * 37.0f + t * 340.0f;
        const alg_color col = with_alpha(pal[i % 6], fade);
        if (i % 3 == 0) {
            const alg_rect dot = circle_r(px, py, 2.8f);
            alg_canvas_fill_ellipse(cv, &dot, col);
        } else {
            alg_canvas_push_rotation(cv, rot, px, py);
            const alg_rect rc = rect_c(px, py, 6.5f, 3.0f);
            alg_canvas_fill_round_rect(cv, &rc, 1.2f, col);
            alg_canvas_pop_rotation(cv);
        }
    }

    // Party popper cone at bottom-left
    alg_canvas_push_scale(cv, 1.0f + recoil * 0.45f, 1.0f - recoil * 0.45f, ox, oy);
    algui::PathBuilder cone;
    cone.move_to(ox - 10.0f, oy + 8.0f)
        .line_to(ox + 10.0f, oy - 24.0f)
        .line_to(ox + 26.0f, oy - 8.0f)
        .close();
    cone.fill(cv, rgba(245, 158, 11));
    stroke_path_ex(cv, cone, rgba(251, 191, 36), 1.8f);

    algui::PathBuilder stripe;
    stripe.move_to(ox + 1.0f, oy - 9.0f).line_to(ox + 11.0f, oy + 1.0f);
    stroke_path_ex(cv, stripe, rgba(244, 63, 94), 3.0f);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  20 果冻按压 Jelly Press
// ============================================================================
void init_20(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.24f);
}
void click_20(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s1, 9.5f);
}
void paint_20_jelly(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float press_sq = c.pressed ? 0.14f : 0.0f;
    const float v = clampf(c.s1.value * 0.16f, -0.26f, 0.26f);
    const float sx = 1.0f + v + press_sq;
    const float sy = 1.0f - v * 0.9f - press_sq;

    alg_canvas_push_scale(cv, sx, sy, cx, cy);
    const alg_rect btn = rect_c(cx, cy, 108.0f, 44.0f);
    const alg_color c0 = c.toggled ? rgba(236, 72, 153) : rgba(139, 92, 246);
    const alg_color c1 = c.toggled ? rgba(244, 63, 94)  : rgba(236, 72, 153);
    alg_canvas_draw_round_rect_shadow(cv, &btn, 22.0f, 0.0f, 6.0f, 10.0f, 0.0f,
                                      with_alpha(c0, th.dark ? 0.40f : 0.28f));
    alg_canvas_fill_round_rect_gradient(cv, &btn, 22.0f, c0, c1, 1);

    // Glossy top highlight strip
    const alg_rect hi = rect_c(cx, cy - 11.0f, 76.0f, 8.0f);
    alg_canvas_fill_round_rect(cv, &hi, 4.0f, rgba(255, 255, 255, 70));

    alg_canvas_draw_text_sized(cv, owner, "Jelly", &btn, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.5f);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  21 磁吸胶囊 Magnetic Pill
// ============================================================================
void init_21(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.24f, 0.55f); // dx
    alg_spring_init(&c.s2, 0.0f, 0.24f, 0.55f); // dy
    alg_spring_init(&c.s3, 0.0f, 0.30f, 0.65f); // active toggle
}
void hover_21(Card& c, bool enter, float nx, float ny) {
    if (enter) {
        alg_spring_set_target(&c.s1, (clampf(nx, 0.0f, 1.0f) - 0.5f) * 30.0f);
        alg_spring_set_target(&c.s2, (clampf(ny, 0.0f, 1.0f) - 0.5f) * 20.0f);
    } else {
        alg_spring_set_target(&c.s1, 0.0f);
        alg_spring_set_target(&c.s2, 0.0f);
    }
}
void click_21(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s3, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, -45.0f);
}
void paint_21_magnetic(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float dx = clampf(c.s1.value, -18.0f, 18.0f);
    const float dy = clampf(c.s2.value, -12.0f, 12.0f);
    const float t = clampf(c.s3.value, 0.0f, 1.0f);

    // Subtle field anchor outline at center
    const alg_rect field = rect_c(cx, cy, 114.0f, 48.0f);
    alg_canvas_stroke_round_rect(cv, &field, 24.0f, with_alpha(th.card_border, 0.55f), 1.0f);

    const alg_rect pill = rect_c(cx + dx, cy + dy, 102.0f, 40.0f);
    alg_canvas_draw_round_rect_shadow(cv, &pill, 20.0f, dx * 0.15f, 5.0f + dy * 0.15f, 9.0f, 0.0f,
                                      th.dark ? rgba(0, 0, 0, 95) : rgba(0, 0, 0, 32));
    alg_canvas_fill_round_rect(cv, &pill, 20.0f, lerp_color(th.surface, rgba(99, 102, 241), t));

    const alg_color sw[4] = {rgba(56, 189, 248), rgba(168, 85, 247), rgba(236, 72, 153), rgba(56, 189, 248)};
    alg_canvas_stroke_round_rect_sweep(cv, &pill, 20.0f, c.hovered ? 2.2f : 1.4f, nullptr, sw, 4,
                                       std::fmod(time_s * 75.0f, 360.0f), c.hovered ? 2.5f : 0.0f);

    // Parallax text inside pill
    const alg_rect tr = rect_c(cx + dx * 1.25f, cy + dy * 1.25f, 90.0f, 30.0f);
    alg_canvas_draw_text_sized(cv, owner, "Magnet", &tr,
                               lerp_color(th.text, rgba(255, 255, 255), t),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
}

// ============================================================================
//  22 涟漪点击 Ripple Click
// ============================================================================
void init_22(Card& c) {
    init_std(c);
    c.input_width = [](float) { return 124.f; };
    c.input_height = [](float) { return 44.f; };
    c.f1 = 0.5f;
    c.f2 = 0.5f;
}
void click_22(Card& c, float nx, float ny) {
    c.f1 = nx;
    c.f2 = ny;
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
    ++c.counter;
}
void paint_22_ripple(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect btn = rect_c(cx, cy, c.input_width(stage.w), c.input_height(stage.h));

    alg_canvas_draw_round_rect_shadow(cv, &btn, 12.0f, 0.0f, c.hovered ? 5.0f : 3.0f, 8.0f, 0.0f,
                                      th.dark ? rgba(0, 0, 0, 90) : rgba(0, 0, 0, 30));
    alg_canvas_fill_round_rect(cv, &btn, 12.0f, th.surface);

    const float p = clampf(c.s1.value, 0.0f, 1.0f);
    if (c.counter > 0 && p < 0.99f) {
        const float rx = btn.x + c.f1 * btn.w;
        const float ry = btn.y + c.f2 * btn.h;
        alg_canvas_push_clip_round_rect(cv, &btn, 12.0f);
        const float rad = lerpf(6.0f, 118.0f, p);
        const alg_rect rr = circle_r(rx, ry, rad);
        alg_canvas_fill_ellipse_gradient(cv, &rr, with_alpha(rgba(56, 189, 248), 0.45f * (1.0f - p)),
                                         rgba(56, 189, 248, 0));
        const algui::PathBuilder ring = make_circle_path(rx, ry, rad * 0.82f);
        stroke_path_ex(cv, ring, with_alpha(rgba(125, 211, 252), 0.70f * (1.0f - p)), 1.6f);
        alg_canvas_pop_clip(cv);
    }

    alg_canvas_stroke_round_rect(cv, &btn, 12.0f, c.hovered ? rgba(56, 189, 248) : th.card_border, 1.6f);
    alg_canvas_draw_text_sized(cv, owner, "Tap Ripple", &btn, th.text,
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
}

// ============================================================================
//  23 滑动解锁 Slide Unlock
// ============================================================================
void paint_23_slide(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect track = rect_c(cx, cy, 134.0f, 40.0f);

    alg_canvas_fill_round_rect(cv, &track, 20.0f, th.surface);

    const float kx = lerpf(track.x + 20.0f, track.x + track.w - 20.0f, t);
    // Active emerald fill behind handle
    if (t > 0.01f) {
        const alg_rect fill_r = alg_rect{track.x, track.y, (kx - track.x) + 20.0f, track.h};
        alg_canvas_fill_round_rect(cv, &fill_r, 20.0f, with_alpha(rgba(16, 185, 129), 0.25f + 0.65f * t));
    }
    alg_canvas_stroke_round_rect(cv, &track, 20.0f,
                                 lerp_color(th.card_border, rgba(52, 211, 153), t), 1.5f);

    if (t < 0.45f) {
        // Shimmering guide chevrons
        for (int i = 0; i < 3; ++i) {
            const float ph = std::fmod(time_s * 2.5f + 10.0f - static_cast<float>(i) * 0.25f, 1.0f);
            const float a = (0.25f + 0.65f * maxf(0.0f, std::sin(ph * kPi))) * (1.0f - t * 2.0f);
            const float gx = cx + 6.0f + static_cast<float>(i) * 10.0f;
            algui::PathBuilder ch;
            ch.move_to(gx - 3.0f, cy - 5.0f).line_to(gx + 2.0f, cy).line_to(gx - 3.0f, cy + 5.0f);
            stroke_path_ex(cv, ch, with_alpha(th.subtext, a), 1.8f);
        }
    } else {
        const alg_rect tr = alg_rect{track.x + 12.0f, track.y, track.w - 48.0f, track.h};
        alg_canvas_draw_text_sized(cv, owner, "Unlocked", &tr, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
    }

    // Handle knob
    const alg_rect knob = circle_r(kx, cy, 16.0f);
    alg_canvas_draw_round_rect_shadow(cv, &knob, 16.0f, 0.0f, 2.0f, 5.0f, 0.0f, rgba(0, 0, 0, 75));
    alg_canvas_fill_ellipse(cv, &knob, rgba(255, 255, 255));

    if (t > 0.65f) {
        algui::PathBuilder chk;
        chk.move_to(kx - 5.0f, cy + 0.5f).line_to(kx - 1.5f, cy + 4.5f).line_to(kx + 6.0f, cy - 4.0f);
        stroke_path_ex(cv, chk, rgba(16, 185, 129), 2.4f);
    } else {
        algui::PathBuilder arr;
        arr.move_to(kx - 2.0f, cy - 5.0f).line_to(kx + 3.5f, cy).line_to(kx - 2.0f, cy + 5.0f);
        stroke_path_ex(cv, arr, rgba(59, 130, 246), 2.4f);
    }
}

// ============================================================================
//  24 指纹扫描 Fingerprint Scan
// ============================================================================
void click_24(Card& c, float, float) {
    if (c.seg == 0) {
        c.seg = 1;
        c.f1 = 0.0f;
    } else {
        c.seg = 0;
        c.f1 = 0.0f;
        alg_spring_set_target(&c.s1, 0.0f);
    }
}
void tick_24(Card& c, float dt_ms, float) {
    if (c.seg == 1) {
        c.f1 = minf(1.0f, c.f1 + dt_ms * 0.0009f);
        if (c.f1 >= 1.0f) {
            c.seg = 2;
            alg_spring_set_target(&c.s1, 1.0f);
        }
    }
}
void paint_24_fingerprint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float done = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect ring_r = circle_r(cx, cy, 30.0f);

    alg_canvas_fill_ellipse(cv, &ring_r, lerp_color(th.surface, rgba(16, 185, 129, 36), done));
    const algui::PathBuilder outer = make_circle_path(cx, cy, 30.0f);
    stroke_path_ex(cv, outer, th.card_border, 2.0f);
    if (c.seg >= 1) {
        const alg_color sc = (c.seg == 2) ? rgba(52, 211, 153) : rgba(56, 189, 248);
        stroke_path_ex(cv, outer, sc, 2.6f, 0.0f, c.seg == 2 ? 1.0f : maxf(0.05f, c.f1), 3.0f);
    }

    // Fingerprint concentric ridge arcs
    const alg_color base_r = lerp_color(th.muted, rgba(52, 211, 153), done);
    for (int i = 0; i < 5; ++i) {
        const float rr = 5.5f + static_cast<float>(i) * 4.2f;
        const float start = -155.0f + static_cast<float>((i * 23) % 35);
        const float sweep = 215.0f - static_cast<float>((i % 2) * 35);
        algui::PathBuilder arc;
        arc.arc_to(alg_rect{cx - rr, cy - rr * 1.15f, rr * 2.0f, rr * 2.30f}, start, sweep);
        const bool lit = (c.seg == 1 && c.f1 > static_cast<float>(i) * 0.18f);
        stroke_path_ex(cv, arc, lit ? rgba(56, 189, 248) : base_r, 1.8f, -1.0f, 1.0f,
                       (lit || c.seg == 2) ? 2.0f : 0.0f);
    }

    // Sweeping laser scan beam while scanning
    if (c.seg == 1) {
        const float beam_y = cy + std::sin(time_s * 7.5f) * 19.0f;
        algui::PathBuilder beam;
        beam.move_to(cx - 21.0f, beam_y).line_to(cx + 21.0f, beam_y);
        stroke_path_ex(cv, beam, rgba(56, 189, 248), 2.2f, -1.0f, 1.0f, 4.5f);
    }
}

// ============================================================================
//  25 鼓掌连击 Clap Counter
// ============================================================================
void init_25(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.24f, 0.40f); // scale pop
    alg_spring_init(&c.s2, 0.0f, 0.34f, 0.55f); // badge float
}
void click_25(Card& c, float, float) {
    ++c.counter;
    c.f1 = 0.001f;
    alg_spring_impulse(&c.s1, 6.5f);
    alg_spring_snap(&c.s2, 0.0f);
    alg_spring_set_target(&c.s2, 1.0f);
}
void paint_25_clap(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f + 6.0f;
    const float sc = 1.0f + clampf(c.s1.value * 0.15f, -0.15f, 0.25f) + (c.hovered ? 0.05f : 0.0f);

    if (c.f1 > 0.01f && c.f1 < 0.99f) {
        const alg_color pal[3] = {rgba(250, 204, 21), rgba(52, 211, 153), rgba(251, 146, 60)};
        draw_burst_dots(cv, cx, cy, c.f1, 20.0f, 44.0f, 6, 3.2f, pal, 3, -60.0f);
    }

    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect btn = circle_r(cx, cy, 24.0f);
    const bool lit = c.counter > 0;
    alg_canvas_fill_ellipse(cv, &btn, lit ? rgba(16, 185, 129, 38) : th.surface);
    alg_canvas_stroke_round_rect(cv, &btn, 24.0f, lit ? rgba(52, 211, 153) : th.card_border, 1.8f);

    // Dual stylized clapping hands
    const alg_color hc = lit ? rgba(52, 211, 153) : th.subtext;
    const float clap_rot = clampf(c.s1.value * 16.0f, -12.0f, 18.0f);
    alg_canvas_push_rotation(cv, -14.0f + clap_rot, cx - 2.0f, cy + 10.0f);
    const alg_rect h1 = rect_c(cx - 4.0f, cy + 1.0f, 11.0f, 18.0f);
    alg_canvas_fill_round_rect(cv, &h1, 5.0f, with_alpha(hc, 0.55f));
    alg_canvas_pop_rotation(cv);

    alg_canvas_push_rotation(cv, 10.0f - clap_rot, cx + 2.0f, cy + 10.0f);
    const alg_rect h2 = rect_c(cx + 3.0f, cy, 11.0f, 19.0f);
    alg_canvas_fill_round_rect(cv, &h2, 5.0f, hc);
    alg_canvas_pop_rotation(cv);

    // Tiny clap rays at top
    for (int i = -1; i <= 1; ++i) {
        const float a = deg2rad(-90.0f + static_cast<float>(i) * 32.0f);
        algui::PathBuilder ray;
        ray.move_to(cx + std::cos(a) * 13.0f, cy - 3.0f + std::sin(a) * 13.0f)
           .line_to(cx + std::cos(a) * 18.0f, cy - 3.0f + std::sin(a) * 18.0f);
        stroke_path_ex(cv, ray, rgba(250, 204, 21), 1.8f);
    }
    alg_canvas_pop_scale(cv);

    // Floating +N counter pill above
    char buf[16];
    std::snprintf(buf, sizeof(buf), "+%d", c.counter > 0 ? c.counter : 0);
    const float fy = cy - 28.0f - clampf(c.s2.value, 0.0f, 1.0f) * 8.0f;
    draw_badge_pill(cv, owner, cx, fy, buf,
                    lit ? rgba(16, 185, 129, 225) : th.surface,
                    lit ? rgba(255, 255, 255) : th.subtext, 38.0f, 18.0f, 10.5f);
}

// ============================================================================
//  26 点赞大拇指 Thumbs Up
// ============================================================================
void init_26(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.45f);
    alg_spring_init(&c.s2, 0.0f, 0.26f, 0.34f); // tilt whip
}
void click_26(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, c.toggled ? -195.0f : 90.0f);
    if (c.toggled) c.f1 = 0.001f;
}
void paint_26_thumbs(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_color col = lerp_color(th.subtext, rgba(59, 130, 246), t);

    const alg_rect bg = circle_r(cx, cy, 29.0f);
    alg_canvas_fill_ellipse(cv, &bg, lerp_color(th.surface, rgba(59, 130, 246, 36), t));
    alg_canvas_stroke_round_rect(cv, &bg, 29.0f, lerp_color(th.card_border, rgba(96, 165, 250), t), 1.5f);

    if (c.toggled && c.f1 > 0.01f && c.f1 < 0.99f) {
        const alg_color pal[2] = {rgba(96, 165, 250), rgba(147, 197, 253)};
        draw_burst_dots(cv, cx + 4.0f, cy - 10.0f, c.f1, 14.0f, 34.0f, 5, 2.8f, pal, 2, -110.0f);
    }

    const float sc = 1.0f + 0.10f * t + (c.hovered ? 0.06f : 0.0f);
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    alg_canvas_push_rotation(cv, clampf(c.s2.value, -28.0f, 22.0f), cx - 8.0f, cy + 8.0f);

    // Cuff
    const alg_rect cuff = alg_rect{cx - 16.0f, cy - 3.0f, 7.0f, 16.0f};
    alg_canvas_fill_round_rect(cv, &cuff, 2.5f, col);

    // Palm + raised thumb
    algui::PathBuilder thm;
    thm.move_to(cx - 7.0f, cy - 2.0f)
       .line_to(cx - 1.0f, cy - 15.0f)
       .quad_to(cx + 5.0f, cy - 16.0f, cx + 4.0f, cy - 8.0f)
       .line_to(cx + 3.0f, cy - 3.0f)
       .line_to(cx + 13.0f, cy - 3.0f)
       .quad_to(cx + 17.0f, cy - 3.0f, cx + 15.5f, cy + 3.0f)
       .line_to(cx + 13.5f, cy + 10.0f)
       .quad_to(cx + 12.0f, cy + 13.0f, cx + 7.0f, cy + 13.0f)
       .line_to(cx - 7.0f, cy + 13.0f)
       .close();
    thm.fill(cv, with_alpha(col, 0.25f + 0.72f * t));
    stroke_path_ex(cv, thm, col, 2.0f);

    alg_canvas_pop_rotation(cv);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  27 火焰连胜 Fire Streak
// ============================================================================
void init_27(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.45f);
    c.counter = 7;
}
void click_27(Card& c, float, float) {
    ++c.counter;
    c.f1 = 0.001f;
    alg_spring_impulse(&c.s1, 5.5f);
}
void paint_27_fire(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage, const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f - 10.0f;
    const float cy = stage.y + stage.h * 0.5f + 6.0f;
    const float surge = clampf(c.s1.value * 0.18f, -0.10f, 0.35f);
    const float sway = std::sin(time_s * 6.5f) * 2.5f;
    const float flick = 1.0f + 0.06f * std::sin(time_s * 9.5f);

    const alg_rect glow = circle_r(cx, cy - 6.0f, 32.0f * (1.0f + surge));
    alg_canvas_fill_ellipse_gradient(cv, &glow, rgba(249, 115, 22, 95), rgba(249, 115, 22, 0));

    // Rising embers on click
    if (c.f1 > 0.01f && c.f1 < 0.99f) {
        for (int i = 0; i < 5; ++i) {
            const float ex = cx + (static_cast<float>(i) - 2.0f) * 7.0f + std::sin(c.f1 * 9.0f + static_cast<float>(i)) * 3.0f;
            const float ey = cy - 12.0f - c.f1 * (26.0f + static_cast<float>(i % 3) * 8.0f);
            const alg_rect em = circle_r(ex, ey, 2.5f * (1.0f - c.f1 * 0.5f));
            alg_canvas_fill_ellipse(cv, &em, with_alpha(rgba(253, 224, 71), 1.0f - c.f1));
        }
    }

    alg_canvas_push_scale(cv, 1.0f + surge * 0.5f, (1.0f + surge) * flick, cx, cy + 16.0f);
    // Outer flame
    algui::PathBuilder f1;
    f1.move_to(cx, cy + 16.0f)
      .cubic_to(cx - 22.0f, cy + 14.0f, cx - 19.0f, cy - 10.0f, cx - 2.0f + sway, cy - 26.0f)
      .cubic_to(cx + 4.0f,  cy - 14.0f, cx + 10.0f, cy - 16.0f, cx + 12.0f - sway * 0.5f, cy - 10.0f)
      .cubic_to(cx + 21.0f, cy + 2.0f,  cx + 16.0f, cy + 16.0f, cx, cy + 16.0f)
      .close();
    f1.fill(cv, rgba(249, 115, 22));

    // Middle amber flame
    algui::PathBuilder f2;
    f2.move_to(cx, cy + 14.0f)
      .cubic_to(cx - 12.0f, cy + 12.0f, cx - 11.0f, cy - 3.0f, cx + sway * 0.6f, cy - 14.0f)
      .cubic_to(cx + 11.0f, cy - 3.0f,  cx + 12.0f, cy + 12.0f, cx, cy + 14.0f)
      .close();
    f2.fill(cv, rgba(251, 191, 36));

    // Hot white-yellow core
    const alg_rect core = rect_c(cx, cy + 7.0f, 8.0f, 11.0f);
    alg_canvas_fill_ellipse(cv, &core, rgba(254, 249, 195));
    alg_canvas_pop_scale(cv);

    // Streak counter badge
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%dd", c.counter);
    draw_badge_pill(cv, owner, cx + 32.0f, cy - 2.0f, buf,
                    rgba(249, 115, 22, 48), rgba(251, 146, 60), 38.0f, 22.0f, 12.0f);
}

// ============================================================================
//  28 电池充电 Battery Charge
// ============================================================================
void init_28(Card& c) {
    alg_spring_init(&c.s1, 0.35f, 0.45f, 0.72f);
    c.toggled = false;
    c.f1 = 0.35f;
}
void click_28(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.35f);
}
void tick_28(Card& c, float dt_ms, float) {
    if (c.toggled) {
        c.f1 += dt_ms * 0.00038f;
        if (c.f1 > 1.0f) c.f1 = 0.25f;
    } else {
        c.f1 = 0.35f;
    }
}
void paint_28_battery(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f - 3.0f;
    const float cy = stage.y + stage.h * 0.5f;
    const float lvl = c.toggled ? c.f1 : clampf(c.s1.value, 0.1f, 1.0f);
    const alg_rect body = rect_c(cx, cy, 80.0f, 40.0f);
    const alg_rect nub  = alg_rect{body.x + body.w + 2.0f, cy - 9.0f, 6.0f, 18.0f};

    const alg_color ch_col = c.toggled ? rgba(34, 197, 94) : rgba(245, 158, 11);
    if (c.toggled) {
        const alg_rect glow = rect_c(cx, cy, 94.0f, 52.0f);
        alg_canvas_fill_ellipse_gradient(cv, &glow, rgba(34, 197, 94, 52), rgba(34, 197, 94, 0));
    }

    alg_canvas_fill_round_rect(cv, &body, 8.0f, th.surface);
    alg_canvas_fill_round_rect(cv, &nub, 3.0f, c.toggled ? ch_col : th.card_border);

    // Charge interior fill
    const float pad = 4.5f;
    const float inner_w = (body.w - pad * 2.0f) * clampf(lvl, 0.14f, 1.0f);
    const alg_rect fill_r = alg_rect{body.x + pad, body.y + pad, inner_w, body.h - pad * 2.0f};
    alg_canvas_fill_round_rect_gradient(cv, &fill_r, 4.5f, ch_col,
                                        c.toggled ? rgba(16, 185, 129) : rgba(251, 191, 36), 1);

    alg_canvas_stroke_round_rect(cv, &body, 8.0f, c.toggled ? rgba(74, 222, 128) : th.card_border, 2.0f);

    // Pulsing lightning bolt when charging
    if (c.toggled) {
        const float pulse = 0.85f + 0.15f * std::sin(time_s * 6.0f);
        alg_canvas_push_scale(cv, pulse, pulse, cx, cy);
        algui::PathBuilder bolt;
        bolt.move_to(cx + 3.0f, cy - 12.0f)
            .line_to(cx - 7.0f, cy + 1.5f)
            .line_to(cx - 0.5f, cy + 1.5f)
            .line_to(cx - 3.5f, cy + 12.0f)
            .line_to(cx + 7.5f, cy - 1.5f)
            .line_to(cx + 1.0f, cy - 1.5f)
            .close();
        bolt.fill(cv, rgba(254, 240, 138));
        alg_canvas_pop_scale(cv);
    }
}

// ============================================================================
//  29 信号波纹 WiFi Signal
// ============================================================================
void init_29(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.30f, 0.65f);
    c.toggled = true; // live connected by default
}
void paint_29_wifi(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage, const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f + 18.0f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);

    // Base dot
    const alg_color base_c = lerp_color(rgba(239, 68, 68), rgba(56, 189, 248), t);
    const alg_rect dot = circle_r(cx, cy, 4.5f);
    alg_canvas_fill_ellipse(cv, &dot, base_c);

    // 3 concentric WiFi signal arcs cascading outward
    for (int i = 0; i < 3; ++i) {
        const float rr = 13.0f + static_cast<float>(i) * 11.5f;
        const float wave = 0.45f + 0.55f * maxf(0.0f, std::sin(time_s * 4.2f - static_cast<float>(i) * 0.85f));
        algui::PathBuilder arc;
        arc.arc_to(circle_r(cx, cy, rr), -134.0f, 88.0f);
        const alg_color ac = lerp_color(with_alpha(th.muted, 0.45f), with_alpha(rgba(56, 189, 248), wave), t);
        stroke_path_ex(cv, arc, ac, 3.2f, -1.0f, 1.0f, t > 0.5f ? 2.5f * wave : 0.0f);
    }

    // Diagonal disconnect slash when off
    if (t < 0.95f) {
        algui::PathBuilder sl;
        sl.move_to(cx - 22.0f, cy - 32.0f).line_to(cx + 22.0f, cy + 4.0f);
        stroke_path_ex(cv, sl, th.card_bg, 5.5f, 0.0f, 1.0f - t);
        stroke_path_ex(cv, sl, rgba(239, 68, 68), 2.8f, 0.0f, 1.0f - t);
    }
}

void push_card(std::vector<Card>& out, int32_t id, const char* zh, const char* en, const char* hint,
               void (*on_init)(Card&), void (*on_click)(Card&, float, float),
               void (*on_hover)(Card&, bool, float, float), void (*on_tick)(Card&, float, float),
               void (*on_paint)(alg_canvas*, alg_widget, const Card&, const alg_rect&, const Theme&, float)) {
    Card c{};
    c.id = id;
    c.set_id = 1;
    c.zh = zh;
    c.en = en;
    c.hint = hint;
    c.on_init = on_init;
    c.on_click = on_click;
    c.on_hover = on_hover;
    c.on_tick = on_tick;
    c.on_paint = on_paint;
    out.push_back(c);
}

} // namespace

void register_set_1(std::vector<Card>& out) {
    push_card(out,  0, "日夜切换",   "Day Night",        "点击切换昼夜",   init_std, click_toggle, nullptr,  nullptr,       paint_00_day_night);
    push_card(out,  1, "液态开关",   "Gooey Toggle",     "点击液态融合",   init_01,  click_01,     nullptr,  nullptr,       paint_01_gooey);
    push_card(out,  2, "弹性点赞",   "Heart Burst",      "点击点赞爆发",   init_02,  click_02,     nullptr,  tick_decay_f1, paint_02_heart);
    push_card(out,  3, "勾选生长",   "Check Morph",      "点击路径生长",   init_std, click_toggle, nullptr,  nullptr,       paint_03_check);
    push_card(out,  4, "垃圾桶掀盖", "Trash Shake",      "悬停/点击丢弃",  init_04,  click_04,     hover_04, tick_04,       paint_04_trash);
    push_card(out,  5, "下载进度",   "Download Arrow",   "点击模拟下载",   init_05,  click_05,     nullptr,  tick_05,       paint_05_download);
    push_card(out,  6, "复制成功",   "Copy Check",       "点击复制确认",   init_std, click_06,     nullptr,  tick_06,       paint_06_copy);
    push_card(out,  7, "收藏书签",   "Bookmark Ribbon",  "点击弹性收藏",   init_std, click_toggle, nullptr,  tick_decay_f1, paint_07_bookmark);
    push_card(out,  8, "分享扩散",   "Share Burst",      "点击信号扩散",   init_std, click_toggle, nullptr,  tick_decay_f1, paint_08_share);
    push_card(out,  9, "静音划斜",   "Mute Cross",       "点击静音斜杠",   init_std, click_toggle, nullptr,  nullptr,       paint_09_mute);
    push_card(out, 10, "播放暂停",   "Play Pause Morph", "点击几何变形",   init_std, click_toggle, nullptr,  nullptr,       paint_10_play_pause);
    push_card(out, 11, "电源发光",   "Power Glow",       "点击霓虹开关",   init_std, click_toggle, nullptr,  nullptr,       paint_11_power);
    push_card(out, 12, "星星弹出",   "Star Pop",         "点击旋转标星",   init_12,  click_12,     nullptr,  tick_decay_f1, paint_12_star);
    push_card(out, 13, "解锁弹跳",   "Lock Unlock",      "点击解锁弹起",   init_std, click_toggle, nullptr,  nullptr,       paint_13_lock);
    push_card(out, 14, "通知铃铛",   "Bell Ring",        "点击物理响铃",   init_14,  click_14,     nullptr,  tick_decay_f1, paint_14_bell);
    push_card(out, 15, "图钉落下",   "Pin Drop",         "点击钉入涟漪",   init_std, click_toggle, nullptr,  tick_decay_f1, paint_15_pin);
    push_card(out, 16, "密码眨眼",   "Eye Peek",         "点击显隐密码",   init_std, click_toggle, hover_16, nullptr,       paint_16_eye);
    push_card(out, 17, "纸飞机发送", "Send Plane",       "点击放飞发送",   init_std, click_17,     nullptr,  tick_17,       paint_17_send);
    push_card(out, 18, "长按确认",   "Hold Confirm",     "按住或连点确认", init_std, click_18,     nullptr,  tick_18,       paint_18_hold);
    push_card(out, 19, "彩带庆祝",   "Confetti Pop",     "点击礼花庆祝",   init_19,  click_19,     nullptr,  tick_19,       paint_19_confetti);
    push_card(out, 20, "果冻按压",   "Jelly Press",      "点击果冻回弹",   init_20,  click_20,     nullptr,  nullptr,       paint_20_jelly);
    push_card(out, 21, "磁吸胶囊",   "Magnetic Pill",    "悬停磁吸偏移",   init_21,  click_21,     hover_21, nullptr,       paint_21_magnetic);
    push_card(out, 22, "涟漪点击",   "Ripple Click",     "任意位置点击",   init_22,  click_22,     nullptr,  nullptr,       paint_22_ripple);
    push_card(out, 23, "滑动解锁",   "Slide Unlock",     "点击滑动解锁",   init_std, click_toggle, nullptr,  nullptr,       paint_23_slide);
    push_card(out, 24, "指纹扫描",   "Fingerprint Scan", "点击扫描认证",   init_std, click_24,     nullptr,  tick_24,       paint_24_fingerprint);
    push_card(out, 25, "鼓掌连击",   "Clap Counter",     "连击鼓掌计数",   init_25,  click_25,     nullptr,  tick_decay_f1, paint_25_clap);
    push_card(out, 26, "点赞大拇指", "Thumbs Up",        "点击大拇指赞",   init_26,  click_26,     nullptr,  tick_decay_f1, paint_26_thumbs);
    push_card(out, 27, "火焰连胜",   "Fire Streak",      "点击点燃连胜",   init_27,  click_27,     nullptr,  tick_decay_f1, paint_27_fire);
    push_card(out, 28, "电池充电",   "Battery Charge",   "点击切换充电",   init_28,  click_28,     nullptr,  tick_28,       paint_28_battery);
    push_card(out, 29, "信号波纹",   "WiFi Signal",      "点击开关信号",   init_29,  click_toggle, nullptr,  nullptr,       paint_29_wifi);
}

} // namespace micro
