#pragma once

#include "micro_common.hpp"

namespace micro {

inline Theme make_theme(float night_t) {
    Theme t{};
    t.dark = night_t >= 0.5f;
    t.bg                = lerp_color(rgba(0xF4, 0xF6, 0xFA), rgba(0x0B, 0x0D, 0x14), night_t);
    t.header_bg         = lerp_color(rgba(0xFF, 0xFF, 0xFF, 248), rgba(0x11, 0x14, 0x1E, 248), night_t);
    t.header_sep        = lerp_color(rgba(0xE2, 0xE7, 0xF0), rgba(0x22, 0x27, 0x38), night_t);
    t.card_bg           = lerp_color(rgba(0xFF, 0xFF, 0xFF), rgba(0x15, 0x18, 0x23), night_t);
    t.card_hover_bg     = lerp_color(rgba(0xFA, 0xFB, 0xFE), rgba(0x1B, 0x1F, 0x2E), night_t);
    t.card_border       = lerp_color(rgba(0xE4, 0xE8, 0xF2), rgba(0x25, 0x2A, 0x3C), night_t);
    t.card_hover_border = lerp_color(rgba(0x63, 0x66, 0xF1, 160), rgba(0x81, 0x8C, 0xF8, 185), night_t);
    t.text              = lerp_color(rgba(0x16, 0x1B, 0x26), rgba(0xF1, 0xF5, 0xF9), night_t);
    t.subtext           = lerp_color(rgba(0x64, 0x74, 0x8B), rgba(0x94, 0xA3, 0xB8), night_t);
    t.muted             = lerp_color(rgba(0xE2, 0xE8, 0xF0), rgba(0x28, 0x2E, 0x40), night_t);
    t.surface           = lerp_color(rgba(0xEE, 0xF2, 0xF7), rgba(0x1D, 0x22, 0x32), night_t);
    t.accent            = lerp_color(rgba(0x4F, 0x46, 0xE5), rgba(0x63, 0x66, 0xF1), night_t);
    return t;
}

inline void init_cards(std::vector<Card>& cards) {
    cards.clear();
    cards.reserve(180);
    register_set_1(cards);
    register_set_2(cards);
    register_set_3(cards);
    register_set_4(cards);
    register_set_5(cards);
    register_set_6(cards);

    for (auto& c : cards) {
        if (c.s1.response <= 0.0f) alg_spring_init(&c.s1, c.s1.value, 0.36f, 0.65f);
        if (c.s2.response <= 0.0f) alg_spring_init(&c.s2, c.s2.value, 0.48f, 0.68f);
        if (c.s3.response <= 0.0f) alg_spring_init(&c.s3, c.s3.value, 0.32f, 0.60f);
        if (c.s4.response <= 0.0f) alg_spring_init(&c.s4, c.s4.value, 0.40f, 0.70f);
        if (c.hover_lift.response <= 0.0f) alg_spring_init(&c.hover_lift, 0.0f, 0.24f, 0.85f);
        if (c.on_init != nullptr) {
            c.on_init(c);
        }
    }
}

inline void advance(Card& c, float dt, float time_s) {
    (void)alg_spring_step(&c.s1, dt);
    (void)alg_spring_step(&c.s2, dt);
    (void)alg_spring_step(&c.s3, dt);
    (void)alg_spring_step(&c.s4, dt);
    (void)alg_spring_step(&c.hover_lift, dt);
    if (c.on_tick != nullptr) {
        c.on_tick(c, dt, time_s);
    }
}

} // namespace micro
