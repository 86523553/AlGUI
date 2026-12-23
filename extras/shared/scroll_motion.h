#pragma once

#include "viewport.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace algui::extras {

// A viewport consumes finger motion in pixels. Only the unconsumed part of
// each axis continues to the parent, including the frame that hits an edge.
struct ScrollMotion {
    void cancel() noexcept { *this = {}; }

    void observe(alg_widget owner, const Viewport& vp, int event,
                 const alg_widget_event_info& info) {
        switch (event) {
            case ALG_WE_PAN_BEGIN:
                cancel();
                tracking = true;
                device = info.device;
                pointer = info.pointer_id;
                sample_ms = info.timestamp_ms;
                break;
            case ALG_WE_PAN_END:
                end(owner, vp, info);
                break;
            case ALG_WE_CONTACT_DOWN:
                if (!tracking) cancel();
                break;
            case ALG_WE_CONTACT_MOVE:
                // The child can consume an entire sample when the finger reverses.
                // In that case the parent sees no PAN_UPDATE for this frame.
                if (tracking && matches(info)) sample(info.timestamp_ms);
                break;
            case ALG_WE_PAN_CANCEL:
            case ALG_WE_CONTACT_CANCEL:
                if (matches(info)) cancel();
                break;
            case ALG_WE_FOCUS_OUT:
            case ALG_WE_POINTER_DOWN:
            case ALG_WE_WHEEL:
            case ALG_WE_KEY_DOWN:
                cancel();
                break;
        }
    }

    bool update(alg_widget owner, Viewport& vp, const alg_widget_event_info& info) {
        if (!tracking || !matches(info)) return false;
        const float x = consume(vp.x, vp.max_x(), info.dx);
        const float y = consume(vp.y, vp.max_y(), info.dy);
        if (info.remaining_dx) *info.remaining_dx = info.dx + x;
        if (info.remaining_dy) *info.remaining_dy = info.dy + y;

        // The first update follows PAN_BEGIN, which carries the down time.
        if (info.timestamp_ms != sample_ms) sample(info.timestamp_ms);
        if (interval_ms > 0) {
            velocity = {std::clamp(x / interval_ms, -4.0f, 4.0f),
                        std::clamp(y / interval_ms, -4.0f, 4.0f)};
        }
        if (x == 0 && y == 0) return false;
        vp.poke();
        alg_widget_request_frame(owner, 8.0f);
        alg_widget_invalidate(owner);
        return info.dx == -x && info.dy == -y;
    }

    bool tick(Viewport& vp, float dt_ms) {
        if (duration_ms == 0 || !(dt_ms > 0)) return false;
        elapsed_ms = std::min(elapsed_ms + dt_ms, duration_ms);
        // OutQuad starts with slope 2. Half the duration preserves release
        // velocity, and sampling absolute time makes travel frame-rate independent.
        const float t = alg_easing_eval(ALG_EASE_OUT_QUAD, elapsed_ms / duration_ms);
        const float distance = t * duration_ms * 0.5f;
        const float x = vp.x, y = vp.y;
        vp.x = start.x + distance * velocity.x;
        vp.y = start.y + distance * velocity.y;
        vp.clamp();
        const bool moved = x != vp.x || y != vp.y;
        if (elapsed_ms == duration_ms || !moved) cancel();
        if (moved) vp.poke();
        return moved;
    }

private:
    static constexpr uint64_t kPauseMs = 80;
    uint64_t sample_ms = 0;
    float interval_ms = 0;
    int32_t device = 0;
    uint32_t pointer = 0;
    bool tracking = false;
    alg_point velocity{}; // viewport pixels/ms, opposite to finger motion
    alg_point start{};
    float elapsed_ms = 0;
    float duration_ms = 0;

    bool matches(const alg_widget_event_info& info) const noexcept {
        return device == info.device && pointer == info.pointer_id;
    }

    void sample(uint64_t now) noexcept {
        const uint64_t dt = now - sample_ms;
        interval_ms = dt <= kPauseMs ? static_cast<float>(dt) : 0.0f;
        sample_ms = now;
        velocity = {};
    }

    void end(alg_widget owner, const Viewport& vp, const alg_widget_event_info& info) {
        if (!tracking || !matches(info)) return;
        tracking = false;
        const float speed = std::max(std::fabs(velocity.x), std::fabs(velocity.y));
        if (speed < 0.08f || info.timestamp_ms - sample_ms > kPauseMs) return;
        start = {vp.x, vp.y};
        duration_ms = std::clamp(speed * 240.0f, 100.0f, 480.0f);
        alg_widget_request_frame(owner, 8.0f);
    }

    static float consume(float& offset, float limit, float delta) noexcept {
        const float travel = std::clamp(-delta, -offset, limit - offset);
        offset += travel;
        return travel;
    }
};

} // namespace algui::extras
