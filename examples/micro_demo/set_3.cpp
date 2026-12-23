// ============================================================================
//  AlGUI 180 DawnUI Micro-Interactions — Set 3 (ids 60..89)
//  矢量路径与描边生长 (Vector Paths, Trim, Dash & Curves)
// ============================================================================
#include "micro_common.hpp"

namespace micro {
namespace {

using InitFn  = void (*)(Card&);
using ClickFn = void (*)(Card&, float, float);
using HoverFn = void (*)(Card&, bool, float, float);
using TickFn  = void (*)(Card&, float, float);
using PaintFn = void (*)(alg_canvas*, alg_widget, const Card&, const alg_rect&, const Theme&, float);

inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }

inline float pos_mod(float v, float m) {
    const float r = std::fmod(v, m);
    return r < 0.0f ? r + m : r;
}

inline void fill_dot(alg_canvas* cv, float x, float y, float r, alg_color col) {
    const alg_rect rc{x - r, y - r, r * 2.0f, r * 2.0f};
    alg_canvas_fill_ellipse(cv, &rc, col);
}

inline void fill_glow_dot(alg_canvas* cv, float x, float y, float r, alg_color col) {
    const alg_rect halo{x - r * 2.4f, y - r * 2.4f, r * 4.8f, r * 4.8f};
    alg_canvas_fill_ellipse_gradient(cv, &halo, with_alpha(col, 0.55f), with_alpha(col, 0.0f));
    fill_dot(cv, x, y, r, col);
}

inline void draw_seg(alg_canvas* cv, float x0, float y0, float x1, float y1,
                     alg_color col, float w, float glow = 0.0f) {
    algui::PathBuilder p;
    p.move_to(x0, y0).line_to(x1, y1);
    stroke_path_ex(cv, p, col, w, -1.0f, 1.0f, glow);
}

inline void add_round_rect_path(algui::PathBuilder& p, const alg_rect& r, float rad) {
    const float rr = minf(rad, minf(r.w, r.h) * 0.5f);
    p.move_to(r.x + rr, r.y)
     .line_to(r.x + r.w - rr, r.y)
     .quad_to(r.x + r.w, r.y, r.x + r.w, r.y + rr)
     .line_to(r.x + r.w, r.y + r.h - rr)
     .quad_to(r.x + r.w, r.y + r.h, r.x + r.w - rr, r.y + r.h)
     .line_to(r.x + rr, r.y + r.h)
     .quad_to(r.x, r.y + r.h, r.x, r.y + r.h - rr)
     .line_to(r.x, r.y + rr)
     .quad_to(r.x, r.y, r.x + rr, r.y)
     .close();
}

inline void stroke_trim_wrap(alg_canvas* cv, const algui::PathBuilder& p, alg_color col,
                             float width, float tail, float head, float glow) {
    const float h = pos_mod(head, 1.0f);
    const float len = clampf(head - tail, 0.005f, 0.995f);
    const float t = h - len;
    if (t >= 0.0f) {
        if (h > t + 0.004f) stroke_path_ex(cv, p, col, width, t, h, glow);
    } else {
        if (h > 0.004f) stroke_path_ex(cv, p, col, width, 0.0f, h, glow);
        const float w_start = 1.0f + t;
        if (1.0f > w_start + 0.004f) stroke_path_ex(cv, p, col, width, w_start, 1.0f, glow);
    }
}

inline void eval_cubic(float x0, float y0, float c1x, float c1y,
                       float c2x, float c2y, float x3, float y3,
                       float t, float& ox, float& oy) {
    const float u = 1.0f - t;
    const float u2 = u * u;
    const float t2 = t * t;
    ox = u2 * u * x0 + 3.0f * u2 * t * c1x + 3.0f * u * t2 * c2x + t2 * t * x3;
    oy = u2 * u * y0 + 3.0f * u2 * t * c1y + 3.0f * u * t2 * c2y + t2 * t * y3;
}

inline Card make_card(int32_t id, const char* zh, const char* en, const char* hint,
                      InitFn init, ClickFn click, HoverFn hover, TickFn tick, PaintFn paint) {
    Card c{};
    c.id = id;
    c.set_id = 3;
    c.zh = zh;
    c.en = en;
    c.hint = hint;
    c.on_init = init;
    c.on_click = click;
    c.on_hover = hover;
    c.on_tick = tick;
    c.on_paint = paint;
    return c;
}

// ----------------------------------------------------------------------------
// 60. 无限流光 Infinity Loop
// ----------------------------------------------------------------------------
void c60_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.35f, 0.70f);
    alg_spring_init(&c.s2, 0.0f, 0.25f, 0.45f);
    c.f1 = 0.22f;
}
void c60_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, 6.0f);
}
void c60_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    c.f1 = pos_mod(c.f1 + dt * (0.42f + 0.56f * clampf(c.s1.value, 0.0f, 1.5f)), 1.0f);
}
void c60_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float rx = 48.0f, ry = 22.0f;
    algui::PathBuilder p;
    p.move_to(cx, cy)
     .cubic_to(cx + rx * 0.52f, cy - ry * 1.45f, cx + rx, cy - ry * 0.92f, cx + rx, cy)
     .cubic_to(cx + rx, cy + ry * 0.92f, cx + rx * 0.52f, cy + ry * 1.45f, cx, cy)
     .cubic_to(cx - rx * 0.52f, cy - ry * 1.45f, cx - rx, cy - ry * 0.92f, cx - rx, cy)
     .cubic_to(cx - rx, cy + ry * 0.92f, cx - rx * 0.52f, cy + ry * 1.45f, cx, cy)
     .close();
    stroke_path_ex(cv, p, with_alpha(th.muted, th.dark ? 0.9f : 1.0f), 5.0f);
    const float glow = 4.2f + clampf(c.s2.value, 0.0f, 1.0f) * 3.0f + (c.hovered ? 1.2f : 0.0f);
    stroke_trim_wrap(cv, p, rgba(0x38, 0xBD, 0xF8), 4.2f, c.f1 - 0.28f, c.f1, glow);
    const float boost = clampf(c.s1.value, 0.0f, 1.0f);
    stroke_trim_wrap(cv, p, lerp_color(rgba(0x81, 0x8C, 0xF8), rgba(0xEC, 0x48, 0x99), boost),
                     3.2f + boost * 1.2f, c.f1 + 0.5f - (0.16f + boost * 0.14f), c.f1 + 0.5f, glow * 0.85f);
    // Glowing head dot on exact cubic segment
    const float seg_f = c.f1 * 4.0f;
    const int si = static_cast<int>(seg_f) & 3;
    const float lt = seg_f - static_cast<float>(si);
    float hx = cx, hy = cy;
    if (si == 0) eval_cubic(cx, cy, cx + rx * 0.52f, cy - ry * 1.45f, cx + rx, cy - ry * 0.92f, cx + rx, cy, lt, hx, hy);
    else if (si == 1) eval_cubic(cx + rx, cy, cx + rx, cy + ry * 0.92f, cx + rx * 0.52f, cy + ry * 1.45f, cx, cy, lt, hx, hy);
    else if (si == 2) eval_cubic(cx, cy, cx - rx * 0.52f, cy - ry * 1.45f, cx - rx, cy - ry * 0.92f, cx - rx, cy, lt, hx, hy);
    else eval_cubic(cx - rx, cy, cx - rx, cy + ry * 0.92f, cx - rx * 0.52f, cy + ry * 1.45f, cx, cy, lt, hx, hy);
    fill_glow_dot(cv, hx, hy, 3.6f, rgba(0xE0, 0xF2, 0xFE));
}

// ----------------------------------------------------------------------------
// 61. 橡皮筋弦 Elastic String
// ----------------------------------------------------------------------------
void c61_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.24f, 0.16f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.55f);
}
void c61_click(Card& c, float nx, float ny) {
    c.counter++;
    const float dir = (ny < 0.5f) ? -1.0f : 1.0f;
    alg_spring_impulse(&c.s1, dir * 340.0f);
    alg_spring_snap(&c.s2, (nx - 0.5f) * 44.0f);
    alg_spring_set_target(&c.s2, 0.0f);
}
void c61_hover(Card& c, bool enter, float nx, float ny) {
    if (enter) {
        const float dy = clampf((ny - 0.5f) * 60.0f, -26.0f, 26.0f);
        alg_spring_set_target(&c.s1, dy);
        alg_spring_set_target(&c.s2, (nx - 0.5f) * 40.0f);
    } else {
        alg_spring_set_target(&c.s1, 0.0f);
        alg_spring_set_target(&c.s2, 0.0f);
    }
}
void c61_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float idle = std::sin(time_s * 3.1f) * 3.5f;
    const float bend = clampf(c.s1.value, -36.0f, 36.0f) + idle;
    const float pull_x = clampf(c.s2.value, -28.0f, 28.0f);
    const alg_color pal[4] = {
        rgba(0xA8, 0x55, 0xF7), rgba(0x38, 0xBD, 0xF8), rgba(0xEC, 0x48, 0x99), rgba(0x10, 0xB9, 0x81)
    };
    const alg_color col = pal[c.counter & 3];
    // Harmonic ghost overtone when vibrating
    if (std::fabs(bend) > 4.5f) {
        algui::PathBuilder ghost;
        ghost.move_to(cx - 64.0f, cy).quad_to(cx + pull_x, cy - bend * 0.55f, cx + 64.0f, cy);
        stroke_path_ex(cv, ghost, with_alpha(col, 0.25f), 2.0f);
    }
    algui::PathBuilder str;
    str.move_to(cx - 64.0f, cy).quad_to(cx + pull_x, cy + bend, cx + 64.0f, cy);
    stroke_path_ex(cv, str, col, 3.4f, -1.0f, 1.0f, minf(6.0f, std::fabs(bend) * 0.14f + 1.2f));
    // Anchor posts
    fill_dot(cv, cx - 64.0f, cy, 5.5f, th.surface);
    fill_dot(cv, cx + 64.0f, cy, 5.5f, th.surface);
    fill_dot(cv, cx - 64.0f, cy, 3.2f, th.text);
    fill_dot(cv, cx + 64.0f, cy, 3.2f, th.text);
    // Midpoint pluck bead
    const float bx = 0.25f * (cx - 64.0f) + 0.5f * (cx + pull_x) + 0.25f * (cx + 64.0f);
    const float by = cy + 0.5f * bend;
    fill_glow_dot(cv, bx, by, 3.5f, col);
}

// ----------------------------------------------------------------------------
// 62. 手写签名 Signature Draw
// ----------------------------------------------------------------------------
void c62_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.92f, 0.92f);
}
void c62_click(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, 0.06f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c62_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float prog = clampf(c.s1.value, 0.0f, 1.0f);
    // Ruled baseline + small x mark
    draw_seg(cv, cx - 62.0f, cy + 20.0f, cx + 62.0f, cy + 20.0f, th.card_border, 1.2f);
    draw_seg(cv, cx - 60.0f, cy + 12.0f, cx - 54.0f, cy + 18.0f, with_alpha(th.subtext, 0.5f), 1.2f);
    draw_seg(cv, cx - 54.0f, cy + 12.0f, cx - 60.0f, cy + 18.0f, with_alpha(th.subtext, 0.5f), 1.2f);

    algui::PathBuilder sig;
    sig.move_to(cx - 52.0f, cy + 10.0f)
       .cubic_to(cx - 42.0f, cy - 30.0f, cx - 22.0f, cy - 28.0f, cx - 30.0f, cy + 10.0f)
       .cubic_to(cx - 16.0f, cy - 12.0f, cx - 6.0f, cy - 10.0f, cx - 8.0f, cy + 8.0f)
       .cubic_to(cx + 2.0f, cy - 16.0f, cx + 14.0f, cy - 14.0f, cx + 14.0f, cy + 7.0f)
       .cubic_to(cx + 24.0f, cy - 24.0f, cx + 40.0f, cy - 22.0f, cx + 32.0f, cy + 9.0f)
       .cubic_to(cx + 42.0f, cy + 14.0f, cx + 52.0f, cy + 2.0f, cx + 58.0f, cy - 6.0f);
    const alg_color inks[4] = {
        th.text, rgba(0x63, 0x66, 0xF1), rgba(0x10, 0xB9, 0x81), rgba(0xF4, 0x3F, 0x5E)
    };
    const alg_color ink = inks[c.counter & 3];
    stroke_path_ex(cv, sig, with_alpha(ink, 0.14f), 2.4f);
    if (prog > 0.008f) {
        const float glow = (prog < 0.98f) ? 3.2f : (0.6f + 0.5f * std::sin(time_s * 2.2f));
        stroke_path_ex(cv, sig, ink, 2.8f, 0.0f, prog, glow);
    }
    // Underline flourish after 65%
    if (prog > 0.65f) {
        const float u = clampf((prog - 0.65f) / 0.35f, 0.0f, 1.0f);
        algui::PathBuilder sw;
        sw.move_to(cx - 32.0f, cy + 16.0f).quad_to(cx + 12.0f, cy + 11.0f, cx + 54.0f, cy + 14.0f);
        if (u > 0.01f) stroke_path_ex(cv, sw, with_alpha(ink, 0.72f), 1.6f, 0.0f, u);
    }
}

// ----------------------------------------------------------------------------
// 63. 脉冲心电 ECG Pulse
// ----------------------------------------------------------------------------
void c63_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.35f, 0.70f);
    alg_spring_init(&c.s2, 0.0f, 0.22f, 0.36f);
    c.f1 = 0.55f;
}
void c63_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, 7.0f);
}
void c63_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    const float prev = c.f1;
    const float speed = 0.58f + 0.55f * clampf(c.s1.value, 0.0f, 1.0f);
    c.f1 = pos_mod(c.f1 + dt * speed, 1.25f);
    if (prev < 0.48f && c.f1 >= 0.48f) alg_spring_impulse(&c.s2, 5.5f);
}
void c63_paint(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_rect scr{cx - 66.0f, cy - 32.0f, 132.0f, 64.0f};
    alg_canvas_fill_round_rect(cv, &scr, 10.0f, with_alpha(th.surface, th.dark ? 0.9f : 0.75f));
    alg_canvas_stroke_round_rect(cv, &scr, 10.0f, th.card_border, 1.0f);
    // Faint monitor grid
    for (int i = 1; i <= 3; ++i) {
        const float gy = scr.y + scr.h * (static_cast<float>(i) / 4.0f);
        draw_seg(cv, scr.x + 6.0f, gy, scr.x + scr.w - 6.0f, gy, with_alpha(th.card_border, 0.45f), 0.8f);
    }
    algui::PathBuilder ecg;
    ecg.move_to(cx - 60.0f, cy + 5.0f)
       .line_to(cx - 32.0f, cy + 5.0f)
       .quad_to(cx - 26.0f, cy - 4.0f, cx - 20.0f, cy + 5.0f)
       .line_to(cx - 14.0f, cy + 12.0f)
       .line_to(cx - 6.0f, cy - 23.0f)
       .line_to(cx + 4.0f, cy + 19.0f)
       .line_to(cx + 12.0f, cy + 5.0f)
       .quad_to(cx + 21.0f, cy - 8.0f, cx + 30.0f, cy + 5.0f)
       .line_to(cx + 60.0f, cy + 5.0f);
    const alg_color col = lerp_color(rgba(0x10, 0xB9, 0x81), rgba(0xF4, 0x3F, 0x5E), clampf(c.s1.value, 0.0f, 1.0f));
    stroke_path_ex(cv, ecg, with_alpha(col, 0.22f), 2.0f);
    const float s0 = clampf(c.f1 - 0.36f, 0.0f, 1.0f);
    const float s1 = clampf(c.f1, 0.0f, 1.0f);
    if (s1 > s0 + 0.006f) {
        stroke_path_ex(cv, ecg, col, 2.5f, s0, s1, 4.0f);
    }
    // Pulsing BPM badge
    const float led_r = 3.0f + clampf(c.s2.value, 0.0f, 1.0f) * 2.2f;
    fill_glow_dot(cv, scr.x + 14.0f, scr.y + 12.0f, led_r, col);
    const alg_rect bpm_r{scr.x + scr.w - 58.0f, scr.y + 4.0f, 52.0f, 16.0f};
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "128 BPM" : "72 BPM", &bpm_r,
                               col, ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE, 10.0f);
}

// ----------------------------------------------------------------------------
// 64. 蚂蚁虚线 Marching Ants
// ----------------------------------------------------------------------------
void c64_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.62f);
}
void c64_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void c64_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    const float dir = c.toggled ? -1.0f : 1.0f;
    const float spd = c.hovered ? 48.0f : 22.0f;
    c.f1 = pos_mod(c.f1 + dir * spd * dt, 120.0f);
}
void c64_paint(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float grow = clampf(c.s1.value, 0.0f, 1.0f) * 6.0f;
    const alg_rect box{cx - 56.0f - grow, cy - 25.0f - grow * 0.4f, 112.0f + grow * 2.0f, 50.0f + grow * 0.8f};
    const alg_color col = lerp_color(th.accent, rgba(0xEC, 0x48, 0x99), clampf(c.s1.value, 0.0f, 1.0f));
    alg_canvas_fill_round_rect(cv, &box, 10.0f, with_alpha(col, 0.10f));
    algui::PathBuilder p;
    add_round_rect_path(p, box, 10.0f);
    const float dash[2] = {7.0f, 5.0f};
    stroke_path_ex(cv, p, col, 2.2f, -1.0f, 1.0f, c.hovered ? 2.5f : 0.8f, dash, 2, -c.f1);
    // 4 corner selection handles
    const float hx[4] = {box.x, box.x + box.w, box.x + box.w, box.x};
    const float hy[4] = {box.y, box.y, box.y + box.h, box.y + box.h};
    for (int i = 0; i < 4; ++i) {
        const alg_rect h{hx[i] - 3.5f, hy[i] - 3.5f, 7.0f, 7.0f};
        alg_canvas_fill_round_rect(cv, &h, 2.0f, th.card_bg);
        alg_canvas_stroke_round_rect(cv, &h, 2.0f, col, 1.5f);
    }
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "反向选区" : "拖放选区", &box,
                               th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
}

// ----------------------------------------------------------------------------
// 65. 流体变形球 Morph Blob
// ----------------------------------------------------------------------------
void c65_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.28f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.65f);
    alg_spring_init(&c.s3, 0.0f, 0.28f, 0.65f);
}
void c65_click(Card& c, float, float) {
    c.counter++;
    alg_spring_impulse(&c.s1, 10.0f);
}
void c65_hover(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s2, enter ? (nx - 0.5f) * 24.0f : 0.0f);
    alg_spring_set_target(&c.s3, enter ? (ny - 0.5f) * 20.0f : 0.0f);
}
void c65_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_color pal[4] = {
        rgba(0x63, 0x66, 0xF1), rgba(0xEC, 0x48, 0x99), rgba(0x10, 0xB9, 0x81), rgba(0xF5, 0x9E, 0x0B)
    };
    const alg_color col = pal[c.counter & 3];
    const float wobble = clampf(c.s1.value, -1.5f, 1.5f);
    constexpr int N = 8;
    float px[N], py[N];
    for (int i = 0; i < N; ++i) {
        const float ang = static_cast<float>(i) * (2.0f * kPi / static_cast<float>(N));
        const float wave = 4.5f * std::sin(ang * 2.0f + time_s * 2.4f)
                         + 3.2f * std::cos(ang * 3.0f - time_s * 1.7f)
                         + wobble * 7.0f * std::cos(ang * 2.0f);
        const float pull = (std::cos(ang) * c.s2.value + std::sin(ang) * c.s3.value) * 0.45f;
        const float r = clampf(25.0f + wave + pull, 14.0f, 36.0f);
        px[i] = cx + std::cos(ang) * r;
        py[i] = cy + std::sin(ang) * r;
    }
    auto build_blob = [&](float scale, algui::PathBuilder& out) {
        float sx[N], sy[N];
        for (int i = 0; i < N; ++i) {
            sx[i] = cx + (px[i] - cx) * scale;
            sy[i] = cy + (py[i] - cy) * scale;
        }
        out.move_to(sx[0], sy[0]);
        for (int i = 0; i < N; ++i) {
            const int i0 = (i + N - 1) % N;
            const int i1 = i;
            const int i2 = (i + 1) % N;
            const int i3 = (i + 2) % N;
            out.cubic_to(sx[i1] + (sx[i2] - sx[i0]) / 6.0f, sy[i1] + (sy[i2] - sy[i0]) / 6.0f,
                         sx[i2] - (sx[i3] - sx[i1]) / 6.0f, sy[i2] - (sy[i3] - sy[i1]) / 6.0f,
                         sx[i2], sy[i2]);
        }
        out.close();
    };
    algui::PathBuilder outer, main_p;
    build_blob(1.16f, outer);
    outer.fill(cv, with_alpha(col, 0.20f));
    build_blob(1.0f, main_p);
    main_p.fill(cv, with_alpha(col, 0.88f));
    stroke_path_ex(cv, main_p, lerp_color(col, rgba(255, 255, 255), 0.4f), 1.6f, -1.0f, 1.0f, 2.5f);
    // Specular highlight arc
    algui::PathBuilder hi;
    hi.move_to(cx - 12.0f, cy - 8.0f).quad_to(cx - 6.0f, cy - 16.0f, cx + 4.0f, cy - 13.0f);
    stroke_path_ex(cv, hi, rgba(255, 255, 255, 165), 2.4f);
}

// ----------------------------------------------------------------------------
// 66. 示波正弦 Sine Wave
// ----------------------------------------------------------------------------
void c66_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.28f, 0.35f);
    alg_spring_init(&c.s2, 0.5f, 0.25f, 0.72f);
}
void c66_click(Card& c, float, float) {
    c.seg = (c.seg + 1) % 3;
    alg_spring_impulse(&c.s1, 5.5f);
}
void c66_hover(Card& c, bool enter, float nx, float) {
    alg_spring_set_target(&c.s2, enter ? clampf(nx, 0.1f, 0.95f) : 0.5f);
}
void c66_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    draw_seg(cv, cx - 64.0f, cy, cx + 64.0f, cy, with_alpha(th.card_border, 0.8f), 1.0f);
    const float freq = 2.0f + c.s2.value * 3.2f;
    const float amp = 22.0f * clampf(c.s1.value, 0.4f, 1.45f);
    const alg_color cols[3] = {rgba(0x38, 0xBD, 0xF8), rgba(0xA8, 0x55, 0xF7), rgba(0x10, 0xB9, 0x81)};
    const alg_color col = cols[c.seg % 3];

    auto sample_y = [&](float u, float phase_off) -> float {
        const float env = std::sin(u * kPi);
        const float x_ang = u * freq * 2.0f * kPi - time_s * 4.2f + phase_off;
        float v = std::sin(x_ang);
        if (c.seg == 1) v = 0.68f * v + 0.38f * std::sin(x_ang * 2.0f + 0.6f);
        else if (c.seg == 2) v = v * std::cos(u * 2.0f * kPi - time_s * 1.4f);
        return cy + v * amp * env;
    };
    algui::PathBuilder back, front;
    constexpr int M = 40;
    for (int i = 0; i <= M; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(M);
        const float x = lerpf(cx - 64.0f, cx + 64.0f, u);
        const float yb = sample_y(u, 1.2f);
        const float yf = sample_y(u, 0.0f);
        if (i == 0) { back.move_to(x, yb); front.move_to(x, yf); }
        else { back.line_to(x, yb); front.line_to(x, yf); }
    }
    stroke_path_ex(cv, back, with_alpha(col, 0.32f), 2.0f);
    stroke_path_ex(cv, front, col, 2.8f, -1.0f, 1.0f, 3.8f);
    fill_dot(cv, cx - 64.0f, cy, 3.0f, col);
    fill_dot(cv, cx + 64.0f, cy, 3.0f, col);
}

// ----------------------------------------------------------------------------
// 67. 轨道卫星 Orbit Dots
// ----------------------------------------------------------------------------
void c67_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.38f, 0.65f);
    alg_spring_init(&c.s2, 0.0f, 0.25f, 0.35f);
}
void c67_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, 8.0f);
}
void c67_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    c.f1 += dt * (1.8f + 2.8f * clampf(c.s1.value, 0.0f, 1.2f));
}
void c67_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float expand = 1.0f + clampf(c.s1.value, 0.0f, 1.0f) * 0.14f;
    const float tilts[3] = {-28.0f, 28.0f, 88.0f};
    const float speeds[3] = {1.0f, -1.25f, 0.85f};
    const alg_color cols[3] = {rgba(0x38, 0xBD, 0xF8), rgba(0xEC, 0x48, 0x99), rgba(0x10, 0xB9, 0x81)};
    const float rx = 44.0f * expand, ry = 16.0f * expand;

    for (int k = 0; k < 3; ++k) {
        const float rad = tilts[k] * (kPi / 180.0f);
        const float ca = std::cos(rad), sa = std::sin(rad);
        auto pt = [&](float th_a, float& ox, float& oy) {
            const float lx = std::cos(th_a) * rx;
            const float ly = std::sin(th_a) * ry;
            ox = cx + lx * ca - ly * sa;
            oy = cy + lx * sa + ly * ca;
        };
        algui::PathBuilder ring;
        constexpr int S = 32;
        for (int i = 0; i <= S; ++i) {
            float x = 0.0f, y = 0.0f;
            pt(static_cast<float>(i) * (2.0f * kPi / static_cast<float>(S)), x, y);
            if (i == 0) ring.move_to(x, y); else ring.line_to(x, y);
        }
        ring.close();
        stroke_path_ex(cv, ring, with_alpha(th.subtext, 0.25f), 1.1f);
        const float cur_a = c.f1 * speeds[k] + static_cast<float>(k) * 2.1f;
        algui::PathBuilder trail;
        for (int i = 0; i <= 10; ++i) {
            const float ta = cur_a - static_cast<float>(10 - i) * 0.09f * (speeds[k] > 0.0f ? 1.0f : -1.0f);
            float x = 0.0f, y = 0.0f;
            pt(ta, x, y);
            if (i == 0) trail.move_to(x, y); else trail.line_to(x, y);
        }
        stroke_path_ex(cv, trail, with_alpha(cols[k], 0.85f), 2.4f, -1.0f, 1.0f, 2.2f);
        float sx = 0.0f, sy = 0.0f;
        pt(cur_a, sx, sy);
        fill_glow_dot(cv, sx, sy, 3.4f, cols[k]);
    }
    const float core_r = 8.5f + clampf(c.s2.value, -2.0f, 3.0f);
    fill_glow_dot(cv, cx, cy, core_r, rgba(0x81, 0x8C, 0xF8));
}

// ----------------------------------------------------------------------------
// 68. 螺旋展开 Spiral Unwind
// ----------------------------------------------------------------------------
void c68_init(Card& c) {
    alg_spring_init(&c.s1, 0.88f, 0.72f, 0.65f);
}
void c68_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    if (!c.toggled) {
        alg_spring_snap(&c.s1, 0.04f);
        alg_spring_set_target(&c.s1, 1.0f);
    } else {
        alg_spring_set_target(&c.s1, 0.24f);
    }
}
void c68_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_rect ring{cx - 36.0f, cy - 36.0f, 72.0f, 72.0f};
    alg_canvas_stroke_round_rect(cv, &ring, 36.0f, with_alpha(th.card_border, 0.55f), 1.0f);

    const float spin = time_s * 0.55f;
    constexpr int S = 72;
    algui::PathBuilder sp;
    for (int i = 0; i <= S; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(S);
        const float ang = spin + u * 3.25f * 2.0f * kPi;
        const float r = 3.0f + u * 31.0f;
        const float x = cx + std::cos(ang) * r;
        const float y = cy + std::sin(ang) * r;
        if (i == 0) sp.move_to(x, y); else sp.line_to(x, y);
    }
    stroke_path_ex(cv, sp, with_alpha(th.muted, 0.7f), 2.2f);
    const float prog = clampf(c.s1.value, 0.02f, 1.0f);
    stroke_path_ex(cv, sp, rgba(0x81, 0x8C, 0xF8), 2.8f, 0.0f, prog, 2.0f);
    const float tip_s = maxf(0.0f, prog - 0.30f);
    if (prog > tip_s + 0.008f) {
        stroke_path_ex(cv, sp, rgba(0x38, 0xBD, 0xF8), 3.1f, tip_s, prog, 4.5f);
    }
    const float tang = spin + prog * 3.25f * 2.0f * kPi;
    const float tr = 3.0f + prog * 31.0f;
    fill_glow_dot(cv, cx + std::cos(tang) * tr, cy + std::sin(tang) * tr, 3.6f, rgba(0xE0, 0xF2, 0xFE));
}

// ----------------------------------------------------------------------------
// 69. 雷达扫描 Radar Sweep
// ----------------------------------------------------------------------------
void c69_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.60f, 0.85f);
    c.f1 = 42.0f;
}
void c69_click(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c69_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    c.f1 = pos_mod(c.f1 + dt * (c.hovered ? 145.0f : 92.0f), 360.0f);
}
void c69_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float R = 36.0f;
    const alg_color green = rgba(0x10, 0xB9, 0x81);
    const alg_rect dish{cx - R, cy - R, R * 2.0f, R * 2.0f};
    alg_canvas_fill_ellipse(cv, &dish, th.dark ? rgba(0x09, 0x1A, 0x16) : rgba(0xEC, 0xFD, 0xF5));
    // Concentric rings + crosshairs
    for (int i = 1; i <= 3; ++i) {
        const float rr = R * (static_cast<float>(i) / 3.0f);
        const alg_rect rc{cx - rr, cy - rr, rr * 2.0f, rr * 2.0f};
        alg_canvas_stroke_round_rect(cv, &rc, rr, with_alpha(green, i == 3 ? 0.55f : 0.24f), 1.0f);
    }
    draw_seg(cv, cx - R, cy, cx + R, cy, with_alpha(green, 0.22f), 0.9f);
    draw_seg(cv, cx, cy - R, cx, cy + R, with_alpha(green, 0.22f), 0.9f);
    // Layered phosphor sweep fan
    for (int k = 0; k < 4; ++k) {
        const float sw = 64.0f - static_cast<float>(k) * 14.0f;
        alg_canvas_fill_ring_sector(cv, &dish, 0.0f, c.f1 - sw, sw, with_alpha(green, 0.07f + static_cast<float>(k) * 0.06f));
    }
    const float ar = c.f1 * (kPi / 180.0f);
    draw_seg(cv, cx, cy, cx + std::cos(ar) * R, cy + std::sin(ar) * R, rgba(0x6E, 0xE7, 0xB7), 2.0f, 3.0f);
    // Blips that brighten as beam passes
    const float ba[3] = {pos_mod(35.0f + static_cast<float>(c.counter * 53), 360.0f),
                         pos_mod(155.0f + static_cast<float>(c.counter * 37), 360.0f),
                         pos_mod(265.0f + static_cast<float>(c.counter * 71), 360.0f)};
    const float br[3] = {15.0f, 25.0f, 21.0f};
    for (int i = 0; i < 3; ++i) {
        const float delta = pos_mod(c.f1 - ba[i], 360.0f);
        const float fade = clampf(1.0f - delta / 220.0f, 0.22f, 1.0f);
        const float rad = ba[i] * (kPi / 180.0f);
        fill_glow_dot(cv, cx + std::cos(rad) * br[i], cy + std::sin(rad) * br[i],
                      2.0f + fade * 1.4f, with_alpha(rgba(0x34, 0xD3, 0x99), fade));
    }
    // Click sonar ping ring
    const float ping = clampf(c.s1.value, 0.0f, 1.0f);
    if (ping > 0.01f && ping < 0.98f) {
        const float pr = ping * R;
        const alg_rect prc{cx - pr, cy - pr, pr * 2.0f, pr * 2.0f};
        alg_canvas_stroke_round_rect(cv, &prc, pr, with_alpha(rgba(0x6E, 0xE7, 0xB7), 1.0f - ping), 1.8f);
    }
    fill_dot(cv, cx, cy, 2.6f, rgba(0x6E, 0xE7, 0xB7));
}

// ----------------------------------------------------------------------------
// 70. 阻尼指南针 Compass Needle
// ----------------------------------------------------------------------------
void c70_init(Card& c) {
    c.input_width = c.input_height = [](float) { return 256.f; };
    alg_spring_init(&c.s1, 22.0f, 0.48f, 0.26f);
    alg_spring_set_target(&c.s1, 0.0f);
}
void c70_click(Card& c, float, float) {
    c.counter = (c.counter + 1) % 4;
    alg_spring_impulse(&c.s1, 880.0f);
    alg_spring_set_target(&c.s1, static_cast<float>(c.counter * 90));
}
void c70_hover(Card& c, bool enter, float nx, float ny) {
    if (enter) {
        const float desired = std::atan2(ny - 0.5f, nx - 0.5f) * (180.0f / kPi) + 90.0f;
        const float cur = c.s1.target;
        float diff = std::fmod(desired - cur, 360.0f);
        if (diff > 180.0f) diff -= 360.0f;
        if (diff < -180.0f) diff += 360.0f;
        alg_spring_set_target(&c.s1, cur + diff);
    } else {
        const float base = std::round(c.s1.value / 360.0f) * 360.0f + static_cast<float>(c.counter * 90);
        alg_spring_set_target(&c.s1, base);
    }
}
void c70_paint(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float R = 36.0f;
    const alg_rect bezel{cx - R, cy - R, R * 2.0f, R * 2.0f};
    alg_canvas_fill_ellipse(cv, &bezel, th.surface);
    alg_canvas_stroke_round_rect(cv, &bezel, R, th.card_border, 1.8f);
    // 12 dial ticks
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast<float>(i) * (kPi / 6.0f) - kPi * 0.5f;
        const bool card = (i % 3 == 0);
        const float r0 = card ? R - 7.0f : R - 4.5f;
        const float r1 = R - 1.5f;
        draw_seg(cv, cx + std::cos(a) * r0, cy + std::sin(a) * r0,
                 cx + std::cos(a) * r1, cy + std::sin(a) * r1,
                 i == 0 ? rgba(0xF4, 0x3F, 0x5E) : with_alpha(th.subtext, card ? 0.8f : 0.4f),
                 card ? 1.8f : 1.0f);
    }
    const alg_rect nr{cx - 8.0f, cy - R + 6.0f, 16.0f, 12.0f};
    alg_canvas_draw_text_sized(cv, owner, "N", &nr, rgba(0xF4, 0x3F, 0x5E),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 8.5f);
    // Magnetic needle with subtle idle micro-tremor
    const float ang = c.s1.value + std::sin(time_s * 1.9f) * 2.5f;
    alg_canvas_push_rotation(cv, ang, cx, cy);
    const alg_point north[3] = {{cx, cy - 23.0f}, {cx + 5.5f, cy}, {cx - 5.5f, cy}};
    const alg_point south[3] = {{cx, cy + 23.0f}, {cx + 5.5f, cy}, {cx - 5.5f, cy}};
    alg_canvas_fill_polygon(cv, north, 3, rgba(0xF4, 0x3F, 0x5E));
    alg_canvas_fill_polygon(cv, south, 3, th.dark ? rgba(0x94, 0xA3, 0xB8) : rgba(0x47, 0x55, 0x69));
    alg_canvas_pop_rotation(cv);
    fill_dot(cv, cx, cy, 4.0f, th.card_bg);
    fill_dot(cv, cx, cy, 2.2f, th.text);
}

// ----------------------------------------------------------------------------
// 71. 钟摆波列 Pendulum Wave
// ----------------------------------------------------------------------------
void c71_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.42f, 0.55f);
    c.f1 = 2.4f;
}
void c71_click(Card& c, float, float) {
    c.f1 = 0.0f;
    alg_spring_snap(&c.s1, 1.42f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c71_tick(Card& c, float dt_ms, float) {
    c.f1 += clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
}
void c71_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float top_y = cy - 32.0f;
    draw_seg(cv, cx - 60.0f, top_y, cx + 60.0f, top_y, th.subtext, 2.4f);
    constexpr int N = 9;
    const float amp = 0.34f * clampf(c.s1.value, 0.6f, 1.5f);
    for (int i = 0; i < N; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(N - 1);
        const float ax = lerpf(cx - 52.0f, cx + 52.0f, u);
        const float len = 34.0f + u * 24.0f;
        const float freq = 2.1f + static_cast<float>(i) * 0.24f;
        const float ang = std::sin(c.f1 * freq) * amp;
        const float bx = ax + std::sin(ang) * len;
        const float by = top_y + std::cos(ang) * len;
        const alg_color col = lerp_color(rgba(0x38, 0xBD, 0xF8), rgba(0xEC, 0x48, 0x99), u);
        draw_seg(cv, ax, top_y, bx, by, with_alpha(th.subtext, 0.45f), 1.1f);
        fill_glow_dot(cv, bx, by, 4.4f, col);
    }
}

// ----------------------------------------------------------------------------
// 72. 牛顿摆球 Newton Cradle
// ----------------------------------------------------------------------------
void c72_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.45f, 0.50f);
    c.f1 = 0.42f;
}
void c72_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_snap(&c.s1, 1.38f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c72_tick(Card& c, float dt_ms, float) {
    c.f1 += clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
}
void c72_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float top_y = cy - 30.0f;
    const float L = 42.0f;
    const float sp = 16.4f;
    const float br = 8.0f;
    // Frame bar + posts
    algui::PathBuilder frame;
    frame.move_to(cx - 50.0f, cy + 28.0f)
         .line_to(cx - 46.0f, top_y)
         .line_to(cx + 46.0f, top_y)
         .line_to(cx + 50.0f, cy + 28.0f);
    stroke_path_ex(cv, frame, with_alpha(th.subtext, 0.6f), 2.2f);

    const float raw_sw = std::sin(c.f1 * 3.4f) * clampf(c.s1.value, 0.5f, 1.4f);
    const int k = c.toggled ? 2 : 1;
    for (int i = 0; i < 5; ++i) {
        const float px = cx + static_cast<float>(i - 2) * sp;
        float ang = 0.0f;
        if (raw_sw < 0.0f && i < k) ang = raw_sw * 0.62f;
        else if (raw_sw > 0.0f && i >= 5 - k) ang = raw_sw * 0.62f;
        const float bx = px + std::sin(ang) * L;
        const float by = top_y + std::cos(ang) * L;
        draw_seg(cv, px, top_y, bx, by, with_alpha(th.subtext, 0.55f), 1.1f);
        // Ground shadow
        const alg_rect sh{bx - 6.0f, cy + 25.0f, 12.0f, 3.0f};
        alg_canvas_fill_ellipse(cv, &sh, with_alpha(rgba(0, 0, 0), th.dark ? 0.35f : 0.14f));
        // Chrome sphere
        const alg_rect ball{bx - br, by - br, br * 2.0f, br * 2.0f};
        const alg_color hi = (ang != 0.0f) ? rgba(0xBA, 0xE6, 0xFD) : rgba(0xE2, 0xE8, 0xF0);
        const alg_color lo = (ang != 0.0f) ? rgba(0x02, 0x84, 0xC7) : rgba(0x47, 0x55, 0x69);
        alg_canvas_fill_ellipse_gradient(cv, &ball, hi, lo);
    }
}

// ----------------------------------------------------------------------------
// 73. 瓶中液位 Liquid Bottle
// ----------------------------------------------------------------------------
void c73_init(Card& c) {
    alg_spring_init(&c.s1, 0.56f, 0.52f, 0.55f);
    alg_spring_init(&c.s2, 0.0f, 0.36f, 0.22f);
}
void c73_click(Card& c, float, float) {
    c.seg = (c.seg + 1) % 3;
    const float levels[3] = {0.26f, 0.58f, 0.84f};
    alg_spring_set_target(&c.s1, levels[c.seg]);
    alg_spring_impulse(&c.s2, 22.0f);
}
void c73_hover(Card& c, bool enter, float nx, float) {
    alg_spring_set_target(&c.s2, enter ? (nx - 0.5f) * 14.0f : 0.0f);
}
void c73_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    algui::PathBuilder bottle;
    bottle.move_to(cx - 10.0f, cy - 31.0f)
          .line_to(cx + 10.0f, cy - 31.0f)
          .line_to(cx + 10.0f, cy - 21.0f)
          .quad_to(cx + 24.0f, cy - 16.0f, cx + 24.0f, cy - 6.0f)
          .line_to(cx + 24.0f, cy + 24.0f)
          .quad_to(cx + 24.0f, cy + 33.0f, cx + 15.0f, cy + 33.0f)
          .line_to(cx - 15.0f, cy + 33.0f)
          .quad_to(cx - 24.0f, cy + 33.0f, cx - 24.0f, cy + 24.0f)
          .line_to(cx - 24.0f, cy - 6.0f)
          .quad_to(cx - 24.0f, cy - 16.0f, cx - 10.0f, cy - 21.0f)
          .close();
    bottle.fill(cv, with_alpha(th.surface, 0.85f));
    bottle.push_clip(cv);
    const float lvl = clampf(c.s1.value, 0.08f, 0.94f);
    const float wy = lerpf(cy + 29.0f, cy - 14.0f, lvl);
    const float slosh = clampf(c.s2.value, -12.0f, 12.0f);
    // Back wave
    algui::PathBuilder wback;
    wback.move_to(cx - 28.0f, cy + 36.0f);
    for (int i = 0; i <= 16; ++i) {
        const float u = static_cast<float>(i) / 16.0f;
        const float x = lerpf(cx - 26.0f, cx + 26.0f, u);
        const float y = wy + std::sin(u * 2.0f * kPi + time_s * 3.2f + 1.5f) * 3.2f - (u - 0.5f) * slosh * 0.5f;
        wback.line_to(x, y);
    }
    wback.line_to(cx + 28.0f, cy + 36.0f).close();
    wback.fill(cv, rgba(0x02, 0x84, 0xC7, 175));
    // Front wave
    algui::PathBuilder wfront;
    wfront.move_to(cx - 28.0f, cy + 36.0f);
    for (int i = 0; i <= 16; ++i) {
        const float u = static_cast<float>(i) / 16.0f;
        const float x = lerpf(cx - 26.0f, cx + 26.0f, u);
        const float y = wy + std::sin(u * 2.0f * kPi - time_s * 3.8f) * 3.4f + (u - 0.5f) * slosh;
        wfront.line_to(x, y);
    }
    wfront.line_to(cx + 28.0f, cy + 36.0f).close();
    wfront.fill(cv, rgba(0x38, 0xBD, 0xF8, 220));
    // Rising bubbles
    for (int i = 0; i < 3; ++i) {
        const float bt = pos_mod(time_s * (0.45f + static_cast<float>(i) * 0.14f) + static_cast<float>(i) * 0.37f, 1.0f);
        const float by = lerpf(cy + 30.0f, wy + 4.0f, bt);
        const float bx = cx + (static_cast<float>(i - 1) * 9.0f) + std::sin(bt * 6.0f) * 2.0f;
        if (by > wy + 3.0f) fill_dot(cv, bx, by, 2.0f, rgba(255, 255, 255, 160));
    }
    alg_canvas_pop_clip(cv);
    stroke_path_ex(cv, bottle, with_alpha(th.text, 0.55f), 1.8f);
    // Cap + specular streak + graduation ticks
    const alg_rect cap{cx - 12.0f, cy - 35.0f, 24.0f, 5.0f};
    alg_canvas_fill_round_rect(cv, &cap, 2.5f, th.accent);
    draw_seg(cv, cx - 17.0f, cy - 2.0f, cx - 17.0f, cy + 20.0f, rgba(255, 255, 255, 125), 2.2f);
    for (int i = 0; i < 3; ++i) {
        const float ty = cy + 16.0f - static_cast<float>(i) * 11.0f;
        draw_seg(cv, cx + 15.0f, ty, cx + 21.0f, ty, with_alpha(th.text, 0.45f), 1.2f);
    }
}

// ----------------------------------------------------------------------------
// 74. 沙漏流沙 Hourglass Sand
// ----------------------------------------------------------------------------
void c74_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.46f, 0.62f);
    c.f1 = 0.34f;
}
void c74_click(Card& c, float, float) {
    c.f1 = clampf(1.0f - c.f1, 0.05f, 0.95f);
    alg_spring_snap(&c.s1, -180.0f);
    alg_spring_set_target(&c.s1, 0.0f);
}
void c74_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    if (std::fabs(c.s1.value) < 8.0f) {
        c.f1 += dt * 0.13f;
        if (c.f1 > 1.08f) c.f1 = 0.08f;
    }
}
void c74_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float prog = clampf(c.f1, 0.0f, 1.0f);
    const alg_color sand = rgba(0xF5, 0x9E, 0x0B);
    const alg_color sand_hi = rgba(0xFD, 0xE0, 0x47);

    alg_canvas_push_rotation(cv, c.s1.value, cx, cy);
    // Glass bulbs silhouette
    algui::PathBuilder glass;
    glass.move_to(cx - 19.0f, cy - 28.0f)
         .line_to(cx + 19.0f, cy - 28.0f)
         .quad_to(cx + 19.0f, cy - 10.0f, cx + 2.5f, cy)
         .quad_to(cx + 19.0f, cy + 10.0f, cx + 19.0f, cy + 28.0f)
         .line_to(cx - 19.0f, cy + 28.0f)
         .quad_to(cx - 19.0f, cy + 10.0f, cx - 2.5f, cy)
         .quad_to(cx - 19.0f, cy - 10.0f, cx - 19.0f, cy - 28.0f)
         .close();
    glass.fill(cv, with_alpha(th.surface, 0.85f));
    glass.push_clip(cv);
    // Top remaining sand triangle
    const float rem = clampf(1.0f - prog, 0.0f, 1.0f);
    if (rem > 0.02f) {
        const float h = std::sqrt(rem) * 23.0f;
        const float hw = (h / 23.0f) * 18.0f;
        const alg_point top_s[3] = {{cx - hw, cy - 2.0f - h}, {cx + hw, cy - 2.0f - h}, {cx, cy - 1.5f}};
        alg_canvas_fill_polygon(cv, top_s, 3, sand);
    }
    // Bottom growing sand mound
    if (prog > 0.02f) {
        const float h = std::sqrt(prog) * 22.0f;
        const alg_point bot_s[3] = {{cx - 19.0f, cy + 28.0f}, {cx + 19.0f, cy + 28.0f}, {cx, cy + 28.0f - h}};
        alg_canvas_fill_polygon(cv, bot_s, 3, sand);
    }
    // Falling sand stream when upright and draining
    if (rem > 0.03f && std::fabs(c.s1.value) < 12.0f) {
        algui::PathBuilder stream;
        stream.move_to(cx, cy).line_to(cx, cy + 26.0f);
        const float dash[2] = {3.5f, 3.0f};
        stroke_path_ex(cv, stream, sand_hi, 1.8f, -1.0f, 1.0f, 1.5f, dash, 2, -time_s * 34.0f);
    }
    alg_canvas_pop_clip(cv);
    stroke_path_ex(cv, glass, with_alpha(th.text, 0.55f), 1.6f);
    // Caps
    const alg_rect top_cap{cx - 24.0f, cy - 33.0f, 48.0f, 5.0f};
    const alg_rect bot_cap{cx - 24.0f, cy + 28.0f, 48.0f, 5.0f};
    alg_canvas_fill_round_rect(cv, &top_cap, 2.5f, th.accent);
    alg_canvas_fill_round_rect(cv, &bot_cap, 2.5f, th.accent);
    alg_canvas_pop_rotation(cv);
}

// ----------------------------------------------------------------------------
// 75. 顺滑指针钟 Smooth Clock
// ----------------------------------------------------------------------------
void c75_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.35f, 0.72f);
    c.f1 = 36552.0f; // Aesthetic ~10:09:12 start
}
void c75_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void c75_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    c.f1 += dt * (1.0f + 55.0f * clampf(c.s1.value, 0.0f, 1.2f));
}
void c75_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float R = 36.0f;
    const alg_rect dial{cx - R, cy - R, R * 2.0f, R * 2.0f};
    alg_canvas_draw_round_rect_shadow(cv, &dial, R, 0.0f, 3.0f, 6.0f, 0.0f,
                                      rgba(0, 0, 0, static_cast<uint8_t>(th.dark ? 90 : 35)));
    alg_canvas_fill_ellipse(cv, &dial, th.surface);
    alg_canvas_stroke_round_rect(cv, &dial, R, c.toggled ? th.accent : th.card_border, 1.6f);
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast<float>(i) * (kPi / 6.0f);
        const bool major = (i % 3 == 0);
        draw_seg(cv, cx + std::cos(a) * (R - (major ? 7.5f : 5.0f)),
                 cy + std::sin(a) * (R - (major ? 7.5f : 5.0f)),
                 cx + std::cos(a) * (R - 2.2f), cy + std::sin(a) * (R - 2.2f),
                 with_alpha(th.text, major ? 0.85f : 0.35f), major ? 1.8f : 1.0f);
    }
    const float sec_a = (c.f1 / 60.0f) * 2.0f * kPi - kPi * 0.5f;
    const float min_a = (c.f1 / 3600.0f) * 2.0f * kPi - kPi * 0.5f;
    const float hr_a  = (c.f1 / 43200.0f) * 2.0f * kPi - kPi * 0.5f;
    draw_seg(cv, cx, cy, cx + std::cos(hr_a) * 17.0f, cy + std::sin(hr_a) * 17.0f, th.text, 3.0f);
    draw_seg(cv, cx, cy, cx + std::cos(min_a) * 24.5f, cy + std::sin(min_a) * 24.5f, with_alpha(th.text, 0.85f), 2.1f);
    draw_seg(cv, cx - std::cos(sec_a) * 7.0f, cy - std::sin(sec_a) * 7.0f,
             cx + std::cos(sec_a) * 27.5f, cy + std::sin(sec_a) * 27.5f, rgba(0xF4, 0x3F, 0x5E), 1.4f, 1.5f);
    fill_dot(cv, cx, cy, 3.2f, rgba(0xF4, 0x3F, 0x5E));
    fill_dot(cv, cx, cy, 1.3f, rgba(255, 255, 255));
}

// ----------------------------------------------------------------------------
// 76. 仪表盘指针 Gauge Needle
// ----------------------------------------------------------------------------
void c76_init(Card& c) {
    alg_spring_init(&c.s1, 0.64f, 0.38f, 0.42f);
}
void c76_click(Card& c, float, float) {
    c.counter = (c.counter + 1) % 4;
    const float vals[4] = {0.64f, 0.94f, 0.28f, 0.82f};
    alg_spring_set_target(&c.s1, vals[c.counter]);
    alg_spring_impulse(&c.s1, 1.8f);
}
void c76_hover(Card& c, bool enter, float nx, float) {
    const float vals[4] = {0.64f, 0.94f, 0.28f, 0.82f};
    alg_spring_set_target(&c.s1, enter ? clampf(nx, 0.06f, 0.98f) : vals[c.counter]);
}
void c76_paint(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f + 7.0f;
    const float R = 38.0f;
    const alg_rect arc_r{cx - R, cy - R, R * 2.0f, R * 2.0f};
    // Background gauge track (150° .. 390°, total 240°)
    alg_canvas_fill_ring_sector(cv, &arc_r, R - 7.5f, 150.0f, 144.0f, with_alpha(rgba(0x38, 0xBD, 0xF8), 0.22f));
    alg_canvas_fill_ring_sector(cv, &arc_r, R - 7.5f, 294.0f, 52.0f, with_alpha(rgba(0xF5, 0x9E, 0x0B), 0.26f));
    alg_canvas_fill_ring_sector(cv, &arc_r, R - 7.5f, 346.0f, 44.0f, with_alpha(rgba(0xF4, 0x3F, 0x5E), 0.30f));
    const float v = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_color active_col = v > 0.82f ? rgba(0xF4, 0x3F, 0x5E)
                               : (v > 0.60f ? rgba(0xF5, 0x9E, 0x0B) : rgba(0x38, 0xBD, 0xF8));
    if (v > 0.01f) {
        alg_canvas_fill_ring_sector(cv, &arc_r, R - 7.5f, 150.0f, v * 240.0f, active_col);
    }
    // Needle
    const float deg = 150.0f + v * 240.0f;
    const float rad = deg * (kPi / 180.0f);
    draw_seg(cv, cx - std::cos(rad) * 6.0f, cy - std::sin(rad) * 6.0f,
             cx + std::cos(rad) * (R - 10.0f), cy + std::sin(rad) * (R - 10.0f),
             th.text, 2.6f, 1.8f);
    fill_dot(cv, cx, cy, 5.0f, active_col);
    fill_dot(cv, cx, cy, 2.2f, th.card_bg);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::lround(v * 100.0f)));
    const alg_rect tr{cx - 28.0f, cy + 10.0f, 56.0f, 16.0f};
    alg_canvas_draw_text_sized(cv, owner, buf, &tr, active_col, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
}

// ----------------------------------------------------------------------------
// 77. 折线图生长 Sparkline Draw
// ----------------------------------------------------------------------------
void c77_init(Card& c) {
    c.input_width = [](float) { return 128.f; };
    alg_spring_init(&c.s1, 1.0f, 0.68f, 0.80f);
}
void c77_click(Card& c, float, float) {
    c.seg = (c.seg + 1) % 3;
    alg_spring_snap(&c.s1, 0.06f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c77_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float w = c.input_width(st.w), x0 = cx - w * .5f;
    const float y_bot = cy + 28.0f, h = 54.0f;
    for (int i = 0; i < 3; ++i) {
        const float gy = y_bot - static_cast<float>(i) * (h * 0.5f);
        draw_seg(cv, x0, gy, x0 + w, gy, with_alpha(th.card_border, 0.55f), 0.9f);
    }
    static constexpr float kData[3][9] = {
        {0.18f, 0.34f, 0.28f, 0.56f, 0.48f, 0.72f, 0.66f, 0.84f, 0.92f},
        {0.72f, 0.42f, 0.65f, 0.30f, 0.78f, 0.52f, 0.88f, 0.46f, 0.74f},
        {0.62f, 0.48f, 0.26f, 0.20f, 0.35f, 0.54f, 0.68f, 0.79f, 0.86f}
    };
    const alg_color cols[3] = {rgba(0x10, 0xB9, 0x81), rgba(0x81, 0x8C, 0xF8), rgba(0x38, 0xBD, 0xF8)};
    const int ds = c.seg % 3;
    const alg_color col = cols[ds];
    const float prog = clampf(c.s1.value, 0.0f, 1.0f);

    algui::PathBuilder line, area;
    for (int i = 0; i < 9; ++i) {
        const float px = x0 + (static_cast<float>(i) / 8.0f) * w;
        const float py = y_bot - kData[ds][i] * h;
        if (i == 0) {
            line.move_to(px, py);
            area.move_to(px, y_bot).line_to(px, py);
        } else {
            line.line_to(px, py);
            area.line_to(px, py);
        }
    }
    area.line_to(x0 + w, y_bot).close();
    // Area fill clipped to [0, prog]
    const alg_rect clip_a{x0 - 2.0f, y_bot - h - 8.0f, (w + 4.0f) * prog, h + 12.0f};
    alg_canvas_push_clip_rect(cv, &clip_a);
    area.fill(cv, with_alpha(col, 0.20f));
    alg_canvas_pop_clip(cv);

    if (prog > 0.01f) stroke_path_ex(cv, line, col, 2.6f, 0.0f, prog, 3.2f);
    // Hover crosshair + tip dot
    const int hi_idx = c.hovered ? static_cast<int>(clampf(std::round(c.mx * 8.0f), 0.0f, 8.0f)) : 8;
    const float tx = x0 + (static_cast<float>(hi_idx) / 8.0f) * w;
    const float ty = y_bot - kData[ds][hi_idx] * h;
    if (prog > static_cast<float>(hi_idx) / 8.0f - 0.05f) {
        if (c.hovered) draw_seg(cv, tx, y_bot - h, tx, y_bot, with_alpha(col, 0.45f), 1.0f);
        fill_glow_dot(cv, tx, ty, 3.8f, col);
    }
}

// ----------------------------------------------------------------------------
// 78. 环形图扫出 Donut Sweep
// ----------------------------------------------------------------------------
void c78_init(Card& c) {
    alg_spring_init(&c.s1, 0.44f, 0.42f, 0.62f);
    alg_spring_init(&c.s2, 0.32f, 0.46f, 0.62f);
    alg_spring_init(&c.s3, 0.24f, 0.50f, 0.62f);
    alg_spring_init(&c.s4, -90.0f, 0.52f, 0.68f);
}
void c78_click(Card& c, float, float) {
    c.seg = (c.seg + 1) % 3;
    static constexpr float kPre[3][3] = {
        {0.44f, 0.32f, 0.24f}, {0.62f, 0.22f, 0.16f}, {0.26f, 0.48f, 0.26f}
    };
    alg_spring_set_target(&c.s1, kPre[c.seg][0]);
    alg_spring_set_target(&c.s2, kPre[c.seg][1]);
    alg_spring_set_target(&c.s3, kPre[c.seg][2]);
    alg_spring_set_target(&c.s4, c.s4.target + 90.0f);
}
void c78_paint(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float R = 35.0f;
    const alg_rect ring{cx - R, cy - R, R * 2.0f, R * 2.0f};
    alg_canvas_fill_ring_sector(cv, &ring, R - 11.0f, 0.0f, 360.0f, with_alpha(th.muted, 0.55f));
    const float v[3] = {maxf(0.02f, c.s1.value), maxf(0.02f, c.s2.value), maxf(0.02f, c.s3.value)};
    const float sum = v[0] + v[1] + v[2];
    const alg_color cols[3] = {rgba(0x63, 0x66, 0xF1), rgba(0x38, 0xBD, 0xF8), rgba(0xEC, 0x48, 0x99)};
    float ang = c.s4.value;
    for (int i = 0; i < 3; ++i) {
        const float sw = (v[i] / sum) * 360.0f;
        const float draw_sw = maxf(2.0f, sw - 4.0f);
        alg_canvas_fill_ring_sector(cv, &ring, R - 11.0f, ang + 2.0f, draw_sw, cols[i]);
        ang += sw;
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::lround((v[0] / sum) * 100.0f)));
    const alg_rect tr{cx - 24.0f, cy - 10.0f, 48.0f, 20.0f};
    alg_canvas_draw_text_sized(cv, owner, buf, &tr, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.0f);
}

// ----------------------------------------------------------------------------
// 79. 柱状图升起 Bar Grow
// ----------------------------------------------------------------------------
void c79_init(Card& c) {
    c.input_width = [](float) { return 6.f * 20.5f; };
    alg_spring_init(&c.s1, 0.58f, 0.34f, 0.50f);
    alg_spring_init(&c.s2, 0.88f, 0.38f, 0.48f);
    alg_spring_init(&c.s3, 0.46f, 0.42f, 0.46f);
    alg_spring_init(&c.s4, 0.94f, 0.46f, 0.44f);
}
void c79_click(Card& c, float, float) {
    c.seg = (c.seg + 1) % 3;
    static constexpr float kSets[3][4] = {
        {0.58f, 0.88f, 0.46f, 0.94f},
        {0.92f, 0.44f, 0.82f, 0.55f},
        {0.38f, 0.72f, 0.96f, 0.64f}
    };
    alg_spring_snap(&c.s1, 0.06f); alg_spring_set_target(&c.s1, kSets[c.seg][0]);
    alg_spring_snap(&c.s2, 0.06f); alg_spring_set_target(&c.s2, kSets[c.seg][1]);
    alg_spring_snap(&c.s3, 0.06f); alg_spring_set_target(&c.s3, kSets[c.seg][2]);
    alg_spring_snap(&c.s4, 0.06f); alg_spring_set_target(&c.s4, kSets[c.seg][3]);
}
void c79_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float base_y = cy + 30.0f;
    draw_seg(cv, cx - 64.0f, base_y, cx + 64.0f, base_y, th.card_border, 1.4f);
    const float vals[6] = {
        c.s1.value, c.s2.value, c.s3.value, c.s4.value,
        lerpf(c.s2.value, c.s4.value, 0.45f), lerpf(c.s1.value, c.s3.value, 0.65f)
    };
    const int hov_i = c.hovered ? static_cast<int>(clampf(std::floor(c.mx * 6.0f), 0.0f, 5.0f)) : -1;
    const float step = c.input_width(st.w) / 6.f;
    for (int i = 0; i < 6; ++i) {
        const float u = static_cast<float>(i) / 5.0f;
        const float bx = cx + (static_cast<float>(i) - 2.5f) * step - 6.75f;
        const float bh = clampf(vals[i], 0.06f, 1.15f) * 56.0f + (hov_i == i ? 5.0f : 0.0f);
        const alg_rect bar{bx, base_y - bh, 13.5f, bh};
        const alg_color c0 = lerp_color(rgba(0x38, 0xBD, 0xF8), rgba(0x63, 0x66, 0xF1), u);
        const alg_color c1 = lerp_color(rgba(0x02, 0x84, 0xC7), rgba(0xEC, 0x48, 0x99), u);
        alg_canvas_fill_round_rect_gradient(cv, &bar, 4.0f,
            hov_i == i ? lerp_color(c0, rgba(255, 255, 255), 0.25f) : c0, c1, 0);
    }
}

// ----------------------------------------------------------------------------
// 80. 六边形脉冲 Hex Pulse
// ----------------------------------------------------------------------------
void c80_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.55f, 0.82f);
    alg_spring_init(&c.s2, 0.0f, 0.24f, 0.36f);
}
void c80_click(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
    alg_spring_impulse(&c.s2, 6.0f);
}
void c80_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_color pal[4] = {
        rgba(0x38, 0xBD, 0xF8), rgba(0xA8, 0x55, 0xF7), rgba(0x10, 0xB9, 0x81), rgba(0xF5, 0x9E, 0x0B)
    };
    const alg_color col = pal[c.counter & 3];
    auto build_hex = [&](float rad, float rot, algui::PathBuilder& out) {
        for (int i = 0; i < 6; ++i) {
            const float a = rot + static_cast<float>(i) * (kPi / 3.0f);
            const float x = cx + std::cos(a) * rad;
            const float y = cy + std::sin(a) * rad;
            if (i == 0) out.move_to(x, y); else out.line_to(x, y);
        }
        out.close();
    };
    // 3 continuous radiating hex rings
    for (int k = 0; k < 3; ++k) {
        const float u = pos_mod(time_s * 0.45f + static_cast<float>(k) / 3.0f, 1.0f);
        algui::PathBuilder ring;
        build_hex(16.0f + u * 25.0f, -kPi * 0.5f + u * 0.25f, ring);
        stroke_path_ex(cv, ring, with_alpha(col, (1.0f - u) * 0.72f), 1.8f);
    }
    // Click shockwave hex
    const float sw = clampf(c.s1.value, 0.0f, 1.0f);
    if (sw > 0.01f && sw < 0.98f) {
        algui::PathBuilder wave;
        build_hex(16.0f + sw * 28.0f, -kPi * 0.5f, wave);
        stroke_path_ex(cv, wave, with_alpha(rgba(255, 255, 255), 1.0f - sw), 2.6f, -1.0f, 1.0f, 4.0f);
    }
    // Central hex core
    const float cr = 16.0f + clampf(c.s2.value, -2.0f, 4.5f);
    algui::PathBuilder core;
    build_hex(cr, -kPi * 0.5f, core);
    core.fill(cv, with_alpha(col, 0.28f));
    stroke_path_ex(cv, core, col, 2.4f, -1.0f, 1.0f, 3.6f);
    fill_dot(cv, cx, cy, 3.8f, lerp_color(col, rgba(255, 255, 255), 0.5f));
}

// ----------------------------------------------------------------------------
// 81. 音频均衡器 Equalizer
// ----------------------------------------------------------------------------
void c81_init(Card& c) {
    c.input_width = [](float) { return 8.f * 13.5f; };
    alg_spring_init(&c.s1, 1.0f, 0.30f, 0.65f);
    alg_spring_init(&c.s2, 0.0f, 0.26f, 0.38f);
}
void c81_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 0.16f : 1.0f);
    alg_spring_impulse(&c.s2, 9.0f);
}
void c81_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float base_y = cy + 28.0f;
    const float gain = clampf(c.s1.value, 0.10f, 1.3f);
    const float kick = maxf(0.0f, c.s2.value) * 8.0f;
    constexpr int N = 9;
    for (int i = 0; i < N; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(N - 1);
        const float bx = cx + (u - .5f) * c.input_width(st.w) - 4.25f;
        const float wave = 0.5f + 0.5f * std::sin(time_s * (4.2f + static_cast<float>(i) * 0.55f) + static_cast<float>(i) * 1.1f);
        const float wave2 = 0.5f + 0.5f * std::cos(time_s * 2.7f - static_cast<float>(i) * 0.8f);
        const float hov_boost = c.hovered ? maxf(0.0f, 1.0f - std::fabs(c.mx - u) * 3.8f) * 18.0f : 0.0f;
        const float h = clampf((10.0f + (wave * 0.65f + wave2 * 0.35f) * 42.0f) * gain + (i < 3 ? kick : kick * 0.3f) + hov_boost, 5.0f, 56.0f);
        const alg_color col = lerp_color(rgba(0x38, 0xBD, 0xF8), rgba(0xEC, 0x48, 0x99), u);
        const alg_rect bar{bx, base_y - h, 8.5f, h};
        alg_canvas_fill_round_rect(cv, &bar, 3.5f, col);
        // Floating peak cap
        const float cap_y = base_y - minf(60.0f, h + 5.0f + wave2 * 4.0f * gain);
        const alg_rect cap{bx, cap_y, 8.5f, 2.5f};
        alg_canvas_fill_round_rect(cv, &cap, 1.2f, lerp_color(col, th.text, 0.45f));
    }
}

// ----------------------------------------------------------------------------
// 82. 双螺旋扭转 DNA Helix
// ----------------------------------------------------------------------------
void c82_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.38f, 0.68f);
}
void c82_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    c.counter++;
    alg_spring_set_target(&c.s1, c.toggled ? -1.5f : 1.0f);
}
void c82_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    c.f1 += dt * 2.3f * c.s1.value * (c.hovered ? 1.7f : 1.0f);
}
void c82_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_color c_a = (c.counter & 1) ? rgba(0x10, 0xB9, 0x81) : rgba(0x38, 0xBD, 0xF8);
    const alg_color c_b = (c.counter & 1) ? rgba(0xF5, 0x9E, 0x0B) : rgba(0xEC, 0x48, 0x99);
    constexpr int M = 28;
    algui::PathBuilder s_a, s_b;
    for (int i = 0; i <= M; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(M);
        const float x = lerpf(cx - 60.0f, cx + 60.0f, u);
        const float ph = u * 2.1f * 2.0f * kPi + c.f1;
        const float ya = cy + std::sin(ph) * 21.0f;
        const float yb = cy + std::sin(ph + kPi) * 21.0f;
        if (i == 0) { s_a.move_to(x, ya); s_b.move_to(x, yb); }
        else { s_a.line_to(x, ya); s_b.line_to(x, yb); }
    }
    // Base-pair rungs
    constexpr int R = 10;
    for (int i = 0; i < R; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(R);
        const float x = lerpf(cx - 56.0f, cx + 56.0f, u);
        const float ph = u * 2.1f * 2.0f * kPi + c.f1;
        const float ya = cy + std::sin(ph) * 21.0f;
        const float yb = cy + std::sin(ph + kPi) * 21.0f;
        const float depth = 0.45f + 0.55f * std::fabs(std::cos(ph));
        draw_seg(cv, x, ya, x, yb, with_alpha(th.subtext, depth * 0.65f), 1.6f);
    }
    stroke_path_ex(cv, s_b, c_b, 2.5f, -1.0f, 1.0f, 2.0f);
    stroke_path_ex(cv, s_a, c_a, 2.5f, -1.0f, 1.0f, 2.0f);
    // Glowing nucleotide beads on rungs
    for (int i = 0; i < R; ++i) {
        const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(R);
        const float x = lerpf(cx - 56.0f, cx + 56.0f, u);
        const float ph = u * 2.1f * 2.0f * kPi + c.f1;
        const float z = std::cos(ph);
        fill_dot(cv, x, cy + std::sin(ph) * 21.0f, 2.8f + z * 0.9f, c_a);
        fill_dot(cv, x, cy + std::sin(ph + kPi) * 21.0f, 2.8f - z * 0.9f, c_b);
    }
}

// ----------------------------------------------------------------------------
// 83. 闪电脉冲 Lightning Flash
// ----------------------------------------------------------------------------
void c83_init(Card& c) {
    alg_spring_init(&c.s1, 0.52f, 0.36f, 0.85f);
    alg_spring_init(&c.s2, 0.0f, 0.18f, 0.42f);
}
void c83_click(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, 1.0f);
    alg_spring_set_target(&c.s1, 0.35f);
    alg_spring_snap(&c.s2, 1.0f);
    alg_spring_set_target(&c.s2, 0.0f);
}
void c83_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float flicker = 0.72f + 0.28f * std::sin(time_s * 16.0f) * std::cos(time_s * 7.0f);
    const float power = clampf(c.s1.value * flicker + c.s2.value * 0.5f, 0.25f, 1.0f);
    const float sign = (c.counter & 1) ? -1.0f : 1.0f;
    const float jx = std::sin(time_s * 24.0f + static_cast<float>(c.counter)) * (2.0f + c.s2.value * 5.0f);

    // Ambient flash halo
    const alg_rect halo{cx - 46.0f, cy - 34.0f, 92.0f, 68.0f};
    alg_canvas_fill_ellipse_gradient(cv, &halo,
        with_alpha(rgba(0x38, 0xBD, 0xF8), power * 0.35f), rgba(0x38, 0xBD, 0xF8, 0));

    algui::PathBuilder bolt;
    bolt.move_to(cx + sign * 8.0f, cy - 33.0f)
        .line_to(cx - sign * 12.0f + jx * 0.5f, cy - 6.0f)
        .line_to(cx + sign * 6.0f + jx, cy - 3.0f)
        .line_to(cx - sign * 14.0f - jx * 0.4f, cy + 32.0f);
    // Secondary electric fork
    algui::PathBuilder fork;
    fork.move_to(cx - sign * 5.0f + jx * 0.5f, cy - 5.0f)
        .line_to(cx + sign * 22.0f, cy + 8.0f)
        .line_to(cx + sign * 14.0f, cy + 20.0f);

    const alg_color arc_c = (c.counter % 3 == 2) ? rgba(0xFB, 0xBF, 0x24) : rgba(0x38, 0xBD, 0xF8);
    stroke_path_ex(cv, fork, with_alpha(arc_c, power * 0.72f), 1.8f, -1.0f, 1.0f, 3.0f * power);
    stroke_path_ex(cv, bolt, with_alpha(arc_c, power), 4.2f, -1.0f, 1.0f, 6.5f * power);
    stroke_path_ex(cv, bolt, with_alpha(rgba(255, 255, 255), minf(1.0f, power + 0.15f)), 1.9f);
    fill_glow_dot(cv, cx + sign * 8.0f, cy - 33.0f, 3.0f, arc_c);
    fill_glow_dot(cv, cx - sign * 14.0f - jx * 0.4f, cy + 32.0f, 3.0f, arc_c);
}

// ----------------------------------------------------------------------------
// 84. 乌云落雨 Rain Drop
// ----------------------------------------------------------------------------
void c84_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.40f, 0.65f);
    alg_spring_init(&c.s2, 0.0f, 0.25f, 0.35f);
}
void c84_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s2, 7.0f);
}
void c84_tick(Card& c, float dt_ms, float) {
    const float dt = clampf(dt_ms, 0.0f, 50.0f) * 0.001f;
    c.f1 += dt * (1.25f + 1.35f * clampf(c.s1.value, 0.0f, 1.0f));
}
void c84_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float storm = clampf(c.s1.value, 0.0f, 1.0f);
    const float bounce = clampf(c.s2.value, -3.0f, 4.0f);
    const float cl_y = cy - 12.0f - bounce;

    // Falling rain strokes + splash ripples
    const alg_color drop_col = lerp_color(rgba(0x38, 0xBD, 0xF8), rgba(0x81, 0x8C, 0xF8), storm);
    const float slant = 4.0f + storm * 6.5f;
    for (int i = 0; i < 6; ++i) {
        const float u = pos_mod(c.f1 + static_cast<float>(i) * 0.19f + static_cast<float>(i & 1) * 0.41f, 1.0f);
        const float rx0 = cx - 30.0f + static_cast<float>(i) * 12.0f;
        const float ry = lerpf(cl_y + 10.0f, cy + 30.0f, u);
        const float rx = rx0 - u * slant;
        const float alpha = (u < 0.82f) ? 0.9f : clampf((1.0f - u) / 0.18f, 0.0f, 1.0f);
        draw_seg(cv, rx, ry - 7.5f, rx - slant * 0.25f, ry, with_alpha(drop_col, alpha), 2.0f);
        if (u > 0.78f) {
            const float ru = (u - 0.78f) / 0.22f;
            const alg_rect rip{rx - 2.0f - ru * 7.0f, cy + 28.0f - ru * 1.5f, 4.0f + ru * 14.0f, 2.0f + ru * 3.0f};
            alg_canvas_stroke_round_rect(cv, &rip, 4.0f, with_alpha(drop_col, (1.0f - ru) * 0.65f), 1.0f);
        }
    }
    // Sculpted vector cloud
    const alg_color cl_c = lerp_color(th.dark ? rgba(0xCB, 0xD5, 0xE1) : rgba(0x94, 0xA3, 0xB8),
                                      rgba(0x47, 0x55, 0x69), storm);
    const alg_rect c1{cx - 34.0f, cl_y - 10.0f, 26.0f, 24.0f};
    const alg_rect c2{cx - 18.0f, cl_y - 22.0f, 34.0f, 34.0f};
    const alg_rect c3{cx + 6.0f, cl_y - 12.0f, 26.0f, 26.0f};
    const alg_rect cb{cx - 24.0f, cl_y - 2.0f, 46.0f, 16.0f};
    alg_canvas_fill_ellipse(cv, &c1, cl_c);
    alg_canvas_fill_ellipse(cv, &c2, lerp_color(cl_c, rgba(255, 255, 255), 0.18f));
    alg_canvas_fill_ellipse(cv, &c3, cl_c);
    alg_canvas_fill_round_rect(cv, &cb, 8.0f, cl_c);
}

// ----------------------------------------------------------------------------
// 85. 朝阳绽放 Sunburst Bloom
// ----------------------------------------------------------------------------
void c85_init(Card& c) {
    alg_spring_init(&c.s1, 0.94f, 0.42f, 0.44f);
    alg_spring_init(&c.s2, 0.0f, 0.65f, 0.68f);
}
void c85_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 0.50f : 1.0f);
    alg_spring_impulse(&c.s2, 260.0f);
}
void c85_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float bloom = clampf(c.s1.value, 0.35f, 1.25f);
    const float rot = time_s * 0.48f + c.s2.value * (kPi / 180.0f);
    // Warm ambient glow
    const float gr = 38.0f * bloom;
    const alg_rect halo{cx - gr, cy - gr, gr * 2.0f, gr * 2.0f};
    alg_canvas_fill_ellipse_gradient(cv, &halo, rgba(0xFB, 0xBF, 0x24, 120), rgba(0xFB, 0xBF, 0x24, 0));
    // 12 alternating long/short rays
    for (int i = 0; i < 12; ++i) {
        const float a = rot + static_cast<float>(i) * (kPi / 6.0f);
        const bool lng = (i % 2 == 0);
        const float r0 = 15.0f + bloom * 4.0f;
        const float r1 = r0 + (lng ? 16.5f : 10.5f) * bloom;
        draw_seg(cv, cx + std::cos(a) * r0, cy + std::sin(a) * r0,
                 cx + std::cos(a) * r1, cy + std::sin(a) * r1,
                 lng ? rgba(0xF5, 0x9E, 0x0B) : rgba(0xFB, 0x92, 0x3C),
                 lng ? 2.8f : 2.0f, 1.6f);
    }
    const float sr = 12.0f + bloom * 3.5f;
    const alg_rect sun{cx - sr, cy - sr, sr * 2.0f, sr * 2.0f};
    alg_canvas_fill_ellipse_gradient(cv, &sun, rgba(0xFE, 0xF0, 0x8A), rgba(0xF5, 0x9E, 0x0B));
}

// ----------------------------------------------------------------------------
// 86. 航线虚迹 Route Trace
// ----------------------------------------------------------------------------
void c86_init(Card& c) {
    alg_spring_init(&c.s1, 0.68f, 0.92f, 0.88f);
}
void c86_click(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, 0.06f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c86_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float x0 = cx - 58.0f, y0 = cy + 18.0f;
    const float qx = cx - 2.0f,  qy = cy - 36.0f;
    const float x2 = cx + 58.0f, y2 = cy - 12.0f;

    // Subtle map horizon curve
    algui::PathBuilder grid;
    grid.move_to(cx - 66.0f, cy + 26.0f).quad_to(cx, cy + 12.0f, cx + 66.0f, cy + 26.0f);
    stroke_path_ex(cv, grid, with_alpha(th.card_border, 0.65f), 1.0f);

    algui::PathBuilder route;
    route.move_to(x0, y0).quad_to(qx, qy, x2, y2);
    const float dash[2] = {5.0f, 5.0f};
    stroke_path_ex(cv, route, with_alpha(th.subtext, 0.45f), 1.8f, -1.0f, 1.0f, 0.0f, dash, 2, -time_s * 16.0f);

    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_color col = (c.counter & 1) ? rgba(0xEC, 0x48, 0x99) : rgba(0x38, 0xBD, 0xF8);
    if (t > 0.01f) stroke_path_ex(cv, route, col, 2.4f, 0.0f, t, 3.0f);

    // City markers
    fill_dot(cv, x0, y0, 4.0f, col);
    fill_dot(cv, x2, y2, 4.0f, rgba(0x10, 0xB9, 0x81));
    const float pr = 6.0f + pos_mod(time_s * 0.9f, 1.0f) * 7.0f;
    const alg_rect prc{x2 - pr, y2 - pr, pr * 2.0f, pr * 2.0f};
    alg_canvas_stroke_round_rect(cv, &prc, pr, with_alpha(rgba(0x10, 0xB9, 0x81), 1.0f - (pr - 6.0f) / 7.0f), 1.2f);

    // Airplane on Bezier tangent
    const float u = 1.0f - t;
    const float px = u * u * x0 + 2.0f * u * t * qx + t * t * x2;
    const float py = u * u * y0 + 2.0f * u * t * qy + t * t * y2;
    const float dx = 2.0f * u * (qx - x0) + 2.0f * t * (x2 - qx);
    const float dy = 2.0f * u * (qy - y0) + 2.0f * t * (y2 - qy);
    const float ang = std::atan2(dy, dx) * (180.0f / kPi);
    alg_canvas_push_rotation(cv, ang, px, py);
    algui::PathBuilder plane;
    plane.move_to(px + 10.0f, py)
         .line_to(px - 8.0f, py - 7.5f)
         .line_to(px - 4.0f, py)
         .line_to(px - 8.0f, py + 7.5f)
         .close();
    plane.fill(cv, th.text);
    alg_canvas_pop_rotation(cv);
}

// ----------------------------------------------------------------------------
// 87. 图钉定位波 Pin Radar
// ----------------------------------------------------------------------------
void c87_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.34f, 0.30f);
    alg_spring_init(&c.s2, 1.0f, 0.65f, 0.85f);
}
void c87_click(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, -24.0f);
    alg_spring_set_target(&c.s1, 0.0f);
    alg_spring_snap(&c.s2, 0.0f);
    alg_spring_set_target(&c.s2, 1.0f);
}
void c87_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float gy = cy + 19.0f;
    const alg_color col = (c.counter & 1) ? rgba(0x63, 0x66, 0xF1) : rgba(0xF4, 0x3F, 0x5E);
    // Expanding perspective ground rings
    for (int i = 0; i < 2; ++i) {
        const float u = pos_mod(time_s * 0.58f + static_cast<float>(i) * 0.5f, 1.0f);
        const float rx = 8.0f + u * 38.0f;
        const float ry = rx * 0.34f;
        const alg_rect rr{cx - rx, gy - ry, rx * 2.0f, ry * 2.0f};
        alg_canvas_stroke_round_rect(cv, &rr, ry, with_alpha(col, (1.0f - u) * 0.72f), 1.6f);
    }
    const float ping = clampf(c.s2.value, 0.0f, 1.0f);
    if (ping > 0.01f && ping < 0.98f) {
        const float rx = 8.0f + ping * 46.0f;
        const float ry = rx * 0.34f;
        const alg_rect rr{cx - rx, gy - ry, rx * 2.0f, ry * 2.0f};
        alg_canvas_stroke_round_rect(cv, &rr, ry, with_alpha(col, (1.0f - ping)), 2.4f);
    }
    // Pin drop shadow
    const float lift = clampf(-c.s1.value, 0.0f, 26.0f);
    const float bob = std::sin(time_s * 2.8f) * 2.2f;
    const float sh_r = clampf(8.5f - lift * 0.18f, 3.0f, 9.0f);
    const alg_rect sh{cx - sh_r, gy - sh_r * 0.32f, sh_r * 2.0f, sh_r * 0.64f};
    alg_canvas_fill_ellipse(cv, &sh, with_alpha(rgba(0, 0, 0), th.dark ? 0.45f : 0.22f));
    // Sculpted teardrop map pin
    const float py = gy + c.s1.value + bob;
    algui::PathBuilder pin;
    pin.move_to(cx, py)
       .cubic_to(cx - 14.0f, py - 14.0f, cx - 16.0f, py - 34.0f, cx, py - 34.0f)
       .cubic_to(cx + 16.0f, py - 34.0f, cx + 14.0f, py - 14.0f, cx, py)
       .close();
    pin.fill(cv, col);
    fill_dot(cv, cx, py - 21.5f, 5.0f, th.card_bg);
}

// ----------------------------------------------------------------------------
// 88. 路径迷宫线 Path Maze
// ----------------------------------------------------------------------------
void c88_init(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 1.05f, 0.92f);
}
void c88_click(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_snap(&c.s1, 0.06f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void c88_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    constexpr int COLS = 7, ROWS = 4;
    const float cell = 17.0f;
    const float ox = cx - static_cast<float>(COLS) * cell * 0.5f;
    const float oy = cy - static_cast<float>(ROWS) * cell * 0.5f;

    struct CellPt { int x, y; };
    static constexpr CellPt kRouteA[24] = {
        {0,0},{0,1},{1,1},{1,0},{2,0},{3,0},{3,1},{2,1},{2,2},{1,2},{1,3},{2,3},
        {3,3},{4,3},{4,2},{4,1},{4,0},{5,0},{6,0},{6,1},{5,1},{5,2},{6,2},{6,3}
    };
    static constexpr CellPt kRouteB[26] = {
        {0,0},{0,1},{0,2},{0,3},{1,3},{1,2},{2,2},{2,1},{1,1},{1,0},{2,0},{3,0},
        {3,1},{3,2},{3,3},{4,3},{5,3},{5,2},{4,2},{4,1},{4,0},{5,0},{6,0},{6,1},{6,2},{6,3}
    };
    const CellPt* route = c.toggled ? kRouteB : kRouteA;
    const int n_pts = c.toggled ? 26 : 24;

    bool open_r[ROWS][COLS - 1]{};
    bool open_d[ROWS - 1][COLS]{};
    auto carve = [&](int x0, int y0, int x1, int y1) {
        if (x1 == x0 + 1 && y1 == y0) open_r[y0][x0] = true;
        else if (x0 == x1 + 1 && y1 == y0) open_r[y0][x1] = true;
        else if (y1 == y0 + 1 && x1 == x0) open_d[y0][x0] = true;
        else if (y0 == y1 + 1 && x1 == x0) open_d[y1][x0] = true;
    };
    for (int i = 0; i + 1 < n_pts; ++i) carve(route[i].x, route[i].y, route[i + 1].x, route[i + 1].y);
    if (!c.toggled) { carve(0,1,0,2); carve(0,2,0,3); carve(3,1,3,2); carve(4,3,5,3); }
    else { carve(1,3,2,3); carve(6,1,5,1); }

    // Maze walls
    algui::PathBuilder walls;
    const float mw = static_cast<float>(COLS) * cell;
    const float mh = static_cast<float>(ROWS) * cell;
    walls.move_to(ox, oy).line_to(ox + mw, oy);
    walls.move_to(ox, oy + mh).line_to(ox + mw, oy + mh);
    walls.move_to(ox, oy + cell).line_to(ox, oy + mh);
    walls.move_to(ox + mw, oy).line_to(ox + mw, oy + mh - cell);
    for (int r = 0; r < ROWS; ++r) {
        for (int col = 0; col < COLS - 1; ++col) {
            if (!open_r[r][col]) {
                const float wx = ox + static_cast<float>(col + 1) * cell;
                walls.move_to(wx, oy + static_cast<float>(r) * cell)
                     .line_to(wx, oy + static_cast<float>(r + 1) * cell);
            }
        }
    }
    for (int r = 0; r < ROWS - 1; ++r) {
        for (int col = 0; col < COLS; ++col) {
            if (!open_d[r][col]) {
                const float wy = oy + static_cast<float>(r + 1) * cell;
                walls.move_to(ox + static_cast<float>(col) * cell, wy)
                     .line_to(ox + static_cast<float>(col + 1) * cell, wy);
            }
        }
    }
    stroke_path_ex(cv, walls, with_alpha(th.subtext, 0.55f), 1.6f);

    // Solution path
    algui::PathBuilder sol;
    for (int i = 0; i < n_pts; ++i) {
        const float px = ox + (static_cast<float>(route[i].x) + 0.5f) * cell;
        const float py = oy + (static_cast<float>(route[i].y) + 0.5f) * cell;
        if (i == 0) sol.move_to(px, py); else sol.line_to(px, py);
    }
    const float prog = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_color sol_c = c.toggled ? rgba(0xA8, 0x55, 0xF7) : rgba(0x38, 0xBD, 0xF8);
    if (prog > 0.01f) stroke_path_ex(cv, sol, sol_c, 3.0f, 0.0f, prog, 3.2f);
    fill_dot(cv, ox + 0.5f * cell, oy + 0.5f * cell, 3.4f, rgba(0x10, 0xB9, 0x81));
    fill_dot(cv, ox + (static_cast<float>(COLS) - 0.5f) * cell,
             oy + (static_cast<float>(ROWS) - 0.5f) * cell, 3.4f, rgba(0xF5, 0x9E, 0x0B));
}

// ----------------------------------------------------------------------------
// 89. 激光扫描线 Laser Scan
// ----------------------------------------------------------------------------
void c89_init(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.35f, 0.70f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.72f);
}
void c89_click(Card& c, float, float) {
    c.counter++;
    c.toggled = !c.toggled;
    alg_spring_snap(&c.s2, 1.0f);
    alg_spring_set_target(&c.s2, 0.0f);
}
void c89_paint(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& st, const Theme& th, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_rect box{cx - 52.0f, cy - 31.0f, 104.0f, 62.0f};
    const alg_color cols[3] = {rgba(0x10, 0xB9, 0x81), rgba(0xF4, 0x3F, 0x5E), rgba(0x38, 0xBD, 0xF8)};
    const alg_color lc = cols[c.counter % 3];

    alg_canvas_fill_round_rect(cv, &box, 8.0f, with_alpha(th.surface, 0.75f));
    // Barcode / target pattern inside
    for (int i = 0; i < 9; ++i) {
        const float bw = (i % 3 == 0) ? 5.0f : 2.5f;
        const alg_rect bar{box.x + 15.0f + static_cast<float>(i) * 8.5f, box.y + 15.0f, bw, 32.0f};
        alg_canvas_fill_round_rect(cv, &bar, 1.2f, with_alpha(th.subtext, 0.28f));
    }
    // Scanning laser curtain + bright core beam
    const float scan = 0.5f + 0.5f * std::sin(time_s * (c.hovered ? 3.8f : 2.3f));
    alg_canvas_push_clip_round_rect(cv, &box, 8.0f);
    if (!c.toggled) {
        const float ly = lerpf(box.y + 6.0f, box.y + box.h - 6.0f, scan);
        const alg_rect trail{box.x, ly - 14.0f, box.w, 14.0f};
        alg_canvas_fill_round_rect_gradient(cv, &trail, 0.0f, with_alpha(lc, 0.0f), with_alpha(lc, 0.36f), 0);
        draw_seg(cv, box.x + 3.0f, ly, box.x + box.w - 3.0f, ly, lc, 2.4f, 4.5f);
        draw_seg(cv, box.x + 3.0f, ly, box.x + box.w - 3.0f, ly, rgba(255, 255, 255, 210), 1.0f);
    } else {
        const float lx = lerpf(box.x + 8.0f, box.x + box.w - 8.0f, scan);
        const alg_rect trail{lx - 18.0f, box.y, 18.0f, box.h};
        alg_canvas_fill_round_rect_gradient(cv, &trail, 0.0f, with_alpha(lc, 0.0f), with_alpha(lc, 0.36f), 1);
        draw_seg(cv, lx, box.y + 3.0f, lx, box.y + box.h - 3.0f, lc, 2.4f, 4.5f);
        draw_seg(cv, lx, box.y + 3.0f, lx, box.y + box.h - 3.0f, rgba(255, 255, 255, 210), 1.0f);
    }
    const float flash = clampf(c.s2.value, 0.0f, 1.0f);
    if (flash > 0.02f) alg_canvas_fill_round_rect(cv, &box, 8.0f, with_alpha(lc, flash * 0.32f));
    alg_canvas_pop_clip(cv);

    // 4 L-shaped viewfinder brackets
    const float cl = 13.0f;
    algui::PathBuilder br;
    br.move_to(box.x, box.y + cl).line_to(box.x, box.y).line_to(box.x + cl, box.y);
    br.move_to(box.x + box.w - cl, box.y).line_to(box.x + box.w, box.y).line_to(box.x + box.w, box.y + cl);
    br.move_to(box.x + box.w, box.y + box.h - cl).line_to(box.x + box.w, box.y + box.h).line_to(box.x + box.w - cl, box.y + box.h);
    br.move_to(box.x + cl, box.y + box.h).line_to(box.x, box.y + box.h).line_to(box.x, box.y + box.h - cl);
    stroke_path_ex(cv, br, lc, 2.4f, -1.0f, 1.0f, 2.2f);
}

} // namespace

void register_set_3(std::vector<Card>& out) {
    out.push_back(make_card(60, "无限流光", "Infinity Loop", "点击切换双流光加速", c60_init, c60_click, nullptr, c60_tick, c60_paint));
    out.push_back(make_card(61, "橡皮筋弦", "Elastic String", "悬停/点击拨动琴弦", c61_init, c61_click, c61_hover, nullptr, c61_paint));
    out.push_back(make_card(62, "手写签名", "Signature Draw", "点击重新书写签名", c62_init, c62_click, nullptr, nullptr, c62_paint));
    out.push_back(make_card(63, "脉冲心电", "ECG Pulse", "点击切换心率档位", c63_init, c63_click, nullptr, c63_tick, c63_paint));
    out.push_back(make_card(64, "蚂蚁虚线", "Marching Ants", "悬停加速 · 点击切换选区", c64_init, c64_click, nullptr, c64_tick, c64_paint));
    out.push_back(make_card(65, "流体变形球", "Morph Blob", "点击变形 · 悬停牵引", c65_init, c65_click, c65_hover, nullptr, c65_paint));
    out.push_back(make_card(66, "示波正弦", "Sine Wave", "点击切谐波 · 悬停调频", c66_init, c66_click, c66_hover, nullptr, c66_paint));
    out.push_back(make_card(67, "轨道卫星", "Orbit Dots", "点击跃迁加速轨道", c67_init, c67_click, nullptr, c67_tick, c67_paint));
    out.push_back(make_card(68, "螺旋展开", "Spiral Unwind", "点击展开/收卷螺旋", c68_init, c68_click, nullptr, nullptr, c68_paint));
    out.push_back(make_card(69, "雷达扫描", "Radar Sweep", "点击触发声呐脉冲", c69_init, c69_click, nullptr, c69_tick, c69_paint));
    out.push_back(make_card(70, "阻尼指南针", "Compass Needle", "悬停指向 · 点击旋转", c70_init, c70_click, c70_hover, nullptr, c70_paint));
    out.push_back(make_card(71, "钟摆波列", "Pendulum Wave", "点击重置同步相位", c71_init, c71_click, nullptr, c71_tick, c71_paint));
    out.push_back(make_card(72, "牛顿摆球", "Newton Cradle", "点击切换单/双球撞击", c72_init, c72_click, nullptr, c72_tick, c72_paint));
    out.push_back(make_card(73, "瓶中液位", "Liquid Bottle", "点击注水 · 悬停摇晃", c73_init, c73_click, c73_hover, nullptr, c73_paint));
    out.push_back(make_card(74, "沙漏流沙", "Hourglass Sand", "点击翻转 180° 倒计", c74_init, c74_click, nullptr, c74_tick, c74_paint));
    out.push_back(make_card(75, "顺滑指针钟", "Smooth Clock", "点击切换快进/实速", c75_init, c75_click, nullptr, c75_tick, c75_paint));
    out.push_back(make_card(76, "仪表盘指针", "Gauge Needle", "点击轰油门 · 悬停调速", c76_init, c76_click, c76_hover, nullptr, c76_paint));
    out.push_back(make_card(77, "折线图生长", "Sparkline Draw", "点击重绘 · 悬停查点", c77_init, c77_click, nullptr, nullptr, c77_paint));
    out.push_back(make_card(78, "环形图扫出", "Donut Sweep", "点击切换扇区比例", c78_init, c78_click, nullptr, nullptr, c78_paint));
    out.push_back(make_card(79, "柱状图升起", "Bar Grow", "点击重排 · 悬停高亮", c79_init, c79_click, nullptr, nullptr, c79_paint));
    out.push_back(make_card(80, "六边形脉冲", "Hex Pulse", "点击释放能量冲击波", c80_init, c80_click, nullptr, nullptr, c80_paint));
    out.push_back(make_card(81, "音频均衡器", "Equalizer", "点击静音 · 悬停增益", c81_init, c81_click, nullptr, nullptr, c81_paint));
    out.push_back(make_card(82, "双螺旋扭转", "DNA Helix", "点击反转 · 悬停加速", c82_init, c82_click, nullptr, c82_tick, c82_paint));
    out.push_back(make_card(83, "闪电脉冲", "Lightning Flash", "点击劈下高压闪电", c83_init, c83_click, nullptr, nullptr, c83_paint));
    out.push_back(make_card(84, "乌云落雨", "Rain Drop", "点击切换阵雨/暴雨", c84_init, c84_click, nullptr, c84_tick, c84_paint));
    out.push_back(make_card(85, "朝阳绽放", "Sunburst Bloom", "点击切换日出绽放", c85_init, c85_click, nullptr, nullptr, c85_paint));
    out.push_back(make_card(86, "航线虚迹", "Route Trace", "点击重飞跨洋航线", c86_init, c86_click, nullptr, nullptr, c86_paint));
    out.push_back(make_card(87, "图钉定位波", "Pin Radar", "点击投放定位图钉", c87_init, c87_click, nullptr, nullptr, c87_paint));
    out.push_back(make_card(88, "路径迷宫线", "Path Maze", "点击重算迷宫路径", c88_init, c88_click, nullptr, nullptr, c88_paint));
    out.push_back(make_card(89, "激光扫描线", "Laser Scan", "点击切换横/纵扫描", c89_init, c89_click, nullptr, nullptr, c89_paint));
}

} // namespace micro
