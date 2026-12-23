#include "micro_common.hpp"

namespace micro {
namespace {

inline float maxf(float a, float b) { return a > b ? a : b; }

inline uint8_t u8(float v) {
    return static_cast<uint8_t>(std::lround(clampf(v, 0.0f, 255.0f)));
}

inline alg_layer_filter_desc make_blur_filter(float sigma, float opacity = -1.0f) {
    alg_layer_filter_desc d{};
    d.struct_size = sizeof(d);
    d.flags = ALG_FILTER_BLUR;
    d.blur_sigma_x = sigma;
    d.blur_sigma_y = sigma;
    if (opacity >= 0.0f) {
        d.flags |= ALG_FILTER_OPACITY;
        d.opacity = clampf(opacity, 0.0f, 1.0f);
    }
    return d;
}

inline alg_layer_filter_desc make_backdrop_blur(float sigma) {
    alg_layer_filter_desc d{};
    d.struct_size = sizeof(d);
    d.flags = ALG_FILTER_BACKDROP | ALG_FILTER_BLUR;
    d.blur_sigma_x = sigma;
    d.blur_sigma_y = sigma;
    return d;
}

inline void draw_glass_rect(alg_canvas* cv, const alg_rect& r, float rad, float blur_sigma,
                            alg_color tint, alg_color border, float sheen_pos = 0.35f) {
    alg_canvas_push_clip_round_rect(cv, &r, rad);
    if (blur_sigma > 0.25f) {
        const auto bd = make_backdrop_blur(blur_sigma);
        alg_canvas_push_filter_layer(cv, &r, &bd);
        alg_canvas_fill_round_rect(cv, &r, rad, tint);
        alg_canvas_pop_layer(cv);
    } else {
        alg_canvas_fill_round_rect(cv, &r, rad, tint);
    }
    const alg_rect sheen{
        r.x + r.w * sheen_pos - r.w * 0.42f,
        r.y - r.h * 0.58f,
        r.w * 0.84f,
        r.h * 1.15f
    };
    alg_canvas_fill_ellipse_gradient(cv, &sheen, rgba(255, 255, 255, 62), rgba(255, 255, 255, 0));
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &r, rad, border, 1.15f);
}

inline Card make_card(
    int32_t id, const char* zh, const char* en, const char* hint,
    void (*on_init)(Card&),
    void (*on_click)(Card&, float, float),
    void (*on_hover)(Card&, bool, float, float),
    void (*on_tick)(Card&, float, float),
    void (*on_paint)(alg_canvas*, alg_widget, const Card&, const alg_rect&, const Theme&, float)) {
    Card c{};
    c.id = id;
    c.set_id = 4;
    c.zh = zh;
    c.en = en;
    c.hint = hint;
    c.on_init = on_init;
    c.on_click = on_click;
    c.on_hover = on_hover;
    c.on_tick = on_tick;
    c.on_paint = on_paint;
    return c;
}

// ============================================================================
//  90 液态水滴 Merge Drops
// ============================================================================
void init_90(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.36f, 0.64f);
    alg_spring_init(&c.s2, 0.5f, 0.24f, 0.76f);
    alg_spring_init(&c.s3, 0.5f, 0.24f, 0.76f);
}
void click_90(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s1, c.toggled ? 2.4f : -2.2f);
}
void hover_90(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s2, enter ? clampf(nx, 0.15f, 0.85f) : 0.5f);
    alg_spring_set_target(&c.s3, enter ? clampf(ny, 0.20f, 0.80f) : 0.5f);
}
void paint_90(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
              const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float lock = clampf(c.s1.value, 0.0f, 1.0f);
    const float wave = 14.5f + 12.5f * std::sin(time_s * 2.3f);
    const float sep = lerpf(wave, 11.5f, lock);

    const alg_rect halo{cx - 54.0f, cy - 34.0f, 108.0f, 68.0f};
    alg_canvas_fill_ellipse_gradient(cv, &halo, rgba(0x38, 0xBD, 0xF8, 34), rgba(0x38, 0xBD, 0xF8, 0));

    const alg_rect lb{stage.x + 6.0f, stage.y + 4.0f, stage.w - 12.0f, stage.h - 8.0f};
    const auto gooey = make_gooey_filter(7.2f);
    alg_canvas_push_filter_layer(cv, &lb, &gooey);
    const alg_rect d1{cx - sep - 19.0f, cy - 19.0f, 38.0f, 38.0f};
    const alg_rect d2{cx + sep - 19.0f, cy - 19.0f, 38.0f, 38.0f};
    const alg_rect bridge{cx - 9.0f, cy - 9.0f, 18.0f, 18.0f};
    alg_canvas_fill_ellipse(cv, &d1, rgba(0x38, 0xBD, 0xF8));
    alg_canvas_fill_ellipse(cv, &d2, rgba(0x81, 0x8C, 0xF8));
    alg_canvas_fill_ellipse(cv, &bridge, rgba(0x60, 0xA5, 0xFA));
    if (c.hovered || std::fabs(c.s2.value - 0.5f) > 0.02f || std::fabs(c.s3.value - 0.5f) > 0.02f) {
        const float px = cx + (c.s2.value - 0.5f) * 72.0f;
        const float py = cy + (c.s3.value - 0.5f) * 44.0f;
        const alg_rect sat{px - 10.5f, py - 10.5f, 21.0f, 21.0f};
        alg_canvas_fill_ellipse(cv, &sat, rgba(0x22, 0xD3, 0xEE));
    }
    alg_canvas_pop_layer(cv);

    const alg_rect g1{cx - sep - 9.0f, cy - 10.0f, 7.0f, 4.5f};
    const alg_rect g2{cx + sep - 9.0f, cy - 10.0f, 7.0f, 4.5f};
    alg_canvas_fill_ellipse(cv, &g1, rgba(255, 255, 255, 115));
    alg_canvas_fill_ellipse(cv, &g2, rgba(255, 255, 255, 115));
}

// ============================================================================
//  91 液态轨道载入 Gooey Orbit
// ============================================================================
void init_91(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.34f, 0.68f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.68f);
}
void click_91(Card& c, float, float) {
    c.counter++;
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.9f : 1.0f);
    alg_spring_impulse(&c.s2, 4.0f);
}
void hover_91(Card& c, bool enter, float, float) {
    alg_spring_set_target(&c.s2, enter ? 1.0f : 0.0f);
}
void paint_91(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
              const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    static constexpr alg_color kCore[3] = {
        rgba(0x10, 0xB9, 0x81), rgba(0x8B, 0x5C, 0xF6), rgba(0xF5, 0x9E, 0x0B)
    };
    static constexpr alg_color kSat[3] = {
        rgba(0x2D, 0xD4, 0xBF), rgba(0xEC, 0x48, 0x99), rgba(0xFB, 0x71, 0x85)
    };
    const int idx = c.counter % 3;
    const float speed = c.s1.value * (c.toggled ? -1.0f : 1.0f);
    const float extra_r = clampf(c.s2.value, -0.2f, 1.4f) * 6.0f;

    const alg_rect lb{cx - 56.0f, cy - 46.0f, 112.0f, 92.0f};
    const auto gooey = make_gooey_filter(5.8f);
    alg_canvas_push_filter_layer(cv, &lb, &gooey);
    const alg_rect core{cx - 13.5f, cy - 13.5f, 27.0f, 27.0f};
    alg_canvas_fill_ellipse(cv, &core, kCore[idx]);
    for (int i = 0; i < 4; ++i) {
        const float phase = static_cast<float>(i) * (kPi * 0.5f);
        const float ang = time_s * 1.75f * speed + phase;
        const float dist = 16.0f + 10.5f * std::sin(time_s * 2.6f + phase) + extra_r;
        const float bx = cx + std::cos(ang) * dist;
        const float by = cy + std::sin(ang) * dist;
        const alg_rect sat{bx - 8.5f, by - 8.5f, 17.0f, 17.0f};
        alg_canvas_fill_ellipse(cv, &sat, kSat[idx]);
    }
    alg_canvas_pop_layer(cv);

    const alg_rect dot{cx - 4.0f, cy - 4.0f, 8.0f, 8.0f};
    alg_canvas_fill_ellipse(cv, &dot, rgba(255, 255, 255, 165));
}

// ============================================================================
//  92 液态分裂按钮 Gooey Split
// ============================================================================
void init_92(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.34f, 0.62f);
    alg_spring_init(&c.s2, 0.0f, 0.48f, 0.72f);
}
void click_92(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_set_target(&c.s2, c.toggled ? 1.0f : 0.0f);
}
void paint_92(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float open = clampf(c.s1.value, 0.0f, 1.25f);
    const float lag = clampf(c.s2.value, 0.0f, 1.15f);
    const float idle_wob = (1.0f - clampf(open, 0.0f, 1.0f)) * (4.0f + 3.0f * std::sin(time_s * 2.8f));
    const float dx = open * 44.0f + idle_wob;
    const float bx = lag * 24.0f;

    const alg_rect lb{cx - 76.0f, cy - 36.0f, 152.0f, 72.0f};
    const auto gooey = make_gooey_filter(5.6f);
    alg_canvas_push_filter_layer(cv, &lb, &gooey);
    const alg_color main_col = lerp_color(rgba(0x63, 0x66, 0xF1), rgba(0xEC, 0x48, 0x99), clampf(open, 0.0f, 1.0f));
    const alg_rect left_orb{cx - dx - 14.0f, cy - 14.0f, 28.0f, 28.0f};
    const alg_rect right_orb{cx + dx - 14.0f, cy - 14.0f, 28.0f, 28.0f};
    const alg_rect center_orb{cx - 18.0f, cy - 18.0f, 36.0f, 36.0f};
    alg_canvas_fill_ellipse(cv, &left_orb, rgba(0x38, 0xBD, 0xF8));
    alg_canvas_fill_ellipse(cv, &right_orb, rgba(0xA8, 0x55, 0xF7));
    if (open > 0.04f && open < 0.92f) {
        const alg_rect b1{cx - bx - 9.5f, cy - 9.5f, 19.0f, 19.0f};
        const alg_rect b2{cx + bx - 9.5f, cy - 9.5f, 19.0f, 19.0f};
        alg_canvas_fill_ellipse(cv, &b1, main_col);
        alg_canvas_fill_ellipse(cv, &b2, main_col);
    }
    alg_canvas_fill_ellipse(cv, &center_orb, main_col);
    alg_canvas_pop_layer(cv);

    alg_canvas_push_rotation(cv, open * 45.0f, cx, cy);
    algui::PathBuilder plus;
    plus.move_to(cx - 7.0f, cy).line_to(cx + 7.0f, cy)
        .move_to(cx, cy - 7.0f).line_to(cx, cy + 7.0f);
    stroke_path_ex(cv, plus, rgba(255, 255, 255), 2.4f);
    alg_canvas_pop_rotation(cv);

    const float icon_a = clampf((open - 0.35f) * 1.65f, 0.0f, 1.0f);
    if (icon_a > 0.02f) {
        alg_canvas_draw_text_sized(cv, owner, "★", &left_orb, with_alpha(rgba(255, 255, 255), icon_a),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
        alg_canvas_draw_text_sized(cv, owner, "↗", &right_orb, with_alpha(rgba(255, 255, 255), icon_a),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.0f);
    }
}

// ============================================================================
//  93 毛玻璃卡片 Glass Frost
// ============================================================================
void init_93(Card& c) {
    alg_spring_init(&c.s1, 7.5f, 0.34f, 0.76f);
    alg_spring_init(&c.s2, 0.35f, 0.28f, 0.80f);
}
void click_93(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 15.0f : 7.5f);
}
void hover_93(Card& c, bool enter, float nx, float) {
    alg_spring_set_target(&c.s2, enter ? clampf(nx, 0.12f, 0.88f) : 0.35f);
}
void paint_93(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float ox = std::sin(time_s * 1.55f) * 34.0f;
    const float oy = std::cos(time_s * 1.15f) * 11.0f;

    const alg_rect o1{cx + ox - 25.0f, cy + oy - 24.0f, 50.0f, 50.0f};
    const alg_rect o2{cx - ox - 22.0f, cy - oy - 20.0f, 44.0f, 44.0f};
    const alg_rect o3{cx - 10.0f + oy * 1.2f, cy - 26.0f, 28.0f, 28.0f};
    alg_canvas_fill_ellipse(cv, &o1, rgba(0xEC, 0x48, 0x99));
    alg_canvas_fill_ellipse(cv, &o2, rgba(0x38, 0xBD, 0xF8));
    alg_canvas_fill_ellipse(cv, &o3, rgba(0xF5, 0x9E, 0x0B));

    const alg_rect glass{cx - 64.0f, cy - 28.0f, 128.0f, 56.0f};
    alg_canvas_draw_round_rect_shadow(cv, &glass, 14.0f, 0.0f, 6.0f, 10.0f, 0.0f, rgba(0, 0, 0, 52));
    draw_glass_rect(cv, glass, 14.0f, clampf(c.s1.value, 2.0f, 18.0f),
                    th.dark ? rgba(255, 255, 255, 28) : rgba(255, 255, 255, 118),
                    rgba(255, 255, 255, th.dark ? 100 : 195), c.s2.value);
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "强磨砂 15px" : "毛玻璃 7.5px", &glass,
                               th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
}

// ============================================================================
//  94 磨砂底栏 Frosted Dock
// ============================================================================
void init_94(Card& c) {
    c.input_width = [](float) { return 116.f; };
    c.seg = 1;
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.52f);
    alg_spring_init(&c.s2, 1.0f, 0.30f, 0.72f);
}
void click_94(Card& c, float nx, float) {
    c.seg = segment_at(nx, 4);
    alg_spring_set_target(&c.s2, static_cast<float>(c.seg));
    alg_spring_impulse(&c.s1, 8.0f);
}
void paint_94(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect wp{cx - 72.0f, cy - 30.0f, 144.0f, 60.0f};
    alg_canvas_push_clip_round_rect(cv, &wp, 12.0f);
    alg_canvas_fill_round_rect_gradient(cv, &wp, 12.0f, rgba(0x31, 0x2E, 0x81), rgba(0x83, 0x18, 0x43), 1);
    const alg_rect b1{wp.x + 12.0f + std::sin(time_s * 1.4f) * 14.0f, wp.y + 8.0f, 44.0f, 44.0f};
    const alg_rect b2{wp.x + 86.0f - std::cos(time_s * 1.2f) * 12.0f, wp.y + 14.0f, 46.0f, 46.0f};
    alg_canvas_fill_ellipse(cv, &b1, rgba(0x06, 0xB6, 0xD4, 195));
    alg_canvas_fill_ellipse(cv, &b2, rgba(0xF5, 0x9E, 0x0B, 185));
    alg_canvas_pop_clip(cv);

    const alg_rect dock{cx - 64.0f, cy - 10.0f, 128.0f, 36.0f};
    draw_glass_rect(cv, dock, 13.0f, 9.0f,
                    th.dark ? rgba(255, 255, 255, 34) : rgba(255, 255, 255, 115),
                    rgba(255, 255, 255, 135), 0.45f);

    static constexpr alg_color kIcons[4] = {
        rgba(0x38, 0xBD, 0xF8), rgba(0xF4, 0x3F, 0x5E), rgba(0x10, 0xB9, 0x81), rgba(0xF5, 0x9E, 0x0B)
    };
    static constexpr const char* kGlyphs[4] = {"F", "M", "C", "S"};
    const float step = c.input_width(stage.w) * 0.25f;
    const float first = cx - step * 1.5f;
    const float bounce = clampf(std::fabs(c.s1.value) * 2.2f, 0.0f, 9.0f);
    for (int i = 0; i < 4; ++i) {
        const float ix = first + static_cast<float>(i) * step;
        const float norm_i = (static_cast<float>(i) + 0.5f) * 0.25f;
        const float mag = c.hovered ? maxf(0.0f, 1.0f - std::fabs(c.mx - norm_i) * 3.2f) : 0.0f;
        const float sz = 20.0f + mag * 6.5f;
        const float jump = (i == c.seg ? bounce : 0.0f) + mag * 5.0f;
        const alg_rect ic{ix - sz * 0.5f, dock.y + 7.0f - jump - mag * 2.0f, sz, sz};
        alg_canvas_draw_round_rect_shadow(cv, &ic, 6.0f, 0.0f, 3.0f, 4.0f, 0.0f, rgba(0, 0, 0, 70));
        alg_canvas_fill_round_rect(cv, &ic, 6.0f, kIcons[i]);
        alg_canvas_draw_text_sized(cv, owner, kGlyphs[i], &ic, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.5f);
    }
    const float dot_x = first + clampf(c.s2.value, 0.0f, 3.0f) * step;
    const alg_rect dot{dot_x - 2.5f, dock.y + dock.h - 5.5f, 5.0f, 3.0f};
    alg_canvas_fill_round_rect(cv, &dot, 1.5f, rgba(255, 255, 255, 230));
}

// ============================================================================
//  95 悬浮深影 Lift Shadow
// ============================================================================
void init_95(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.34f, 0.65f); }
void click_95(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_impulse(&c.s1, c.toggled ? 1.8f : -1.4f);
}
void hover_95(Card& c, bool enter, float, float) {
    if (!c.toggled) alg_spring_set_target(&c.s1, enter ? 0.62f : 0.0f);
}
void paint_95(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float lift = clampf(c.s1.value, 0.0f, 1.25f);
    const float sc = 1.0f + lift * 0.07f;

    alg_canvas_push_translation(cv, 0.0f, -lift * 10.5f);
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect box{cx - 56.0f, cy - 23.0f, 112.0f, 46.0f};
    // Dual-layer ambient + directional shadow
    alg_canvas_draw_round_rect_shadow(cv, &box, 12.0f, 0.0f, 2.0f + lift * 5.0f,
                                      3.5f + lift * 8.0f, lift * 1.2f,
                                      rgba(0, 0, 0, u8(26.0f + lift * 38.0f)));
    alg_canvas_draw_round_rect_shadow(cv, &box, 12.0f, 0.0f, 4.0f + lift * 14.0f,
                                      5.0f + lift * 15.0f, lift * 2.0f,
                                      rgba(0x0F, 0x17, 0x2A, u8(38.0f + lift * 95.0f)));
    alg_canvas_fill_round_rect(cv, &box, 12.0f, th.card_hover_bg);
    alg_canvas_stroke_round_rect(cv, &box, 12.0f, lerp_color(th.card_border, th.accent, clampf(lift, 0.0f, 1.0f)), 1.3f);
    alg_canvas_draw_text_sized(cv, owner, lift > 0.45f ? "Z = 24dp · 悬浮" : "Z = 2dp · 贴地",
                               &box, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
    alg_canvas_pop_scale(cv);
    alg_canvas_pop_translation(cv);
}

// ============================================================================
//  96 呼吸霓虹 Neon Pulse
// ============================================================================
void init_96(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.30f, 0.58f); }
void click_96(Card& c, float, float) {
    c.counter++;
    alg_spring_impulse(&c.s1, 5.5f);
}
void paint_96(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    static constexpr alg_color kNeon[4] = {
        rgba(0x06, 0xB6, 0xD4), rgba(0xEC, 0x48, 0x99), rgba(0x22, 0xC5, 0x5E), rgba(0xF5, 0x9E, 0x0B)
    };
    const alg_color nc = kNeon[c.counter % 4];
    const float pulse = 0.5f + 0.5f * std::sin(time_s * 3.2f);
    const float flare = clampf(std::fabs(c.s1.value) * 0.4f, 0.0f, 1.0f);
    const alg_rect pill{cx - 56.0f, cy - 20.0f, 112.0f, 40.0f};
    const alg_rect lb{pill.x - 24.0f, pill.y - 24.0f, pill.w + 48.0f, pill.h + 48.0f};

    const auto bloom = make_blur_filter(7.0f + pulse * 7.5f + flare * 7.0f, 0.55f + pulse * 0.35f);
    alg_canvas_push_filter_layer(cv, &lb, &bloom);
    alg_canvas_stroke_round_rect(cv, &pill, 20.0f, nc, 6.5f + flare * 3.0f);
    alg_canvas_fill_round_rect(cv, &pill, 20.0f, with_alpha(nc, 0.25f));
    alg_canvas_pop_layer(cv);

    alg_canvas_fill_round_rect(cv, &pill, 20.0f, rgba(12, 16, 28, 224));
    alg_canvas_stroke_round_rect(cv, &pill, 20.0f, nc, 2.2f);
    const alg_rect inner{pill.x + 2.5f, pill.y + 2.5f, pill.w - 5.0f, pill.h - 5.0f};
    alg_canvas_stroke_round_rect(cv, &inner, 17.5f, with_alpha(rgba(255, 255, 255), 0.45f + pulse * 0.35f), 0.9f);
    alg_canvas_draw_text_sized(cv, owner, "NEON PULSE", &pill, lerp_color(nc, rgba(255, 255, 255), 0.55f),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
}

// ============================================================================
//  97 聚焦去模糊 Focus Unblur
// ============================================================================
void init_97(Card& c) {
    alg_spring_init(&c.s1, 4.6f, 0.30f, 0.78f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.68f);
}
void click_97(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 0.0f : 4.6f);
    alg_spring_set_target(&c.s2, c.toggled ? 1.0f : 0.0f);
}
void hover_97(Card& c, bool enter, float, float) {
    if (!c.toggled) {
        alg_spring_set_target(&c.s1, enter ? 0.0f : 4.6f);
        alg_spring_set_target(&c.s2, enter ? 1.0f : 0.0f);
    }
}
void paint_97(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float blur = clampf(c.s1.value, 0.0f, 7.0f);
    const float focus = clampf(c.s2.value, 0.0f, 1.0f);
    const alg_rect box{cx - 60.0f, cy - 24.0f, 120.0f, 48.0f};
    const bool use_blur = blur > 0.25f;

    if (use_blur) {
        const alg_rect lb{box.x - 18.0f, box.y - 18.0f, box.w + 36.0f, box.h + 36.0f};
        const auto bf = make_blur_filter(blur);
        alg_canvas_push_filter_layer(cv, &lb, &bf);
    }
    alg_canvas_fill_round_rect_gradient(cv, &box, 11.0f, rgba(0x63, 0x66, 0xF1), rgba(0xEC, 0x48, 0x99), 1);
    const alg_rect badge{box.x + 10.0f, box.y + 15.0f, 18.0f, 18.0f};
    alg_canvas_fill_ellipse(cv, &badge, rgba(255, 255, 255, 70));
    const alg_rect txt{box.x + 28.0f, box.y, box.w - 34.0f, box.h};
    alg_canvas_draw_text_sized(cv, owner, "FOCUS · 097", &txt, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
    if (use_blur) {
        alg_canvas_pop_layer(cv);
    }

    // Optical autofocus corner brackets
    const float pad = lerpf(8.5f, 3.0f, focus);
    const float arm = 10.0f;
    const float x0 = box.x - pad, y0 = box.y - pad;
    const float x1 = box.x + box.w + pad, y1 = box.y + box.h + pad;
    algui::PathBuilder br;
    br.move_to(x0, y0 + arm).line_to(x0, y0).line_to(x0 + arm, y0)
      .move_to(x1 - arm, y0).line_to(x1, y0).line_to(x1, y0 + arm)
      .move_to(x0, y1 - arm).line_to(x0, y1).line_to(x0 + arm, y1)
      .move_to(x1 - arm, y1).line_to(x1, y1).line_to(x1, y1 - arm);
    stroke_path_ex(cv, br, lerp_color(th.subtext, rgba(0x10, 0xB9, 0x81), focus), 1.8f);
}

// ============================================================================
//  98 聚光灯探照 Spotlight Reveal
// ============================================================================
void init_98(Card& c) {
    alg_spring_init(&c.s1, 0.5f, 0.22f, 0.80f);
    alg_spring_init(&c.s2, 0.5f, 0.22f, 0.80f);
    alg_spring_init(&c.s3, 30.0f, 0.32f, 0.68f);
}
void click_98(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s3, c.toggled ? 48.0f : 30.0f);
}
void hover_98(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s1, enter ? clampf(nx, 0.08f, 0.92f) : 0.5f);
    alg_spring_set_target(&c.s2, enter ? clampf(ny, 0.14f, 0.86f) : 0.5f);
}
void paint_98(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
              const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect plate{cx - 72.0f, cy - 33.0f, 144.0f, 66.0f};
    const float rad = clampf(c.s3.value, 18.0f, 58.0f);
    const float sx = c.hovered ? (plate.x + plate.w * c.s1.value) : (cx + std::sin(time_s * 1.35f) * 38.0f);
    const float sy = c.hovered ? (plate.y + plate.h * c.s2.value) : (cy + std::sin(time_s * 2.7f) * 11.0f);

    alg_canvas_fill_round_rect(cv, &plate, 12.0f, rgba(0x0E, 0x13, 0x20));
    alg_canvas_push_clip_round_rect(cv, &plate, 12.0f);
    // Faint hidden grid & text
    for (int gy = 0; gy < 4; ++gy) {
        for (int gx = 0; gx < 8; ++gx) {
            const alg_rect dot{plate.x + 12.0f + gx * 17.0f, plate.y + 10.0f + gy * 15.0f, 2.2f, 2.2f};
            alg_canvas_fill_ellipse(cv, &dot, rgba(148, 163, 184, 34));
        }
    }
    alg_canvas_draw_text_sized(cv, owner, "DAWN UI", &plate, rgba(148, 163, 184, 30),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 17.0f);

    // Illuminated radial spotlight cone + clipped reveal
    const alg_rect beam{sx - rad * 1.45f, sy - rad * 1.45f, rad * 2.9f, rad * 2.9f};
    alg_canvas_fill_ellipse_gradient(cv, &beam, rgba(0x38, 0xBD, 0xF8, 88), rgba(0x38, 0xBD, 0xF8, 0));

    const alg_rect spot{sx - rad, sy - rad, rad * 2.0f, rad * 2.0f};
    alg_canvas_push_clip_round_rect(cv, &spot, rad);
    for (int gy = 0; gy < 4; ++gy) {
        for (int gx = 0; gx < 8; ++gx) {
            const alg_rect dot{plate.x + 11.5f + gx * 17.0f, plate.y + 9.5f + gy * 15.0f, 3.2f, 3.2f};
            alg_canvas_fill_ellipse(cv, &dot, rgba(0x7D, 0xD3, 0xFC, 180));
        }
    }
    alg_canvas_draw_text_sized(cv, owner, "DAWN UI", &plate, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 17.0f);
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &spot, rad, rgba(0x7D, 0xD3, 0xFC, 130), 1.0f);
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &plate, 12.0f, th.card_border, 1.0f);
}

// ============================================================================
//  99 流光圆环 Glow Ring
// ============================================================================
void init_99(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.55f, 0.72f);
    alg_spring_init(&c.s2, 0.0f, 0.35f, 0.65f);
}
void click_99(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s1, 460.0f);
    alg_spring_impulse(&c.s2, 4.5f);
}
void paint_99(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
              const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float ang = std::fmod(time_s * 95.0f + c.s1.value, 360.0f);
    const float boost = clampf(std::fabs(c.s2.value) * 0.5f, 0.0f, 1.0f);
    static constexpr alg_color kCols[5] = {
        rgba(0x06, 0xB6, 0xD4), rgba(0x63, 0x66, 0xF1),
        rgba(0xEC, 0x48, 0x99), rgba(0xF5, 0x9E, 0x0B), rgba(0x06, 0xB6, 0xD4)
    };
    const alg_rect ring{cx - 30.0f, cy - 30.0f, 60.0f, 60.0f};
    const alg_rect lb{ring.x - 22.0f, ring.y - 22.0f, ring.w + 44.0f, ring.h + 44.0f};

    const auto bloom = make_blur_filter(6.5f + boost * 6.5f, 0.78f);
    alg_canvas_push_filter_layer(cv, &lb, &bloom);
    alg_canvas_stroke_round_rect_sweep(cv, &ring, 30.0f, 6.0f + boost * 2.5f, nullptr, kCols, 5, ang, 0.0f);
    alg_canvas_pop_layer(cv);

    alg_canvas_stroke_round_rect_sweep(cv, &ring, 30.0f, 3.2f, nullptr, kCols, 5, ang, 2.2f);
    const alg_rect inner{cx - 23.0f, cy - 23.0f, 46.0f, 46.0f};
    alg_canvas_fill_ellipse(cv, &inner, th.dark ? rgba(0x14, 0x18, 0x24) : rgba(0xF8, 0xFA, 0xFC));
    algui::PathBuilder glyph;
    if (c.toggled) {
        glyph.move_to(cx + 2.0f, cy - 10.5f)
             .line_to(cx - 6.0f, cy + 1.0f)
             .line_to(cx + 0.5f, cy + 1.0f)
             .line_to(cx - 2.0f, cy + 10.5f)
             .line_to(cx + 6.0f, cy - 1.0f)
             .line_to(cx - 0.5f, cy - 1.0f)
             .close();
        glyph.fill(cv, rgba(0x38, 0xBD, 0xF8));
    } else {
        glyph.move_to(cx, cy - 10.0f)
             .quad_to(cx + 1.5f, cy - 1.5f, cx + 10.0f, cy)
             .quad_to(cx + 1.5f, cy + 1.5f, cx, cy + 10.0f)
             .quad_to(cx - 1.5f, cy + 1.5f, cx - 10.0f, cy)
             .quad_to(cx - 1.5f, cy - 1.5f, cx, cy - 10.0f)
             .close();
        glyph.fill(cv, th.text);
    }
}

// ============================================================================
//  100 渐变流光边 Gradient Border
// ============================================================================
void init_100(Card& c) {
    alg_spring_init(&c.s1, 45.0f, 0.30f, 0.76f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.55f);
}
void click_100(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s2, 2.4f);
}
void hover_100(Card& c, bool enter, float nx, float) {
    alg_spring_set_target(&c.s1, enter ? lerpf(0.0f, 360.0f, nx) : 45.0f);
}
void paint_100(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float sc = 1.0f + clampf(c.s2.value * 0.07f, -0.06f, 0.14f);
    static constexpr alg_color kPalA[4] = {
        rgba(0x63, 0x66, 0xF1), rgba(0xEC, 0x48, 0x99), rgba(0xF5, 0x9E, 0x0B), rgba(0x8B, 0x5C, 0xF6)
    };
    static constexpr alg_color kPalB[4] = {
        rgba(0x06, 0xB6, 0xD4), rgba(0x10, 0xB9, 0x81), rgba(0x84, 0xCC, 0x16), rgba(0x38, 0xBD, 0xF8)
    };
    const alg_color* pal = c.toggled ? kPalB : kPalA;
    const float ang = c.s1.value + time_s * 28.0f;

    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect pill{cx - 64.0f, cy - 21.0f, 128.0f, 42.0f};
    alg_canvas_fill_round_rect(cv, &pill, 21.0f, th.dark ? rgba(0x12, 0x15, 0x22) : rgba(255, 255, 255));
    alg_canvas_stroke_round_rect_gradient(cv, &pill, 21.0f, 2.8f, nullptr, pal, 4, ang,
                                          c.hovered ? 5.2f : 3.2f);
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "Emerald Pro" : "Gradient Pro",
                               &pill, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  101 扫光边框 Sweep Border
// ============================================================================
void init_101(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.45f, 0.74f); }
void click_101(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s1, 340.0f);
}
void paint_101(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect box{cx - 66.0f, cy - 26.0f, 132.0f, 52.0f};
    const float ang = std::fmod(time_s * 120.0f + c.s1.value, 360.0f);

    alg_canvas_fill_round_rect(cv, &box, 14.0f, th.dark ? rgba(0x13, 0x17, 0x24) : rgba(0xF8, 0xFA, 0xFC));
    alg_canvas_stroke_round_rect(cv, &box, 14.0f, th.card_border, 1.1f);
    if (!c.toggled) {
        static constexpr float pos[5] = {0.0f, 0.62f, 0.82f, 0.94f, 1.0f};
        static constexpr alg_color cols[5] = {
            rgba(0x38, 0xBD, 0xF8, 0), rgba(0x38, 0xBD, 0xF8, 0),
            rgba(0x38, 0xBD, 0xF8, 220), rgba(255, 255, 255, 255), rgba(0x38, 0xBD, 0xF8, 0)
        };
        alg_canvas_stroke_round_rect_sweep(cv, &box, 14.0f, 2.6f, pos, cols, 5, ang, 4.2f);
    } else {
        static constexpr float pos[7] = {0.0f, 0.16f, 0.34f, 0.50f, 0.66f, 0.84f, 1.0f};
        static constexpr alg_color cols[7] = {
            rgba(0x38, 0xBD, 0xF8, 0), rgba(0x38, 0xBD, 0xF8, 255), rgba(0x38, 0xBD, 0xF8, 0),
            rgba(0xEC, 0x48, 0x99, 0), rgba(0xEC, 0x48, 0x99, 255), rgba(0xEC, 0x48, 0x99, 0),
            rgba(0x38, 0xBD, 0xF8, 0)
        };
        alg_canvas_stroke_round_rect_sweep(cv, &box, 14.0f, 2.6f, pos, cols, 7, ang, 4.5f);
    }
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "双彗星扫光" : "AI 流光边框",
                               &box, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
}

// ============================================================================
//  102 玻璃信用卡 Glass Card
// ============================================================================
void init_102(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.28f, 0.72f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.72f);
    alg_spring_init(&c.s3, 0.0f, 0.30f, 0.60f);
}
void click_102(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s3, 3.0f);
}
void hover_102(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s1, enter ? (nx - 0.5f) * 24.0f : 0.0f);
    alg_spring_set_target(&c.s2, enter ? (0.5f - ny) * 18.0f : 0.0f);
}
void paint_102(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect bg1{cx - 58.0f + std::sin(time_s * 1.2f) * 10.0f, cy - 34.0f, 52.0f, 52.0f};
    const alg_rect bg2{cx + 10.0f - std::cos(time_s * 1.1f) * 10.0f, cy - 12.0f, 48.0f, 48.0f};
    alg_canvas_fill_ellipse(cv, &bg1, c.toggled ? rgba(0xF5, 0x9E, 0x0B) : rgba(0x7C, 0x3A, 0xED));
    alg_canvas_fill_ellipse(cv, &bg2, c.toggled ? rgba(0xEC, 0x48, 0x99) : rgba(0x06, 0xB6, 0xD4));

    alg_transform_3d tf{};
    tf.struct_size = sizeof(tf);
    tf.cx = cx;
    tf.cy = cy;
    tf.perspective = 460.0f;
    tf.rotate_y_deg = c.s1.value;
    tf.rotate_x_deg = c.s2.value;
    tf.translate_z = clampf(c.s3.value * 8.0f, -12.0f, 24.0f);
    alg_canvas_push_perspective_3d(cv, &tf);

    const alg_rect card{cx - 67.0f, cy - 35.0f, 134.0f, 70.0f};
    alg_canvas_draw_round_rect_shadow(cv, &card, 11.0f, -c.s1.value * 0.25f, 7.0f, 10.0f, 0.0f, rgba(0, 0, 0, 72));
    draw_glass_rect(cv, card, 11.0f, 9.5f,
                    th.dark ? rgba(255, 255, 255, 30) : rgba(255, 255, 255, 112),
                    rgba(255, 255, 255, th.dark ? 115 : 210),
                    clampf(0.45f + c.s1.value * 0.02f, 0.1f, 0.9f));

    const alg_rect chip{card.x + 12.0f, card.y + 13.0f, 20.0f, 14.0f};
    alg_canvas_fill_round_rect_gradient(cv, &chip, 3.0f, rgba(0xFD, 0xE0, 0x47), rgba(0xD9, 0x77, 0x06), 1);
    const alg_rect tag{card.x + 62.0f, card.y + 10.0f, 62.0f, 18.0f};
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "AURORA" : "PLATINUM", &tag,
                               th.dark ? rgba(255, 255, 255, 225) : rgba(15, 23, 42, 215),
                               ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE, 9.5f);
    const alg_rect num{card.x + 12.0f, card.y + 42.0f, card.w - 24.0f, 20.0f};
    alg_canvas_draw_text_sized(cv, owner, "••••  4096", &num,
                               th.dark ? rgba(255, 255, 255, 240) : rgba(15, 23, 42, 230),
                               ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 11.5f);
    alg_canvas_pop_transform(cv);
}

// ============================================================================
//  103 液态气泡钮 Liquid Blob Btn
// ============================================================================
void init_103(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.45f);
    alg_spring_init(&c.s2, 0.0f, 0.42f, 0.50f);
}
void click_103(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s1, 8.5f);
    alg_spring_impulse(&c.s2, -7.0f);
}
void paint_103(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float splash = clampf(std::fabs(c.s1.value) * 1.4f, 0.0f, 2.0f);
    const float jelly = clampf(c.s2.value * 0.03f, -0.12f, 0.12f);
    const alg_color col = c.toggled ? rgba(0xEC, 0x48, 0x99) : rgba(0x63, 0x66, 0xF1);
    const alg_rect pill{cx - 54.0f, cy - 18.0f, 108.0f, 36.0f};
    const alg_rect lb{pill.x - 24.0f, pill.y - 24.0f, pill.w + 48.0f, pill.h + 48.0f};

    const auto gooey = make_gooey_filter(5.2f);
    alg_canvas_push_filter_layer(cv, &lb, &gooey);
    alg_canvas_push_scale(cv, 1.0f + jelly, 1.0f - jelly, cx, cy);
    alg_canvas_fill_round_rect(cv, &pill, 18.0f, col);
    alg_canvas_pop_scale(cv);
    static constexpr float dirs[4][2] = {{-1.0f, -0.7f}, {1.0f, -0.8f}, {-0.8f, 0.8f}, {1.0f, 0.75f}};
    for (int i = 0; i < 4; ++i) {
        const float wob = std::sin(time_s * 3.1f + static_cast<float>(i) * 1.6f) * 3.5f;
        const float bx = cx + dirs[i][0] * (36.0f + splash * 14.0f) + wob;
        const float by = cy + dirs[i][1] * (12.0f + splash * 11.0f) - wob * 0.6f;
        const float r = 8.5f + (i % 2 == 0 ? 1.5f : 0.0f) - splash * 1.2f;
        const alg_rect b{bx - r, by - r, r * 2.0f, r * 2.0f};
        alg_canvas_fill_ellipse(cv, &b, col);
    }
    alg_canvas_pop_layer(cv);

    alg_canvas_draw_text_sized(cv, owner, "液态气泡", &pill, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
}

// ============================================================================
//  104 柔和云雾漂移 Cloud Drift
// ============================================================================
void init_104(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.45f, 0.80f); }
void click_104(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void paint_104(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float night = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect sky{cx - 72.0f, cy - 34.0f, 144.0f, 68.0f};

    alg_canvas_push_clip_round_rect(cv, &sky, 14.0f);
    alg_canvas_fill_round_rect_gradient(
        cv, &sky, 14.0f,
        lerp_color(rgba(0x38, 0xBD, 0xF8), rgba(0x1E, 0x1B, 0x4B), night),
        lerp_color(rgba(0xFB, 0x92, 0x3C), rgba(0x31, 0x2E, 0x81), night), 0);

    // Sun / moon glow
    const alg_rect sun_g{sky.x + 88.0f, sky.y + 4.0f, 44.0f, 44.0f};
    alg_canvas_fill_ellipse_gradient(
        cv, &sun_g,
        lerp_color(rgba(0xFE, 0xF0, 0x8A, 220), rgba(0xE0, 0xE7, 0xFF, 200), night),
        rgba(255, 255, 255, 0));

    // Blurred drifting cloud deck
    const float speed = c.hovered ? 26.0f : 14.0f;
    const auto haze = make_blur_filter(5.2f, 0.88f);
    alg_canvas_push_filter_layer(cv, &sky, &haze);
    const alg_color cloud_c = lerp_color(rgba(255, 250, 245, 235), rgba(165, 180, 252, 165), night);
    for (int k = 0; k < 2; ++k) {
        const float px = sky.x - 42.0f + std::fmod(time_s * speed + static_cast<float>(k) * 95.0f, 210.0f);
        const float py = sky.y + (k == 0 ? 34.0f : 22.0f);
        const alg_rect p1{px, py, 44.0f, 24.0f};
        const alg_rect p2{px + 14.0f, py - 10.0f, 34.0f, 28.0f};
        const alg_rect p3{px + 30.0f, py - 2.0f, 32.0f, 22.0f};
        alg_canvas_fill_ellipse(cv, &p1, cloud_c);
        alg_canvas_fill_ellipse(cv, &p2, cloud_c);
        alg_canvas_fill_ellipse(cv, &p3, cloud_c);
    }
    alg_canvas_pop_layer(cv);
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &sky, 14.0f, th.card_border, 1.0f);
}

// ============================================================================
//  105 双光球融合 Dual Orb Blend
// ============================================================================
void init_105(Card& c) {
    alg_spring_init(&c.s1, 0.5f, 0.24f, 0.72f);
    alg_spring_init(&c.s2, 0.5f, 0.24f, 0.72f);
    alg_spring_init(&c.s3, 0.0f, 0.34f, 0.55f);
}
void click_105(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s3, 5.5f);
}
void hover_105(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s1, enter ? clampf(nx, 0.14f, 0.86f) : 0.5f);
    alg_spring_set_target(&c.s2, enter ? clampf(ny, 0.16f, 0.84f) : 0.5f);
}
void paint_105(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
               const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float pulse = clampf(std::fabs(c.s3.value) * 0.45f, 0.0f, 1.0f);
    const float ox = c.hovered ? ((c.s1.value - 0.5f) * 68.0f) : (std::cos(time_s * 1.9f) * 24.0f);
    const float oy = c.hovered ? ((c.s2.value - 0.5f) * 34.0f) : (std::sin(time_s * 3.8f) * 10.0f);
    const float pull = 1.0f - pulse * 0.65f;
    const float x1 = cx - ox * pull, y1 = cy - oy * pull;
    const float x2 = cx + ox * pull, y2 = cy + oy * pull;
    const alg_rect lb{stage.x + 4.0f, stage.y + 2.0f, stage.w - 8.0f, stage.h - 4.0f};

    // Pass 1: luminous plasma outer bloom
    const auto bloom = make_blur_filter(10.5f, 0.62f);
    alg_canvas_push_filter_layer(cv, &lb, &bloom);
    const alg_rect g1{x1 - 24.0f, y1 - 24.0f, 48.0f, 48.0f};
    const alg_rect g2{x2 - 24.0f, y2 - 24.0f, 48.0f, 48.0f};
    alg_canvas_fill_ellipse(cv, &g1, rgba(0x22, 0xD3, 0xEE));
    alg_canvas_fill_ellipse(cv, &g2, rgba(0xF4, 0x3F, 0x5E));
    alg_canvas_pop_layer(cv);

    // Pass 2: sticky gooey inner fusion
    const auto gooey = make_gooey_filter(6.2f);
    alg_canvas_push_filter_layer(cv, &lb, &gooey);
    const alg_rect c1{x1 - 15.0f, y1 - 15.0f, 30.0f, 30.0f};
    const alg_rect c2{x2 - 15.0f, y2 - 15.0f, 30.0f, 30.0f};
    alg_canvas_fill_ellipse(cv, &c1, rgba(0x38, 0xBD, 0xF8));
    alg_canvas_fill_ellipse(cv, &c2, rgba(0xFB, 0x71, 0x85));
    const float dist = std::sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1));
    if (dist < 42.0f) {
        const alg_rect mid{cx - 11.0f, cy - 11.0f, 22.0f, 22.0f};
        alg_canvas_fill_ellipse(cv, &mid, rgba(0xC0, 0x84, 0xFC));
    }
    alg_canvas_pop_layer(cv);

    if (pulse > 0.05f) {
        const float rr = 22.0f + (1.0f - pulse) * 26.0f;
        const alg_rect ring{cx - rr, cy - rr, rr * 2.0f, rr * 2.0f};
        alg_canvas_stroke_round_rect(cv, &ring, rr, with_alpha(rgba(255, 255, 255), pulse * 0.85f), 1.6f);
    }
}

// ============================================================================
//  106 磨砂通知条 Frosted Toast
// ============================================================================
void init_106(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.62f);
    alg_spring_init(&c.s2, 1.0f, 0.28f, 0.60f);
}
void click_106(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, -24.0f);
    alg_spring_set_target(&c.s1, 0.0f);
    alg_spring_snap(&c.s2, 0.86f);
    alg_spring_set_target(&c.s2, 1.0f);
}
void paint_106(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    // Vivid stripes behind toast so backdrop blur is dramatic
    const alg_rect b1{cx - 60.0f, cy - 26.0f, 36.0f, 52.0f};
    const alg_rect b2{cx - 16.0f, cy - 26.0f, 36.0f, 52.0f};
    const alg_rect b3{cx + 28.0f, cy - 26.0f, 36.0f, 52.0f};
    alg_canvas_fill_round_rect(cv, &b1, 8.0f, rgba(0x63, 0x66, 0xF1, 185));
    alg_canvas_fill_round_rect(cv, &b2, 8.0f, rgba(0xEC, 0x48, 0x99, 185));
    alg_canvas_fill_round_rect(cv, &b3, 8.0f, rgba(0x10, 0xB9, 0x81, 185));

    const float sc = clampf(c.s2.value, 0.78f, 1.14f);
    alg_canvas_push_translation(cv, 0.0f, c.s1.value);
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect toast{cx - 72.0f, cy - 20.0f, 144.0f, 40.0f};
    alg_canvas_draw_round_rect_shadow(cv, &toast, 12.0f, 0.0f, 6.0f, 10.0f, 0.0f, rgba(0, 0, 0, 62));
    draw_glass_rect(cv, toast, 12.0f, 9.0f,
                    th.dark ? rgba(18, 22, 34, 130) : rgba(255, 255, 255, 165),
                    rgba(255, 255, 255, th.dark ? 95 : 210), 0.30f);

    static constexpr alg_color kDots[3] = {
        rgba(0x10, 0xB9, 0x81), rgba(0x38, 0xBD, 0xF8), rgba(0xF5, 0x9E, 0x0B)
    };
    static constexpr const char* kMsg[3] = {"云端同步完成", "收到一条新消息", "GPU 渲染 60fps"};
    const int idx = c.counter % 3;
    const alg_rect dot{toast.x + 12.0f, cy - 4.5f, 9.0f, 9.0f};
    alg_canvas_fill_ellipse(cv, &dot, kDots[idx]);
    const alg_rect tr{toast.x + 26.0f, toast.y, toast.w - 34.0f, toast.h - 2.0f};
    alg_canvas_draw_text_sized(cv, owner, kMsg[idx], &tr, th.text, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 11.5f);
    const float pw = (toast.w - 24.0f) * (0.4f + 0.6f * (0.5f + 0.5f * std::sin(time_s * 2.0f)));
    const alg_rect bar{toast.x + 12.0f, toast.y + toast.h - 4.0f, pw, 2.2f};
    alg_canvas_fill_round_rect(cv, &bar, 1.1f, kDots[idx]);
    alg_canvas_pop_scale(cv);
    alg_canvas_pop_translation(cv);
}

// ============================================================================
//  107 新拟态按压 Soft Neumorph
// ============================================================================
void init_107(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.28f, 0.72f); }
void click_107(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void paint_107(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
               const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float p = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_color base = th.dark ? rgba(0x1E, 0x24, 0x33) : rgba(0xE6, 0xEC, 0xF5);
    const alg_color light_s = th.dark ? rgba(0x36, 0x41, 0x5B, u8(160.0f * (1.0f - p))) : rgba(255, 255, 255, u8(230.0f * (1.0f - p)));
    const alg_color dark_s  = th.dark ? rgba(0x09, 0x0C, 0x14, u8(215.0f * (1.0f - p))) : rgba(0xB4, 0xC2, 0xD8, u8(210.0f * (1.0f - p)));

    const alg_rect pad{cx - 68.0f, cy - 35.0f, 136.0f, 70.0f};
    alg_canvas_fill_round_rect(cv, &pad, 16.0f, base);

    const alg_rect btn{cx - 34.0f, cy - 22.0f, 68.0f, 44.0f};
    if (p < 0.96f) {
        alg_canvas_draw_round_rect_shadow(cv, &btn, 14.0f, -4.5f, -4.5f, 7.0f, 0.0f, light_s);
        alg_canvas_draw_round_rect_shadow(cv, &btn, 14.0f,  5.0f,  5.0f, 8.0f, 0.0f, dark_s);
    }
    const alg_color pressed_bg = th.dark ? rgba(0x19, 0x1E, 0x2B) : rgba(0xDC, 0xE3, 0xEE);
    alg_canvas_fill_round_rect(cv, &btn, 14.0f, lerp_color(base, pressed_bg, p));
    if (p > 0.05f) {
        alg_canvas_stroke_round_rect(cv, &btn, 14.0f, with_alpha(th.dark ? rgba(8, 10, 18) : rgba(160, 174, 198), p * 0.75f), 1.4f);
        const alg_rect inner{btn.x + 1.5f, btn.y + 1.5f, btn.w - 3.0f, btn.h - 3.0f};
        alg_canvas_stroke_round_rect(cv, &inner, 12.5f, with_alpha(rgba(255, 255, 255), p * (th.dark ? 0.12f : 0.65f)), 1.0f);
    }

    // Power icon LED
    const alg_color led = lerp_color(th.subtext, rgba(0x10, 0xB9, 0x81), p);
    algui::PathBuilder pwr;
    const alg_rect arc_r{cx - 9.0f, cy - 9.0f, 18.0f, 18.0f};
    pwr.arc_to(arc_r, -52.0f, 284.0f)
       .move_to(cx, cy - 11.0f).line_to(cx, cy - 2.0f);
    stroke_path_ex(cv, pwr, led, 2.3f, -1.0f, 1.0f, p * 3.8f);
}

// ============================================================================
//  108 景深叠卡 Depth Stack
// ============================================================================
void init_108(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.34f, 0.68f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.72f);
}
void click_108(Card& c, float, float) {
    c.counter++;
    alg_spring_snap(&c.s1, 1.0f);
    alg_spring_set_target(&c.s1, 0.0f);
}
void hover_108(Card& c, bool enter, float, float) {
    alg_spring_set_target(&c.s2, enter ? 1.0f : 0.0f);
}
void paint_108(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme&, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    static constexpr alg_color kC0[3] = {rgba(0x4F, 0x46, 0xE5), rgba(0xEC, 0x48, 0x99), rgba(0x0E, 0xA5, 0xE9)};
    static constexpr alg_color kC1[3] = {rgba(0x7C, 0x3A, 0xED), rgba(0xF4, 0x3F, 0x5E), rgba(0x10, 0xB9, 0x81)};
    static constexpr const char* kTitles[3] = {"景深前景 #1", "景深前景 #2", "景深前景 #3"};
    const float fan = clampf(c.s2.value, 0.0f, 1.0f);
    const float slide = c.s1.value;

    for (int depth = 2; depth >= 0; --depth) {
        const int idx = (c.counter + depth) % 3;
        const float sc = 1.0f - static_cast<float>(depth) * 0.10f;
        const float dy = 8.0f - static_cast<float>(depth) * (9.0f + fan * 5.5f) + (depth == 0 ? slide * 16.0f : 0.0f);
        const float blur = (depth == 2) ? 3.8f : (depth == 1 ? 1.7f : 0.0f);
        const alg_rect card{cx - 58.0f, cy - 22.0f + dy, 116.0f, 44.0f};

        if (blur > 0.1f) {
            const alg_rect lb{card.x - 16.0f, card.y - 16.0f, card.w + 32.0f, card.h + 32.0f};
            const auto bf = make_blur_filter(blur, depth == 2 ? 0.72f : 0.88f);
            alg_canvas_push_filter_layer(cv, &lb, &bf);
        }
        alg_canvas_push_scale(cv, sc, sc, cx, cy + dy);
        if (depth == 0) {
            alg_canvas_draw_round_rect_shadow(cv, &card, 11.0f, 0.0f, 6.0f, 10.0f, 0.0f, rgba(0, 0, 0, 80));
        }
        alg_canvas_fill_round_rect_gradient(cv, &card, 11.0f, kC0[idx], kC1[idx], 1);
        alg_canvas_stroke_round_rect(cv, &card, 11.0f, rgba(255, 255, 255, 85), 1.0f);
        if (depth == 0) {
            alg_canvas_draw_text_sized(cv, owner, kTitles[idx], &card, rgba(255, 255, 255),
                                       ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
        }
        alg_canvas_pop_scale(cv);
        if (blur > 0.1f) {
            alg_canvas_pop_layer(cv);
        }
    }
}

// ============================================================================
//  109 辉光进度条 Glow Progress
// ============================================================================
void init_109(Card& c) {
    c.input_width = [](float) { return 144.f; };
    c.on_drag = drag_slider;
    alg_spring_init(&c.s1, 0.68f, 0.36f, 0.68f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.56f);
}
void click_109(Card& c, float nx, float) {
    alg_spring_set_target(&c.s1, nx);
    alg_spring_impulse(&c.s2, 4.5f);
}
void paint_109(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float prog = clampf(c.s1.value, 0.0f, 1.0f);
    const float flare = clampf(std::fabs(c.s2.value) * 0.45f, 0.0f, 1.0f);
    const float width = c.input_width(stage.w);
    const alg_rect track{cx - width * .5f, cy + 4.0f, width, 12.0f};
    const float fw = track.w * prog;
    const alg_rect fill{track.x, track.y, fw, track.h};
    static constexpr float pos[3] = {0.0f, 0.52f, 1.0f};
    static constexpr alg_color cols[3] = {
        rgba(0x06, 0xB6, 0xD4), rgba(0x63, 0x66, 0xF1), rgba(0xEC, 0x48, 0x99)
    };

    alg_canvas_fill_round_rect(cv, &track, 6.0f, th.surface);
    alg_canvas_stroke_round_rect(cv, &track, 6.0f, th.card_border, 1.0f);

    const alg_rect lb{track.x - 16.0f, track.y - 16.0f, track.w + 32.0f, track.h + 32.0f};
    const auto glow = make_blur_filter(6.5f + flare * 5.0f, 0.82f);
    alg_canvas_push_filter_layer(cv, &lb, &glow);
    alg_canvas_fill_round_rect_gradient_stops(cv, &fill, 6.0f, pos, cols, 3,
                                              track.x, track.y, track.x + track.w, track.y, 0);
    alg_canvas_pop_layer(cv);

    alg_canvas_fill_round_rect_gradient_stops(cv, &fill, 6.0f, pos, cols, 3,
                                              track.x, track.y, track.x + track.w, track.y, 0);
    const float spark_r = 6.5f + 1.5f * std::sin(time_s * 5.0f) + flare * 3.0f;
    const alg_rect spark{fill.x + fill.w - spark_r, fill.y + 6.0f - spark_r, spark_r * 2.0f, spark_r * 2.0f};
    alg_canvas_fill_ellipse_gradient(cv, &spark, rgba(255, 255, 255, 240), rgba(0xEC, 0x48, 0x99, 0));

    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::lround(prog * 100.0f)));
    const alg_rect lr{track.x, track.y - 24.0f, track.w, 18.0f};
    alg_canvas_draw_text_sized(cv, owner, buf, &lr, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.0f);
}

// ============================================================================
//  110 头像环境光 Aura Avatar
// ============================================================================
void init_110(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.30f, 0.55f);
    alg_spring_init(&c.s2, 0.0f, 0.32f, 0.72f);
}
void click_110(Card& c, float, float) {
    c.counter++;
    alg_spring_impulse(&c.s1, 3.6f);
}
void hover_110(Card& c, bool enter, float, float) {
    alg_spring_set_target(&c.s2, enter ? 1.0f : 0.0f);
}
void paint_110(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    static constexpr alg_color kA[4] = {rgba(0xF4, 0x3F, 0x5E), rgba(0x06, 0xB6, 0xD4), rgba(0x10, 0xB9, 0x81), rgba(0xF5, 0x9E, 0x0B)};
    static constexpr alg_color kB[4] = {rgba(0x8B, 0x5C, 0xF6), rgba(0x63, 0x66, 0xF1), rgba(0x38, 0xBD, 0xF8), rgba(0xEC, 0x48, 0x99)};
    const int idx = c.counter % 4;
    const float hv = clampf(c.s2.value, 0.0f, 1.0f);
    const float sc = 1.0f + clampf(c.s1.value * 0.08f, -0.06f, 0.16f);

    const alg_rect lb{cx - 56.0f, cy - 46.0f, 112.0f, 92.0f};
    const auto aura = make_blur_filter(11.0f + hv * 4.5f, 0.74f + hv * 0.22f);
    alg_canvas_push_filter_layer(cv, &lb, &aura);
    const float ang = time_s * 1.4f;
    const alg_rect a1{cx + std::cos(ang) * 11.0f - 24.0f, cy + std::sin(ang) * 8.0f - 24.0f, 48.0f, 48.0f};
    const alg_rect a2{cx - std::cos(ang) * 11.0f - 22.0f, cy - std::sin(ang) * 8.0f - 22.0f, 44.0f, 44.0f};
    alg_canvas_fill_ellipse(cv, &a1, kA[idx]);
    alg_canvas_fill_ellipse(cv, &a2, kB[idx]);
    alg_canvas_pop_layer(cv);

    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect av{cx - 24.0f, cy - 24.0f, 48.0f, 48.0f};
    alg_canvas_fill_ellipse_gradient(cv, &av, kA[idx], kB[idx]);
    alg_canvas_push_clip_round_rect(cv, &av, 24.0f);
    const alg_rect head{cx - 7.5f, cy - 11.5f, 15.0f, 15.0f};
    const alg_rect body{cx - 15.0f, cy + 6.0f, 30.0f, 22.0f};
    alg_canvas_fill_ellipse(cv, &head, rgba(255, 255, 255, 235));
    alg_canvas_fill_ellipse(cv, &body, rgba(255, 255, 255, 220));
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &av, 24.0f, rgba(255, 255, 255, 180), 1.8f);
    const alg_rect st{cx + 12.0f, cy + 12.0f, 11.0f, 11.0f};
    alg_canvas_fill_ellipse(cv, &st, rgba(0x10, 0xB9, 0x81));
    alg_canvas_stroke_round_rect(cv, &st, 5.5f, th.card_bg, 2.0f);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  111 倒影反射卡 Mirror Card
// ============================================================================
void init_111(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.34f, 0.66f); }
void click_111(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void hover_111(Card& c, bool enter, float, float) {
    if (!c.toggled) alg_spring_set_target(&c.s1, enter ? 0.65f : 0.0f);
}
void paint_111(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float lift = clampf(c.s1.value, 0.0f, 1.15f);
    const float hy = cy + 11.0f;
    const alg_rect card{cx - 56.0f, hy - 39.0f - lift * 8.0f, 112.0f, 36.0f};

    // Reflection pass below horizon
    const alg_rect refl_clip{stage.x + 8.0f, hy + 1.0f, stage.w - 16.0f, maxf(18.0f, stage.y + stage.h - hy - 2.0f)};
    alg_canvas_push_clip_rect(cv, &refl_clip);
    const auto rf = make_blur_filter(2.2f + lift * 2.6f, clampf(0.40f - lift * 0.16f, 0.12f, 0.44f));
    alg_canvas_push_filter_layer(cv, &refl_clip, &rf);
    alg_canvas_push_scale(cv, 1.0f, -0.64f, cx, hy + 1.0f);
    alg_canvas_fill_round_rect_gradient(cv, &card, 10.0f, rgba(0x06, 0xB6, 0xD4), rgba(0x63, 0x66, 0xF1), 1);
    alg_canvas_draw_text_sized(cv, owner, "MIRROR", &card, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
    alg_canvas_pop_scale(cv);
    alg_canvas_pop_layer(cv);
    alg_canvas_pop_clip(cv);

    // Subtle mirror floor horizon line
    const alg_rect line{cx - 64.0f, hy, 128.0f, 1.0f};
    alg_canvas_fill_rect(cv, &line, with_alpha(th.subtext, 0.35f));

    // Crisp floating card above horizon
    alg_canvas_draw_round_rect_shadow(cv, &card, 10.0f, 0.0f, 4.0f + lift * 5.0f, 7.0f + lift * 5.0f, 0.0f,
                                      rgba(0, 0, 0, u8(36.0f + lift * 44.0f)));
    alg_canvas_fill_round_rect_gradient(cv, &card, 10.0f, rgba(0x06, 0xB6, 0xD4), rgba(0x63, 0x66, 0xF1), 1);
    alg_canvas_stroke_round_rect(cv, &card, 10.0f, rgba(255, 255, 255, 115), 1.0f);
    alg_canvas_draw_text_sized(cv, owner, "MIRROR", &card, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
}

// ============================================================================
//  112 放大镜虚化 Lens Blur
// ============================================================================
void init_112(Card& c) {
    alg_spring_init(&c.s1, 0.5f, 0.22f, 0.76f);
    alg_spring_init(&c.s2, 0.5f, 0.22f, 0.76f);
    alg_spring_init(&c.s3, 1.24f, 0.30f, 0.68f);
}
void click_112(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s3, c.toggled ? 1.54f : 1.24f);
}
void hover_112(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s1, enter ? clampf(nx, 0.16f, 0.84f) : 0.5f);
    alg_spring_set_target(&c.s2, enter ? clampf(ny, 0.20f, 0.80f) : 0.5f);
}
void paint_112(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect frame{cx - 70.0f, cy - 30.0f, 140.0f, 60.0f};

    auto draw_scene = [&]() {
        alg_canvas_fill_round_rect(cv, &frame, 10.0f, th.surface);
        static constexpr alg_color kBars[5] = {
            rgba(0x38, 0xBD, 0xF8), rgba(0x63, 0x66, 0xF1), rgba(0xA8, 0x55, 0xF7),
            rgba(0xEC, 0x48, 0x99), rgba(0x10, 0xB9, 0x81)
        };
        static constexpr float kH[5] = {18.0f, 30.0f, 22.0f, 38.0f, 28.0f};
        for (int i = 0; i < 5; ++i) {
            const alg_rect b{frame.x + 12.0f + static_cast<float>(i) * 14.0f,
                             frame.y + 48.0f - kH[i], 9.0f, kH[i]};
            alg_canvas_fill_round_rect(cv, &b, 3.0f, kBars[i]);
        }
        const alg_rect tr{frame.x + 82.0f, frame.y + 10.0f, 52.0f, 40.0f};
        alg_canvas_draw_text_sized(cv, owner, "AlGUI", &tr, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.0f);
    };

    // Pass 1: blurred background scene
    const alg_rect lb{frame.x - 14.0f, frame.y - 14.0f, frame.w + 28.0f, frame.h + 28.0f};
    const auto bf = make_blur_filter(3.6f);
    alg_canvas_push_filter_layer(cv, &lb, &bf);
    draw_scene();
    alg_canvas_pop_layer(cv);

    // Pass 2: sharp magnified optical lens
    const float lx = c.hovered ? (frame.x + frame.w * c.s1.value) : (cx + std::sin(time_s * 1.3f) * 38.0f);
    const float ly = c.hovered ? (frame.y + frame.h * c.s2.value) : cy;
    const float lr = 23.0f;
    const float zoom = clampf(c.s3.value, 1.1f, 1.7f);
    const alg_rect lens{lx - lr, ly - lr, lr * 2.0f, lr * 2.0f};

    alg_canvas_draw_round_rect_shadow(cv, &lens, lr, 0.0f, 4.0f, 8.0f, 0.0f, rgba(0, 0, 0, 88));
    alg_canvas_push_clip_round_rect(cv, &lens, lr);
    alg_canvas_fill_ellipse(cv, &lens, th.card_bg);
    alg_canvas_push_scale(cv, zoom, zoom, lx, ly);
    draw_scene();
    alg_canvas_pop_scale(cv);
    const alg_rect glare{lx - 14.0f, ly - 17.0f, 18.0f, 10.0f};
    alg_canvas_fill_ellipse_gradient(cv, &glare, rgba(255, 255, 255, 95), rgba(255, 255, 255, 0));
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &lens, lr, rgba(255, 255, 255, 220), 2.0f);
}

// ============================================================================
//  113 热浪辉光徽 Heat Badge
// ============================================================================
void init_113(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.34f, 0.55f); }
void click_113(Card& c, float, float) {
    c.counter++;
    alg_spring_impulse(&c.s1, 6.0f);
}
void paint_113(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float surge = clampf(std::fabs(c.s1.value) * 0.45f, 0.0f, 1.0f);
    const float pulse = 0.5f + 0.5f * std::sin(time_s * 4.2f);
    const alg_rect pill{cx - 55.0f, cy - 17.0f, 110.0f, 34.0f};
    const alg_rect lb{pill.x - 24.0f, pill.y - 26.0f, pill.w + 48.0f, pill.h + 52.0f};

    const auto heat = make_blur_filter(8.5f + pulse * 4.5f + surge * 7.0f, 0.68f + surge * 0.30f);
    alg_canvas_push_filter_layer(cv, &lb, &heat);
    const alg_rect fl1{cx - 50.0f, cy - 22.0f - pulse * 5.0f, 100.0f, 44.0f};
    const alg_rect fl2{cx - 32.0f, cy - 26.0f - surge * 8.0f, 64.0f, 40.0f};
    alg_canvas_fill_ellipse(cv, &fl1, rgba(0xEF, 0x44, 0x44));
    alg_canvas_fill_ellipse(cv, &fl2, rgba(0xF5, 0x9E, 0x0B));
    alg_canvas_pop_layer(cv);

    // Rising ember sparks
    for (int i = 0; i < 4; ++i) {
        const float p = std::fmod(time_s * (0.85f + static_cast<float>(i) * 0.2f) + static_cast<float>(i) * 0.27f, 1.0f);
        const float ex = cx - 34.0f + static_cast<float>(i) * 22.0f + std::sin(time_s * 5.0f + static_cast<float>(i)) * 4.0f;
        const float ey = cy - 10.0f - p * 26.0f;
        const alg_rect em{ex - 2.0f, ey - 2.0f, 4.0f, 4.0f};
        alg_canvas_fill_ellipse(cv, &em, with_alpha(rgba(0xFD, 0xE0, 0x47), 1.0f - p));
    }

    const float sc = 1.0f + surge * 0.08f;
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    alg_canvas_fill_round_rect_gradient(cv, &pill, 17.0f, rgba(0xF9, 0x73, 0x16), rgba(0xDC, 0x26, 0x26), 1);
    alg_canvas_stroke_round_rect(cv, &pill, 17.0f, rgba(0xFE, 0xF0, 0x8A, 170), 1.2f);
    // Crisp vector flame emblem
    algui::PathBuilder flame;
    const float fx = pill.x + 19.0f;
    flame.move_to(fx, cy - 8.5f)
         .cubic_to(fx + 7.5f, cy - 1.5f, fx + 6.0f, cy + 7.5f, fx, cy + 8.0f)
         .cubic_to(fx - 6.0f, cy + 7.5f, fx - 7.5f, cy - 1.5f, fx, cy - 8.5f)
         .close();
    flame.fill(cv, rgba(0xFE, 0xF0, 0x8A));
    static constexpr const char* kHeat[3] = {"HOT · 99°", "HEAT · 260°", "MAX · 520°"};
    const alg_rect tr{pill.x + 28.0f, pill.y, pill.w - 34.0f, pill.h};
    alg_canvas_draw_text_sized(cv, owner, kHeat[c.counter % 3], &tr, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  114 散景光斑 Bokeh Dots
// ============================================================================
void init_114(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.25f, 0.78f);
    alg_spring_init(&c.s2, 0.0f, 0.25f, 0.78f);
    alg_spring_init(&c.s3, 0.0f, 0.38f, 0.75f);
}
void click_114(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s3, c.toggled ? 1.0f : 0.0f);
}
void hover_114(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s1, enter ? (nx - 0.5f) : 0.0f);
    alg_spring_set_target(&c.s2, enter ? (ny - 0.5f) : 0.0f);
}
void paint_114(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect box{cx - 72.0f, cy - 35.0f, 144.0f, 70.0f};
    const float rack = clampf(c.s3.value, 0.0f, 1.0f);

    alg_canvas_push_clip_round_rect(cv, &box, 12.0f);
    alg_canvas_fill_round_rect_gradient(cv, &box, 12.0f, rgba(0x11, 0x13, 0x26), rgba(0x28, 0x16, 0x3A), 1);

    // Far plane
    const float far_b = lerpf(8.0f, 1.0f, rack);
    const auto fb = make_blur_filter(far_b, 0.78f);
    alg_canvas_push_filter_layer(cv, &box, &fb);
    const float fdx = c.s1.value * 7.0f, fdy = c.s2.value * 5.0f;
    const alg_rect d0{box.x + 12.0f + fdx, box.y + 8.0f + fdy + std::sin(time_s * 1.1f) * 3.0f, 34.0f, 34.0f};
    const alg_rect d1{box.x + 92.0f + fdx, box.y + 16.0f + fdy - std::cos(time_s * 0.9f) * 3.0f, 38.0f, 38.0f};
    const alg_rect d2{box.x + 54.0f + fdx, box.y + 30.0f + fdy, 28.0f, 28.0f};
    alg_canvas_fill_ellipse(cv, &d0, rgba(0xF5, 0x9E, 0x0B, 170));
    alg_canvas_fill_ellipse(cv, &d1, rgba(0xEC, 0x48, 0x99, 165));
    alg_canvas_fill_ellipse(cv, &d2, rgba(0x38, 0xBD, 0xF8, 155));
    alg_canvas_pop_layer(cv);

    // Mid plane
    const auto mb = make_blur_filter(3.0f, 0.85f);
    alg_canvas_push_filter_layer(cv, &box, &mb);
    const float mdx = c.s1.value * 14.0f, mdy = c.s2.value * 9.0f;
    const alg_rect m0{box.x + 36.0f + mdx, box.y + 18.0f + mdy, 22.0f, 22.0f};
    const alg_rect m1{box.x + 78.0f + mdx, box.y + 8.0f + mdy, 18.0f, 18.0f};
    const alg_rect m2{box.x + 108.0f + mdx, box.y + 42.0f + mdy, 20.0f, 20.0f};
    alg_canvas_fill_ellipse(cv, &m0, rgba(0xC0, 0x84, 0xFC, 185));
    alg_canvas_fill_ellipse(cv, &m1, rgba(0xFD, 0xE0, 0x47, 175));
    alg_canvas_fill_ellipse(cv, &m2, rgba(0x2D, 0xD4, 0xBF, 175));
    alg_canvas_pop_layer(cv);

    // Near plane
    const float near_b = lerpf(0.0f, 5.8f, rack);
    const bool blur_near = near_b > 0.25f;
    if (blur_near) {
        const auto nb = make_blur_filter(near_b, 0.90f);
        alg_canvas_push_filter_layer(cv, &box, &nb);
    }
    const float ndx = c.s1.value * 24.0f, ndy = c.s2.value * 14.0f;
    const alg_rect n0{box.x + 22.0f + ndx, box.y + 42.0f + ndy, 12.0f, 12.0f};
    const alg_rect n1{box.x + 68.0f + ndx, box.y + 36.0f + ndy, 10.0f, 10.0f};
    const alg_rect n2{box.x + 114.0f + ndx, box.y + 14.0f + ndy, 11.0f, 11.0f};
    alg_canvas_fill_ellipse(cv, &n0, rgba(255, 255, 255, 200));
    alg_canvas_stroke_round_rect(cv, &n1, 5.0f, rgba(0xFE, 0xF0, 0x8A, 220), 1.4f);
    alg_canvas_fill_ellipse(cv, &n2, rgba(0x7D, 0xD3, 0xFC, 210));
    if (blur_near) {
        alg_canvas_pop_layer(cv);
    }

    const alg_rect tag{box.x + 8.0f, box.y + 6.0f, 44.0f, 16.0f};
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "f/1.2" : "f/2.0", &tag,
                               rgba(255, 255, 255, 190), ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 9.5f);
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &box, 12.0f, th.card_border, 1.0f);
}

// ============================================================================
//  115 磨砂滑轨 Frost Slider
// ============================================================================
void init_115(Card& c) {
    c.input_width = [](float) { return 118.f; };
    c.on_drag = drag_slider;
    alg_spring_init(&c.s1, 0.66f, 0.30f, 0.66f);
    alg_spring_init(&c.s2, 0.0f, 0.26f, 0.54f);
}
void click_115(Card& c, float nx, float) {
    alg_spring_set_target(&c.s1, nx);
    alg_spring_impulse(&c.s2, 3.8f);
}
void paint_115(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f + 4.0f;
    const float val = clampf(c.s1.value, 0.0f, 1.0f);

    // Colorful backdrop orbs so frosted track & thumb visibly blur them
    const alg_rect orb1{cx - 58.0f + std::sin(time_s * 1.4f) * 12.0f, cy - 22.0f, 44.0f, 44.0f};
    const alg_rect orb2{cx + 16.0f - std::cos(time_s * 1.2f) * 12.0f, cy - 20.0f, 40.0f, 40.0f};
    alg_canvas_fill_ellipse(cv, &orb1, rgba(0xEC, 0x48, 0x99, 210));
    alg_canvas_fill_ellipse(cv, &orb2, rgba(0x38, 0xBD, 0xF8, 210));

    const alg_rect track{cx - 72.0f, cy - 11.0f, 144.0f, 22.0f};
    draw_glass_rect(cv, track, 11.0f, 8.0f,
                    th.dark ? rgba(255, 255, 255, 26) : rgba(255, 255, 255, 115),
                    rgba(255, 255, 255, 130), 0.35f);

    const float kx = cx + c.input_width(stage.w) * (val - .5f);
    const alg_rect fill{track.x + 3.0f, track.y + 3.0f, maxf(16.0f, kx - track.x), 16.0f};
    alg_canvas_fill_round_rect_gradient(cv, &fill, 8.0f, rgba(0x38, 0xBD, 0xF8, 190), rgba(0x81, 0x8C, 0xF8, 225), 1);

    const float stretch = clampf(std::fabs(c.s2.value) * 0.08f, 0.0f, 0.22f);
    alg_canvas_push_scale(cv, 1.0f + stretch, 1.0f - stretch * 0.65f, kx, cy);
    const alg_rect knob{kx - 13.0f, cy - 13.0f, 26.0f, 26.0f};
    alg_canvas_draw_round_rect_shadow(cv, &knob, 13.0f, 0.0f, 3.5f, 6.0f, 0.0f, rgba(0, 0, 0, 82));
    draw_glass_rect(cv, knob, 13.0f, 6.0f, rgba(255, 255, 255, 165), rgba(255, 255, 255, 245), 0.40f);
    alg_canvas_pop_scale(cv);

    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::lround(val * 100.0f)));
    const alg_rect tr{track.x, track.y - 24.0f, track.w, 18.0f};
    alg_canvas_draw_text_sized(cv, owner, buf, &tr, th.text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
}

// ============================================================================
//  116 阴影随鼠动 Shadow Follow
// ============================================================================
void init_116(Card& c) {
    alg_spring_init(&c.s1, 0.5f, 0.22f, 0.76f);
    alg_spring_init(&c.s2, 0.2f, 0.22f, 0.76f);
}
void click_116(Card& c, float, float) { c.toggled = !c.toggled; }
void hover_116(Card& c, bool enter, float nx, float ny) {
    alg_spring_set_target(&c.s1, enter ? clampf(nx, 0.06f, 0.94f) : 0.5f);
    alg_spring_set_target(&c.s2, enter ? clampf(ny, 0.08f, 0.92f) : 0.2f);
}
void paint_116(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme& th, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float lx = c.hovered ? (stage.x + stage.w * c.s1.value) : (cx + std::cos(time_s * 1.45f) * 56.0f);
    const float ly = c.hovered ? (stage.y + stage.h * c.s2.value) : (cy + std::sin(time_s * 1.45f) * 32.0f);
    const float sdx = clampf((cx - lx) * 0.24f, -15.0f, 15.0f);
    const float sdy = clampf((cy - ly) * 0.24f, -12.0f, 12.0f);

    const alg_color lamp = c.toggled ? rgba(0x38, 0xBD, 0xF8) : rgba(0xFB, 0xBF, 0x24);
    const alg_color sh_col = c.toggled ? rgba(0x0B, 0x16, 0x35, 130) : rgba(0x0F, 0x0A, 0x05, 130);
    const alg_rect tile{cx - 25.0f, cy - 25.0f, 50.0f, 50.0f};
    alg_canvas_draw_round_rect_shadow(cv, &tile, 13.0f, sdx, sdy, 11.0f, 1.5f, sh_col);
    alg_canvas_draw_round_rect_shadow(cv, &tile, 13.0f, sdx * 0.45f, sdy * 0.45f, 4.5f, 0.0f, with_alpha(sh_col, 0.85f));
    alg_canvas_fill_round_rect(cv, &tile, 13.0f, th.card_hover_bg);
    alg_canvas_stroke_round_rect(cv, &tile, 13.0f, lerp_color(th.card_border, lamp, 0.55f), 1.4f);
    alg_canvas_draw_text_sized(cv, owner, "◆", &tile, lamp, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 18.0f);

    // Visible light source indicator
    const alg_rect lg{lx - 14.0f, ly - 14.0f, 28.0f, 28.0f};
    const alg_rect lc{lx - 4.0f, ly - 4.0f, 8.0f, 8.0f};
    alg_canvas_fill_ellipse_gradient(cv, &lg, with_alpha(lamp, 0.72f), with_alpha(lamp, 0.0f));
    alg_canvas_fill_ellipse(cv, &lc, rgba(255, 255, 255));
}

// ============================================================================
//  117 天鹅绒脉冲 Velvet Pulse
// ============================================================================
void init_117(Card& c) {
    alg_spring_init(&c.s1, 1.0f, 0.55f, 0.86f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.52f);
}
void click_117(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
    alg_spring_impulse(&c.s2, -4.5f);
}
void paint_117(alg_canvas* cv, alg_widget, const Card& c, const alg_rect& stage,
               const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_color c_ring = c.toggled ? rgba(0x38, 0xBD, 0xF8) : rgba(0xC0, 0x84, 0xFC);
    const alg_color c_core = c.toggled ? rgba(0x63, 0x66, 0xF1) : rgba(0xEC, 0x48, 0x99);
    const alg_rect lb{cx - 56.0f, cy - 48.0f, 112.0f, 96.0f};

    for (int i = 0; i < 3; ++i) {
        const float p = std::fmod(time_s * 0.52f + static_cast<float>(i) * 0.333f, 1.0f);
        const float r = 15.0f + p * 31.0f;
        const float a = (1.0f - p) * (1.0f - p) * 0.85f;
        const auto rf = make_blur_filter(2.5f + p * 4.5f, a);
        alg_canvas_push_filter_layer(cv, &lb, &rf);
        const alg_rect rr{cx - r, cy - r, r * 2.0f, r * 2.0f};
        alg_canvas_stroke_round_rect(cv, &rr, r, c_ring, 4.5f - p * 2.5f);
        alg_canvas_pop_layer(cv);
    }

    const float wave = clampf(c.s1.value, 0.0f, 1.0f);
    if (wave > 0.02f && wave < 0.98f) {
        const float r = 16.0f + wave * 36.0f;
        const auto wf = make_blur_filter(3.5f, (1.0f - wave) * 0.95f);
        alg_canvas_push_filter_layer(cv, &lb, &wf);
        const alg_rect rr{cx - r, cy - r, r * 2.0f, r * 2.0f};
        alg_canvas_stroke_round_rect(cv, &rr, r, rgba(255, 255, 255), 3.6f);
        alg_canvas_pop_layer(cv);
    }

    const float sc = 1.0f + clampf(c.s2.value * 0.06f, -0.14f, 0.14f);
    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect orb{cx - 16.0f, cy - 16.0f, 32.0f, 32.0f};
    alg_canvas_fill_ellipse_gradient(cv, &orb, lerp_color(c_core, rgba(255, 255, 255), 0.35f), c_core);
    const alg_rect gl{cx - 8.0f, cy - 11.0f, 10.0f, 5.5f};
    alg_canvas_fill_ellipse(cv, &gl, rgba(255, 255, 255, 130));
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  118 虹彩标签 Iridescent Tag
// ============================================================================
void init_118(Card& c) {
    alg_spring_init(&c.s1, 0.5f, 0.26f, 0.72f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.55f);
}
void click_118(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s2, 3.2f);
}
void hover_118(Card& c, bool enter, float nx, float) {
    alg_spring_set_target(&c.s1, enter ? clampf(nx, 0.0f, 1.0f) : 0.5f);
}
void paint_118(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const float sc = 1.0f + clampf(c.s2.value * 0.06f, -0.05f, 0.14f);
    const float shift = (c.s1.value - 0.5f) * 84.0f + std::sin(time_s * 1.6f) * 24.0f;

    static constexpr float pos[5] = {0.0f, 0.25f, 0.50f, 0.75f, 1.0f};
    static constexpr alg_color kLightHolo[5] = {
        rgba(0xA5, 0xF3, 0xFC), rgba(0xDD, 0xD6, 0xFE), rgba(0xFB, 0xCF, 0xE8),
        rgba(0xFE, 0xF0, 0x8A), rgba(0xA7, 0xF3, 0xD0)
    };
    static constexpr alg_color kDarkHolo[5] = {
        rgba(0x0E, 0x74, 0x90), rgba(0x5B, 0x21, 0xB6), rgba(0x9D, 0x17, 0x4D),
        rgba(0x43, 0x38, 0xCA), rgba(0x0F, 0x76, 0x6E)
    };
    static constexpr alg_color kRim[5] = {
        rgba(0x67, 0xE8, 0xF9), rgba(0xE8, 0x79, 0xF9), rgba(0xFD, 0xE0, 0x47),
        rgba(0x6E, 0xE7, 0xB7), rgba(0x67, 0xE8, 0xF9)
    };

    alg_canvas_push_scale(cv, sc, sc, cx, cy);
    const alg_rect pill{cx - 65.0f, cy - 19.0f, 130.0f, 38.0f};
    alg_canvas_draw_round_rect_shadow(cv, &pill, 19.0f, 0.0f, 5.0f, 10.0f, 0.0f, rgba(0xA8, 0x55, 0xF7, 72));
    alg_canvas_fill_round_rect_gradient_stops(
        cv, &pill, 19.0f, pos, c.toggled ? kDarkHolo : kLightHolo, 5,
        pill.x - 20.0f + shift, pill.y - 10.0f, pill.x + pill.w + 20.0f + shift, pill.y + pill.h + 10.0f, 0);
    alg_canvas_stroke_round_rect_sweep(cv, &pill, 19.0f, 2.0f, nullptr, kRim, 5,
                                       std::fmod(time_s * 65.0f + shift * 2.0f, 360.0f), 2.4f);
    const alg_color fg = c.toggled ? rgba(255, 255, 255) : rgba(0x1E, 0x1B, 0x4B);
    algui::PathBuilder sp;
    const float sx = pill.x + 21.0f;
    sp.move_to(sx, cy - 6.0f)
      .quad_to(sx + 1.0f, cy - 1.0f, sx + 6.0f, cy)
      .quad_to(sx + 1.0f, cy + 1.0f, sx, cy + 6.0f)
      .quad_to(sx - 1.0f, cy + 1.0f, sx - 6.0f, cy)
      .quad_to(sx - 1.0f, cy - 1.0f, sx, cy - 6.0f)
      .close();
    sp.fill(cv, fg);
    const alg_rect tr{pill.x + 28.0f, pill.y, pill.w - 36.0f, pill.h};
    alg_canvas_draw_text_sized(cv, owner, "IRIDESCENT", &tr, fg,
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.5f);
    alg_canvas_pop_scale(cv);
}

// ============================================================================
//  119 极光渐变卡 Aurora Card
// ============================================================================
void init_119(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.36f, 0.65f);
    alg_spring_init(&c.s2, 0.5f, 0.28f, 0.78f);
}
void click_119(Card& c, float, float) {
    c.counter++;
    alg_spring_impulse(&c.s1, 5.0f);
}
void hover_119(Card& c, bool enter, float nx, float) {
    alg_spring_set_target(&c.s2, enter ? clampf(nx, 0.10f, 0.90f) : 0.5f);
}
void paint_119(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
               const Theme&, float time_s) {
    const float cx = stage.x + stage.w * 0.5f;
    const float cy = stage.y + stage.h * 0.5f;
    const alg_rect card{cx - 72.0f, cy - 36.0f, 144.0f, 72.0f};
    static constexpr alg_color kP[3][3] = {
        {rgba(0x10, 0xB9, 0x81), rgba(0x06, 0xB6, 0xD4), rgba(0x8B, 0x5C, 0xF6)},
        {rgba(0xEC, 0x48, 0x99), rgba(0x7C, 0x3A, 0xED), rgba(0x38, 0xBD, 0xF8)},
        {rgba(0xF5, 0x9E, 0x0B), rgba(0xF4, 0x3F, 0x5E), rgba(0x63, 0x66, 0xF1)}
    };
    const int idx = c.counter % 3;
    const float sway = (c.s2.value - 0.5f) * 32.0f;
    const float shimmer = clampf(std::fabs(c.s1.value) * 3.0f, 0.0f, 12.0f);

    alg_canvas_push_clip_round_rect(cv, &card, 13.0f);
    alg_canvas_fill_round_rect(cv, &card, 13.0f, rgba(0x09, 0x0D, 0x1A));

    // Heavily blurred undulating aurora curtains
    const auto aur = make_blur_filter(12.0f, 0.92f);
    alg_canvas_push_filter_layer(cv, &card, &aur);
    const alg_rect r1{card.x - 10.0f + sway + std::sin(time_s * 1.1f) * 16.0f,
                      card.y + 4.0f - shimmer, 88.0f, 40.0f};
    const alg_rect r2{card.x + 36.0f - sway * 0.6f + std::cos(time_s * 1.4f) * 14.0f,
                      card.y + 18.0f + shimmer * 0.5f, 84.0f, 38.0f};
    const alg_rect r3{card.x + 68.0f + sway * 0.8f - std::sin(time_s * 0.9f) * 14.0f,
                      card.y - 6.0f, 76.0f, 44.0f};
    alg_canvas_fill_ellipse(cv, &r1, kP[idx][0]);
    alg_canvas_fill_ellipse(cv, &r2, kP[idx][1]);
    alg_canvas_fill_ellipse(cv, &r3, kP[idx][2]);
    alg_canvas_pop_layer(cv);

    // Subtle twinkling stars
    static constexpr float kStars[5][2] = {{16.0f, 12.0f}, {44.0f, 18.0f}, {92.0f, 11.0f}, {122.0f, 20.0f}, {70.0f, 24.0f}};
    for (int i = 0; i < 5; ++i) {
        const float tw = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(time_s * 3.4f + static_cast<float>(i) * 1.3f));
        const alg_rect st{card.x + kStars[i][0], card.y + kStars[i][1], 2.2f, 2.2f};
        alg_canvas_fill_ellipse(cv, &st, with_alpha(rgba(255, 255, 255), tw));
    }
    const alg_rect lbl{card.x + 12.0f, card.y + 46.0f, 84.0f, 18.0f};
    alg_canvas_draw_text_sized(cv, owner, "AURORA", &lbl, rgba(255, 255, 255, 235),
                               ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 11.0f);
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &card, 13.0f, rgba(255, 255, 255, 75), 1.0f);
}

} // namespace

void register_set_4(std::vector<Card>& out) {
    out.push_back(make_card(90,  "液态水滴",   "Merge Drops",      "点击锁距 · 悬停拉丝",   init_90,  click_90,  hover_90,  nullptr, paint_90));
    out.push_back(make_card(91,  "液态轨道载入", "Gooey Orbit",      "点击变速换色",         init_91,  click_91,  hover_91,  nullptr, paint_91));
    out.push_back(make_card(92,  "液态分裂按钮", "Gooey Split",      "点击分裂子操作",       init_92,  click_92,  nullptr,   nullptr, paint_92));
    out.push_back(make_card(93,  "毛玻璃卡片", "Glass Frost",      "Backdrop 实时磨砂",    init_93,  click_93,  hover_93,  nullptr, paint_93));
    out.push_back(make_card(94,  "磨砂底栏",   "Frosted Dock",     "悬停放大 · 点击切换",   init_94,  click_94,  nullptr,   nullptr, paint_94));
    out.push_back(make_card(95,  "悬浮深影",   "Lift Shadow",      "悬停/点击抬升投影",    init_95,  click_95,  hover_95,  nullptr, paint_95));
    out.push_back(make_card(96,  "呼吸霓虹",   "Neon Pulse",       "点击切换霓虹色系",     init_96,  click_96,  nullptr,   nullptr, paint_96));
    out.push_back(make_card(97,  "聚焦去模糊", "Focus Unblur",     "悬停或点击清晰聚焦",   init_97,  click_97,  hover_97,  nullptr, paint_97));
    out.push_back(make_card(98,  "聚光灯探照", "Spotlight Reveal", "移动鼠标探照隐藏字",   init_98,  click_98,  hover_98,  nullptr, paint_98));
    out.push_back(make_card(99,  "流光圆环",   "Glow Ring",        "点击加速流光圆环",     init_99,  click_99,  nullptr,   nullptr, paint_99));
    out.push_back(make_card(100, "渐变流光边", "Gradient Border",  "悬停旋转渐变角度",     init_100, click_100, hover_100, nullptr, paint_100));
    out.push_back(make_card(101, "扫光边框",   "Sweep Border",     "点击切换单/双彗星",    init_101, click_101, nullptr,   nullptr, paint_101));
    out.push_back(make_card(102, "玻璃信用卡", "Glass Card",       "悬停3D折射 · 点击切卡", init_102, click_102, hover_102, nullptr, paint_102));
    out.push_back(make_card(103, "液态气泡钮", "Liquid Blob Btn",  "点击气泡液态飞溅",     init_103, click_103, nullptr,   nullptr, paint_103));
    out.push_back(make_card(104, "柔和云雾漂移", "Cloud Drift",      "点击切换晨昏云层",     init_104, click_104, nullptr,   nullptr, paint_104));
    out.push_back(make_card(105, "双光球融合", "Dual Orb Blend",   "悬停牵引 · 点击融合",   init_105, click_105, hover_105, nullptr, paint_105));
    out.push_back(make_card(106, "磨砂通知条", "Frosted Toast",    "点击弹出磨砂通知",     init_106, click_106, nullptr,   nullptr, paint_106));
    out.push_back(make_card(107, "新拟态按压", "Soft Neumorph",    "点击切换凸起/凹陷",    init_107, click_107, nullptr,   nullptr, paint_107));
    out.push_back(make_card(108, "景深叠卡",   "Depth Stack",      "点击切卡 · 悬停散开",   init_108, click_108, hover_108, nullptr, paint_108));
    out.push_back(make_card(109, "辉光进度条", "Glow Progress",    "点击或拖动调节进度",     init_109, click_109, nullptr,   nullptr, paint_109));
    out.push_back(make_card(110, "头像环境光", "Aura Avatar",      "点击切换环境光色",     init_110, click_110, hover_110, nullptr, paint_110));
    out.push_back(make_card(111, "倒影反射卡", "Mirror Card",      "悬停/点击微抬倒影",    init_111, click_111, hover_111, nullptr, paint_111));
    out.push_back(make_card(112, "放大镜虚化", "Lens Blur",        "悬停透过清晰放大镜",   init_112, click_112, hover_112, nullptr, paint_112));
    out.push_back(make_card(113, "热浪辉光徽", "Heat Badge",       "点击点燃热浪脉冲",     init_113, click_113, nullptr,   nullptr, paint_113));
    out.push_back(make_card(114, "散景光斑",   "Bokeh Dots",       "悬停视差 · 点击变焦",   init_114, click_114, hover_114, nullptr, paint_114));
    out.push_back(make_card(115, "磨砂滑轨",   "Frost Slider",     "点击或拖动磨砂滑块",     init_115, click_115, nullptr,   nullptr, paint_115));
    out.push_back(make_card(116, "阴影随鼠动", "Shadow Follow",    "移动光源改变投射影",   init_116, click_116, hover_116, nullptr, paint_116));
    out.push_back(make_card(117, "天鹅绒脉冲", "Velvet Pulse",     "点击扩散天鹅绒光波",   init_117, click_117, nullptr,   nullptr, paint_117));
    out.push_back(make_card(118, "虹彩标签",   "Iridescent Tag",   "悬停折射 · 点击切箔",   init_118, click_118, hover_118, nullptr, paint_118));
    out.push_back(make_card(119, "极光渐变卡", "Aurora Card",      "点击切换极光色幕",     init_119, click_119, hover_119, nullptr, paint_119));
}

} // namespace micro
