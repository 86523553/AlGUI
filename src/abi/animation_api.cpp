#include <algui/algui.h>
#include "core/easing.h"
#include "core/spring.h"

extern "C" {

// 缓动
// 曲线编号必须与内核 alg::easing::Curve 逐个对齐（顺序错位 = 静默画错动画）
static_assert(static_cast<int>(alg::easing::Curve::Linear) == ALG_EASE_LINEAR);
static_assert(static_cast<int>(alg::easing::Curve::InQuad) == ALG_EASE_IN_QUAD);
static_assert(static_cast<int>(alg::easing::Curve::OutQuad) == ALG_EASE_OUT_QUAD);
static_assert(static_cast<int>(alg::easing::Curve::InOutQuad) == ALG_EASE_IN_OUT_QUAD);
static_assert(static_cast<int>(alg::easing::Curve::InCubic) == ALG_EASE_IN_CUBIC);
static_assert(static_cast<int>(alg::easing::Curve::OutCubic) == ALG_EASE_OUT_CUBIC);
static_assert(static_cast<int>(alg::easing::Curve::InOutCubic) == ALG_EASE_IN_OUT_CUBIC);
static_assert(static_cast<int>(alg::easing::Curve::InQuart) == ALG_EASE_IN_QUART);
static_assert(static_cast<int>(alg::easing::Curve::OutQuart) == ALG_EASE_OUT_QUART);
static_assert(static_cast<int>(alg::easing::Curve::InOutQuart) == ALG_EASE_IN_OUT_QUART);
static_assert(static_cast<int>(alg::easing::Curve::InQuint) == ALG_EASE_IN_QUINT);
static_assert(static_cast<int>(alg::easing::Curve::OutQuint) == ALG_EASE_OUT_QUINT);
static_assert(static_cast<int>(alg::easing::Curve::InOutQuint) == ALG_EASE_IN_OUT_QUINT);
static_assert(static_cast<int>(alg::easing::Curve::InSine) == ALG_EASE_IN_SINE);
static_assert(static_cast<int>(alg::easing::Curve::OutSine) == ALG_EASE_OUT_SINE);
static_assert(static_cast<int>(alg::easing::Curve::InOutSine) == ALG_EASE_IN_OUT_SINE);
static_assert(static_cast<int>(alg::easing::Curve::InCirc) == ALG_EASE_IN_CIRC);
static_assert(static_cast<int>(alg::easing::Curve::OutCirc) == ALG_EASE_OUT_CIRC);
static_assert(static_cast<int>(alg::easing::Curve::InOutCirc) == ALG_EASE_IN_OUT_CIRC);
static_assert(static_cast<int>(alg::easing::Curve::InExpo) == ALG_EASE_IN_EXPO);
static_assert(static_cast<int>(alg::easing::Curve::OutExpo) == ALG_EASE_OUT_EXPO);
static_assert(static_cast<int>(alg::easing::Curve::InOutExpo) == ALG_EASE_IN_OUT_EXPO);
static_assert(static_cast<int>(alg::easing::Curve::InBack) == ALG_EASE_IN_BACK);
static_assert(static_cast<int>(alg::easing::Curve::OutBack) == ALG_EASE_OUT_BACK);
static_assert(static_cast<int>(alg::easing::Curve::InOutBack) == ALG_EASE_IN_OUT_BACK);
static_assert(static_cast<int>(alg::easing::Curve::InBounce) == ALG_EASE_IN_BOUNCE);
static_assert(static_cast<int>(alg::easing::Curve::OutBounce) == ALG_EASE_OUT_BOUNCE);
static_assert(static_cast<int>(alg::easing::Curve::InOutBounce) == ALG_EASE_IN_OUT_BOUNCE);
static_assert(static_cast<int>(alg::easing::Curve::InElastic) == ALG_EASE_IN_ELASTIC);
static_assert(static_cast<int>(alg::easing::Curve::OutElastic) == ALG_EASE_OUT_ELASTIC);
static_assert(static_cast<int>(alg::easing::Curve::InOutElastic) == ALG_EASE_IN_OUT_ELASTIC);
static_assert(static_cast<int>(alg::easing::Curve::Spring) == ALG_EASE_SPRING);
static_assert(static_cast<int>(alg::easing::Curve::Punch) == ALG_EASE_PUNCH);
static_assert(static_cast<int>(alg::easing::Curve::Count) == ALG_EASE_CURVE_COUNT);

float ALG_CALL alg_easing_eval(int32_t curve, float t) {
    // 越界编号退回 linear：不崩、也不给一个"看起来像"的随机曲线
    if (curve < 0 || curve >= static_cast<int32_t>(alg::easing::Curve::Count)) {
        return alg::easing::eval(alg::easing::Curve::Linear, t);
    }
    return alg::easing::eval(static_cast<alg::easing::Curve>(curve), t);
}

float ALG_CALL alg_easing_linear(float t)       { return alg::easing::linear(t); }
float ALG_CALL alg_easing_in_cubic(float t)     { return alg::easing::in_cubic(t); }
float ALG_CALL alg_easing_out_cubic(float t)    { return alg::easing::out_cubic(t); }
float ALG_CALL alg_easing_in_out_quad(float t)  { return alg::easing::in_out_quad(t); }
float ALG_CALL alg_easing_out_back(float t)     { return alg::easing::out_back(t); }

// 可打断弹簧
void ALG_CALL alg_spring_init(alg_spring* spring, float initial, float response,
                              float damping_ratio) {
    if (spring == nullptr) return;
    alg::spring::init(*reinterpret_cast<alg::spring::State*>(spring), initial, response,
                      damping_ratio);
}

void ALG_CALL alg_spring_set_target(alg_spring* spring, float target) {
    if (spring == nullptr) return;
    alg::spring::set_target(*reinterpret_cast<alg::spring::State*>(spring), target);
}

void ALG_CALL alg_spring_impulse(alg_spring* spring, float delta_velocity) {
    if (spring == nullptr) return;
    alg::spring::impulse(*reinterpret_cast<alg::spring::State*>(spring), delta_velocity);
}

void ALG_CALL alg_spring_snap(alg_spring* spring, float value) {
    if (spring == nullptr) return;
    alg::spring::snap(*reinterpret_cast<alg::spring::State*>(spring), value);
}

int32_t ALG_CALL alg_spring_step(alg_spring* spring, float dt_ms) {
    if (spring == nullptr) return 0;
    return alg::spring::step(*reinterpret_cast<alg::spring::State*>(spring), dt_ms) ? 1 : 0;
}

int32_t ALG_CALL alg_spring_is_active(const alg_spring* spring) {
    if (spring == nullptr) return 0;
    return alg::spring::is_active(*reinterpret_cast<const alg::spring::State*>(spring)) ? 1 : 0;
}

} // extern "C"
