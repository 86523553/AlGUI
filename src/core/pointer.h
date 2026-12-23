// Contact capture and gestures are scoped to one window. Handles survive callback-driven tree changes.
#pragma once
#include "core/event.h"
#include "core/handles.h"
#include <array>

namespace alg {
class Window;
class Widget;

class PointerRouter {
public:
    bool dispatch(Window&, PointerSample);
    void cancel(Window&);
    void tick(Window&, float dt_ms);
    void forget(Handle);
    void stamp(WidgetEventInfo&) const;

private:
    enum class State { Idle, Pending, Raw, Pan, Held, Paired };
    struct Contact {
        State state = State::Idle;
        Handle target{};
        PointerSample start{}, last{};
        double down_ms{};
        float elapsed_ms{};
    };
    std::array<Contact, 16> contacts_{};
    struct Pinch {
        Contact* a{};
        Contact* b{};
        Handle target{};
        float distance{};
    } pinch_;
    struct Tap {
        Handle target{};
        PointerSample sample{};
    } tap_;
    bool dispatching_{};
    bool cancel_pending_{};
    const PointerSample* current_{};

    bool down(Window&, const PointerSample&);
    void update(Window&, Contact&, const PointerSample&);
    void finish(Window&, Contact&, bool cancelled);
    void hold(Window&, Contact&);
    void pair(Window&, Contact&, Contact&);
    void pinch(Window&, WidgetEventKind, const PointerSample&);
    void tap(Window&, Contact&);
    static bool send(Window&, Handle, WidgetEventKind, const PointerSample&,
                     float dx = 0, float dy = 0, float scale = 1);
};
} // namespace alg
