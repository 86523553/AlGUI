// 缓动曲线采用 Robert Penner 的经典函数族，由窗口的帧回调统一推进。
// 输入进度 t 在 [0,1] 内，过冲曲线的中间值可超出此范围。
// spring 和 punch 归一化后也保持起点 0、终点 1。
#pragma once

#include <cmath>

namespace alg::easing {

/// 曲线编号。顺序必须与公共头 algui.h 的 alg_easing_curve 完全一致
/// （ABI 层用 static_assert 钉死，改一边编译就会报错）。
enum class Curve : int {
    Linear = 0,
    InQuad, OutQuad, InOutQuad,
    InCubic, OutCubic, InOutCubic,
    InQuart, OutQuart, InOutQuart,
    InQuint, OutQuint, InOutQuint,
    InSine, OutSine, InOutSine,
    InCirc, OutCirc, InOutCirc,
    InExpo, OutExpo, InOutExpo,
    InBack, OutBack, InOutBack,
    InBounce, OutBounce, InOutBounce,
    InElastic, OutElastic, InOutElastic,
    Spring, Punch,
    Count
};

constexpr float kPi = 3.14159265358979323846f;

constexpr float clamp01(float t) noexcept { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }

namespace detail {

constexpr float out_bounce(float t) noexcept {
    constexpr float n1 = 7.5625f;
    constexpr float d1 = 2.75f;
    if (t < 1.0f / d1) return n1 * t * t;
    if (t < 2.0f / d1) {
        t -= 1.5f / d1;
        return n1 * t * t + 0.75f;
    }
    if (t < 2.5f / d1) {
        t -= 2.25f / d1;
        return n1 * t * t + 0.9375f;
    }
    t -= 2.625f / d1;
    return n1 * t * t + 0.984375f;
}

constexpr float in_bounce(float t) noexcept { return 1.0f - out_bounce(1.0f - t); }

/// 对阻尼振荡归一化，使 f(1)=1。C++20 数学库的指数和三角函数不支持常量求值。
inline float damped(float t, float decay, float freq) noexcept {
    const float raw = 1.0f - std::exp(-decay * t) * std::cos(freq * kPi * t);
    const float end = 1.0f - std::exp(-decay) * std::cos(freq * kPi);
    return end != 0.0f ? raw / end : raw;
}

} // namespace detail

/// 按编号求值。inline 而不是 constexpr：一半曲线要用 std::pow/sqrt/sin/exp，
/// 它们在 C++20 里不是 constexpr（C++26 才补）——统一成 inline，避免"一半能编译期算"的割裂。
inline float eval(Curve c, float t) noexcept {
    t = clamp01(t);
    switch (c) {
        case Curve::Linear: return t;
        case Curve::InQuad: return t * t;
        case Curve::OutQuad: return 1.0f - (1.0f - t) * (1.0f - t);
        case Curve::InOutQuad:
            return t < 0.5f ? 2.0f * t * t : 1.0f - ((-2.0f * t + 2.0f) * (-2.0f * t + 2.0f)) * 0.5f;
        case Curve::InCubic: return t * t * t;
        case Curve::OutCubic: {
            const float u = 1.0f - t;
            return 1.0f - u * u * u;
        }
        case Curve::InOutCubic: {
            if (t < 0.5f) return 4.0f * t * t * t;
            const float u = -2.0f * t + 2.0f;
            return 1.0f - (u * u * u) * 0.5f;
        }
        case Curve::InQuart: return t * t * t * t;
        case Curve::OutQuart: {
            const float u = 1.0f - t;
            return 1.0f - u * u * u * u;
        }
        case Curve::InOutQuart: {
            if (t < 0.5f) return 8.0f * t * t * t * t;
            const float u = -2.0f * t + 2.0f;
            return 1.0f - (u * u * u * u) * 0.5f;
        }
        case Curve::InQuint: return t * t * t * t * t;
        case Curve::OutQuint: {
            const float u = 1.0f - t;
            return 1.0f - u * u * u * u * u;
        }
        case Curve::InOutQuint: {
            if (t < 0.5f) return 16.0f * t * t * t * t * t;
            const float u = -2.0f * t + 2.0f;
            return 1.0f - (u * u * u * u * u) * 0.5f;
        }
        case Curve::InSine: return 1.0f - std::cos(t * kPi * 0.5f);
        case Curve::OutSine: return std::sin(t * kPi * 0.5f);
        case Curve::InOutSine: return -(std::cos(kPi * t) - 1.0f) * 0.5f;
        case Curve::InCirc: return 1.0f - std::sqrt(1.0f - t * t);
        case Curve::OutCirc: {
            const float u = t - 1.0f;
            return std::sqrt(1.0f - u * u);
        }
        case Curve::InOutCirc:
            if (t < 0.5f) return (1.0f - std::sqrt(1.0f - 4.0f * t * t)) * 0.5f;
            {
                const float u = -2.0f * t + 2.0f;
                return (std::sqrt(1.0f - u * u) + 1.0f) * 0.5f;
            }
        case Curve::InExpo:
            return t <= 0.0f ? 0.0f : std::pow(2.0f, 10.0f * t - 10.0f);
        case Curve::OutExpo:
            return t >= 1.0f ? 1.0f : 1.0f - std::pow(2.0f, -10.0f * t);
        case Curve::InOutExpo:
            if (t <= 0.0f) return 0.0f;
            if (t >= 1.0f) return 1.0f;
            return t < 0.5f ? std::pow(2.0f, 20.0f * t - 10.0f) * 0.5f
                            : (2.0f - std::pow(2.0f, -20.0f * t + 10.0f)) * 0.5f;
        case Curve::InBack: {
            constexpr float c1 = 1.70158f;
            constexpr float c3 = c1 + 1.0f;
            return c3 * t * t * t - c1 * t * t;
        }
        case Curve::OutBack: {
            constexpr float c1 = 1.70158f;
            constexpr float c3 = c1 + 1.0f;
            const float u = t - 1.0f;
            return 1.0f + c3 * u * u * u + c1 * u * u;
        }
        case Curve::InOutBack: {
            constexpr float c2 = 1.70158f * 1.525f;
            if (t < 0.5f) {
                const float u = 2.0f * t;
                return (u * u * ((c2 + 1.0f) * u - c2)) * 0.5f;
            }
            const float u = 2.0f * t - 2.0f;
            return (u * u * ((c2 + 1.0f) * u + c2) + 2.0f) * 0.5f;
        }
        case Curve::InBounce: return detail::in_bounce(t);
        case Curve::OutBounce: return detail::out_bounce(t);
        case Curve::InOutBounce:
            return t < 0.5f ? (1.0f - detail::out_bounce(1.0f - 2.0f * t)) * 0.5f
                            : (1.0f + detail::out_bounce(2.0f * t - 1.0f)) * 0.5f;
        case Curve::InElastic:
            if (t <= 0.0f) return 0.0f;
            if (t >= 1.0f) return 1.0f;
            return -std::pow(2.0f, 10.0f * t - 10.0f) *
                   std::sin((t * 10.0f - 10.75f) * (2.0f * kPi / 3.0f));
        case Curve::OutElastic:
            if (t <= 0.0f) return 0.0f;
            if (t >= 1.0f) return 1.0f;
            return std::pow(2.0f, -10.0f * t) * std::sin((t * 10.0f - 0.75f) * (2.0f * kPi / 3.0f)) + 1.0f;
        case Curve::InOutElastic:
            if (t <= 0.0f) return 0.0f;
            if (t >= 1.0f) return 1.0f;
            if (t < 0.5f) {
                return -(std::pow(2.0f, 20.0f * t - 10.0f) *
                         std::sin((20.0f * t - 11.125f) * (2.0f * kPi / 4.5f))) * 0.5f;
            }
            return (std::pow(2.0f, -20.0f * t + 10.0f) *
                    std::sin((20.0f * t - 11.125f) * (2.0f * kPi / 4.5f))) * 0.5f + 1.0f;
        case Curve::Spring: return detail::damped(t, 6.0f, 4.5f);
        case Curve::Punch: return detail::damped(t, 5.0f, 3.0f);
        case Curve::Count: break;
    }
    return t;
}

// 具名便捷函数（只保留最常用的几条；其余用 eval 按编号取）
inline float linear(float t) noexcept { return eval(Curve::Linear, t); }
inline float in_quad(float t) noexcept { return eval(Curve::InQuad, t); }
inline float out_quad(float t) noexcept { return eval(Curve::OutQuad, t); }
inline float in_out_quad(float t) noexcept { return eval(Curve::InOutQuad, t); }
inline float in_cubic(float t) noexcept { return eval(Curve::InCubic, t); }
inline float out_cubic(float t) noexcept { return eval(Curve::OutCubic, t); }
inline float out_back(float t) noexcept { return eval(Curve::OutBack, t); }

} // namespace alg::easing
