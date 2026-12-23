#pragma once

#include "backend/desktop.h"
#include <X11/Xlib.h>
#include <memory>
#include <poll.h>

namespace alg::desktop {

// 与 X11Platform 共享 Display 和消息泵。桌面服务在首次使用时才连接。
struct X11Desktop {
    struct State;
    Display* display = nullptr;
#if ALGUI_DESKTOP_SERVICES
    std::unique_ptr<State> state;
    X11Desktop();
    ~X11Desktop();
    State& ensure();
    void reset();
    void forget(void* native);
    bool dispatch(XEvent& event);
    void pump();
    pollfd system_events() const;
    pollfd user_events() const;
#else
    void reset() {}
    void forget(void*) {}
    bool dispatch(XEvent&) { return false; }
    void pump() {}
    pollfd system_events() const { return {-1, 0, 0}; }
    pollfd user_events() const { return {-1, 0, 0}; }
#endif
};

X11Desktop& desktop_for(void* native);
void present_icon(Display* display, ::Window id, const uint8_t* bgra, int width, int height);
} // namespace alg::desktop
