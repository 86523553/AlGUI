
//  可打断阻尼弹簧物理求解器（Retargetable Damped Harmonic Oscillator）
//
//  设计目标：
//    * 帧率无关的解析解（Closed-form Analytical Solution）：无论 dt 是 4ms (240Hz)、
//      16.6ms (60Hz) 还是卡顿后的 100ms，都不会像显式欧拉那样发散爆炸，轨迹严格一致。
//    * 随时可打断（Retargetable）：动画中途修改 target 时保留当前 value 与 velocity，
//      自然平滑转弯（UIKit / SwiftUI / DawnUI 同款弹簧手感）。
//    * 零平台依赖、纯数学运算，Skia / D2D 后端共用。

#pragma once

#include <algorithm>
#include <cmath>

namespace alg::spring {

constexpr double kTwoPi = 6.28318530717958647692;

/// 与公共 C ABI `alg_spring` 内存布局逐字段一致（ABI 层用 static_assert 钉死）。
struct State {
    float value         = 0.0f;
    float velocity      = 0.0f;
    float target        = 0.0f;
    float response      = 0.35f;   ///< 响应周期（秒），越小越紧致；自然角频率 ω = 2π / response
    float damping_ratio = 0.75f;   ///< 阻尼比 ζ（<1 欠阻尼过冲，=1 临界阻尼，>1 过阻尼）
    float rest_epsilon  = 0.001f;  ///< 静止收敛阈值
};

inline double effective_omega(const State& s) noexcept {
    const double resp = (std::isfinite(s.response) && s.response > 1e-4f)
                            ? static_cast<double>(s.response)
                            : 0.35;
    return kTwoPi / resp;
}

inline double effective_zeta(const State& s) noexcept {
    if (!std::isfinite(s.damping_ratio) || s.damping_ratio < 0.0f) return 0.75;
    return static_cast<double>(s.damping_ratio);
}

inline double effective_epsilon(const State& s) noexcept {
    if (!std::isfinite(s.rest_epsilon) || s.rest_epsilon <= 0.0f) return 1e-3;
    return static_cast<double>(s.rest_epsilon);
}

inline void init(State& s, float initial, float response, float damping_ratio) noexcept {
    s.value = initial;
    s.velocity = 0.0f;
    s.target = initial;
    s.response = (std::isfinite(response) && response > 1e-4f) ? response : 0.35f;
    s.damping_ratio = (std::isfinite(damping_ratio) && damping_ratio >= 0.0f) ? damping_ratio : 0.75f;
    s.rest_epsilon = 0.001f;
}

inline void set_target(State& s, float target) noexcept {
    if (std::isfinite(target)) s.target = target;
}

inline void impulse(State& s, float delta_velocity) noexcept {
    if (std::isfinite(delta_velocity)) s.velocity += delta_velocity;
}

inline void snap(State& s, float value) noexcept {
    if (!std::isfinite(value)) return;
    s.value = value;
    s.target = value;
    s.velocity = 0.0f;
}

inline bool is_active(const State& s) noexcept {
    const double eps = effective_epsilon(s);
    const double omega = effective_omega(s);
    const double dx = std::fabs(static_cast<double>(s.value) - static_cast<double>(s.target));
    const double dv = std::fabs(static_cast<double>(s.velocity));
    return dx > eps || dv > eps * std::max(omega, 1.0);
}

/// 推进弹簧 dt_ms 毫秒。返回 true 表示仍在运动（需继续请求下一帧），false 表示已静止收敛。
inline bool step(State& s, float dt_ms) noexcept {
    if (!std::isfinite(s.value) || !std::isfinite(s.target) || !std::isfinite(s.velocity)) {
        s.value = std::isfinite(s.target) ? s.target : 0.0f;
        s.target = s.value;
        s.velocity = 0.0f;
        return false;
    }
    if (!is_active(s)) {
        s.value = s.target;
        s.velocity = 0.0f;
        return false;
    }
    if (!std::isfinite(dt_ms) || dt_ms <= 0.0f) {
        return true;
    }

    const double t = static_cast<double>(dt_ms) * 0.001;
    const double omega = effective_omega(s);
    const double zeta = effective_zeta(s);
    const double eps = effective_epsilon(s);

    const double x0 = static_cast<double>(s.value) - static_cast<double>(s.target);
    const double v0 = static_cast<double>(s.velocity);
    double x = 0.0;
    double v = 0.0;

    if (zeta < 1.0 - 1e-4) {
        // 欠阻尼（有弹性过冲）
        const double wd = omega * std::sqrt(std::max(0.0, 1.0 - zeta * zeta));
        const double decay = std::exp(-zeta * omega * t);
        const double c = std::cos(wd * t);
        const double sn = std::sin(wd * t);
        const double A = x0;
        const double B = (v0 + zeta * omega * x0) / wd;
        x = decay * (A * c + B * sn);
        v = decay * ((B * wd - A * zeta * omega) * c - (A * wd + B * zeta * omega) * sn);
    } else if (zeta <= 1.0 + 1e-4) {
        // 临界阻尼（最快无过冲收敛）
        const double decay = std::exp(-omega * t);
        const double A = x0;
        const double B = v0 + omega * x0;
        x = decay * (A + B * t);
        v = decay * (B - omega * (A + B * t));
    } else {
        // 过阻尼（无过冲黏滞收敛）
        const double rad = omega * std::sqrt(zeta * zeta - 1.0);
        const double r1 = -zeta * omega + rad;
        const double r2 = -zeta * omega - rad;
        const double c1 = (v0 - r2 * x0) / (r1 - r2);
        const double c2 = x0 - c1;
        const double e1 = std::exp(r1 * t);
        const double e2 = std::exp(r2 * t);
        x = c1 * e1 + c2 * e2;
        v = c1 * r1 * e1 + c2 * r2 * e2;
    }

    s.value = static_cast<float>(static_cast<double>(s.target) + x);
    s.velocity = static_cast<float>(v);

    // 仅当阻尼 > 0 时才检查静止吸附；zeta == 0 是无阻尼永动谐振子，允许持续振荡
    if (zeta > 1e-6 && std::fabs(x) <= eps && std::fabs(v) <= eps * std::max(omega, 1.0)) {
        s.value = s.target;
        s.velocity = 0.0f;
        return false;
    }
    return true;
}

} // namespace alg::spring
