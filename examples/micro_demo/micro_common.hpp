#pragma once

#include <algui/algui.h>
#include <algui/algui.hpp>
#include <algui/algui_extras.h>
#include <algui/algui_extras.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace micro {

inline constexpr float kPi = 3.14159265358979323846f;

constexpr alg_color rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return alg_color{r, g, b, a};
}

inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline alg_color lerp_color(alg_color a, alg_color b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    return alg_color{
        static_cast<uint8_t>(std::lround(clampf(lerpf(static_cast<float>(a.r), static_cast<float>(b.r), t), 0.0f, 255.0f))),
        static_cast<uint8_t>(std::lround(clampf(lerpf(static_cast<float>(a.g), static_cast<float>(b.g), t), 0.0f, 255.0f))),
        static_cast<uint8_t>(std::lround(clampf(lerpf(static_cast<float>(a.b), static_cast<float>(b.b), t), 0.0f, 255.0f))),
        static_cast<uint8_t>(std::lround(clampf(lerpf(static_cast<float>(a.a), static_cast<float>(b.a), t), 0.0f, 255.0f))),
    };
}

inline alg_color with_alpha(alg_color c, float mul) {
    c.a = static_cast<uint8_t>(std::lround(clampf(static_cast<float>(c.a) * mul, 0.0f, 255.0f)));
    return c;
}

inline alg_layer_filter_desc make_gooey_filter(float blur_sigma) {
    alg_layer_filter_desc d{};
    d.struct_size = sizeof(d);
    d.flags = ALG_FILTER_BLUR | ALG_FILTER_COLOR_MATRIX;
    d.opacity = 1.0f;
    d.blur_sigma_x = blur_sigma;
    d.blur_sigma_y = blur_sigma;
    d.color_matrix[0] = 1.0f;
    d.color_matrix[6] = 1.0f;
    d.color_matrix[12] = 1.0f;
    d.color_matrix[18] = 22.0f;
    d.color_matrix[19] = -9.0f;
    return d;
}

inline void stroke_path_ex(alg_canvas* cv, const algui::PathBuilder& p, alg_color col,
                           float width, float trim_s = -1.0f, float trim_e = 1.0f,
                           float glow = 0.0f, const float* dash = nullptr,
                           int32_t dash_n = 0, float dash_phase = 0.0f) {
    alg_path_stroke_desc sd{};
    sd.struct_size = sizeof(sd);
    sd.width = width;
    sd.cap = ALG_CAP_ROUND;
    sd.join = ALG_JOIN_ROUND;
    if (trim_s >= 0.0f) {
        sd.trim_enable = 1;
        sd.trim_start = clampf(trim_s, 0.0f, 1.0f);
        sd.trim_end = clampf(trim_e, 0.0f, 1.0f);
    }
    sd.dash_intervals = dash;
    sd.dash_count = dash_n;
    sd.dash_phase = dash_phase;
    sd.glow_sigma = glow;
    p.stroke(cv, col, &sd);
}

struct Theme {
    alg_color bg;
    alg_color header_bg;
    alg_color header_sep;
    alg_color card_bg;
    alg_color card_hover_bg;
    alg_color card_border;
    alg_color card_hover_border;
    alg_color text;
    alg_color subtext;
    alg_color muted;
    alg_color surface;
    alg_color accent;
    bool dark = true;
};

inline int32_t segment_at(float position, int32_t count) {
    return std::clamp(static_cast<int32_t>(position * count), 0, count - 1);
}

struct Card {
    int32_t id = 0;
    int32_t set_id = 1;
    const char* zh = "";
    const char* en = "";
    const char* hint = "";
    bool toggled = false;
    int32_t counter = 0;
    int32_t seg = 0;
    float f1 = 0.0f;
    float f2 = 0.0f;
    bool hovered = false;
    bool pressed = false;
    float mx = 0.5f;
    float my = 0.5f;
    alg_spring s1{};
    alg_spring s2{};
    alg_spring s3{};
    alg_spring s4{};
    alg_spring hover_lift{};
    void (*on_init)(Card&) = nullptr;
    void (*on_click)(Card&, float nx, float ny) = nullptr;
    void (*on_hover)(Card&, bool enter, float nx, float ny) = nullptr;
    void (*on_tick)(Card&, float dt_ms, float time_s) = nullptr;
    void (*on_paint)(alg_canvas* cv, alg_widget owner, const Card& c, const alg_rect& stage,
                     const Theme& th, float time_s) = nullptr;
    float (*input_width)(float stage_width) = nullptr;
    float (*input_height)(float stage_height) = nullptr;
    void (*on_drag)(Card&, float nx) = nullptr;
    bool dragging = false;

    // Center each input axis on the artwork, independent of the card margins.
    static float normalized(float p, float start, float size, float (*span)(float)) {
        const float length = span ? span(size) : size;
        return clampf(.5f + (p - start - size * .5f) / std::max(1.f, length), 0.f, 1.f);
    }
    float normalized_x(float x, const alg_rect& stage) const {
        return normalized(x, stage.x, stage.w, input_width);
    }
    float normalized_y(float y, const alg_rect& stage) const {
        return normalized(y, stage.y, stage.h, input_height);
    }
};

inline void drag_slider(Card& c, float nx) {
    alg_spring_snap(&c.s1, nx);
}

void register_set_1(std::vector<Card>& out);
void register_set_2(std::vector<Card>& out);
void register_set_3(std::vector<Card>& out);
void register_set_4(std::vector<Card>& out);
void register_set_5(std::vector<Card>& out);
void register_set_6(std::vector<Card>& out);

}  // namespace micro
