// ============================================================================
//  AlGUI 180 DawnUI Micro-Interactions · Set 5 (ids 120..149)
//  3D 透视与立体翻折 (3D Perspective, Flips, Coins & Folds)
// ============================================================================
#include "micro_common.hpp"

namespace micro {
namespace {

inline float maxf(float a, float b) { return a > b ? a : b; }

inline void push_3d(alg_canvas* cv, float cx, float cy, float persp,
                    float rx, float ry, float rz = 0.0f,
                    float tx = 0.0f, float ty = 0.0f, float tz = 0.0f) {
    alg_transform_3d tf{};
    tf.struct_size = sizeof(tf);
    tf.cx = cx;
    tf.cy = cy;
    tf.perspective = persp;
    tf.rotate_x_deg = rx;
    tf.rotate_y_deg = ry;
    tf.rotate_z_deg = rz;
    tf.translate_x = tx;
    tf.translate_y = ty;
    tf.translate_z = tz;
    alg_canvas_push_perspective_3d(cv, &tf);
}

inline void draw_seg(alg_canvas* cv, float x0, float y0, float x1, float y1,
                     alg_color col, float w, float glow = 0.0f) {
    algui::PathBuilder p;
    p.move_to(x0, y0).line_to(x1, y1);
    stroke_path_ex(cv, p, col, w, -1.0f, 1.0f, glow);
}

struct Vec3 {
    float x, y, z;
};

inline Vec3 rot3(Vec3 v, float rx_deg, float ry_deg, float rz_deg) {
    const float rx = rx_deg * kPi / 180.0f;
    const float ry = ry_deg * kPi / 180.0f;
    const float rz = rz_deg * kPi / 180.0f;
    const float cx = std::cos(rx), sx = std::sin(rx);
    const float cy = std::cos(ry), sy = std::sin(ry);
    const float cz = std::cos(rz), sz = std::sin(rz);
    // Rotate X
    const float y1 = v.y * cx - v.z * sx;
    const float z1 = v.y * sx + v.z * cx;
    // Rotate Y
    const float x2 = v.x * cy + z1 * sy;
    const float z2 = -v.x * sy + z1 * cy;
    // Rotate Z
    return Vec3{x2 * cz - y1 * sz, x2 * sz + y1 * cz, z2};
}

inline alg_point proj3(Vec3 v, float cx, float cy, float fov, float dist) {
    const float denom = maxf(24.0f, dist - v.z);
    const float s = fov / denom;
    return alg_point{cx + v.x * s, cy + v.y * s};
}

inline void hover_tilt_cb(Card& c, bool enter, float nx, float ny) {
    if (enter) {
        alg_spring_set_target(&c.s2, (nx - 0.5f) * 34.0f);
        alg_spring_set_target(&c.s3, (0.5f - ny) * 28.0f);
    } else {
        alg_spring_set_target(&c.s2, 0.0f);
        alg_spring_set_target(&c.s3, 0.0f);
    }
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
    c.set_id = 5;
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

// ----------------------------------------------------------------------------
// 120 3D 翻转卡片 Flip Card
// ----------------------------------------------------------------------------
void init_120(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.54f, 0.68f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.72f);
    alg_spring_init(&c.s3, 0.0f, 0.28f, 0.72f);
}
void click_120(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 180.0f : 0.0f);
}
void paint_120(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float idle_ry = std::sin(time_s * 1.6f) * 6.0f;
    const float deg = c.s1.value + (c.hovered ? c.s2.value * 0.5f : idle_ry);
    const float norm = std::fmod(deg + 36000.0f, 360.0f);
    const bool back = norm > 90.0f && norm < 270.0f;
    const float lift = std::sin(clampf(norm / 180.0f, 0.0f, 1.0f) * kPi) * 20.0f;
    const float rx = c.hovered ? c.s3.value * 0.45f : 4.0f;

    push_3d(cv, cx, cy, 480.0f, rx, back ? (deg - 180.0f) : deg, 0.0f, 0.0f, 0.0f, lift);
    const alg_rect card{cx - 56.0f, cy - 32.0f, 112.0f, 64.0f};
    alg_canvas_draw_round_rect_shadow(cv, &card, 11.0f, 0.0f, 7.0f + lift * 0.2f, 12.0f, 0.0f, rgba(0, 0, 0, 95));
    alg_canvas_fill_round_rect_gradient(
        cv, &card, 11.0f,
        back ? rgba(0x05, 0x96, 0x69) : rgba(0x4F, 0x46, 0xE5),
        back ? rgba(0x06, 0xB6, 0xD4) : rgba(0x7C, 0x3A, 0xED), 1);

    alg_canvas_push_clip_round_rect(cv, &card, 11.0f);
    const alg_rect glare{cx - 32.0f + std::sin(deg * kPi / 180.0f) * 44.0f, cy - 42.0f, 52.0f, 84.0f};
    alg_canvas_fill_ellipse_gradient(cv, &glare, rgba(255, 255, 255, 70), rgba(255, 255, 255, 0));
    if (!back) {
        const alg_rect chip{card.x + 12.0f, card.y + 13.0f, 18.0f, 13.0f};
        alg_canvas_fill_round_rect_gradient(cv, &chip, 3.0f, rgba(0xFD, 0xE0, 0x47), rgba(0xD9, 0x77, 0x06), 1);
        const alg_rect txt{card.x, card.y + 30.0f, card.w, 26.0f};
        alg_canvas_draw_text_sized(cv, owner, "正面 · CLICK", &txt, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
    } else {
        const alg_rect mag{card.x, card.y + 10.0f, card.w, 12.0f};
        alg_canvas_fill_rect(cv, &mag, rgba(0x0F, 0x17, 0x2A, 210));
        const alg_rect cvv{card.x + 14.0f, card.y + 30.0f, 44.0f, 14.0f};
        alg_canvas_fill_round_rect(cv, &cvv, 3.0f, rgba(255, 255, 255, 215));
        alg_canvas_draw_text_sized(cv, owner, "842", &cvv, rgba(0x0F, 0x17, 0x2A),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
        const alg_rect lbl{card.x + 58.0f, card.y + 28.0f, 46.0f, 18.0f};
        alg_canvas_draw_text_sized(cv, owner, "背面 3D", &lbl, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.5f);
    }
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &card, 11.0f, rgba(255, 255, 255, 100), 1.0f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 121 翻页时钟 Flip Clock
// ----------------------------------------------------------------------------
void init_121(Card& c) {
    c.counter = 28;
    alg_spring_init(&c.s1, 0.0f, 0.44f, 0.86f);
}
void click_121(Card& c, float, float) {
    if (c.s1.target > 0.5f) {
        c.counter = (c.counter + 1) % 60;
    }
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void tick_121(Card& c, float, float) {
    if (c.s1.target > 0.5f && c.s1.value >= 0.985f) {
        c.counter = (c.counter + 1) % 60;
        alg_spring_snap(&c.s1, 0.0f);
    }
}
void draw_flip_digit(alg_canvas* cv, alg_widget owner, const alg_rect& tile,
                     int cur_d, int next_d, float flip_t, alg_color bg) {
    const float cx = tile.x + tile.w * 0.5f;
    const float cy = tile.y + tile.h * 0.5f;
    const alg_rect top_h{tile.x, tile.y, tile.w, tile.h * 0.5f};
    const alg_rect bot_h{tile.x, cy, tile.w, tile.h * 0.5f};
    char sc[8], sn[8];
    std::snprintf(sc, sizeof(sc), "%d", cur_d);
    std::snprintf(sn, sizeof(sn), "%d", next_d);

    alg_canvas_draw_round_rect_shadow(cv, &tile, 8.0f, 0.0f, 4.0f, 8.0f, 0.0f, rgba(0, 0, 0, 85));
    alg_canvas_fill_round_rect(cv, &tile, 8.0f, bg);
    alg_canvas_push_clip_rect(cv, &top_h);
    alg_canvas_draw_text_sized(cv, owner, flip_t > 0.01f ? sn : sc, &tile,
                               rgba(248, 250, 252), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 28.0f);
    alg_canvas_pop_clip(cv);
    alg_canvas_push_clip_rect(cv, &bot_h);
    alg_canvas_draw_text_sized(cv, owner, sc, &tile,
                               rgba(226, 232, 240), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 28.0f);
    alg_canvas_pop_clip(cv);

    if (flip_t > 0.01f && flip_t < 0.99f) {
        if (flip_t < 0.5f) {
            push_3d(cv, cx, cy, 380.0f, -flip_t * 180.0f, 0.0f);
            alg_canvas_push_clip_rect(cv, &top_h);
            alg_canvas_fill_round_rect(cv, &tile, 8.0f, lerp_color(bg, rgba(0x09, 0x0C, 0x14), flip_t * 1.1f));
            alg_canvas_draw_text_sized(cv, owner, sc, &tile,
                                       rgba(248, 250, 252), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 28.0f);
            alg_canvas_pop_clip(cv);
            alg_canvas_pop_transform(cv);
        } else {
            push_3d(cv, cx, cy, 380.0f, (1.0f - flip_t) * 180.0f, 0.0f);
            alg_canvas_push_clip_rect(cv, &bot_h);
            alg_canvas_fill_round_rect(cv, &tile, 8.0f, lerp_color(bg, rgba(0x09, 0x0C, 0x14), (1.0f - flip_t) * 1.1f));
            alg_canvas_draw_text_sized(cv, owner, sn, &tile,
                                       rgba(248, 250, 252), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 28.0f);
            alg_canvas_pop_clip(cv);
            alg_canvas_pop_transform(cv);
        }
    }
    const alg_rect seam{tile.x, cy - 0.9f, tile.w, 1.8f};
    alg_canvas_fill_rect(cv, &seam, rgba(0, 0, 0, 165));
    alg_canvas_stroke_round_rect(cv, &tile, 8.0f, rgba(255, 255, 255, 30), 1.0f);
}
void paint_121(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float flip_t = clampf(c.s1.value, 0.0f, 1.0f);
    const int cur = c.counter % 60;
    const int nxt = (c.counter + 1) % 60;
    const alg_color bg = th.dark ? rgba(0x21, 0x26, 0x36) : rgba(0x1E, 0x24, 0x33);
    const alg_rect left_t{cx - 50.0f, cy - 30.0f, 46.0f, 60.0f};
    const alg_rect right_t{cx + 4.0f, cy - 30.0f, 46.0f, 60.0f};
    const float tens_flip = (cur / 10 != nxt / 10) ? flip_t : 0.0f;
    draw_flip_digit(cv, owner, left_t, cur / 10, nxt / 10, tens_flip, bg);
    draw_flip_digit(cv, owner, right_t, cur % 10, nxt % 10, flip_t, bg);
}

// ----------------------------------------------------------------------------
// 122 立体抛硬币 Coin Spin
// ----------------------------------------------------------------------------
void init_122(Card& c) {
    alg_spring_init(&c.s1, 18.0f, 0.78f, 0.64f);
    alg_spring_init(&c.s2, 0.0f, 0.42f, 0.58f);
}
void click_122(Card& c, float, float) {
    alg_spring_set_target(&c.s1, c.s1.target + 540.0f);
    alg_spring_impulse(&c.s2, 165.0f);
}
void paint_122(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float lift = maxf(0.0f, c.s2.value);
    const float deg = c.s1.value + std::sin(time_s * 2.0f) * 10.0f;
    const float norm = std::fmod(deg + 36000.0f, 360.0f);
    const bool tails = norm > 90.0f && norm < 270.0f;
    const float ry = tails ? (deg - 180.0f) : deg;
    const float shadow_s = clampf(1.0f - lift * 0.012f, 0.45f, 1.0f);
    const alg_rect sh{cx - 26.0f * shadow_s, cy + 28.0f, 52.0f * shadow_s, 11.0f * shadow_s};
    alg_canvas_fill_ellipse_gradient(cv, &sh, with_alpha(rgba(0, 0, 0, 105), shadow_s), rgba(0, 0, 0, 0));

    const float coin_cy = cy - 4.0f - lift * 0.36f;
    const float edge_dx = -std::sin(ry * kPi / 180.0f) * 4.5f;
    // Metallic rim back layer
    push_3d(cv, cx, coin_cy, 440.0f, 10.0f, ry, 0.0f, edge_dx, 0.0f, lift * 0.35f - 2.0f);
    const alg_rect rim{cx - 28.0f, coin_cy - 28.0f, 56.0f, 56.0f};
    alg_canvas_fill_ellipse(cv, &rim, tails ? rgba(0x47, 0x55, 0x69) : rgba(0xB4, 0x53, 0x09));
    alg_canvas_pop_transform(cv);

    // Front face
    push_3d(cv, cx, coin_cy, 440.0f, 10.0f, ry, 0.0f, 0.0f, 0.0f, lift * 0.35f);
    const alg_rect coin{cx - 28.0f, coin_cy - 28.0f, 56.0f, 56.0f};
    alg_canvas_fill_ellipse_gradient(
        cv, &coin,
        tails ? rgba(0xF1, 0xF5, 0xF9) : rgba(0xFE, 0xF0, 0x8A),
        tails ? rgba(0x64, 0x74, 0x8B) : rgba(0xD9, 0x77, 0x06));
    const alg_rect inner{cx - 22.0f, coin_cy - 22.0f, 44.0f, 44.0f};
    alg_canvas_stroke_round_rect(cv, &inner, 22.0f, rgba(255, 255, 255, 145), 1.5f);
    alg_canvas_draw_text_sized(cv, owner, tails ? "★" : "¥", &coin,
                               tails ? rgba(0x1E, 0x29, 0x3B) : rgba(0x78, 0x35, 0x0F),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 23.0f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 123 随鼠 3D 倾角 Tilt 3D Card
// ----------------------------------------------------------------------------
void init_123(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.32f, 0.62f);
    alg_spring_init(&c.s2, 0.0f, 0.26f, 0.68f);
    alg_spring_init(&c.s3, 0.0f, 0.26f, 0.68f);
}
void click_123(Card& c, float nx, float ny) {
    c.toggled = !c.toggled;
    alg_spring_impulse(&c.s1, 140.0f);
    alg_spring_set_target(&c.s2, (nx - 0.5f) * 38.0f + (c.toggled ? 14.0f : -14.0f));
    alg_spring_set_target(&c.s3, (0.5f - ny) * 30.0f + (c.toggled ? -10.0f : 10.0f));
}
void paint_123(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float ry = c.s2.value + (c.hovered ? 0.0f : std::cos(time_s * 1.4f) * 11.0f);
    const float rx = c.s3.value + (c.hovered ? 0.0f : std::sin(time_s * 1.8f) * 8.0f);
    const float pop = clampf(c.s1.value * 0.18f, -4.0f, 24.0f);

    push_3d(cv, cx, cy, 460.0f, rx, ry, 0.0f, 0.0f, 0.0f, pop);
    const alg_rect card{cx - 58.0f, cy - 33.0f, 116.0f, 66.0f};
    alg_canvas_draw_round_rect_shadow(cv, &card, 12.0f, -ry * 0.4f, 6.0f + rx * 0.4f, 13.0f, 0.0f, rgba(0, 0, 0, 100));
    alg_canvas_fill_round_rect_gradient(cv, &card, 12.0f, rgba(0x0E, 0xA5, 0xE9), rgba(0x63, 0x66, 0xF1), 1);

    alg_canvas_push_clip_round_rect(cv, &card, 12.0f);
    const alg_rect sheen{cx + ry * 2.1f - 30.0f, cy - rx * 1.9f - 30.0f, 60.0f, 60.0f};
    alg_canvas_fill_ellipse_gradient(cv, &sheen, rgba(255, 255, 255, 110), rgba(255, 255, 255, 0));
    alg_canvas_pop_clip(cv);

    alg_canvas_stroke_round_rect(cv, &card, 12.0f, rgba(255, 255, 255, 115), 1.0f);
    // Parallax inner emblem
    const alg_rect badge{cx - 46.0f + ry * 0.22f, cy - 11.0f - rx * 0.22f, 22.0f, 22.0f};
    alg_canvas_fill_round_rect(cv, &badge, 6.0f, rgba(255, 255, 255, 55));
    alg_canvas_draw_text_sized(cv, owner, "◆", &badge, rgba(255, 255, 255), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.0f);
    const alg_rect lbl{cx - 18.0f + ry * 0.14f, cy - 12.0f - rx * 0.14f, 68.0f, 24.0f};
    alg_canvas_draw_text_sized(cv, owner, "3D TILT", &lbl, rgba(255, 255, 255), ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 12.5f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 124 立方体按钮 Cube Button
// ----------------------------------------------------------------------------
void init_124(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.44f, 0.68f); }
void click_124(Card& c, float, float) {
    ++c.counter;
    alg_spring_set_target(&c.s1, static_cast<float>(c.counter));
}
void paint_124(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    static constexpr alg_color kCols[3] = {
        rgba(0x4F, 0x46, 0xE5), rgba(0xF5, 0x9E, 0x0B), rgba(0x10, 0xB9, 0x81)
    };
    static constexpr const char* kLabs[3] = {"确认提交", "同步中...", "已完成 ✓"};
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float val = c.s1.value;
    const int32_t base = static_cast<int32_t>(std::floor(val));
    const float t = clampf(val - static_cast<float>(base), 0.0f, 1.0f);
    const int32_t f0 = ((base % 3) + 3) % 3;
    const int32_t f1 = (f0 + 1) % 3;
    const float hh = 20.0f;
    const alg_rect btn{cx - 58.0f, cy - hh, 116.0f, hh * 2.0f};

    if (t < 0.98f) {
        push_3d(cv, cx, cy, 420.0f, t * 90.0f, 0.0f, 0.0f, 0.0f, -t * hh, 0.0f);
        alg_canvas_push_opacity(cv, clampf(1.0f - t * 1.12f, 0.0f, 1.0f), nullptr);
        alg_canvas_fill_round_rect(cv, &btn, 9.0f, kCols[f0]);
        alg_canvas_stroke_round_rect(cv, &btn, 9.0f, rgba(255, 255, 255, 75), 1.0f);
        alg_canvas_draw_text_sized(cv, owner, kLabs[f0], &btn, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
        alg_canvas_pop_layer(cv);
        alg_canvas_pop_transform(cv);
    }
    if (t > 0.02f) {
        push_3d(cv, cx, cy, 420.0f, (t - 1.0f) * 90.0f, 0.0f, 0.0f, 0.0f, (1.0f - t) * hh, 0.0f);
        alg_canvas_push_opacity(cv, clampf(t * 1.12f, 0.0f, 1.0f), nullptr);
        alg_canvas_fill_round_rect(cv, &btn, 9.0f, kCols[f1]);
        alg_canvas_stroke_round_rect(cv, &btn, 9.0f, rgba(255, 255, 255, 75), 1.0f);
        alg_canvas_draw_text_sized(cv, owner, kLabs[f1], &btn, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);
        alg_canvas_pop_layer(cv);
        alg_canvas_pop_transform(cv);
    }
}

// ----------------------------------------------------------------------------
// 125 折纸双页 Fold Panel
// ----------------------------------------------------------------------------
void init_125(Card& c) { alg_spring_init(&c.s1, 0.25f, 0.46f, 0.65f); }
void click_125(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.18f);
}
void paint_125(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float fold = clampf(c.s1.value + std::sin(time_s * 1.7f) * 0.06f, 0.0f, 1.0f);
    const float ang = fold * 62.0f;
    const float pw = 114.0f, hh = 29.0f;
    const float top_y = cy - hh;
    const float mid_y = top_y + hh * std::cos(ang * kPi / 180.0f);

    // Top leaf
    push_3d(cv, cx, top_y, 440.0f, -ang, 0.0f);
    const alg_rect tp{cx - pw * 0.5f, top_y, pw, hh};
    alg_canvas_fill_round_rect_gradient(cv, &tp, 6.0f,
                                        lerp_color(rgba(0x63, 0x66, 0xF1), rgba(0x37, 0x30, 0xA3), fold),
                                        lerp_color(rgba(0x4F, 0x46, 0xE5), rgba(0x31, 0x2E, 0x81), fold), 0);
    alg_canvas_draw_text_sized(cv, owner, "上折页 · FOLD", &tp, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.0f);
    alg_canvas_pop_transform(cv);

    // Bottom leaf
    push_3d(cv, cx, mid_y, 440.0f, ang, 0.0f);
    const alg_rect bp{cx - pw * 0.5f, mid_y, pw, hh};
    alg_canvas_fill_round_rect_gradient(cv, &bp, 6.0f,
                                        lerp_color(rgba(0x8B, 0x5C, 0xF6), rgba(0x4C, 0x1D, 0x95), fold),
                                        lerp_color(rgba(0xA8, 0x55, 0xF7), rgba(0x6D, 0x28, 0xD9), fold), 0);
    alg_canvas_draw_text_sized(cv, owner, "下折页 · ORIGAMI", &bp, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 11.0f);
    alg_canvas_pop_transform(cv);

    // Crease shadow
    const alg_rect crease{cx - pw * 0.48f, mid_y - 1.2f, pw * 0.96f, 2.4f};
    alg_canvas_fill_rect(cv, &crease, rgba(0, 0, 0, static_cast<uint8_t>(45.0f + fold * 110.0f)));
}

// ----------------------------------------------------------------------------
// 126 书页翻动 Book Page Turn
// ----------------------------------------------------------------------------
void init_126(Card& c) {
    c.counter = 1;
    alg_spring_init(&c.s1, 0.0f, 0.58f, 0.82f);
}
void click_126(Card& c, float, float) {
    if (c.s1.target > 0.5f) {
        c.counter = (c.counter % 9) + 1;
    }
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void tick_126(Card& c, float, float) {
    if (c.s1.target > 0.5f && c.s1.value >= 0.985f) {
        c.counter = (c.counter % 9) + 1;
        alg_spring_snap(&c.s1, 0.0f);
    }
}
void draw_book_page_lines(alg_canvas* cv, const alg_rect& pg, alg_color ink) {
    for (int i = 0; i < 4; ++i) {
        const float lw = (i == 3) ? (pg.w * 0.42f) : (pg.w * 0.68f);
        const alg_rect ln{pg.x + 9.0f, pg.y + 13.0f + static_cast<float>(i) * 9.0f, lw, 3.0f};
        alg_canvas_fill_round_rect(cv, &ln, 1.5f, ink);
    }
}
void paint_126(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float turn = clampf(c.s1.value, 0.0f, 1.0f);
    const float pw = 56.0f, ph = 66.0f;
    const alg_rect cover{cx - pw - 4.0f, cy - ph * 0.5f - 3.0f, pw * 2.0f + 8.0f, ph + 6.0f};
    const alg_rect lp{cx - pw, cy - ph * 0.5f, pw, ph};
    const alg_rect rp{cx, cy - ph * 0.5f, pw, ph};

    alg_canvas_draw_round_rect_shadow(cv, &cover, 6.0f, 0.0f, 5.0f, 9.0f, 0.0f, rgba(0, 0, 0, 90));
    alg_canvas_fill_round_rect(cv, &cover, 6.0f, rgba(0x31, 0x2E, 0x81));

    const alg_color paper = rgba(0xF8, 0xFA, 0xFC);
    const alg_color paper_r = rgba(0xF1, 0xF5, 0xF9);
    const alg_color ink = rgba(0x94, 0xA3, 0xB8, 175);
    alg_canvas_fill_round_rect(cv, &lp, 3.0f, paper);
    alg_canvas_fill_round_rect(cv, &rp, 3.0f, paper_r);
    draw_book_page_lines(cv, lp, ink);
    draw_book_page_lines(cv, rp, ink);

    char sl[16], sr_cur[16], sr_nxt[16];
    std::snprintf(sl, sizeof(sl), "P.%d", c.counter * 2 - 1);
    std::snprintf(sr_cur, sizeof(sr_cur), "P.%d", c.counter * 2);
    std::snprintf(sr_nxt, sizeof(sr_nxt), "P.%d", (c.counter + 1) * 2);
    const alg_rect fl{lp.x, lp.y + ph - 18.0f, lp.w, 16.0f};
    const alg_rect fr{rp.x, rp.y + ph - 18.0f, rp.w, 16.0f};
    alg_canvas_draw_text_sized(cv, owner, sl, &fl, rgba(0x47, 0x55, 0x69), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    alg_canvas_draw_text_sized(cv, owner, turn > 0.01f ? sr_nxt : sr_cur, &fr, rgba(0x47, 0x55, 0x69),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);

    if (turn > 0.01f && turn < 0.99f) {
        if (turn < 0.5f) {
            push_3d(cv, cx, cy, 420.0f, 0.0f, -turn * 180.0f);
            alg_canvas_fill_round_rect(cv, &rp, 3.0f, lerp_color(paper, rgba(0xCB, 0xD5, 0xE1), turn * 0.9f));
            draw_book_page_lines(cv, rp, rgba(0x63, 0x66, 0xF1, 160));
            alg_canvas_pop_transform(cv);
        } else {
            push_3d(cv, cx, cy, 420.0f, 0.0f, (1.0f - turn) * 180.0f);
            alg_canvas_fill_round_rect(cv, &lp, 3.0f, lerp_color(paper, rgba(0xCB, 0xD5, 0xE1), (1.0f - turn) * 0.9f));
            draw_book_page_lines(cv, lp, rgba(0x10, 0xB9, 0x81, 160));
            alg_canvas_pop_transform(cv);
        }
    }
    const alg_rect spine{cx - 1.5f, lp.y, 3.0f, ph};
    alg_canvas_fill_rect(cv, &spine, rgba(0x0F, 0x17, 0x2A, 90));
}

// ----------------------------------------------------------------------------
// 127 推门铰链 Door Hinge
// ----------------------------------------------------------------------------
void init_127(Card& c) { alg_spring_init(&c.s1, 0.22f, 0.52f, 0.66f); }
void click_127(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.14f);
}
void paint_127(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float open = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect frame{cx - 30.0f, cy - 38.0f, 60.0f, 76.0f};
    const alg_rect door{frame.x + 3.0f, frame.y + 3.0f, frame.w - 6.0f, frame.h - 3.0f};

    // Warm glowing room interior
    alg_canvas_fill_round_rect_gradient(cv, &frame, 4.0f, rgba(0xFE, 0xF3, 0xC7), rgba(0xF5, 0x9E, 0x0B), 0);
    // Floor light beam spilling outward
    const alg_point beam[4] = {
        {door.x, door.y + door.h},
        {door.x + door.w, door.y + door.h},
        {door.x + door.w + 18.0f * open, door.y + door.h + 10.0f},
        {door.x - 10.0f * open, door.y + door.h + 10.0f}
    };
    alg_canvas_fill_polygon(cv, beam, 4, with_alpha(rgba(0xFD, 0xE6, 0x8A), 0.18f + 0.34f * open));

    // Door leaf pivoted on LEFT jamb
    push_3d(cv, door.x, cy, 380.0f, 0.0f, open * 68.0f);
    alg_canvas_fill_round_rect_gradient(cv, &door, 3.0f, rgba(0x78, 0x35, 0x0F), rgba(0x45, 0x1A, 0x03), 1);
    const alg_rect p1{door.x + 7.0f, door.y + 8.0f, door.w - 14.0f, 24.0f};
    const alg_rect p2{door.x + 7.0f, door.y + 39.0f, door.w - 14.0f, 24.0f};
    alg_canvas_stroke_round_rect(cv, &p1, 2.0f, rgba(0xFB, 0xBF, 0x24, 95), 1.0f);
    alg_canvas_stroke_round_rect(cv, &p2, 2.0f, rgba(0xFB, 0xBF, 0x24, 95), 1.0f);
    const alg_rect knob{door.x + door.w - 11.0f, cy - 3.0f, 6.0f, 6.0f};
    alg_canvas_fill_ellipse(cv, &knob, rgba(0xFD, 0xE0, 0x47));
    alg_canvas_pop_transform(cv);

    alg_canvas_stroke_round_rect(cv, &frame, 4.0f, th.dark ? rgba(0x94, 0xA3, 0xB8, 160) : rgba(0x33, 0x41, 0x55, 190), 2.5f);
}

// ----------------------------------------------------------------------------
// 128 活板门坠落 Trapdoor Drop
// ----------------------------------------------------------------------------
void init_128(Card& c) {
    alg_spring_init(&c.s1, 0.12f, 0.36f, 0.56f);
    alg_spring_init(&c.s2, 0.0f, 0.42f, 0.68f);
}
void click_128(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
    alg_spring_set_target(&c.s2, c.toggled ? 1.0f : 0.0f);
}
void paint_128(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float drop = clampf(c.s1.value, 0.0f, 1.0f);
    const float orb_t = clampf(c.s2.value, 0.0f, 1.0f);

    push_3d(cv, cx, cy, 420.0f, 34.0f, 0.0f);
    const alg_rect deck{cx - 56.0f, cy - 34.0f, 112.0f, 68.0f};
    alg_canvas_fill_round_rect(cv, &deck, 8.0f, rgba(0x33, 0x41, 0x55));
    alg_canvas_stroke_round_rect(cv, &deck, 8.0f, rgba(0xF5, 0x9E, 0x0B, 180), 2.0f);

    // Pit opening
    const alg_rect hole{cx - 32.0f, cy - 20.0f, 64.0f, 40.0f};
    alg_canvas_fill_round_rect(cv, &hole, 4.0f, rgba(0x05, 0x08, 0x11));
    alg_canvas_pop_transform(cv);

    // Hatch leaf hinged at top edge of pit, dropping downward into shaft
    const float hinge_y = cy - 16.0f;
    const alg_rect leaf{cx - 30.0f, hinge_y, 60.0f, 36.0f};
    push_3d(cv, cx, hinge_y, 380.0f, 34.0f - drop * 74.0f, 0.0f);
    alg_canvas_fill_round_rect_gradient(
        cv, &leaf, 4.0f,
        lerp_color(rgba(0x64, 0x74, 0x8B), rgba(0x1E, 0x29, 0x3B), drop * 0.72f),
        lerp_color(rgba(0x33, 0x41, 0x55), rgba(0x0B, 0x11, 0x20), drop * 0.72f), 0);
    alg_canvas_stroke_round_rect(cv, &leaf, 4.0f, rgba(0xFB, 0xBF, 0x24, 185), 1.5f);
    draw_seg(cv, leaf.x + 12.0f, hinge_y + 18.0f, leaf.x + leaf.w - 12.0f, hinge_y + 18.0f,
             rgba(0xFB, 0xBF, 0x24, 160), 2.0f);
    alg_canvas_pop_transform(cv);

    // Glowing orb dropping through the open trapdoor
    const alg_rect pit_clip{cx - 31.0f, cy - 16.0f, 62.0f, 36.0f};
    alg_canvas_push_clip_round_rect(cv, &pit_clip, 4.0f);
    const float oy = cy - 6.0f + orb_t * 28.0f;
    const float orad = lerpf(9.5f, 6.5f, orb_t);
    const alg_rect orb{cx - orad, oy - orad, orad * 2.0f, orad * 2.0f};
    alg_canvas_fill_ellipse_gradient(cv, &orb, rgba(0x67, 0xE8, 0xF9),
                                     with_alpha(rgba(0x0E, 0xA5, 0xE9), 0.25f + 0.55f * (1.0f - orb_t)));
    alg_canvas_pop_clip(cv);
}

// ----------------------------------------------------------------------------
// 129 3D 扇形卡组 Card Deck 3D
// ----------------------------------------------------------------------------
void init_129(Card& c) { alg_spring_init(&c.s1, 0.28f, 0.44f, 0.62f); }
void click_129(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.22f);
}
void hover_129(Card& c, bool enter, float, float) {
    if (!c.toggled) alg_spring_set_target(&c.s1, enter ? 0.68f : 0.25f);
}
void paint_129(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    static constexpr alg_color kCardCols[5] = {
        rgba(0xEC, 0x48, 0x99), rgba(0xF5, 0x9E, 0x0B), rgba(0x63, 0x66, 0xF1),
        rgba(0x10, 0xB9, 0x81), rgba(0x06, 0xB6, 0xD4)
    };
    static constexpr const char* kSuits[5] = {"♠", "♥", "★", "♦", "♣"};
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f + 4.0f;
    const float sp = clampf(c.s1.value, 0.0f, 1.2f);
    const int order[5] = {0, 4, 1, 3, 2};

    for (int k = 0; k < 5; ++k) {
        const int i = order[k];
        const float u = static_cast<float>(i - 2);
        const float rz = u * sp * 16.0f;
        const float ry = -u * sp * 14.0f;
        const float tx = u * (4.0f + sp * 16.0f);
        const float ty = std::fabs(u) * sp * 4.5f - (i == 2 ? sp * 4.0f : 0.0f);
        const float tz = -std::fabs(u) * 8.0f + (i == 2 ? sp * 14.0f : 0.0f);

        push_3d(cv, cx, cy, 460.0f, 18.0f, ry, rz, tx, ty, tz);
        const alg_rect rc{cx - 21.0f, cy - 30.0f, 42.0f, 60.0f};
        alg_canvas_draw_round_rect_shadow(cv, &rc, 7.0f, 0.0f, 4.0f, 7.0f, 0.0f, rgba(0, 0, 0, 85));
        alg_canvas_fill_round_rect(cv, &rc, 7.0f, kCardCols[i]);
        alg_canvas_stroke_round_rect(cv, &rc, 7.0f, rgba(255, 255, 255, 175), 1.4f);
        alg_canvas_draw_text_sized(cv, owner, kSuits[i], &rc, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 18.0f);
        alg_canvas_pop_transform(cv);
    }
}

// ----------------------------------------------------------------------------
// 130 棱柱旋转条 Prism Bar
// ----------------------------------------------------------------------------
void init_130(Card& c) { alg_spring_init(&c.s1, 14.0f, 0.48f, 0.64f); }
void click_130(Card& c, float, float) {
    alg_spring_set_target(&c.s1, c.s1.target + 120.0f);
}
void paint_130(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    static constexpr alg_color kCols[3] = {
        rgba(0x0D, 0x94, 0x88), rgba(0x63, 0x66, 0xF1), rgba(0xE1, 0x1D, 0x48)
    };
    static constexpr const char* kTxt[3] = {"● ONLINE", "↻ SYNCING", "★ SHIELD"};
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float deg = c.s1.value;
    const float apothem = 16.0f;

    struct FaceDraw { int idx; float ang; float cosv; };
    FaceDraw faces[3]{};
    int nf = 0;
    for (int f = 0; f < 3; ++f) {
        float a = std::fmod(deg + static_cast<float>(f) * 120.0f + 36000.0f, 360.0f);
        if (a > 180.0f) a -= 360.0f;
        if (std::fabs(a) < 88.0f) {
            faces[nf++] = FaceDraw{f, a, std::cos(a * kPi / 180.0f)};
        }
    }
    // Sort back-to-front by cosv
    for (int i = 0; i < nf; ++i) {
        for (int j = i + 1; j < nf; ++j) {
            if (faces[j].cosv < faces[i].cosv) {
                const FaceDraw tmp = faces[i];
                faces[i] = faces[j];
                faces[j] = tmp;
            }
        }
    }
    const alg_rect bar{cx - 60.0f, cy - 17.0f, 120.0f, 34.0f};
    for (int k = 0; k < nf; ++k) {
        const float rad = faces[k].ang * kPi / 180.0f;
        const float ty = std::sin(rad) * apothem;
        const float tz = (faces[k].cosv - 1.0f) * apothem;
        const alg_color lit = lerp_color(rgba(0x0F, 0x17, 0x2A), kCols[faces[k].idx], 0.45f + 0.55f * faces[k].cosv);
        push_3d(cv, cx, cy, 420.0f, -faces[k].ang, 0.0f, 0.0f, 0.0f, ty, tz);
        alg_canvas_fill_round_rect(cv, &bar, 6.0f, lit);
        alg_canvas_stroke_round_rect(cv, &bar, 6.0f, rgba(255, 255, 255, 95), 1.0f);
        alg_canvas_draw_text_sized(cv, owner, kTxt[faces[k].idx], &bar, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
        alg_canvas_pop_transform(cv);
    }
}

// ----------------------------------------------------------------------------
// 131 立体价格卡 Pricing 3D
// ----------------------------------------------------------------------------
void init_131(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.36f, 0.58f);
    alg_spring_init(&c.s2, 10.0f, 0.28f, 0.72f);
    alg_spring_init(&c.s3, 8.0f, 0.28f, 0.72f);
}
void click_131(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void hover_131(Card& c, bool enter, float nx, float ny) {
    if (enter) {
        alg_spring_set_target(&c.s2, (nx - 0.5f) * 32.0f);
        alg_spring_set_target(&c.s3, (0.5f - ny) * 24.0f);
    } else {
        alg_spring_set_target(&c.s2, 10.0f);
        alg_spring_set_target(&c.s3, 8.0f);
    }
}
void paint_131(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float ry = c.s2.value + (c.hovered ? 0.0f : std::sin(time_s * 1.5f) * 5.0f);
    const float rx = c.s3.value;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect card{cx - 56.0f, cy - 35.0f, 112.0f, 70.0f};

    // Layer 1: Base card
    push_3d(cv, cx, cy, 460.0f, rx, ry, 0.0f, 0.0f, 0.0f, 0.0f);
    alg_canvas_draw_round_rect_shadow(cv, &card, 11.0f, -ry * 0.35f, 8.0f, 12.0f, 0.0f, rgba(0, 0, 0, 95));
    alg_canvas_fill_round_rect_gradient(
        cv, &card, 11.0f,
        lerp_color(rgba(0x1E, 0x1B, 0x4B), rgba(0x06, 0x4E, 0x3B), t),
        lerp_color(rgba(0x31, 0x2E, 0x81), rgba(0x0F, 0x76, 0x6E), t), 0);
    alg_canvas_stroke_round_rect(cv, &card, 11.0f, rgba(255, 255, 255, 85), 1.0f);
    const alg_rect price_r{card.x + 8.0f, card.y + 12.0f, 76.0f, 26.0f};
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "$79/mo" : "$29/mo", &price_r,
                               rgba(255, 255, 255), ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 16.0f);
    alg_canvas_pop_transform(cv);

    // Layer 2: Elevated parallax badge & CTA button (translate_z = +26)
    push_3d(cv, cx, cy, 460.0f, rx, ry, 0.0f, 0.0f, 0.0f, 24.0f + t * 6.0f);
    const alg_rect tag{card.x + card.w - 38.0f, card.y - 5.0f, 38.0f, 16.0f};
    alg_canvas_draw_round_rect_shadow(cv, &tag, 8.0f, 0.0f, 4.0f, 6.0f, 0.0f, rgba(0, 0, 0, 80));
    alg_canvas_fill_round_rect(cv, &tag, 8.0f, c.toggled ? rgba(0x10, 0xB9, 0x81) : rgba(0xF5, 0x9E, 0x0B));
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "TEAM" : "PRO", &tag, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 8.5f);

    const alg_rect cta{card.x + 12.0f, card.y + 44.0f, card.w - 24.0f, 19.0f};
    alg_canvas_draw_round_rect_shadow(cv, &cta, 6.0f, 0.0f, 4.0f, 6.0f, 0.0f, rgba(0, 0, 0, 80));
    alg_canvas_fill_round_rect(cv, &cta, 6.0f, c.toggled ? rgba(0x14, 0xB8, 0xA6) : rgba(0x63, 0x66, 0xF1));
    alg_canvas_draw_text_sized(cv, owner, c.toggled ? "升级团队版" : "立即订阅", &cta,
                               rgba(255, 255, 255), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 132 等距图层堆 Isometric Stack
// ----------------------------------------------------------------------------
void init_132(Card& c) { alg_spring_init(&c.s1, 0.36f, 0.46f, 0.62f); }
void click_132(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.25f);
}
void paint_132(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    static constexpr alg_color kLayerCols[4] = {
        rgba(0x33, 0x41, 0x55, 235), rgba(0x4F, 0x46, 0xE5, 230),
        rgba(0x06, 0xB6, 0xD4, 220), rgba(0xF5, 0x9E, 0x0B, 240)
    };
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f + 4.0f;
    const float exp_t = clampf(c.s1.value, 0.0f, 1.2f);
    const float gap = 6.5f + exp_t * 10.5f;
    const float sway = std::sin(time_s * 1.8f) * 3.0f;

    for (int i = 0; i < 4; ++i) {
        const float ly = cy + (1.5f - static_cast<float>(i)) * gap;
        push_3d(cv, cx, ly, 520.0f, 56.0f, 0.0f, -45.0f + sway);
        const alg_rect sq{cx - 26.0f, ly - 26.0f, 52.0f, 52.0f};
        alg_canvas_draw_round_rect_shadow(cv, &sq, 8.0f, 0.0f, 5.0f, 7.0f, 0.0f, rgba(0, 0, 0, 70));
        alg_canvas_fill_round_rect(cv, &sq, 8.0f, kLayerCols[i]);
        alg_canvas_stroke_round_rect(cv, &sq, 8.0f, rgba(255, 255, 255, 130), 1.2f);
        if (i == 3) {
            alg_canvas_draw_text_sized(cv, owner, "★", &sq, rgba(255, 255, 255),
                                       ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 18.0f);
        }
        alg_canvas_pop_transform(cv);
    }
}

// ----------------------------------------------------------------------------
// 133 日历撕页 Calendar Tear
// ----------------------------------------------------------------------------
void init_133(Card& c) {
    c.counter = 12;
    alg_spring_init(&c.s1, 0.0f, 0.55f, 0.85f);
}
void click_133(Card& c, float, float) {
    if (c.s1.target > 0.5f) {
        c.counter = (c.counter % 31) + 1;
    }
    alg_spring_snap(&c.s1, 0.0f);
    alg_spring_set_target(&c.s1, 1.0f);
}
void tick_133(Card& c, float, float) {
    if (c.s1.target > 0.5f && c.s1.value >= 0.985f) {
        c.counter = (c.counter % 31) + 1;
        alg_spring_snap(&c.s1, 0.0f);
    }
}
void draw_cal_sheet(alg_canvas* cv, alg_widget owner, const alg_rect& r, int day) {
    alg_canvas_fill_round_rect(cv, &r, 8.0f, rgba(0xF8, 0xFA, 0xFC));
    const alg_rect hdr{r.x, r.y, r.w, 18.0f};
    alg_canvas_fill_round_rect(cv, &hdr, 7.0f, rgba(0xE1, 0x1D, 0x48));
    const alg_rect fix{r.x, r.y + 11.0f, r.w, 7.0f};
    alg_canvas_fill_rect(cv, &fix, rgba(0xE1, 0x1D, 0x48));
    alg_canvas_draw_text_sized(cv, owner, "DEC", &hdr, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%02d", day);
    const alg_rect body{r.x, r.y + 18.0f, r.w, r.h - 18.0f};
    alg_canvas_draw_text_sized(cv, owner, buf, &body, rgba(0x0F, 0x17, 0x2A),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 24.0f);
    alg_canvas_stroke_round_rect(cv, &r, 8.0f, rgba(0xCB, 0xD5, 0xE1), 1.0f);
}
void paint_133(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float tear = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect pad{cx - 32.0f, cy - 35.0f, 64.0f, 70.0f};

    alg_canvas_draw_round_rect_shadow(cv, &pad, 8.0f, 0.0f, 5.0f, 9.0f, 0.0f, rgba(0, 0, 0, 95));
    draw_cal_sheet(cv, owner, pad, (c.counter % 31) + 1);

    if (tear < 0.99f) {
        push_3d(cv, cx, pad.y + 18.0f, 380.0f, -tear * 52.0f, tear * 18.0f, tear * 24.0f,
                tear * 18.0f, tear * 38.0f, tear * 26.0f);
        alg_canvas_push_opacity(cv, clampf(1.0f - tear * tear, 0.0f, 1.0f), nullptr);
        draw_cal_sheet(cv, owner, pad, c.counter);
        alg_canvas_pop_layer(cv);
        alg_canvas_pop_transform(cv);
    }
    // Top binding rings
    for (int i = 0; i < 2; ++i) {
        const alg_rect ring{pad.x + 14.0f + static_cast<float>(i) * 32.0f, pad.y - 4.0f, 5.0f, 10.0f};
        alg_canvas_fill_round_rect(cv, &ring, 2.5f, rgba(0x94, 0xA3, 0xB8));
    }
}

// ----------------------------------------------------------------------------
// 134 黑胶倾转 Vinyl Tilt
// ----------------------------------------------------------------------------
void init_134(Card& c) {
    c.toggled = true;
    alg_spring_init(&c.s1, 1.0f, 0.42f, 0.72f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.75f);
    alg_spring_init(&c.s3, 0.0f, 0.30f, 0.75f);
}
void click_134(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void tick_134(Card& c, float dt_ms, float) {
    c.f1 = std::fmod(c.f1 + (dt_ms * 0.001f) * (25.0f + 130.0f * clampf(c.s1.value, 0.0f, 1.0f)), 360.0f);
}
void paint_134(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float play = clampf(c.s1.value, 0.0f, 1.0f);
    const float rx = 38.0f + c.s3.value * 0.35f;
    const float ry = -8.0f + c.s2.value * 0.45f;

    push_3d(cv, cx, cy, 420.0f, rx, ry, 0.0f);
    const alg_rect deck{cx - 56.0f, cy - 38.0f, 112.0f, 76.0f};
    alg_canvas_draw_round_rect_shadow(cv, &deck, 10.0f, 0.0f, 8.0f, 12.0f, 0.0f, rgba(0, 0, 0, 100));
    alg_canvas_fill_round_rect_gradient(cv, &deck, 10.0f, rgba(0x27, 0x2C, 0x3C), rgba(0x14, 0x18, 0x24), 0);
    alg_canvas_stroke_round_rect(cv, &deck, 10.0f, rgba(255, 255, 255, 45), 1.0f);

    const float vx = cx - 10.0f;
    const alg_rect disc{vx - 32.0f, cy - 32.0f, 64.0f, 64.0f};
    alg_canvas_fill_ellipse(cv, &disc, rgba(0x0B, 0x0D, 0x13));
    for (int i = 0; i < 3; ++i) {
        const float r = 28.0f - static_cast<float>(i) * 6.0f;
        const alg_rect gr{vx - r, cy - r, r * 2.0f, r * 2.0f};
        alg_canvas_stroke_round_rect(cv, &gr, r, rgba(255, 255, 255, 24), 1.0f);
    }
    // Spinning specular sheen wedges
    alg_canvas_fill_ring_sector(cv, &disc, 12.0f, c.f1, 42.0f, rgba(255, 255, 255, 34));
    alg_canvas_fill_ring_sector(cv, &disc, 12.0f, c.f1 + 180.0f, 42.0f, rgba(255, 255, 255, 34));
    // Center label
    const alg_rect lbl{vx - 11.0f, cy - 11.0f, 22.0f, 22.0f};
    alg_canvas_fill_ellipse_gradient(cv, &lbl, rgba(0xF4, 0x3F, 0x5E), rgba(0xF5, 0x9E, 0x0B));
    const alg_rect hole{vx - 2.5f, cy - 2.5f, 5.0f, 5.0f};
    alg_canvas_fill_ellipse(cv, &hole, rgba(0x0B, 0x0D, 0x13));

    // Pivoting tonearm
    const float ax = cx + 38.0f, ay = cy - 22.0f;
    const alg_rect base{ax - 5.0f, ay - 5.0f, 10.0f, 10.0f};
    alg_canvas_fill_ellipse(cv, &base, rgba(0x94, 0xA3, 0xB8));
    alg_canvas_push_rotation(cv, lerpf(-6.0f, 22.0f, play), ax, ay);
    draw_seg(cv, ax, ay, ax - 4.0f, ay + 40.0f, rgba(0xE2, 0xE8, 0xF0), 2.5f);
    const alg_rect head{ax - 8.0f, ay + 36.0f, 8.0f, 10.0f};
    alg_canvas_fill_round_rect(cv, &head, 2.0f, play > 0.5f ? rgba(0x10, 0xB9, 0x81) : rgba(0x94, 0xA3, 0xB8));
    alg_canvas_pop_rotation(cv);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 135 3D 轮播三卡 Carousel 3D
// ----------------------------------------------------------------------------
void init_135(Card& c) {
    c.input_width = [](float) { return 64.f; };
    alg_spring_init(&c.s1, 0.0f, 0.46f, 0.72f);
}
void click_135(Card& c, float nx, float) {
    // 左侧露出的卡片向前翻，封面和右侧卡片向后翻。
    c.counter += nx <= 0.0f ? -1 : 1;
    alg_spring_set_target(&c.s1, static_cast<float>(c.counter));
}
void paint_135(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    static constexpr alg_color kC0[3] = {rgba(0x4F, 0x46, 0xE5), rgba(0x0E, 0xA5, 0xE9), rgba(0xF5, 0x9E, 0x0B)};
    static constexpr alg_color kC1[3] = {rgba(0xEC, 0x48, 0x99), rgba(0x10, 0xB9, 0x81), rgba(0xE1, 0x1D, 0x48)};
    static constexpr const char* kNames[3] = {"AURORA", "NEBULA", "SOLAR"};
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;

    struct Slot { int idx; float d; float ad; };
    Slot slots[3]{};
    for (int i = 0; i < 3; ++i) {
        float d = std::fmod(static_cast<float>(i) - c.s1.value + 3000.0f, 3.0f);
        if (d > 1.5f) d -= 3.0f;
        slots[i] = Slot{i, d, std::fabs(d)};
    }
    for (int i = 0; i < 3; ++i) {
        for (int j = i + 1; j < 3; ++j) {
            if (slots[j].ad > slots[i].ad) {
                const Slot tmp = slots[i];
                slots[i] = slots[j];
                slots[j] = tmp;
            }
        }
    }
    const float width = c.input_width(st.w);
    const alg_rect card{cx - width * 0.5f, cy - 30.0f, width, 60.0f};
    for (int k = 0; k < 3; ++k) {
        const int idx = slots[k].idx;
        const float d = slots[k].d;
        const float focus = clampf(1.0f - slots[k].ad, 0.0f, 1.0f);
        push_3d(cv, cx, cy, 380.0f, 0.0f, clampf(-d * 46.0f, -58.0f, 58.0f), 0.0f,
                d * 44.0f, 0.0f, focus * 26.0f - 16.0f);
        alg_canvas_draw_round_rect_shadow(cv, &card, 9.0f, 0.0f, 5.0f, 9.0f, 0.0f, rgba(0, 0, 0, 95));
        alg_canvas_fill_round_rect_gradient(cv, &card, 9.0f, kC0[idx], kC1[idx], 1);
        if (focus < 0.95f) {
            alg_canvas_fill_round_rect(cv, &card, 9.0f, rgba(0, 0, 0, static_cast<uint8_t>((1.0f - focus) * 90.0f)));
        }
        alg_canvas_stroke_round_rect(cv, &card, 9.0f, rgba(255, 255, 255, static_cast<uint8_t>(60.0f + focus * 110.0f)), 1.2f);
        alg_canvas_draw_text_sized(cv, owner, kNames[idx], &card, rgba(255, 255, 255),
                                   ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.5f);
        alg_canvas_pop_transform(cv);
    }
}

// ----------------------------------------------------------------------------
// 136 信封开盖 Envelope Flap
// ----------------------------------------------------------------------------
void init_136(Card& c) { alg_spring_init(&c.s1, 0.16f, 0.48f, 0.68f); }
void click_136(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void paint_136(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f + 8.0f;
    const float open = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect env{cx - 50.0f, cy - 28.0f, 100.0f, 56.0f};

    auto draw_flap = [&]() {
        push_3d(cv, cx, env.y, 380.0f, open * 168.0f, 0.0f);
        const alg_point fl[3] = {{env.x, env.y}, {env.x + env.w, env.y}, {cx, env.y + 32.0f}};
        alg_canvas_fill_polygon(cv, fl, 3, open > 0.5f ? rgba(0xC7, 0xD2, 0xFE) : rgba(0x63, 0x66, 0xF1));
        alg_canvas_pop_transform(cv);
    };

    alg_canvas_draw_round_rect_shadow(cv, &env, 6.0f, 0.0f, 5.0f, 9.0f, 0.0f, rgba(0, 0, 0, 85));
    alg_canvas_fill_round_rect(cv, &env, 6.0f, rgba(0x31, 0x2E, 0x81));
    if (open >= 0.5f) draw_flap();

    // Rising letter inside
    const alg_rect letter{cx - 40.0f, env.y + 6.0f - open * 26.0f, 80.0f, 44.0f};
    alg_canvas_fill_round_rect(cv, &letter, 5.0f, rgba(0xFF, 0xFF, 0xFF));
    alg_canvas_stroke_round_rect(cv, &letter, 5.0f, rgba(0xCB, 0xD5, 0xE1), 1.0f);
    const alg_rect lhdr{letter.x, letter.y + 4.0f, letter.w, 18.0f};
    alg_canvas_draw_text_sized(cv, owner, "★ NEW MAIL", &lhdr, rgba(0x4F, 0x46, 0xE5),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);

    // Front pocket folds
    const alg_point side_l[3] = {{env.x, env.y}, {env.x, env.y + env.h}, {cx, cy + 2.0f}};
    const alg_point side_r[3] = {{env.x + env.w, env.y}, {env.x + env.w, env.y + env.h}, {cx, cy + 2.0f}};
    const alg_point bot[3] = {{env.x, env.y + env.h}, {env.x + env.w, env.y + env.h}, {cx, cy - 3.0f}};
    alg_canvas_fill_polygon(cv, side_l, 3, rgba(0x4F, 0x46, 0xE5));
    alg_canvas_fill_polygon(cv, side_r, 3, rgba(0x43, 0x38, 0xCA));
    alg_canvas_fill_polygon(cv, bot, 3, rgba(0x81, 0x8C, 0xF8));
    if (open < 0.5f) draw_flap();
}

// ----------------------------------------------------------------------------
// 137 票根折弯 Ticket Bend
// ----------------------------------------------------------------------------
void init_137(Card& c) { alg_spring_init(&c.s1, 0.20f, 0.44f, 0.62f); }
void click_137(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.12f);
}
void paint_137(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float bend = clampf(c.s1.value, 0.0f, 1.0f);
    const float seam_x = cx + 18.0f;
    const alg_rect main_r{cx - 62.0f, cy - 26.0f, 80.0f, 52.0f};
    const alg_rect stub_r{seam_x, cy - 26.0f, 42.0f, 52.0f};

    alg_canvas_draw_round_rect_shadow(cv, &main_r, 7.0f, 0.0f, 5.0f, 8.0f, 0.0f, rgba(0, 0, 0, 85));
    alg_canvas_fill_round_rect_gradient(cv, &main_r, 7.0f, rgba(0xF5, 0x9E, 0x0B), rgba(0xEA, 0x58, 0x0C), 1);
    alg_canvas_draw_text_sized(cv, owner, "VIP PASS", &main_r, rgba(255, 255, 255),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.5f);

    // Bending right stub pivoted at perforation line
    push_3d(cv, seam_x, cy, 380.0f, 0.0f, -bend * 58.0f, bend * 6.0f, bend * 3.0f, 0.0f, 0.0f);
    alg_canvas_fill_round_rect(cv, &stub_r, 7.0f, lerp_color(rgba(0xFB, 0xBF, 0x24), rgba(0xB4, 0x53, 0x09), bend * 0.45f));
    alg_canvas_draw_text_sized(cv, owner, "#42", &stub_r, rgba(0x45, 0x1A, 0x03),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
    alg_canvas_pop_transform(cv);

    // Perforation notches & dashed tear line
    const alg_rect n1{seam_x - 5.0f, cy - 31.0f, 10.0f, 10.0f};
    const alg_rect n2{seam_x - 5.0f, cy + 21.0f, 10.0f, 10.0f};
    alg_canvas_fill_ellipse(cv, &n1, th.card_bg);
    alg_canvas_fill_ellipse(cv, &n2, th.card_bg);
    static constexpr float kDash[2] = {3.5f, 3.5f};
    algui::PathBuilder p;
    p.move_to(seam_x, cy - 20.0f).line_to(seam_x, cy + 20.0f);
    stroke_path_ex(cv, p, rgba(255, 255, 255, 190), 1.4f, -1.0f, 1.0f, 0.0f, kDash, 2, 0.0f);
}

// ----------------------------------------------------------------------------
// 138 Z 字手风琴 Z-Fold 3D
// ----------------------------------------------------------------------------
void init_138(Card& c) { alg_spring_init(&c.s1, 0.26f, 0.48f, 0.66f); }
void click_138(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 0.96f : 0.16f);
}
void paint_138(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float open = clampf(c.s1.value, 0.0f, 1.0f);
    const float ang = (1.0f - open) * 54.0f;
    const float w = 40.0f, h = 64.0f;
    const float pw = w * std::cos(ang * kPi / 180.0f);

    // Mid panel (valley shaded)
    push_3d(cv, cx, cy, 460.0f, 0.0f, -ang);
    const alg_rect p1{cx - w * 0.5f, cy - h * 0.5f, w, h};
    alg_canvas_fill_round_rect(cv, &p1, 4.0f, lerp_color(rgba(0x43, 0x38, 0xCA), rgba(0x7C, 0x3A, 0xED), open));
    alg_canvas_draw_text_sized(cv, owner, "02", &p1, rgba(255, 255, 255), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 14.0f);
    alg_canvas_pop_transform(cv);

    // Left panel hinged at left seam
    const float seam_l = cx - pw * 0.5f;
    push_3d(cv, seam_l, cy, 460.0f, 0.0f, ang);
    const alg_rect p0{seam_l - w, cy - h * 0.5f, w, h};
    alg_canvas_fill_round_rect(cv, &p0, 4.0f, rgba(0x63, 0x66, 0xF1));
    alg_canvas_draw_text_sized(cv, owner, "01", &p0, rgba(255, 255, 255), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 14.0f);
    alg_canvas_pop_transform(cv);

    // Right panel hinged at right seam
    const float seam_r = cx + pw * 0.5f;
    push_3d(cv, seam_r, cy, 460.0f, 0.0f, ang);
    const alg_rect p2{seam_r, cy - h * 0.5f, w, h};
    alg_canvas_fill_round_rect(cv, &p2, 4.0f, rgba(0x06, 0xB6, 0xD4));
    alg_canvas_draw_text_sized(cv, owner, "03", &p2, rgba(255, 255, 255), ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 14.0f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 139 透视网格地 Perspective Grid
// ----------------------------------------------------------------------------
void init_139(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.40f, 0.72f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.75f);
    alg_spring_init(&c.s3, 0.0f, 0.30f, 0.75f);
}
void click_139(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void tick_139(Card& c, float dt_ms, float) {
    c.f1 = std::fmod(c.f1 + (dt_ms * 0.001f) * (0.9f + 2.2f * clampf(c.s1.value, 0.0f, 1.0f)), 1.0f);
}
void paint_139(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float warp = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect vp{cx - 72.0f, cy - 40.0f, 144.0f, 80.0f};
    const float hor_y = vp.y + 34.0f;

    alg_canvas_fill_round_rect_gradient(cv, &vp, 9.0f,
                                        lerp_color(rgba(0x0F, 0x0A, 0x2A), rgba(0x2E, 0x10, 0x65), warp),
                                        rgba(0x09, 0x0C, 0x18), 0);
    alg_canvas_push_clip_round_rect(cv, &vp, 9.0f);
    // Synthwave sun
    const alg_rect sun{cx - 18.0f, hor_y - 20.0f, 36.0f, 36.0f};
    alg_canvas_fill_ellipse_gradient(cv, &sun,
                                     lerp_color(rgba(0xFD, 0xE0, 0x47), rgba(0x38, 0xBD, 0xF8), warp),
                                     lerp_color(rgba(0xEC, 0x48, 0x99), rgba(0xA8, 0x55, 0xF7), warp));
    // Floor fill
    const alg_rect flr{vp.x, hor_y, vp.w, vp.h - (hor_y - vp.y)};
    alg_canvas_fill_rect(cv, &flr, rgba(0x0B, 0x0F, 0x22));

    // 3D perspective scrolling grid
    const alg_color grid_col = lerp_color(rgba(0x22, 0xD3, 0xEE, 210), rgba(0xF4, 0x3F, 0x5E, 220), warp);
    push_3d(cv, cx, hor_y, 190.0f, 68.0f, c.s2.value * 0.35f);
    for (int i = -5; i <= 5; ++i) {
        const float gx = cx + static_cast<float>(i) * 20.0f;
        draw_seg(cv, gx, hor_y, gx, hor_y + 130.0f, with_alpha(grid_col, 0.72f), 1.3f);
    }
    for (int j = 0; j < 7; ++j) {
        const float gy = hor_y + (static_cast<float>(j) + c.f1) * 18.0f;
        draw_seg(cv, cx - 120.0f, gy, cx + 120.0f, gy, grid_col, 1.3f);
    }
    alg_canvas_pop_transform(cv);

    draw_seg(cv, vp.x, hor_y, vp.x + vp.w, hor_y, rgba(255, 255, 255, 180), 1.5f, 2.5f);
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &vp, 9.0f, rgba(255, 255, 255, 45), 1.0f);
}

// ----------------------------------------------------------------------------
// 140 悬浮 3D 徽章 Floating Badge
// ----------------------------------------------------------------------------
void init_140(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.66f, 0.62f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.70f);
    alg_spring_init(&c.s3, 0.0f, 0.30f, 0.70f);
    alg_spring_init(&c.s4, 0.0f, 0.36f, 0.55f);
}
void click_140(Card& c, float, float) {
    alg_spring_set_target(&c.s1, c.s1.target + 360.0f);
    alg_spring_impulse(&c.s4, 110.0f);
}
void paint_140(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float bob = std::sin(time_s * 2.5f) * 4.0f + maxf(0.0f, c.s4.value * 0.14f);
    const float ry = c.s1.value + std::sin(time_s * 1.4f) * 18.0f + c.s2.value * 0.5f;
    const float rx = 8.0f + std::cos(time_s * 1.2f) * 6.0f + c.s3.value * 0.4f;

    const float ss = clampf(1.0f - bob * 0.025f, 0.62f, 1.05f);
    const alg_rect sh{cx - 24.0f * ss, cy + 29.0f, 48.0f * ss, 10.0f * ss};
    alg_canvas_fill_ellipse_gradient(cv, &sh, with_alpha(rgba(0, 0, 0, 105), ss), rgba(0, 0, 0, 0));

    const float by = cy - 4.0f - bob;
    push_3d(cv, cx, by, 420.0f, rx, ry, 0.0f, 0.0f, 0.0f, bob * 0.6f);
    // Shield hexagon polygon
    const alg_point hex[6] = {
        {cx, by - 30.0f}, {cx + 26.0f, by - 14.0f}, {cx + 22.0f, by + 16.0f},
        {cx, by + 30.0f}, {cx - 22.0f, by + 16.0f}, {cx - 26.0f, by - 14.0f}
    };
    alg_canvas_fill_polygon(cv, hex, 6, rgba(0xF5, 0x9E, 0x0B));
    const alg_point inner[6] = {
        {cx, by - 24.0f}, {cx + 20.0f, by - 11.0f}, {cx + 17.0f, by + 12.0f},
        {cx, by + 23.0f}, {cx - 17.0f, by + 12.0f}, {cx - 20.0f, by - 11.0f}
    };
    alg_canvas_fill_polygon(cv, inner, 6, rgba(0x4F, 0x46, 0xE5));
    const alg_rect star_r{cx - 20.0f, by - 20.0f, 40.0f, 40.0f};
    alg_canvas_draw_text_sized(cv, owner, "★", &star_r, rgba(0xFE, 0xF0, 0x8A),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 21.0f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 141 全息贴纸 Holo Sticker
// ----------------------------------------------------------------------------
void init_141(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.42f, 0.55f);
    alg_spring_init(&c.s2, 0.0f, 0.28f, 0.68f);
    alg_spring_init(&c.s3, 0.0f, 0.28f, 0.68f);
}
void click_141(Card& c, float, float) {
    alg_spring_set_target(&c.s1, c.s1.target + 1.0f);
    alg_spring_impulse(&c.s2, 160.0f);
}
void paint_141(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float ry = c.s2.value + std::sin(time_s * 1.9f) * 14.0f;
    const float rx = c.s3.value + std::cos(time_s * 1.5f) * 10.0f;

    push_3d(cv, cx, cy, 420.0f, rx, ry, -4.0f);
    const alg_rect outer{cx - 52.0f, cy - 28.0f, 104.0f, 56.0f};
    const alg_rect inner{outer.x + 4.0f, outer.y + 4.0f, outer.w - 8.0f, outer.h - 8.0f};
    alg_canvas_draw_round_rect_shadow(cv, &outer, 28.0f, -ry * 0.3f, 6.0f, 10.0f, 0.0f, rgba(0, 0, 0, 85));
    alg_canvas_fill_round_rect(cv, &outer, 28.0f, rgba(255, 255, 255, 245));

    static constexpr float kPos[5] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    static constexpr alg_color kHolo[5] = {
        rgba(0x38, 0xBD, 0xF8), rgba(0xA8, 0x55, 0xF7), rgba(0xFB, 0x71, 0x85),
        rgba(0xFD, 0xE0, 0x47), rgba(0x34, 0xD3, 0x99)
    };
    const float shift = std::sin(time_s * 2.2f + c.s1.value * 1.5f) * 38.0f + ry * 1.8f;
    alg_canvas_fill_round_rect_gradient_stops(
        cv, &inner, 24.0f, kPos, kHolo, 5,
        inner.x - 20.0f + shift, inner.y, inner.x + inner.w + 20.0f + shift, inner.y + inner.h, 1);

    alg_canvas_push_clip_round_rect(cv, &inner, 24.0f);
    const alg_point sheen[4] = {
        {cx - 18.0f + shift * 0.7f, inner.y - 4.0f},
        {cx + 2.0f + shift * 0.7f, inner.y - 4.0f},
        {cx - 14.0f + shift * 0.7f, inner.y + inner.h + 4.0f},
        {cx - 34.0f + shift * 0.7f, inner.y + inner.h + 4.0f}
    };
    alg_canvas_fill_polygon(cv, sheen, 4, rgba(255, 255, 255, 110));
    alg_canvas_pop_clip(cv);

    alg_canvas_draw_text_sized(cv, owner, "✦ HOLO", &inner, rgba(0x0F, 0x17, 0x2A),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 14.0f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 142 机械拨片开关 Flipper Switch
// ----------------------------------------------------------------------------
void init_142(Card& c) {
    c.toggled = true;
    alg_spring_init(&c.s1, 1.0f, 0.28f, 0.56f);
}
void click_142(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void paint_142(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float t = clampf(c.s1.value, 0.0f, 1.0f);
    const alg_rect bezel{cx - 30.0f, cy - 37.0f, 60.0f, 74.0f};
    const alg_rect well{bezel.x + 5.0f, bezel.y + 5.0f, bezel.w - 10.0f, bezel.h - 10.0f};

    alg_canvas_fill_round_rect(cv, &bezel, 10.0f, rgba(0x33, 0x41, 0x55));
    alg_canvas_stroke_round_rect(cv, &bezel, 10.0f, rgba(255, 255, 255, 55), 1.2f);
    alg_canvas_fill_round_rect(cv, &well, 7.0f, rgba(0x0B, 0x0E, 0x17));

    // Tilting rocker paddle
    const float rx = lerpf(24.0f, -24.0f, t);
    push_3d(cv, cx, cy, 340.0f, rx, 0.0f);
    const alg_rect pad{well.x + 2.0f, well.y + 3.0f, well.w - 4.0f, well.h - 6.0f};
    alg_canvas_fill_round_rect_gradient(
        cv, &pad, 6.0f,
        lerp_color(rgba(0x47, 0x55, 0x69), rgba(0x1E, 0x29, 0x3B), t),
        lerp_color(rgba(0x1E, 0x29, 0x3B), rgba(0x47, 0x55, 0x69), t), 0);
    alg_canvas_stroke_round_rect(cv, &pad, 6.0f, rgba(255, 255, 255, 70), 1.0f);

    // Embedded status LED bar
    const alg_rect led{cx - 12.0f, pad.y + 8.0f, 24.0f, 4.5f};
    const alg_color led_c = lerp_color(rgba(0xF4, 0x3F, 0x5E, 110), rgba(0x34, 0xD3, 0x99, 255), t);
    alg_canvas_draw_round_rect_shadow(cv, &led, 2.0f, 0.0f, 0.0f, 6.0f * t, 1.0f, led_c);
    alg_canvas_fill_round_rect(cv, &led, 2.0f, led_c);

    const alg_rect t_on{pad.x, pad.y + 13.0f, pad.w, 16.0f};
    const alg_rect t_off{pad.x, pad.y + pad.h - 20.0f, pad.w, 16.0f};
    alg_canvas_draw_text_sized(cv, owner, "ON", &t_on, with_alpha(rgba(255, 255, 255), 0.45f + 0.55f * t),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    alg_canvas_draw_text_sized(cv, owner, "OFF", &t_off, with_alpha(rgba(255, 255, 255), 1.0f - 0.55f * t),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 143 3D 转盘轮盘 Roulette 3D
// ----------------------------------------------------------------------------
void init_143(Card& c) { alg_spring_init(&c.s1, 22.0f, 1.15f, 0.88f); }
void click_143(Card& c, float, float) {
    ++c.counter;
    alg_spring_set_target(&c.s1, c.s1.target + 405.0f + static_cast<float>((c.counter * 45) % 180));
}
void paint_143(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    static constexpr alg_color kWedges[8] = {
        rgba(0xEF, 0x44, 0x44), rgba(0xF5, 0x9E, 0x0B), rgba(0x10, 0xB9, 0x81), rgba(0x06, 0xB6, 0xD4),
        rgba(0x3B, 0x82, 0xF6), rgba(0x63, 0x66, 0xF1), rgba(0xA8, 0x55, 0xF7), rgba(0xEC, 0x48, 0x99)
    };
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f + 4.0f;
    const float ang = c.s1.value + time_s * 12.0f;

    push_3d(cv, cx, cy, 380.0f, 48.0f, 0.0f);
    // Cylinder base depth
    const alg_rect base{cx - 42.0f, cy - 36.0f, 84.0f, 84.0f};
    alg_canvas_fill_ellipse(cv, &base, rgba(0x1E, 0x29, 0x3B));
    const alg_rect wheel{cx - 42.0f, cy - 42.0f, 84.0f, 84.0f};
    alg_canvas_fill_ellipse(cv, &wheel, rgba(0xF8, 0xFA, 0xFC));
    const alg_rect inner{cx - 38.0f, cy - 38.0f, 76.0f, 76.0f};
    for (int i = 0; i < 8; ++i) {
        alg_canvas_fill_ring_sector(cv, &inner, 10.0f, ang + static_cast<float>(i) * 45.0f, 45.0f, kWedges[i]);
    }
    const alg_rect hub{cx - 11.0f, cy - 11.0f, 22.0f, 22.0f};
    alg_canvas_fill_ellipse_gradient(cv, &hub, rgba(0xFE, 0xF0, 0x8A), rgba(0xD9, 0x77, 0x06));
    alg_canvas_pop_transform(cv);

    // Top pointer triangle
    const alg_point ptr[3] = {{cx - 6.0f, cy - 36.0f}, {cx + 6.0f, cy - 36.0f}, {cx, cy - 24.0f}};
    alg_canvas_fill_polygon(cv, ptr, 3, rgba(0xFD, 0xE0, 0x47));
}

// ----------------------------------------------------------------------------
// 144 3D 骰子翻滚 Dice Roll (True 3D projected cube + pips)
// ----------------------------------------------------------------------------
void init_144(Card& c) {
    alg_spring_init(&c.s1, 24.0f, 0.62f, 0.62f);
    alg_spring_init(&c.s2, -32.0f, 0.62f, 0.62f);
    alg_spring_init(&c.s3, 0.0f, 0.62f, 0.62f);
    alg_spring_init(&c.s4, 0.0f, 0.36f, 0.52f);
}
void click_144(Card& c, float, float) {
    static constexpr float kFaceRot[6][2] = {
        {18.0f, -24.0f}, {108.0f, -20.0f}, {20.0f, 68.0f},
        {20.0f, -112.0f}, {-72.0f, -24.0f}, {198.0f, -24.0f}
    };
    c.counter = (c.counter + 1) % 6;
    const float k = static_cast<float>((c.counter + 1)) * 360.0f;
    alg_spring_set_target(&c.s1, k + kFaceRot[c.counter][0]);
    alg_spring_set_target(&c.s2, k * 0.5f + kFaceRot[c.counter][1]);
    alg_spring_impulse(&c.s4, 150.0f);
}
void paint_144(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float hop = maxf(0.0f, c.s4.value * 0.16f);
    const float rx = c.s1.value + std::sin(time_s * 1.4f) * 8.0f;
    const float ry = c.s2.value + std::cos(time_s * 1.1f) * 10.0f;
    const float rz = c.s3.value;

    const float ss = clampf(1.0f - hop * 0.02f, 0.5f, 1.0f);
    const alg_rect sh{cx - 22.0f * ss, cy + 29.0f, 44.0f * ss, 9.0f * ss};
    alg_canvas_fill_ellipse_gradient(cv, &sh, with_alpha(rgba(0, 0, 0, 100), ss), rgba(0, 0, 0, 0));

    const float s = 22.0f;
    const Vec3 verts[8] = {
        {-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s},
        {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s}
    };
    Vec3 rv[8]{};
    alg_point pv[8]{};
    const float dcy = cy - 4.0f - hop;
    for (int i = 0; i < 8; ++i) {
        rv[i] = rot3(verts[i], rx, ry, rz);
        pv[i] = proj3(rv[i], cx, dcy, 280.0f, 240.0f);
    }
    struct FaceDef { int v[4]; int pips; Vec3 n; Vec3 u; Vec3 w; };
    static constexpr FaceDef kFaces[6] = {
        {{0, 1, 2, 3}, 1, { 0.0f,  0.0f,  1.0f}, { 1.0f, 0.0f,  0.0f}, {0.0f, 1.0f,  0.0f}},
        {{5, 4, 7, 6}, 6, { 0.0f,  0.0f, -1.0f}, {-1.0f, 0.0f,  0.0f}, {0.0f, 1.0f,  0.0f}},
        {{4, 5, 1, 0}, 2, { 0.0f, -1.0f,  0.0f}, { 1.0f, 0.0f,  0.0f}, {0.0f, 0.0f,  1.0f}},
        {{3, 2, 6, 7}, 5, { 0.0f,  1.0f,  0.0f}, { 1.0f, 0.0f,  0.0f}, {0.0f, 0.0f, -1.0f}},
        {{1, 5, 6, 2}, 3, { 1.0f,  0.0f,  0.0f}, { 0.0f, 0.0f, -1.0f}, {0.0f, 1.0f,  0.0f}},
        {{4, 0, 3, 7}, 4, {-1.0f,  0.0f,  0.0f}, { 0.0f, 0.0f,  1.0f}, {0.0f, 1.0f,  0.0f}}
    };
    static constexpr float kPipPos[7][6][2] = {
        {{0.0f, 0.0f}},
        {{0.0f, 0.0f}},
        {{-0.45f, -0.45f}, {0.45f, 0.45f}},
        {{-0.48f, -0.48f}, {0.0f, 0.0f}, {0.48f, 0.48f}},
        {{-0.45f, -0.45f}, {0.45f, -0.45f}, {-0.45f, 0.45f}, {0.45f, 0.45f}},
        {{-0.48f, -0.48f}, {0.48f, -0.48f}, {0.0f, 0.0f}, {-0.48f, 0.48f}, {0.48f, 0.48f}},
        {{-0.45f, -0.50f}, {0.45f, -0.50f}, {-0.45f, 0.0f}, {0.45f, 0.0f}, {-0.45f, 0.50f}, {0.45f, 0.50f}}
    };

    for (int f = 0; f < 6; ++f) {
        const Vec3 rn = rot3(kFaces[f].n, rx, ry, rz);
        if (rn.z <= 0.02f) continue;
        const alg_point quad[4] = {pv[kFaces[f].v[0]], pv[kFaces[f].v[1]], pv[kFaces[f].v[2]], pv[kFaces[f].v[3]]};
        const float shade = clampf(0.55f + 0.45f * rn.z - 0.12f * rn.y, 0.35f, 1.0f);
        const alg_color fc = lerp_color(rgba(0x94, 0xA3, 0xB8), rgba(0xFF, 0xFF, 0xFF), shade);
        alg_canvas_fill_polygon(cv, quad, 4, fc);
        algui::PathBuilder edge;
        edge.move_to(quad[0].x, quad[0].y).line_to(quad[1].x, quad[1].y)
            .line_to(quad[2].x, quad[2].y).line_to(quad[3].x, quad[3].y).close();
        stroke_path_ex(cv, edge, rgba(0x33, 0x41, 0x55, 160), 1.3f);

        const int np = kFaces[f].pips;
        const alg_color pip_c = (np == 1 || np == 4) ? rgba(0xE1, 0x1D, 0x48) : rgba(0x0F, 0x17, 0x2A);
        for (int p = 0; p < np; ++p) {
            const float pu = kPipPos[np][p][0] * s;
            const float pw = kPipPos[np][p][1] * s;
            const Vec3 pos{
                kFaces[f].n.x * (s + 0.5f) + kFaces[f].u.x * pu + kFaces[f].w.x * pw,
                kFaces[f].n.y * (s + 0.5f) + kFaces[f].u.y * pu + kFaces[f].w.y * pw,
                kFaces[f].n.z * (s + 0.5f) + kFaces[f].u.z * pu + kFaces[f].w.z * pw
            };
            const alg_point pp = proj3(rot3(pos, rx, ry, rz), cx, dcy, 280.0f, 240.0f);
            const float pr = (np == 1) ? 4.2f : 2.8f;
            const alg_rect dot{pp.x - pr, pp.y - pr, pr * 2.0f, pr * 2.0f};
            alg_canvas_fill_ellipse(cv, &dot, pip_c);
        }
    }
}

// ----------------------------------------------------------------------------
// 145 奖杯展台转 Trophy Spin
// ----------------------------------------------------------------------------
void init_145(Card& c) {
    alg_spring_init(&c.s1, 0.0f, 0.78f, 0.66f);
    alg_spring_init(&c.s2, 0.0f, 0.40f, 0.72f);
}
void click_145(Card& c, float, float) {
    alg_spring_set_target(&c.s1, c.s1.target + 360.0f);
    alg_spring_impulse(&c.s2, 4.5f);
}
void paint_145(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float glow = clampf(0.45f + c.s2.value * 0.3f + 0.15f * std::sin(time_s * 3.0f), 0.25f, 1.0f);

    // Spotlight cone
    const alg_point cone[4] = {{cx - 18.0f, cy - 42.0f}, {cx + 18.0f, cy - 42.0f},
                               {cx + 38.0f, cy + 32.0f}, {cx - 38.0f, cy + 32.0f}};
    alg_canvas_fill_polygon(cv, cone, 4, with_alpha(rgba(0xFD, 0xE0, 0x47), 0.14f * glow));

    // Tilted museum pedestal ring
    push_3d(cv, cx, cy + 28.0f, 360.0f, 64.0f, 0.0f);
    const alg_rect ped{cx - 34.0f, cy - 6.0f, 68.0f, 68.0f};
    alg_canvas_fill_ellipse_gradient(cv, &ped, rgba(0x33, 0x41, 0x55), rgba(0x0F, 0x17, 0x2A));
    alg_canvas_stroke_round_rect(cv, &ped, 34.0f, with_alpha(rgba(0xFD, 0xE0, 0x47), glow), 2.5f);
    alg_canvas_pop_transform(cv);

    // Spinning golden trophy cup
    const float yaw = time_s * 34.0f + c.s1.value;
    push_3d(cv, cx, cy - 4.0f, 400.0f, 6.0f, yaw);
    // Handles
    const alg_rect hl{cx - 24.0f, cy - 26.0f, 14.0f, 18.0f};
    const alg_rect hr{cx + 10.0f, cy - 26.0f, 14.0f, 18.0f};
    alg_canvas_stroke_round_rect(cv, &hl, 7.0f, rgba(0xF5, 0x9E, 0x0B), 2.6f);
    alg_canvas_stroke_round_rect(cv, &hr, 7.0f, rgba(0xF5, 0x9E, 0x0B), 2.6f);
    // Cup body
    algui::PathBuilder cup;
    cup.move_to(cx - 17.0f, cy - 30.0f).line_to(cx + 17.0f, cy - 30.0f)
       .cubic_to(cx + 16.0f, cy - 4.0f, cx + 6.0f, cy + 2.0f, cx, cy + 2.0f)
       .cubic_to(cx - 6.0f, cy + 2.0f, cx - 16.0f, cy - 4.0f, cx - 17.0f, cy - 30.0f).close();
    cup.fill(cv, rgba(0xFA, 0xCC, 0x15));
    // Stem & base
    const alg_rect stem{cx - 3.5f, cy + 2.0f, 7.0f, 14.0f};
    alg_canvas_fill_rect(cv, &stem, rgba(0xD9, 0x77, 0x06));
    const alg_rect plinth{cx - 14.0f, cy + 15.0f, 28.0f, 11.0f};
    alg_canvas_fill_round_rect(cv, &plinth, 3.0f, rgba(0x92, 0x40, 0x0E));
    const alg_rect star{cx - 12.0f, cy - 26.0f, 24.0f, 20.0f};
    alg_canvas_draw_text_sized(cv, owner, "★", &star, rgba(0x78, 0x35, 0x0F),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 13.0f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 146 百叶窗叶片 Shutter Blinds
// ----------------------------------------------------------------------------
void init_146(Card& c) { alg_spring_init(&c.s1, 0.35f, 0.48f, 0.70f); }
void click_146(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.08f);
}
void paint_146(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme& th, float) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const alg_rect win{cx - 58.0f, cy - 36.0f, 116.0f, 72.0f};

    // Bright sunset sky behind window
    alg_canvas_fill_round_rect_gradient(cv, &win, 8.0f, rgba(0x38, 0xBD, 0xF8), rgba(0xFB, 0x92, 0x3C), 0);
    alg_canvas_push_clip_round_rect(cv, &win, 8.0f);
    const alg_rect sun{cx + 16.0f, win.y + 10.0f, 22.0f, 22.0f};
    alg_canvas_fill_ellipse(cv, &sun, rgba(0xFE, 0xF9, 0xC3));

    for (int i = 0; i < 5; ++i) {
        const float slat_y = win.y + 4.0f + static_cast<float>(i) * 13.5f;
        const float slat_cy = slat_y + 6.0f;
        const float local_t = clampf(c.s1.value * 1.32f - static_cast<float>(i) * 0.08f, 0.0f, 1.0f);
        push_3d(cv, cx, slat_cy, 360.0f, 10.0f + local_t * 68.0f, 0.0f);
        const alg_rect slat{win.x + 3.0f, slat_y, win.w - 6.0f, 12.0f};
        const alg_color sc = lerp_color(rgba(0xE2, 0xE8, 0xF0), rgba(0x64, 0x74, 0x8B), local_t * 0.65f);
        alg_canvas_fill_round_rect(cv, &slat, 2.0f, sc);
        alg_canvas_stroke_round_rect(cv, &slat, 2.0f, rgba(255, 255, 255, 110), 0.8f);
        alg_canvas_pop_transform(cv);
    }
    alg_canvas_pop_clip(cv);
    alg_canvas_stroke_round_rect(cv, &win, 8.0f, th.dark ? rgba(0x94, 0xA3, 0xB8, 120) : rgba(0x33, 0x41, 0x55, 160), 2.0f);
}

// ----------------------------------------------------------------------------
// 147 磁带转盘倾角 Cassette Tilt
// ----------------------------------------------------------------------------
void init_147(Card& c) {
    c.toggled = true;
    alg_spring_init(&c.s1, 1.0f, 0.38f, 0.72f);
    alg_spring_init(&c.s2, 0.0f, 0.30f, 0.72f);
    alg_spring_init(&c.s3, 0.0f, 0.30f, 0.72f);
}
void click_147(Card& c, float, float) {
    c.toggled = !c.toggled;
    alg_spring_set_target(&c.s1, c.toggled ? 1.0f : 0.0f);
}
void tick_147(Card& c, float dt_ms, float) {
    c.f1 = std::fmod(c.f1 + (dt_ms * 0.001f) * (50.0f + 170.0f * clampf(c.s1.value, 0.0f, 1.0f)), 360.0f);
}
void paint_147(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float fast = clampf(c.s1.value, 0.0f, 1.0f);
    const float rx = 12.0f + c.s3.value * 0.45f;
    const float ry = -10.0f + c.s2.value * 0.5f + std::sin(time_s * 1.5f) * 6.0f;

    push_3d(cv, cx, cy, 440.0f, rx, ry, 0.0f);
    const alg_rect body{cx - 58.0f, cy - 35.0f, 116.0f, 70.0f};
    alg_canvas_draw_round_rect_shadow(cv, &body, 8.0f, -ry * 0.35f, 7.0f, 11.0f, 0.0f, rgba(0, 0, 0, 95));
    alg_canvas_fill_round_rect(cv, &body, 8.0f, rgba(0x1E, 0x24, 0x33));
    alg_canvas_stroke_round_rect(cv, &body, 8.0f, rgba(255, 255, 255, 55), 1.2f);

    // Retro label band
    const alg_rect lbl{body.x + 8.0f, body.y + 7.0f, body.w - 16.0f, 40.0f};
    alg_canvas_fill_round_rect(cv, &lbl, 4.0f, rgba(0xFE, 0xF3, 0xC7));
    const alg_rect stripe1{lbl.x, lbl.y + 4.0f, lbl.w, 6.0f};
    const alg_rect stripe2{lbl.x, lbl.y + 10.0f, lbl.w, 5.0f};
    alg_canvas_fill_rect(cv, &stripe1, rgba(0xF4, 0x3F, 0x5E));
    alg_canvas_fill_rect(cv, &stripe2, rgba(0xF5, 0x9E, 0x0B));

    // Tape window & spinning reels
    const alg_rect win{cx - 34.0f, cy - 9.0f, 68.0f, 20.0f};
    alg_canvas_fill_round_rect(cv, &win, 10.0f, rgba(0x0F, 0x17, 0x2A));
    for (int r = 0; r < 2; ++r) {
        const float rcx = cx + (r == 0 ? -18.0f : 18.0f);
        const float rcy = cy + 1.0f;
        const alg_rect sp{rcx - 7.5f, rcy - 7.5f, 15.0f, 15.0f};
        alg_canvas_fill_ellipse(cv, &sp, rgba(0xE2, 0xE8, 0xF0));
        alg_canvas_push_rotation(cv, c.f1 * (r == 0 ? 1.0f : 1.15f), rcx, rcy);
        for (int k = 0; k < 3; ++k) {
            const float a = static_cast<float>(k) * (kPi / 3.0f);
            draw_seg(cv, rcx - std::cos(a) * 6.0f, rcy - std::sin(a) * 6.0f,
                     rcx + std::cos(a) * 6.0f, rcy + std::sin(a) * 6.0f, rgba(0x1E, 0x29, 0x3B), 1.6f);
        }
        alg_canvas_pop_rotation(cv);
    }
    // Bottom tape head bridge + speed LED
    const alg_point bridge[4] = {
        {cx - 34.0f, body.y + body.h}, {cx - 26.0f, body.y + body.h - 14.0f},
        {cx + 26.0f, body.y + body.h - 14.0f}, {cx + 34.0f, body.y + body.h}
    };
    alg_canvas_fill_polygon(cv, bridge, 4, rgba(0x33, 0x41, 0x55));
    const alg_rect dot{cx - 3.0f, body.y + body.h - 10.0f, 6.0f, 6.0f};
    alg_canvas_fill_ellipse(cv, &dot, fast > 0.5f ? rgba(0x34, 0xD3, 0x99) : rgba(0xF5, 0x9E, 0x0B));
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 148 拍立得落桌 Polaroid Drop
// ----------------------------------------------------------------------------
void init_148(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.52f, 0.62f); }
void click_148(Card& c, float, float) {
    c.counter = (c.counter + 1) % 3;
    alg_spring_snap(&c.s1, 1.0f);
    alg_spring_set_target(&c.s1, 0.0f);
}
void paint_148(alg_canvas* cv, alg_widget owner, const Card& c,
               const alg_rect& st, const Theme&, float) {
    static constexpr alg_color kSky0[3] = {rgba(0x38, 0xBD, 0xF8), rgba(0xF4, 0x3F, 0x5E), rgba(0x63, 0x66, 0xF1)};
    static constexpr alg_color kSky1[3] = {rgba(0xFD, 0xE0, 0x47), rgba(0xFB, 0x92, 0x3C), rgba(0x2D, 0xD4, 0xBF)};
    static constexpr const char* kCap[3] = {"ALGUI '26", "SUNSET", "AURORA"};
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const float p = clampf(c.s1.value, 0.0f, 1.2f);
    const alg_rect frame{cx - 33.0f, cy - 38.0f, 66.0f, 76.0f};

    // Previous photo resting underneath
    push_3d(cv, cx, cy, 420.0f, 4.0f, 0.0f, 7.0f, 6.0f, 3.0f, -4.0f);
    alg_canvas_fill_round_rect(cv, &frame, 4.0f, rgba(0xE2, 0xE8, 0xF0));
    alg_canvas_stroke_round_rect(cv, &frame, 4.0f, rgba(0x94, 0xA3, 0xB8, 120), 1.0f);
    alg_canvas_pop_transform(cv);

    // Active dropping Polaroid
    push_3d(cv, cx, cy, 400.0f, p * 36.0f, -p * 20.0f, -5.0f + p * 18.0f,
            -p * 8.0f, -p * 22.0f, p * 86.0f);
    alg_canvas_draw_round_rect_shadow(cv, &frame, 4.0f, 2.0f + p * 8.0f, 5.0f + p * 14.0f,
                                      8.0f + p * 10.0f, 0.0f,
                                      rgba(0, 0, 0, static_cast<uint8_t>(clampf(95.0f - p * 35.0f, 15.0f, 100.0f))));
    alg_canvas_fill_round_rect(cv, &frame, 4.0f, rgba(0xFF, 0xFF, 0xFF));
    const alg_rect pic{frame.x + 5.0f, frame.y + 5.0f, frame.w - 10.0f, 50.0f};
    const int idx = c.counter % 3;
    alg_canvas_fill_round_rect_gradient(cv, &pic, 2.0f, kSky0[idx], kSky1[idx], 0);
    const alg_rect sun{pic.x + pic.w - 18.0f, pic.y + 7.0f, 11.0f, 11.0f};
    alg_canvas_fill_ellipse(cv, &sun, rgba(0xFE, 0xF9, 0xC3));
    const alg_point m1[3] = {{pic.x, pic.y + pic.h}, {pic.x + 20.0f, pic.y + 22.0f}, {pic.x + 42.0f, pic.y + pic.h}};
    const alg_point m2[3] = {{pic.x + 18.0f, pic.y + pic.h}, {pic.x + 40.0f, pic.y + 18.0f}, {pic.x + pic.w, pic.y + pic.h}};
    alg_canvas_fill_polygon(cv, m1, 3, rgba(0x31, 0x2E, 0x81, 210));
    alg_canvas_fill_polygon(cv, m2, 3, rgba(0x1E, 0x1B, 0x4B, 235));
    const alg_rect cap{frame.x, frame.y + 56.0f, frame.w, 19.0f};
    alg_canvas_draw_text_sized(cv, owner, kCap[idx], &cap, rgba(0x33, 0x41, 0x55),
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
    alg_canvas_pop_transform(cv);
}

// ----------------------------------------------------------------------------
// 149 旋转线框立方 Wireframe Cube (Nested hypercube projection)
// ----------------------------------------------------------------------------
void init_149(Card& c) { alg_spring_init(&c.s1, 0.0f, 0.72f, 0.58f); }
void click_149(Card& c, float, float) {
    c.counter = (c.counter + 1) % 3;
    alg_spring_set_target(&c.s1, c.s1.target + 180.0f);
}
void paint_149(alg_canvas* cv, alg_widget, const Card& c,
               const alg_rect& st, const Theme&, float time_s) {
    static constexpr alg_color kOuter[3] = {rgba(0x22, 0xD3, 0xEE), rgba(0x34, 0xD3, 0x99), rgba(0xFB, 0x71, 0x85)};
    static constexpr alg_color kInner[3] = {rgba(0x81, 0x8C, 0xF8), rgba(0xFB, 0xBF, 0x24), rgba(0xA8, 0x55, 0xF7)};
    const float cx = st.x + st.w * 0.5f;
    const float cy = st.y + st.h * 0.5f;
    const int pal = c.counter % 3;
    const float rx = time_s * 34.0f + c.s1.value * 0.5f;
    const float ry = time_s * 48.0f + c.s1.value;
    const float rz = time_s * 16.0f;

    static constexpr int kEdges[12][2] = {
        {0,1},{1,3},{3,2},{2,0}, {4,5},{5,7},{7,6},{6,4}, {0,4},{1,5},{2,6},{3,7}
    };
    const float r_out = 26.0f, r_in = 13.0f;
    Vec3 vo[8]{}, vi[8]{};
    alg_point po[8]{}, pi[8]{};
    for (int i = 0; i < 8; ++i) {
        const float sx = (i & 1) ? 1.0f : -1.0f;
        const float sy = (i & 2) ? 1.0f : -1.0f;
        const float sz = (i & 4) ? 1.0f : -1.0f;
        vo[i] = rot3(Vec3{sx * r_out, sy * r_out, sz * r_out}, rx, ry, rz);
        vi[i] = rot3(Vec3{sx * r_in, sy * r_in, sz * r_in}, -rx * 0.8f, ry * 1.2f, rz);
        po[i] = proj3(vo[i], cx, cy, 240.0f, 210.0f);
        pi[i] = proj3(vi[i], cx, cy, 240.0f, 210.0f);
    }
    // Inner cube & connectors
    for (int e = 0; e < 12; ++e) {
        const int a = kEdges[e][0], b = kEdges[e][1];
        draw_seg(cv, pi[a].x, pi[a].y, pi[b].x, pi[b].y, with_alpha(kInner[pal], 0.85f), 1.4f);
    }
    for (int i = 0; i < 8; ++i) {
        draw_seg(cv, po[i].x, po[i].y, pi[i].x, pi[i].y, with_alpha(kInner[pal], 0.35f), 1.0f);
    }
    // Outer cube glowing edges
    for (int e = 0; e < 12; ++e) {
        const int a = kEdges[e][0], b = kEdges[e][1];
        const float depth = clampf(((vo[a].z + vo[b].z) * 0.5f + r_out) / (2.0f * r_out), 0.25f, 1.0f);
        draw_seg(cv, po[a].x, po[a].y, po[b].x, po[b].y, with_alpha(kOuter[pal], depth),
                 1.4f + depth * 1.0f, depth > 0.65f ? 2.0f : 0.0f);
    }
    // Vertex nodes sized by Z depth
    for (int i = 0; i < 8; ++i) {
        const float d = clampf((vo[i].z + r_out) / (2.0f * r_out), 0.2f, 1.0f);
        const float nr = 2.0f + d * 1.8f;
        const alg_rect nd{po[i].x - nr, po[i].y - nr, nr * 2.0f, nr * 2.0f};
        alg_canvas_fill_ellipse(cv, &nd, lerp_color(kOuter[pal], rgba(255, 255, 255), d * 0.6f));
    }
}

} // namespace

void register_set_5(std::vector<Card>& out) {
    out.push_back(make_card(120, "3D 翻转卡片",  "Flip Card",        "点击 180° 翻面",    init_120, click_120, hover_tilt_cb, nullptr, paint_120));
    out.push_back(make_card(121, "翻页时钟",     "Flip Clock",       "点击机械翻页",      init_121, click_121, nullptr,       tick_121, paint_121));
    out.push_back(make_card(122, "立体抛硬币",   "Coin Spin",        "点击高速抛转",      init_122, click_122, nullptr,       nullptr, paint_122));
    out.push_back(make_card(123, "随鼠 3D 倾角", "Tilt 3D Card",     "移动鼠标/点击倾角", init_123, click_123, hover_tilt_cb, nullptr, paint_123));
    out.push_back(make_card(124, "立方体按钮",   "Cube Button",      "点击 90° 滚面",     init_124, click_124, nullptr,       nullptr, paint_124));
    out.push_back(make_card(125, "折纸双页",     "Fold Panel",       "点击双页对折",      init_125, click_125, nullptr,       nullptr, paint_125));
    out.push_back(make_card(126, "书页翻动",     "Book Page Turn",   "点击翻阅书页",      init_126, click_126, nullptr,       tick_126, paint_126));
    out.push_back(make_card(127, "推门铰链",     "Door Hinge",       "点击推门进入",      init_127, click_127, nullptr,       nullptr, paint_127));
    out.push_back(make_card(128, "活板门坠落",   "Trapdoor Drop",    "点击开启活板门",    init_128, click_128, nullptr,       nullptr, paint_128));
    out.push_back(make_card(129, "3D 扇形卡组",  "Card Deck 3D",     "点击/悬停扇形展开", init_129, click_129, hover_129,     nullptr, paint_129));
    out.push_back(make_card(130, "棱柱旋转条",   "Prism Bar",        "点击旋转三棱柱",    init_130, click_130, nullptr,       nullptr, paint_130));
    out.push_back(make_card(131, "立体价格卡",   "Pricing 3D",       "悬停/点击立体浮雕", init_131, click_131, hover_131,     nullptr, paint_131));
    out.push_back(make_card(132, "等距图层堆",   "Isometric Stack",  "点击展开等距图层",  init_132, click_132, nullptr,       nullptr, paint_132));
    out.push_back(make_card(133, "日历撕页",     "Calendar Tear",    "点击撕下日历页",    init_133, click_133, nullptr,       tick_133, paint_133));
    out.push_back(make_card(134, "黑胶倾转",     "Vinyl Tilt",       "点击播放/悬停倾转", init_134, click_134, hover_tilt_cb, tick_134, paint_134));
    out.push_back(make_card(135, "3D 轮播三卡",  "Carousel 3D",      "点击切换封面轮播",  init_135, click_135, nullptr,       nullptr, paint_135));
    out.push_back(make_card(136, "信封开盖",     "Envelope Flap",    "点击拆开信封",      init_136, click_136, nullptr,       nullptr, paint_136));
    out.push_back(make_card(137, "票根折弯",     "Ticket Bend",      "点击折弯票根",      init_137, click_137, nullptr,       nullptr, paint_137));
    out.push_back(make_card(138, "Z 字手风琴",   "Z-Fold 3D",        "点击展开 Z 字折页", init_138, click_138, nullptr,       nullptr, paint_138));
    out.push_back(make_card(139, "透视网格地",   "Perspective Grid", "点击加速/悬停偏移", init_139, click_139, hover_tilt_cb, tick_139, paint_139));
    out.push_back(make_card(140, "悬浮 3D 徽章", "Floating Badge",   "点击旋转/悬停倾角", init_140, click_140, hover_tilt_cb, nullptr, paint_140));
    out.push_back(make_card(141, "全息贴纸",     "Holo Sticker",     "悬停/点击彩虹折射", init_141, click_141, hover_tilt_cb, nullptr, paint_141));
    out.push_back(make_card(142, "机械拨片开关", "Flipper Switch",   "点击机械翘板",      init_142, click_142, nullptr,       nullptr, paint_142));
    out.push_back(make_card(143, "3D 转盘轮盘",  "Roulette 3D",      "点击旋转幸运轮盘",  init_143, click_143, nullptr,       nullptr, paint_143));
    out.push_back(make_card(144, "3D 骰子翻滚",  "Dice Roll",        "点击投掷 3D 骰子",  init_144, click_144, nullptr,       nullptr, paint_144));
    out.push_back(make_card(145, "奖杯展台转",   "Trophy Spin",      "点击旋转冠军奖杯",  init_145, click_145, nullptr,       nullptr, paint_145));
    out.push_back(make_card(146, "百叶窗叶片",   "Shutter Blinds",   "点击开合百叶窗",    init_146, click_146, nullptr,       nullptr, paint_146));
    out.push_back(make_card(147, "磁带转盘倾角", "Cassette Tilt",    "点击加速/悬停倾角", init_147, click_147, hover_tilt_cb, tick_147, paint_147));
    out.push_back(make_card(148, "拍立得落桌",   "Polaroid Drop",    "点击拍立得落桌",    init_148, click_148, nullptr,       nullptr, paint_148));
    out.push_back(make_card(149, "旋转线框立方", "Wireframe Cube",   "点击切换配色/旋转", init_149, click_149, nullptr,       nullptr, paint_149));
}

} // namespace micro
