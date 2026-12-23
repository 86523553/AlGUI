#include "core/pointer.h"
#include "core/widget.h"
#include "core/window.h"
#include <algorithm>
#include <cmath>

namespace alg {
namespace {
using Kind = WidgetEventKind;
constexpr float kSlop = 8;
constexpr uint64_t kHoldMs = 500, kDoubleTapMs = 300;

float distance(const PointerSample& a, const PointerSample& b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}

Widget* resolve(Window& window, Handle h) {
    auto* w = static_cast<Widget*>(widget_handles().get(h, HandleTag::Widget));
    return w && w->window() == &window && !w->destroy_pending() ? w : nullptr;
}

void stamp_sample(WidgetEventInfo& info, const PointerSample& s) {
    info.device = static_cast<int32_t>(s.device);
    info.pointer_id = s.id;
    info.timestamp_ms = s.time_ms;
    info.pressure = s.pressure;
}

float remainder(float rest, float offered) {
    if (!std::isfinite(rest)) return offered;
    return std::clamp(rest, std::min(0.f, offered), std::max(0.f, offered));
}
} // namespace

bool Window::on_pointer(const PointerSample& sample) {
    PointerSample local = sample;
    local.y -= title_height_;
    return inject_pointer(local);
}

bool Window::inject_pointer(const PointerSample& sample) {
    if (destroyed_ || !root_) return false;
    begin_delivery();
    const bool accepted = pointers_.dispatch(*this, sample);
    end_delivery();
    return accepted;
}

void Window::cancel_contacts() {
    if (destroyed_) return;
    begin_delivery();
    pointers_.cancel(*this);
    end_delivery();
}

void PointerRouter::stamp(WidgetEventInfo& info) const {
    if (current_) {
        stamp_sample(info, *current_);
        if (info.kind == Kind::PointerMove) info.button = current_->buttons;
    }
}

bool PointerRouter::send(Window& win, Handle target, Kind kind, const PointerSample& s,
                         float dx, float dy, float scale) {
    bool handled = false;
    for (auto* w = resolve(win, target); w && w->window() == &win; w = w->parent()) {
        if (w->destroy_pending()) break;
        WidgetEventInfo info;
        // A nested recognizer may commit the gesture (e.g. edge navigation).
        // Enclosing scroll views still need a terminal event to stop tracking.
        info.kind = kind == Kind::PanEnd && handled ? Kind::PanCancel : kind;
        stamp_sample(info, s);
        info.x = s.x - w->bounds().x;
        info.y = s.y - w->bounds().y;
        info.button = s.buttons;
        info.scale = scale;
        info.dx = dx;
        info.dy = dy;
        if (kind == Kind::PanUpdate) {
            info.remaining_dx = &dx;
            info.remaining_dy = &dy;
        }
        const bool consumed = w->on_widget_event(info) != 0;
        handled |= consumed;
        if (kind == Kind::PanUpdate) {
            dx = remainder(dx, info.dx);
            dy = remainder(dy, info.dy);
            if (consumed || (dx == 0 && dy == 0)) break;
        }
        if ((kind == Kind::LongPress || kind == Kind::PinchUpdate) && consumed) break;
    }
    return handled;
}

bool PointerRouter::dispatch(Window& win, PointerSample s) {
    if (dispatching_) return false;
    if (!s.time_ms) s.time_ms = static_cast<uint64_t>(Window::now_ms());
    dispatching_ = true;
    bool accepted = true;
    if (s.device == PointerDevice::Mouse) {
        current_ = &s;
        switch (s.phase) {
        case PointerPhase::Down:
            if (s.buttons & MouseButtonRight) win.handle_pointer_down_right(s.x, s.y);
            else win.handle_pointer_down(s.x, s.y);
            break;
        case PointerPhase::Move: win.handle_pointer_move(s.x, s.y, false); break;
        case PointerPhase::Up: win.handle_pointer_up(s.x, s.y); break;
        case PointerPhase::Cancel: win.handle_capture_lost(); break;
        }
        current_ = nullptr;
    } else {
        auto it = std::find_if(contacts_.begin(), contacts_.end(), [&](const Contact& c) {
            return c.state != State::Idle && c.start.id == s.id && c.start.device == s.device;
        });
        if (s.phase == PointerPhase::Down) {
            accepted = it == contacts_.end() && down(win, s);
        } else if (it == contacts_.end() || s.time_ms < it->last.time_ms) {
            accepted = false;
        } else {
            update(win, *it, s);
        }
    }
    dispatching_ = false;
    if (cancel_pending_) cancel(win);
    return accepted;
}

bool PointerRouter::down(Window& win, const PointerSample& s) {
    auto* target = win.root_->hit_test(s.x, s.y);
    if (!target) return false;
    Contact* slot = nullptr;
    Contact* first = nullptr;
    for (auto& c : contacts_) {
        if (!slot && c.state == State::Idle) slot = &c;
        if (c.state == State::Pending || c.state == State::Pan) first = &c;
    }
    if (!slot) return false;
    *slot = {State::Pending, target->handle(), s, s, Window::now_ms()};
    if (send(win, slot->target, Kind::ContactDown, s) || pinch_.a) {
        slot->state = State::Raw;
    } else if (first && first->start.device == s.device) {
        pair(win, *first, *slot);
    } else {
        if (auto* w = resolve(win, slot->target)) w->preview_touch(true);
        // Only a pending contact needs a frame clock for long press.
        win.request_frame(kHoldMs);
    }
    return true;
}

void PointerRouter::pair(Window& win, Contact& a, Contact& b) {
    auto* left = resolve(win, a.target);
    auto* right = resolve(win, b.target);
    if (!left || !right) return;
    Widget* ancestor = left;
    for (; ancestor; ancestor = ancestor->parent()) {
        auto* p = right;
        while (p && p != ancestor) p = p->parent();
        if (p) break;
    }
    if (!ancestor) return;
    left->preview_touch(false);
    right->preview_touch(false);
    if (a.state == State::Pan) send(win, a.target, Kind::PanCancel, a.last);
    a.state = b.state = State::Paired;
    tap_ = {};
    pinch_ = {&a, &b, ancestor->handle(), distance(a.last, b.last)};
    pinch(win, Kind::PinchBegin, b.last);
}

void PointerRouter::pinch(Window& win, Kind kind, const PointerSample& s) {
    const auto& a = pinch_.a->last;
    const auto& b = pinch_.b->last;
    PointerSample center = s;
    center.x = (a.x + b.x) * .5f;
    center.y = (a.y + b.y) * .5f;
    const float d = distance(a, b);
    if (pinch_.distance < 1) pinch_.distance = d;
    send(win, pinch_.target, kind, center, 0, 0, pinch_.distance < 1 ? 1 : d / pinch_.distance);
}

void PointerRouter::update(Window& win, Contact& c, const PointerSample& s) {
    const auto previous = c.last;
    c.last = s;
    if (s.phase == PointerPhase::Cancel) {
        finish(win, c, true);
        return;
    }
    const bool moved = (s.x != previous.x || s.y != previous.y);
    if (s.phase == PointerPhase::Move || moved) send(win, c.target, Kind::ContactMove, s);
    if (cancel_pending_) return;
    if (c.state == State::Paired) {
        if (moved) pinch(win, Kind::PinchUpdate, s);
    } else if (c.state == State::Pending || c.state == State::Pan) {
        const bool begin = c.state == State::Pending && distance(c.start, s) >= kSlop;
        if (begin) {
            if (auto* w = resolve(win, c.target)) w->preview_touch(false);
            c.state = State::Pan;
            tap_ = {};
            send(win, c.target, Kind::PanBegin, c.start);
        }
        if (c.state == State::Pan && moved && !cancel_pending_) {
            const auto& origin = begin ? c.start : previous;
            send(win, c.target, Kind::PanUpdate, s, s.x - origin.x, s.y - origin.y);
        }
        if (c.state == State::Pending && s.time_ms - c.start.time_ms >= kHoldMs) hold(win, c);
    }
    if (s.phase == PointerPhase::Up) finish(win, c, cancel_pending_);
}

void PointerRouter::finish(Window& win, Contact& c, bool cancelled) {
    if (c.state == State::Pending || c.state == State::Held) {
        if (auto* w = resolve(win, c.target)) w->preview_touch(false);
    }
    if (c.state == State::Pan) {
        send(win, c.target, cancelled ? Kind::PanCancel : Kind::PanEnd, c.last);
    } else if (c.state == State::Paired) {
        pinch(win, cancelled ? Kind::PinchCancel : Kind::PinchEnd, c.last);
        // The remaining finger belongs to the previous gesture, never a new tap.
        if (pinch_.a) pinch_.a->state = pinch_.b->state = State::Raw;
        pinch_ = {};
    }
    send(win, c.target, cancelled ? Kind::ContactCancel : Kind::ContactUp, c.last);
    if (!cancelled && !cancel_pending_ && c.state == State::Pending) tap(win, c);
    c = {};
}

void PointerRouter::tap(Window& win, Contact& c) {
    const auto& s = c.last;
    auto* target = resolve(win, c.target);
    if (!target || win.pressed_ || win.root_->hit_test(s.x, s.y) != target) return;
    const bool twice = tap_.target == c.target && s.device == tap_.sample.device &&
        s.time_ms >= tap_.sample.time_ms && s.time_ms - tap_.sample.time_ms <= kDoubleTapMs &&
        distance(s, tap_.sample) <= kSlop;
    tap_ = twice ? Tap{} : Tap{c.target, s};
    current_ = &s;
    win.pointer_x_ = s.x;
    win.pointer_y_ = s.y;
    win.handle_pointer_down(s.x, s.y);
    if (twice && !cancel_pending_ && resolve(win, c.target) == target)
        win.handle_pointer_double_click(s.x, s.y);
    if (cancel_pending_) win.handle_capture_lost();
    else win.handle_pointer_up(s.x, s.y);
    current_ = nullptr;
}

void PointerRouter::hold(Window& win, Contact& c) {
    c.state = State::Held;
    tap_ = {};
    PointerSample sample = c.last;
    sample.time_ms = std::max(sample.time_ms, c.start.time_ms + kHoldMs);
    send(win, c.target, Kind::LongPress, sample);
}

void PointerRouter::tick(Window& win, float dt_ms) {
    if (dispatching_) return;
    dispatching_ = true;
    for (auto& c : contacts_) {
        if (c.state != State::Pending) continue;
        // Native frame intervals can include time preceding the contact.
        if (dt_ms < 0) c.elapsed_ms = static_cast<float>(Window::now_ms() - c.down_ms);
        else c.elapsed_ms += dt_ms;
        if (c.elapsed_ms >= kHoldMs) hold(win, c);
        else win.request_frame(kHoldMs - c.elapsed_ms);
    }
    dispatching_ = false;
    if (cancel_pending_) cancel(win);
}

void PointerRouter::cancel(Window& win) {
    if (dispatching_) {
        cancel_pending_ = true;
        return;
    }
    dispatching_ = true;
    for (auto& c : contacts_) if (c.state != State::Idle) finish(win, c, true);
    tap_ = {};
    dispatching_ = cancel_pending_ = false;
}

void PointerRouter::forget(Handle h) {
    if (tap_.target == h) tap_ = {};
    for (auto& c : contacts_) {
        if (c.target != h) continue;
        if (c.state == State::Paired) {
            pinch_.a->state = pinch_.b->state = State::Raw;
            pinch_ = {};
        }
        c = {};
    }
}
} // namespace alg
