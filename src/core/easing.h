// ============================================================================
//  缓动函数库
//
//  参考 ExDUIR 的 Easing_ex（它有 34 条曲线）。这里先给常用的几条，
//  签名与 易语言 里常见的写法一致：输入进度 0..1 → 输出 0..1。
//  涟漪按钮用的就是 out_cubic（扩张）+ in_cubic（淡出）。
// ============================================================================
#pragma once

namespace alg::easing {

constexpr float clamp01(float t) noexcept { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }

constexpr float linear(float t) noexcept { return clamp01(t); }

constexpr float in_quad(float t) noexcept {
    t = clamp01(t);
    return t * t;
}

constexpr float out_quad(float t) noexcept {
    t = clamp01(t);
    return t * (2.0f - t);
}

constexpr float in_out_quad(float t) noexcept {
    t = clamp01(t);
    return t < 0.5f ? 2.0f * t * t : -1.0f + (4.0f - 2.0f * t) * t;
}

constexpr float in_cubic(float t) noexcept {
    t = clamp01(t);
    return t * t * t;
}

constexpr float out_cubic(float t) noexcept {
    t = clamp01(t);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

/// 回弹（"过冲"感），按钮缩放/弹窗常用
constexpr float out_back(float t) noexcept {
    t = clamp01(t);
    constexpr float c1 = 1.70158f;
    constexpr float c3 = c1 + 1.0f;
    const float u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

} // namespace alg::easing
