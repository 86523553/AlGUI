#pragma once

#include "core/handles.h"

#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>

namespace alg {

class Platform;

// Workers use only post() and owner_thread(). Both use the synchronized
// registry, never the UI thread's handle tables.
class Dispatcher {
public:
    using Callback = std::function<void()>;
    using TimerCallback = std::function<void(uint64_t)>;

    void attach(Handle engine, Platform& platform);
    void close();
    bool attached() const noexcept { return platform_ != nullptr; }
    static uint32_t owner_thread(Handle engine);
    static bool post(Handle engine, Callback fn, Callback release);
    uint64_t start_timer(uint32_t delay, uint32_t interval, TimerCallback fn);
    bool cancel_timer(uint64_t id);

    // Run a bounded batch, then return milliseconds to the next deadline.
    // -1 lets the platform sleep until its next native event.
    int dispatch();
    bool running = false;
    bool destroy_requested = false;

private:
    using Clock = std::chrono::steady_clock;
    struct Task { Callback fn, release; };
    struct Timer {
        uint64_t id;
        std::chrono::milliseconds interval;
        std::shared_ptr<TimerCallback> fn;
    };
    Handle engine_ = 0;
    uint32_t owner_thread_ = 0;
    Platform* platform_ = nullptr;
    // Detaching the queue must not allocate, even when deque's move can throw.
    std::unique_ptr<std::deque<Task>> tasks_;
    std::multimap<Clock::time_point, Timer> timers_;
};

} // namespace alg
