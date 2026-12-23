#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/utf8.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kPostToggleSparkleSec = 1.8f;

struct SwitchState {
    uint32_t   magic;
    float      anim;           ///< 0 = 关（白天），1 = 开（夜晚），始终落在 [0, 1]
    int32_t    animating;
    int32_t    hovered;
    int32_t    pressed;
    alg_spring slide;          ///< Day/Night 主滑动弹簧（轻微自然过冲）
    alg_spring hover_spring;   ///< 悬停柔光与 +5% 微绽放弹簧 [0, 1]
    alg_spring press_spring;   ///< 按压沿轨道轴向触感挤压弹簧 [0, 1]
    float      ray_angle;      ///< 太阳光芒轻柔自转角（度）
    float      star_phase;     ///< 夜空星芒闪烁相位（秒）
    float      cloud_phase;    ///< 白天云朵微浮相位（秒）
    float      sparkle_timer;  ///< 切换后星芒/光芒余韵计时（~1.8s 归零即停帧）
};

constexpr uint32_t kSwitchMagic = 0x53574954u;  // 'SWIT'

constexpr alg_color kSwitchOff     = {74, 79, 92, 255};
constexpr alg_color kSwitchOn      = {46, 134, 96, 255};
constexpr alg_color kSwitchThumb   = {245, 246, 250, 255};

// 天体日夜配色（晴空天蓝 ↔ 深邃暮夜靛蓝）
constexpr alg_color kDaySkyTop     = {86, 173, 235, 255};   // #56ADEB（清透晴空顶）
constexpr alg_color kDaySkyBot     = {147, 213, 250, 255};  // #93D5FA
constexpr alg_color kNightSkyTop   = {21, 25, 46, 255};     // #15192E（深邃夜空顶）
constexpr alg_color kNightSkyBot   = {37, 45, 79, 255};     // #252D4F（暮夜靛蓝底）
constexpr alg_color kTwilightTint  = {76, 68, 128, 255};    // 昼夜切换的中间色

inline float lerp_f(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float smoothstep_f(float edge0, float edge1, float x) {
    if (edge1 <= edge0) return x >= edge1 ? 1.0f : 0.0f;
    const float u = clamp_float((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

inline alg_color with_alpha_f(alg_color c, float scale) {
    const float s = clamp_float(scale, 0.0f, 1.0f);
    c.a = static_cast<uint8_t>(static_cast<float>(c.a) * s + 0.5f);
    return c;
}

bool is_day_night_variant(alg_widget self) {
    const float v = alg_widget_style_number(self, ALGUI_STYLE_SWITCH_VARIANT, 0.0f,
                                            ALG_STYLE_ANY_STATE);
    if (v >= 0.5f) return true;
    const char* s = alg_widget_style_string(self, ALGUI_STYLE_SWITCH_VARIANT, "",
                                            ALG_STYLE_ANY_STATE);
    return s != nullptr && (std::strcmp(s, "day-night") == 0 || std::strcmp(s, "day_night") == 0);
}

/// 将圆弧 [a0, a1]（弧度，支持正/负扫角）拆分为 <= 90° 的精确三次贝塞尔段写入 cmds。
int32_t append_arc_cubics(alg_path_cmd* cmds, int32_t count, int32_t cap,
                          float cx, float cy, float r, float a0, float a1, bool emit_move) {
    const float delta = a1 - a0;
    const int32_t raw_segs = static_cast<int32_t>(std::ceil(std::fabs(delta) / (kPi * 0.5f)));
    const int32_t segs = std::clamp(raw_segs, 1, 4);
    const float step = delta / static_cast<float>(segs);

    if (emit_move && count < cap) {
        cmds[count++] = alg_path_cmd{
            ALG_PATH_MOVE_TO, cx + r * std::cos(a0), cy + r * std::sin(a0),
            0.0f, 0.0f, 0.0f, 0.0f};
    }

    for (int32_t i = 0; i < segs && count < cap; ++i) {
        const float th0 = a0 + step * static_cast<float>(i);
        const float th1 = th0 + step;
        const float dth = th1 - th0;
        const float k = (4.0f / 3.0f) * std::tan(dth * 0.25f);
        const float c0 = std::cos(th0);
        const float s0 = std::sin(th0);
        const float c1 = std::cos(th1);
        const float s1 = std::sin(th1);
        const float x0 = cx + r * c0;
        const float y0 = cy + r * s0;
        const float x3 = cx + r * c1;
        const float y3 = cy + r * s1;
        const float x1 = x0 - k * r * s0;
        const float y1 = y0 + k * r * c0;
        const float x2 = x3 + k * r * s1;
        const float y2 = y3 - k * r * c1;
        cmds[count++] = alg_path_cmd{ALG_PATH_CUBIC_TO, x1, y1, x2, y2, x3, y3};
    }
    return count;
}

/// 太阳为整圆，新月由外弧和内凹弧组成。
int32_t build_celestial_orb_path(alg_path_cmd cmds[16], float cx, float cy, float r,
                                 float eclipse_u) {
    int32_t n = 0;
    const float rm = r * 0.84f;
    // 遮罩圆心沿 -30° 方向移至距圆心 0.72r 处。
    const float dist = lerp_f(r + rm + 0.04f * r, r * 0.72f, clamp_float(eclipse_u, 0.0f, 1.0f));
    const float min_dist = std::fabs(r - rm) + 1e-3f;
    const float max_dist = r + rm - 1e-3f;

    if (dist >= max_dist || dist <= min_dist) {
        n = append_arc_cubics(cmds, n, 15, cx, cy, r, 0.0f, 2.0f * kPi, true);
        cmds[n++] = alg_path_cmd{ALG_PATH_CLOSE, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        return n;
    }

    constexpr float kMaskAngle = -0.52359878f;  // -30°（配合整体 -18° 旋转后呈经典右上月蚀倾角）
    const float mx = cx + dist * std::cos(kMaskAngle);
    const float my = cy + dist * std::sin(kMaskAngle);

    const float cos_alpha = clamp_float(
        (r * r + dist * dist - rm * rm) / (2.0f * r * dist), -1.0f, 1.0f);
    const float cos_beta = clamp_float(
        (rm * rm + dist * dist - r * r) / (2.0f * rm * dist), -1.0f, 1.0f);
    const float alpha = std::acos(cos_alpha);
    const float beta = std::acos(cos_beta);

    // 外弧顺时针从 P1 到 P2。
    const float out_a0 = kMaskAngle + alpha;
    const float out_a1 = kMaskAngle + 2.0f * kPi - alpha;
    n = append_arc_cubics(cmds, n, 14, cx, cy, r, out_a0, out_a1, true);

    // 内弧逆时针从 P2 到 P1。
    const float in_a0 = kMaskAngle + kPi + beta;
    const float in_a1 = kMaskAngle + kPi - beta;
    n = append_arc_cubics(cmds, n, 15, mx, my, rm, in_a0, in_a1, false);

    cmds[n++] = alg_path_cmd{ALG_PATH_CLOSE, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    return n;
}

/// 三瓣云使用单一路径，避免半透明区域重复叠画。
void draw_cloud_silhouette(alg_canvas* canvas, float cx, float cy, float scale, alg_color color) {
    if (color.a < 2u || scale <= 0.5f) return;
    auto px = [cx, scale](float u) { return cx + u * scale; };
    auto py = [cy, scale](float v) { return cy + v * scale; };

    const alg_path_cmd cmds[6] = {
        {ALG_PATH_MOVE_TO,  px(-0.34f), py(0.24f),  0.0f,       0.0f,       0.0f,       0.0f},
        {ALG_PATH_CUBIC_TO, px(-0.54f), py(0.24f),  px(-0.56f), py(-0.08f), px(-0.36f), py(-0.10f)},
        {ALG_PATH_CUBIC_TO, px(-0.32f), py(-0.38f), px(0.08f),  py(-0.40f), px(0.16f),  py(-0.12f)},
        {ALG_PATH_CUBIC_TO, px(0.38f),  py(-0.16f), px(0.54f),  py(0.02f),  px(0.48f),  py(0.16f)},
        {ALG_PATH_CUBIC_TO, px(0.45f),  py(0.22f),  px(0.38f),  py(0.24f),  px(0.30f),  py(0.24f)},
        {ALG_PATH_CLOSE,    0.0f,       0.0f,       0.0f,       0.0f,       0.0f,       0.0f},
    };
    alg_canvas_fill_path(canvas, cmds, 6, color, ALG_FILL_WINDING);
}

/// 用二次贝塞尔曲线绘制四角星。
void draw_four_point_star(alg_canvas* canvas, float cx, float cy, float radius, alg_color color) {
    if (color.a < 2u || radius <= 0.35f) return;

    // 微弱星芒光晕
    if (radius >= 1.4f && color.a > 24u) {
        const float hr = radius * 1.45f;
        const alg_rect halo{cx - hr, cy - hr, hr * 2.0f, hr * 2.0f};
        alg_canvas_fill_ellipse_gradient(
            canvas, &halo, with_alpha_f(color, 0.28f), alg_color{color.r, color.g, color.b, 0});
    }

    const alg_path_cmd cmds[6] = {
        {ALG_PATH_MOVE_TO, cx,          cy - radius, 0.0f,        0.0f,        0.0f, 0.0f},
        {ALG_PATH_QUAD_TO, cx,          cy,          cx + radius, cy,          0.0f, 0.0f},
        {ALG_PATH_QUAD_TO, cx,          cy,          cx,          cy + radius, 0.0f, 0.0f},
        {ALG_PATH_QUAD_TO, cx,          cy,          cx - radius, cy,          0.0f, 0.0f},
        {ALG_PATH_QUAD_TO, cx,          cy,          cx,          cy - radius, 0.0f, 0.0f},
        {ALG_PATH_CLOSE,   0.0f,        0.0f,        0.0f,        0.0f,        0.0f, 0.0f},
    };
    alg_canvas_fill_path(canvas, cmds, 6, color, ALG_FILL_WINDING);
}

void paint_day_night(alg_widget self, SwitchState* state, alg_canvas* canvas,
                     const alg_rect& body, int32_t /*slot*/) {
    if (body.w <= 1.0f || body.h <= 1.0f) return;

    const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, body.h * 0.5f);
    const float raw_v = state->slide.value;
    const float t = clamp_float(raw_v, 0.0f, 1.0f);
    const float hov = clamp_float(state->hover_spring.value, 0.0f, 1.0f);
    const float prs = clamp_float(state->press_spring.value, -0.35f, 1.25f);
    const float sparkle_env = state->hovered
        ? 1.0f
        : clamp_float(state->sparkle_timer / 0.65f, 0.0f, 1.0f);

    // 轨道与天体几何（自适应 42x20 / 48x22 / 84x38 / 100x46 任意比例）
    const float end_inset = std::min(body.h * 0.5f, body.w * 0.35f);
    const float travel = std::max(0.0f, body.w - end_inset * 2.0f);
    const float cx = body.x + end_inset + travel * raw_v;
    const float cy = body.y + body.h * 0.5f;

    const float slot_r = std::max(3.2f, std::min(body.h * 0.365f, body.w * 0.23f));
    const float r_sun = slot_r * 0.74f;
    const float r_moon = slot_r * 0.96f;
    const float orb_r = lerp_f(r_sun, r_moon, smoothstep_f(0.08f, 0.82f, t));

    // 1. 胶囊裁剪内的天体天空轨道
    alg_canvas_push_clip_round_rect(canvas, &body, radius);

    // 轨道背景随进度渐变，悬停时提高亮度。
    const float twilight_mid = 4.0f * t * (1.0f - t);
    alg_color sky_top = blend_color(kDaySkyTop, kNightSkyTop, t);
    alg_color sky_bot = blend_color(kDaySkyBot, kNightSkyBot, t);
    if (twilight_mid > 0.01f) {
        sky_bot = blend_color(sky_bot, kTwilightTint, twilight_mid * 0.26f);
    }
    if (hov > 0.01f) {
        const alg_color lift = blend_color(alg_color{235, 248, 255, 255},
                                           alg_color{120, 142, 210, 255}, t);
        sky_top = blend_color(sky_top, lift, hov * 0.07f);
        sky_bot = blend_color(sky_bot, lift, hov * 0.09f);
    }
    alg_canvas_fill_round_rect_gradient(canvas, &body, radius, sky_top, sky_bot, 0);

    // 1b. 白天太阳侧温润地平线辉光 / 夜晚月亮侧微弱星云月晕
    if (t < 0.98f) {
        const float day_a = (1.0f - t) * (1.0f + 0.18f * hov);
        const float gw = body.h * 1.65f;
        const float gh = body.h * 1.30f;
        const alg_rect warm_rc{cx - gw * 0.5f, cy + body.h * 0.12f - gh * 0.5f, gw, gh};
        alg_canvas_fill_ellipse_gradient(
            canvas, &warm_rc,
            with_alpha_f(alg_color{255, 243, 190, 108}, day_a),
            alg_color{255, 243, 190, 0});
    }
    if (t > 0.05f) {
        const float night_a = smoothstep_f(0.05f, 0.90f, t) * (1.0f + 0.28f * hov);
        const float mw = body.h * 1.55f;
        const float mh = body.h * 1.35f;
        const alg_rect mist_rc{cx - mw * 0.5f, cy - mh * 0.5f, mw, mh};
        alg_canvas_fill_ellipse_gradient(
            canvas, &mist_rc,
            with_alpha_f(alg_color{128, 154, 236, 48}, night_a),
            alg_color{128, 154, 236, 0});
    }

    // 绘制顶部内侧阴影。
    {
        const alg_rect inset_sh{
            body.x - 1.0f, body.y + std::max(0.8f, body.h * 0.045f),
            body.w + 2.0f, body.h + 2.0f};
        const alg_color sh_col = blend_color(alg_color{24, 72, 128, 28},
                                             alg_color{4, 6, 16, 62}, t);
        alg_canvas_stroke_round_rect(canvas, &inset_sh, radius, sh_col,
                                     std::max(1.2f, body.h * 0.06f));
    }

    // 切换到夜间时，两层云向右下方移动并淡出。
    const float cloud_fade = 1.0f - smoothstep_f(0.02f, 0.68f, t);
    if (cloud_fade > 0.01f) {
        const float drift = smoothstep_f(0.0f, 0.85f, t);
        const float float_a = std::sin(state->cloud_phase * 1.4f) * body.h * 0.022f * sparkle_env;
        const float float_b = std::sin(state->cloud_phase * 1.8f + 1.3f) * body.h * 0.026f * sparkle_env;

        // 后景云层。
        const float back_x = body.x + body.w * 0.65f + drift * body.w * 0.20f + float_a;
        const float back_y = body.y + body.h * 0.43f + drift * body.h * 0.52f;
        draw_cloud_silhouette(
            canvas, back_x, back_y, body.h * 0.44f,
            with_alpha_f(alg_color{236, 248, 255, 148}, cloud_fade));

        // 前景白云（偏右下、纯净雪白，视差位移稍快）
        const float front_x = body.x + body.w * 0.77f + drift * body.w * 0.28f - float_b;
        const float front_y = body.y + body.h * 0.69f + drift * body.h * 0.70f;
        draw_cloud_silhouette(
            canvas, front_x, front_y, body.h * 0.56f,
            with_alpha_f(alg_color{255, 255, 255, 236}, cloud_fade));
    }

    // 3. 夜空左侧 4 颗错峰弹出星芒 / 微星（弹簧感弹出 + 悬停/余韵轻柔闪烁）
    if (t > 0.14f) {
        struct StarSpec {
            float     rx;
            float     ry;
            float     size_ratio;
            float     min_px;
            float     t0;
            float     t1;
            float     speed;
            float     phase;
            bool      sparkle;
            alg_color color;
        };
        constexpr StarSpec kStars[4] = {
            {0.22f, 0.33f, 0.130f, 2.2f, 0.22f, 0.68f, 3.2f, 0.0f, true,  {255, 250, 224, 248}},
            {0.41f, 0.67f, 0.100f, 1.8f, 0.34f, 0.80f, 2.7f, 1.7f, true,  {224, 238, 255, 235}},
            {0.16f, 0.69f, 0.044f, 0.85f, 0.28f, 0.74f, 3.8f, 3.1f, false, {212, 228, 255, 225}},
            {0.44f, 0.28f, 0.038f, 0.75f, 0.42f, 0.88f, 4.1f, 4.6f, false, {254, 244, 210, 220}},
        };

        for (const auto& st : kStars) {
            const float u = clamp_float((t - st.t0) / (st.t1 - st.t0), 0.0f, 1.0f);
            if (u <= 0.005f) continue;

            const float pop_scale = std::max(0.0f, alg_easing_eval(ALG_EASE_OUT_BACK, u));
            const float pop_alpha = smoothstep_f(0.0f, 0.72f, u);
            const float drop_dy = (1.0f - smoothstep_f(0.0f, 1.0f, u)) * (-body.h * 0.16f);

            const float tw_wave = 0.5f + 0.5f * std::sin(state->star_phase * st.speed + st.phase);
            const float tw_scale = 1.0f + sparkle_env * (tw_wave - 0.5f) * (0.26f + 0.14f * hov);
            const float tw_alpha = 1.0f - sparkle_env * (1.0f - tw_wave) * (0.36f + 0.10f * hov);

            const float final_r = std::max(st.min_px, body.h * st.size_ratio) * pop_scale * tw_scale;
            const alg_color col = with_alpha_f(st.color, pop_alpha * tw_alpha);
            if (col.a < 2u || final_r <= 0.25f) continue;

            const float sx = body.x + body.w * st.rx;
            const float sy = body.y + body.h * st.ry + drop_dy;
            if (st.sparkle) {
                draw_four_point_star(canvas, sx, sy, final_r, col);
            } else {
                const alg_rect dot{sx - final_r, sy - final_r, final_r * 2.0f, final_r * 2.0f};
                alg_canvas_fill_ellipse(canvas, &dot, col);
            }
        }
    }

    // 4. 太阳 ↔ 月蚀新月天体滑块（含悬停 +5% 微绽放 & 按压轴向触感挤压）
    const float squish_x = 1.0f + 0.13f * prs;
    const float squish_y = 1.0f - 0.05f * prs;
    const float press_anchor_x = cx + (t - 0.5f) * orb_r * 0.70f;
    const float bloom = 1.0f + 0.05f * hov;

    alg_canvas_push_scale(canvas, squish_x, squish_y, press_anchor_x, cy);
    alg_canvas_push_scale(canvas, bloom, bloom, cx, cy);

    // 4a. 柔光天体光晕（暖金日光晕 ↔ 冷珠光月晕）
    {
        const float aura_r = orb_r * lerp_f(1.88f, 1.62f, t) * (1.0f + 0.08f * hov);
        const alg_rect aura_rc{cx - aura_r, cy - aura_r, aura_r * 2.0f, aura_r * 2.0f};
        const alg_color day_aura{255, 240, 168,
                                 static_cast<uint8_t>(118.0f + 32.0f * hov + 0.5f)};
        const alg_color night_aura{196, 214, 255,
                                   static_cast<uint8_t>(84.0f + 36.0f * hov + 0.5f)};
        const alg_color aura_in = blend_color(day_aura, night_aura, t);
        const alg_color aura_out{aura_in.r, aura_in.g, aura_in.b, 0};
        alg_canvas_fill_ellipse_gradient(canvas, &aura_rc, aura_in, aura_out);
    }

    // 夜间过渡时太阳光线旋转并向圆心收拢。
    const float ray_vis = 1.0f - smoothstep_f(0.04f, 0.62f, t);
    if (ray_vis > 0.01f) {
        const float retract = smoothstep_f(0.0f, 0.62f, t);
        const float r_in = lerp_f(orb_r * 1.18f, orb_r * 0.55f, retract);
        const float r_out_base = lerp_f(slot_r * 1.10f, orb_r * 0.76f, retract);
        if (r_out_base > r_in + 0.25f) {
            const float total_ray_deg = state->ray_angle + retract * 65.0f;
            const alg_color ray_col = with_alpha_f(
                blend_color(alg_color{255, 247, 204, 245}, alg_color{255, 253, 232, 255}, hov),
                ray_vis);
            const float w_base = std::max(0.60f, body.h * 0.032f) * (1.0f - 0.35f * retract);
            const float w_tip = w_base * 0.28f;

            alg_canvas_push_rotation(canvas, total_ray_deg, cx, cy);
            for (int i = 0; i < 8; ++i) {
                const float ang = static_cast<float>(i) * (kPi * 0.25f);
                const float cs = std::cos(ang);
                const float sn = std::sin(ang);
                const float px_n = -sn;
                const float py_n = cs;
                const float len_scale = (i & 1) == 0 ? 1.0f : 0.84f;
                const float r_tip = r_in + (r_out_base - r_in) * len_scale;
                const float x_in = cx + cs * r_in;
                const float y_in = cy + sn * r_in;
                const float x_out = cx + cs * r_tip;
                const float y_out = cy + sn * r_tip;

                const alg_point ray_quad[4] = {
                    {x_in + px_n * w_base,  y_in + py_n * w_base},
                    {x_out + px_n * w_tip,  y_out + py_n * w_tip},
                    {x_out - px_n * w_tip,  y_out - py_n * w_tip},
                    {x_in - px_n * w_base,  y_in - py_n * w_base},
                };
                alg_canvas_fill_polygon(canvas, ray_quad, 4, ray_col);
            }
            alg_canvas_pop_rotation(canvas);
        }
    }

    // 以 -18° 倾角绘制日月轮廓。
    const float eclipse_u = smoothstep_f(0.16f, 0.96f, t);
    const float sh_dy = std::max(0.55f, body.h * 0.032f);

    // 投影沿当前轮廓绘制，避免覆盖新月的凹口。
    if (eclipse_u < 0.95f) {
        const alg_rect sun_sh_rc{cx - orb_r, cy - orb_r, orb_r * 2.0f, orb_r * 2.0f};
        alg_canvas_draw_round_rect_shadow(
            canvas, &sun_sh_rc, orb_r, 0.0f, sh_dy, std::max(1.2f, body.h * 0.068f), 0.0f,
            with_alpha_f(alg_color{28, 72, 122, 58}, 1.0f - eclipse_u));
    }

    alg_canvas_push_rotation(canvas, -18.0f * raw_v, cx, cy);

    if (eclipse_u > 0.05f) {
        alg_path_cmd sh_cmds[16]{};
        const int32_t sh_n = build_celestial_orb_path(sh_cmds, cx, cy + sh_dy, orb_r, eclipse_u);
        alg_canvas_fill_path(
            canvas, sh_cmds, sh_n,
            with_alpha_f(alg_color{8, 12, 30, 68}, eclipse_u), ALG_FILL_WINDING);
    }

    alg_path_cmd orb_cmds[16]{};
    const int32_t orb_n = build_celestial_orb_path(orb_cmds, cx, cy, orb_r, eclipse_u);

    // 基底天体色（暖金日光边 ↔ 冷珍珠银月边）
    const alg_color base_orb = blend_color(alg_color{255, 224, 118, 255},
                                           alg_color{206, 219, 242, 255}, t);
    alg_canvas_fill_path(canvas, orb_cmds, orb_n, base_orb, ALG_FILL_WINDING);

    // 高光和月面纹理裁剪到轮廓内。
    alg_canvas_push_clip_path(canvas, orb_cmds, orb_n, ALG_FILL_WINDING);
    {
        const float hi_r = orb_r * 1.18f;
        const float hi_x = cx - orb_r * 0.24f;
        const float hi_y = cy - orb_r * 0.24f;
        const alg_rect hi_rc{hi_x - hi_r, hi_y - hi_r, hi_r * 2.0f, hi_r * 2.0f};
        const alg_color core_in = blend_color(alg_color{255, 253, 238, 255},
                                              alg_color{248, 251, 255, 255}, t);
        const alg_color core_out{core_in.r, core_in.g, core_in.b, 0};
        alg_canvas_fill_ellipse_gradient(canvas, &hi_rc, core_in, core_out);

        // 夜间逐渐显示月面纹理。
        const float crater_a = smoothstep_f(0.35f, 0.92f, t);
        if (crater_a > 0.01f) {
            const alg_color cr_in = with_alpha_f(alg_color{146, 164, 202, 76}, crater_a);
            const alg_color cr_out = with_alpha_f(alg_color{166, 182, 214, 28}, crater_a);

            const float cr1 = std::max(0.95f, orb_r * 0.20f);
            const float c1x = cx - orb_r * 0.38f;
            const float c1y = cy + orb_r * 0.26f;
            const alg_rect c1_rc{c1x - cr1, c1y - cr1, cr1 * 2.0f, cr1 * 2.0f};
            alg_canvas_fill_ellipse_gradient(canvas, &c1_rc, cr_in, cr_out);

            const float cr2 = std::max(0.65f, orb_r * 0.125f);
            const float c2x = cx - orb_r * 0.50f;
            const float c2y = cy - orb_r * 0.16f;
            const alg_rect c2_rc{c2x - cr2, c2y - cr2, cr2 * 2.0f, cr2 * 2.0f};
            alg_canvas_fill_ellipse_gradient(canvas, &c2_rc, cr_in, cr_out);
        }
    }
    alg_canvas_pop_clip(canvas);

    // 沿轮廓绘制高光。
    {
        alg_path_stroke_desc rim_sd{};
        rim_sd.struct_size = sizeof(rim_sd);
        rim_sd.width = std::max(0.55f, body.h * 0.025f);
        rim_sd.cap = ALG_CAP_ROUND;
        rim_sd.join = ALG_JOIN_ROUND;
        const alg_color orb_rim = with_alpha_f(
            blend_color(alg_color{255, 252, 232, 130}, alg_color{242, 248, 255, 118}, t),
            0.85f + 0.15f * hov);
        alg_canvas_stroke_path(canvas, orb_cmds, orb_n, orb_rim, &rim_sd);
    }

    alg_canvas_pop_rotation(canvas);
    alg_canvas_pop_scale(canvas);
    alg_canvas_pop_scale(canvas);

    // 轨道内侧高光。
    {
        const alg_rect inner_rc = shrink_rect(body, 0.75f, 0.75f);
        const float inner_r = std::max(0.0f, radius - 0.75f);
        const alg_color day_inner{255, 255, 255,
                                  static_cast<uint8_t>(95.0f + 38.0f * hov + 0.5f)};
        const alg_color night_inner{148, 163, 184,
                                    static_cast<uint8_t>(70.0f + 46.0f * hov + 0.5f)};
        alg_canvas_stroke_round_rect(canvas, &inner_rc, inner_r,
                                     blend_color(day_inner, night_inner, t), 1.0f);
    }

    alg_canvas_pop_clip(canvas);

    // 悬停时提高外边框亮度。
    const float custom_bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 1.0f);
    alg_color border = blend_color(alg_color{66, 145, 208, 168},
                                   alg_color{78, 92, 138, 188}, t);
    if (hov > 0.01f) {
        alg_color hover_target = blend_color(alg_color{255, 245, 202, 215},
                                             alg_color{176, 194, 255, 215}, t);
        if (alg_widget_style_has(self, ALG_STYLE_BORDER_COLOR, ALG_STATE_HOVER)) {
            const alg_color styled_hv = alg_widget_style_color(
                self, ALG_STYLE_BORDER_COLOR, hover_target, ALG_STATE_HOVER);
            hover_target = blend_color(styled_hv, hover_target, 0.40f);
        }
        border = blend_color(border, hover_target, hov * 0.62f);
    }
    if (custom_bw > 0.0f && border.a > 0) {
        const float half = custom_bw * 0.5f;
        const alg_rect br{body.x + half, body.y + half,
                          std::max(0.0f, body.w - custom_bw),
                          std::max(0.0f, body.h - custom_bw)};
        alg_canvas_stroke_round_rect(canvas, &br, std::max(0.0f, radius - half), border, custom_bw);
    }
}

int32_t ALG_CALL switch_proc(alg_widget self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<SwitchState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT: {
            state->magic = kSwitchMagic;
            const float init_v = alg_button_is_checked(self) ? 1.0f : 0.0f;
            state->anim = init_v;
            state->animating = 0;
            state->hovered = 0;
            state->pressed = 0;
            alg_spring_init(&state->slide, init_v, 0.35f, 0.72f);
            alg_spring_init(&state->hover_spring, 0.0f, 0.22f, 0.88f);
            alg_spring_init(&state->press_spring, 0.0f, 0.16f, 0.72f);
            state->ray_angle = 0.0f;
            state->star_phase = 0.0f;
            state->cloud_phase = 0.0f;
            state->sparkle_timer = 0.0f;
            alg_button_set_checkable(self, 1);
            return 1;
        }

        case ALG_WE_POINTER_MOVE:
            if (!state->hovered) {
                state->hovered = 1;
                if (is_day_night_variant(self)) {
                    alg_spring_set_target(&state->hover_spring, 1.0f);
                    state->animating = 1;
                    alg_widget_request_frame(self, 8.0f);
                }
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_LEAVE:
            if (state->hovered) {
                state->hovered = 0;
                if (is_day_night_variant(self)) {
                    alg_spring_set_target(&state->hover_spring, 0.0f);
                    state->animating = 1;
                    alg_widget_request_frame(self, 8.0f);
                }
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN:
            if (is_day_night_variant(self)) {
                state->pressed = 1;
                alg_spring_set_target(&state->press_spring, 1.0f);
                state->animating = 1;
                alg_widget_request_frame(self, 8.0f);
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_UP:
            if (state->pressed) {
                state->pressed = 0;
                if (is_day_night_variant(self)) {
                    alg_spring_set_target(&state->press_spring, 0.0f);
                    state->animating = 1;
                    alg_widget_request_frame(self, 8.0f);
                    alg_widget_invalidate(self);
                }
            }
            return 0;

        case ALG_WE_ACTIVATE: {
            state->animating = 1;
            if (is_day_night_variant(self)) {
                state->pressed = 0;
                state->sparkle_timer = kPostToggleSparkleSec;
                alg_spring_set_target(&state->press_spring, 0.0f);
                if (state->press_spring.value < 0.25f) {
                    alg_spring_impulse(&state->press_spring, 4.2f);
                }
            }
            alg_widget_request_frame(self, 8.0f);   // 帧时钟只在这时候要（目标在 TICK/PAINT 按翻转后的 checked 同步）
            return 1;
        }

        case ALG_WE_TICK: {
            const float dt_ms = info != nullptr ? info->delta : 0.0f;
            const float target = alg_button_is_checked(self) ? 1.0f : 0.0f;
            if (is_day_night_variant(self)) {
                alg_spring_set_target(&state->slide, target);
                alg_spring_set_target(&state->hover_spring, state->hovered != 0 ? 1.0f : 0.0f);
                alg_spring_set_target(&state->press_spring, state->pressed != 0 ? 1.0f : 0.0f);

                const int32_t slide_moving = alg_spring_step(&state->slide, dt_ms);
                const int32_t hover_moving = alg_spring_step(&state->hover_spring, dt_ms);
                const int32_t press_moving = alg_spring_step(&state->press_spring, dt_ms);
                state->anim = clamp_float(state->slide.value, 0.0f, 1.0f);

                const float raw_dt_sec = dt_ms > 0.0f ? (dt_ms * 0.001f) : 0.0f;
                const float phase_dt = std::min(raw_dt_sec, 0.05f);
                if (state->sparkle_timer > 0.0f) {
                    state->sparkle_timer = std::max(0.0f, state->sparkle_timer - raw_dt_sec);
                }

                const bool ambient_active = (slide_moving != 0) || (state->hovered != 0) ||
                                            (state->sparkle_timer > 0.0f);
                if (ambient_active) {
                    const float motion_env = state->hovered != 0
                        ? 1.0f
                        : clamp_float(state->sparkle_timer / 0.65f, 0.0f, 1.0f);
                    if (state->anim < 0.85f) {
                        state->ray_angle = std::fmod(
                            state->ray_angle + 22.0f * (0.35f + 0.65f * motion_env) * phase_dt,
                            360.0f);
                        state->cloud_phase = std::fmod(state->cloud_phase + phase_dt, 60.0f);
                    }
                    if (state->anim > 0.14f) {
                        state->star_phase = std::fmod(state->star_phase + phase_dt, 60.0f);
                    }
                }

                const bool need_more = (slide_moving != 0) || (hover_moving != 0) ||
                                       (press_moving != 0) || (state->hovered != 0) ||
                                       (state->sparkle_timer > 0.0f);
                state->animating = need_more ? 1 : 0;
                return need_more ? 1 : 0;
            }

            // 标准开关。
            if (state->anim == target) {
                state->animating = 0;
                return 0;                                // 到位了：不再要帧
            }
            state->animating = 1;
            const float duration = style_num(self, ALGUI_STYLE_SWITCH_DURATION, 160.0f);
            const float step = dt_ms / (duration > 1.0f ? duration : 1.0f);
            if (state->anim < target) {
                state->anim = clamp_float(state->anim + step, 0.0f, target);
            } else {
                state->anim = clamp_float(state->anim - step, target, 1.0f);
            }
            alg_spring_snap(&state->slide, state->anim);
            return state->anim != target ? 1 : 0;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info != nullptr ? info->canvas : nullptr;
            if (canvas == nullptr) return 0;

            const int32_t slot = edit_slot(self);
            const alg_rect body = alg_widget_get_bounds(self);
            const float target = alg_button_is_checked(self) ? 1.0f : 0.0f;

            if (is_day_night_variant(self)) {
                if (state->slide.target != target) {
                    alg_spring_set_target(&state->slide, target);
                    state->sparkle_timer = kPostToggleSparkleSec;
                }
                const bool springs_active = (alg_spring_is_active(&state->slide) != 0) ||
                                            (alg_spring_is_active(&state->hover_spring) != 0) ||
                                            (alg_spring_is_active(&state->press_spring) != 0) ||
                                            (state->hovered != 0) ||
                                            (state->sparkle_timer > 0.0f);
                if (!state->animating && springs_active) {
                    state->animating = 1;
                    alg_widget_request_frame(self, 8.0f);
                }
                paint_day_night(self, state, canvas, body, slot);
                return 1;
            }

            // 程序或 JSON 设置 checked 后也需要启动动画。
            if (!state->animating && state->anim != target) {
                state->animating = 1;
                alg_widget_request_frame(self, 8.0f);
            }

            const float t = alg_easing_in_out_quad(state->anim);
            const float pad = style_num(self, ALG_STYLE_PADDING_X, 3.0f);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, body.h * 0.5f);
            const float border_w = style_num(self, ALG_STYLE_BORDER_WIDTH, 0.0f);

            const alg_color off = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kSwitchOff,
                                                         ALG_STATE_NORMAL);
            const alg_color on = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kSwitchOn,
                                                        ALG_STATE_CHECKED);
            alg_color track = blend_color(off, on, t);
            if (slot == ALG_STATE_PRESSED || slot == ALG_STATE_HOVER) {
                const alg_color tint = {0, 0, 0, track.a};
                const alg_color fallback = blend_color(track, tint, slot == ALG_STATE_PRESSED ? 0.16f : 0.07f);
                track = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, fallback, slot);
            }

            alg_canvas_fill_round_rect(canvas, &body, radius, track);
            if (border_w > 0.0f) {
                const alg_color border = alg_widget_style_color(
                    self, ALG_STYLE_BORDER_COLOR, alg_color{0, 0, 0, 0}, slot);
                if (border.a > 0) {
                    alg_canvas_stroke_round_rect(canvas, &body, radius, border, border_w);
                }
            }

            float side = body.h - pad * 2.0f;
            if (side > body.w * 0.5f) side = body.w * 0.5f;
            if (side < 4.0f) side = 4.0f;
            const float travel = body.w - side - pad * 2.0f;
            const float knob_x = body.x + pad + (travel > 0.0f ? travel * t : 0.0f);

            const alg_color thumb = alg_widget_style_color(self, ALGUI_STYLE_THUMB_COLOR,
                                                          kSwitchThumb, slot);
            alg_rect knob{knob_x, body.y + (body.h - side) * 0.5f, side, side};
            alg_canvas_fill_ellipse(canvas, &knob, thumb);
            return 1;
        }

        default:
            return 0;
    }
}

} // namespace

void ALG_CALL algui_switch_set_on(alg_widget widget, int32_t on) {
    auto* state = static_cast<SwitchState*>(state_of(widget, kSwitchMagic));
    if (state == nullptr) return;
    const float next_target = on != 0 ? 1.0f : 0.0f;
    const bool changed = (state->slide.target != next_target) ||
                         (alg_button_is_checked(widget) != (on != 0 ? 1 : 0));
    alg_button_set_checked(widget, on);
    alg_spring_set_target(&state->slide, next_target);
    if (changed && is_day_night_variant(widget)) {
        state->sparkle_timer = kPostToggleSparkleSec;
    }
    // 下次绘制时按需请求动画帧。
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_switch_is_on(alg_widget widget) {
    if (state_of(widget, kSwitchMagic) == nullptr) return 0;
    return alg_button_is_checked(widget);
}

float ALG_CALL algui_switch_anim(alg_widget widget) {
    const auto* state = static_cast<const SwitchState*>(state_of(widget, kSwitchMagic));
    return state != nullptr ? state->anim : 0.0f;
}

void ALG_CALL algui_switch_set_variant(alg_widget widget, int32_t variant) {
    auto* state = static_cast<SwitchState*>(state_of(widget, kSwitchMagic));
    if (state == nullptr) return;
    const int32_t v = variant == ALGUI_SWITCH_DAY_NIGHT ? ALGUI_SWITCH_DAY_NIGHT
                                                        : ALGUI_SWITCH_DEFAULT;
    alg_widget_set_style_number(widget, ALGUI_STYLE_SWITCH_VARIANT, static_cast<float>(v),
                                ALG_STYLE_ANY_STATE);
    const float cur = alg_button_is_checked(widget) ? 1.0f : 0.0f;
    alg_spring_snap(&state->slide, cur);
    alg_spring_snap(&state->press_spring, 0.0f);
    alg_spring_snap(&state->hover_spring, state->hovered != 0 ? 1.0f : 0.0f);
    state->anim = cur;
    state->pressed = 0;
    state->sparkle_timer = 0.0f;
    state->animating = 0;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_switch_variant_of(alg_widget widget) {
    if (state_of(widget, kSwitchMagic) == nullptr) return ALGUI_SWITCH_DEFAULT;
    return is_day_night_variant(widget) ? ALGUI_SWITCH_DAY_NIGHT : ALGUI_SWITCH_DEFAULT;
}

void ALG_CALL algui_switch_snap_on(alg_widget widget, int32_t on) {
    auto* state = static_cast<SwitchState*>(state_of(widget, kSwitchMagic));
    if (state == nullptr) return;
    alg_button_set_checked(widget, on);
    const float v = on != 0 ? 1.0f : 0.0f;
    state->anim = v;
    state->animating = 0;
    state->pressed = 0;
    state->sparkle_timer = 0.0f;
    alg_spring_snap(&state->slide, v);
    alg_spring_snap(&state->press_spring, 0.0f);
    alg_spring_snap(&state->hover_spring, state->hovered != 0 ? 1.0f : 0.0f);
    alg_widget_invalidate(widget);
}

int32_t algui_switch_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SWITCH;
    cls.user_data_size = static_cast<uint32_t>(sizeof(SwitchState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE | ALG_WCF_PRESS_PREVIEW;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &switch_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}
