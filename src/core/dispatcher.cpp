#include "core/dispatcher.h"
#include "core/error.h"
#include "backend/backend.h"

#include <algorithm>
#include <climits>
#include <mutex>
#include <unordered_map>

namespace alg {
namespace {
// Keep lookup, enqueue and native wake inside the same critical section as
// detachment. Never call user code while holding it.
std::mutex registry_mutex;
std::unordered_map<Handle, Dispatcher*> dispatchers;
HandleTable timer_handles;
constexpr unsigned batch_size = 64;
}

void Dispatcher::attach(Handle engine, Platform& platform) {
    tasks_ = std::make_unique<std::deque<Task>>();
    owner_thread_ = platform.thread_id();
    std::lock_guard lock(registry_mutex);
    dispatchers.emplace(engine, this);
    engine_ = engine;
    platform_ = &platform;
}

uint32_t Dispatcher::owner_thread(Handle engine) {
    std::lock_guard lock(registry_mutex);
    const auto it = dispatchers.find(engine);
    return it == dispatchers.end() ? 0 : it->second->owner_thread_;
}

void Dispatcher::close() {
    {
        std::lock_guard lock(registry_mutex);
        if (!platform_) return;
        dispatchers.erase(engine_);
        platform_ = nullptr;
    }
    for (const auto& item : timers_) timer_handles.free(item.second.id);
    timers_.clear();
    // A release function may itself destroy the engine. Do not access the
    // dispatcher after calling user code, even when quit precedes run.
    auto canceled = std::move(tasks_);
    for (auto& task : *canceled) {
        if (task.release) invoke_callback("alg_engine_post_ex.release", task.release);
    }
}

bool Dispatcher::post(Handle engine, Callback fn, Callback release) {
    std::lock_guard lock(registry_mutex);
    auto it = dispatchers.find(engine);
    if (it == dispatchers.end()) return false;
    Dispatcher& queue = *it->second;
    auto& tasks = *queue.tasks_;
    tasks.push_back({std::move(fn), std::move(release)});
    if (tasks.size() == 1 && !queue.platform_->wake()) {
        tasks.pop_back();
        return false;
    }
    return true;
}

uint64_t Dispatcher::start_timer(uint32_t delay, uint32_t interval, TimerCallback fn) {
    if (!platform_) return 0;
    // Keep the callback alive if it cancels its own timer. Copying the
    // std::function after extracting the node could allocate on each tick.
    auto callback = std::make_shared<TimerCallback>(std::move(fn));
    auto entry = timers_.emplace(Clock::now() + std::chrono::milliseconds(delay),
                                 Timer{0, std::chrono::milliseconds(interval), std::move(callback)});
    try {
        entry->second.id = timer_handles.alloc(HandleTag::Timer, this);
    } catch (...) {
        timers_.erase(entry);
        throw;
    }
    const auto id = entry->second.id;
    if (!id) timers_.erase(entry);
    return id;
}

bool Dispatcher::cancel_timer(uint64_t id) {
    if (timer_handles.get(id, HandleTag::Timer) != this) return false;
    auto it = std::find_if(timers_.begin(), timers_.end(),
                           [id](const auto& entry) { return entry.second.id == id; });
    if (it == timers_.end()) return false;
    timer_handles.free(id);
    timers_.erase(it);
    return true;
}

int Dispatcher::dispatch() {
    for (unsigned i = 0; i < batch_size; ++i) {
        Task task;
        {
            std::lock_guard lock(registry_mutex);
            if (!tasks_ || tasks_->empty()) break;
            task = std::move(tasks_->front());
            tasks_->pop_front();
        }
        invoke_callback("alg_engine_post", task.fn);
        if (task.release) invoke_callback("alg_engine_post_ex.release", task.release);
    }

    const auto now = Clock::now();
    for (unsigned i = 0; i < batch_size && !timers_.empty(); ++i) {
        if (timers_.begin()->first > now) break;
        auto node = timers_.extract(timers_.begin());
        const auto id = node.mapped().id;
        auto callback = node.mapped().fn;
        const auto interval = node.mapped().interval;
        // Re-arm before invoking so a repeating callback may cancel itself.
        // Skip missed ticks after a stall instead of replaying them in a burst.
        if (interval.count()) {
            node.key() += interval * ((now - node.key()) / interval + 1);
            timers_.insert(std::move(node));
        } else {
            timer_handles.free(id);
        }
        invoke_callback("alg_timer_start", [&] { (*callback)(id); });
    }
    {
        std::lock_guard lock(registry_mutex);
        if (tasks_ && !tasks_->empty()) return 0;
    }
    if (timers_.empty()) return -1;
    const auto remaining = timers_.begin()->first - Clock::now();
    const auto ms = std::chrono::ceil<std::chrono::milliseconds>(remaining).count();
    return static_cast<int>(std::clamp<int64_t>(ms, 0, INT_MAX));
}
} // namespace alg
