#include "core/handles.h"
#include "core/error.h"

#include <atomic>

namespace alg {
namespace {
std::atomic<bool> ui_claimed{false};
thread_local unsigned local_engines = 0;

bool may_access_handles(const char* operation) noexcept {
    if (local_engines) return true;
    if (ui_thread_active()) report_error(ErrorCode::wrong_thread, operation);
    return false;
}
} // namespace

bool on_ui_thread() noexcept { return local_engines != 0; }
bool ui_thread_active() noexcept { return ui_claimed.load(std::memory_order_relaxed); }

UiThreadLease::UiThreadLease() noexcept {
    if (!local_engines) {
        bool expected = false;
        if (!ui_claimed.compare_exchange_strong(expected, true, std::memory_order_acquire)) return;
    }
    ++local_engines;
    acquired_ = true;
}

UiThreadLease::~UiThreadLease() {
    // Publish all changes to the shared tables before another thread claims them.
    if (acquired_ && --local_engines == 0) ui_claimed.store(false, std::memory_order_release);
}

Handle HandleTable::alloc(HandleTag tag, void* ptr) {
    if (!may_access_handles("HandleTable::alloc")) return kInvalidHandle;
    uint32_t index = 0;
    if (first_free_) {
        index = first_free_ - 1;
        first_free_ = slots_[index].next_free;
        slots_[index].used = true;
        slots_[index].ptr = ptr;
        slots_[index].tag = static_cast<uint32_t>(tag);
        slots_[index].generation += 1;      // 世代自增：旧句柄就此失效
    } else {
        index = static_cast<uint32_t>(slots_.size());
        if (index + 1 > kIndexMask) return kInvalidHandle;   // 槽位耗尽（不可能到，保险）
        Slot slot;
        slot.tag = static_cast<uint32_t>(tag);
        slot.ptr = ptr;
        slot.used = true;
        slots_.push_back(slot);
    }
    ++alive_;

    const Handle handle = static_cast<Handle>(index + 1) |
                          (static_cast<Handle>(static_cast<uint32_t>(tag)) << kTagShift) |
                          (static_cast<Handle>(slots_[index].generation) << kGenShift);
    return handle;
}

void* HandleTable::get(Handle handle, HandleTag tag) const noexcept {
    if (handle == kInvalidHandle || !may_access_handles("HandleTable::get")) return nullptr;
    const uint32_t index = static_cast<uint32_t>(handle & kIndexMask);
    const uint32_t handle_tag = static_cast<uint32_t>((handle >> kTagShift) & 0xFFu);
    const uint32_t generation = static_cast<uint32_t>(handle >> kGenShift);
    if (index == 0 || index > slots_.size()) return nullptr;
    if (handle_tag != static_cast<uint32_t>(tag)) return nullptr;      // 类型不符

    const Slot& slot = slots_[index - 1];
    if (!slot.used || slot.tag != handle_tag || slot.generation != generation) return nullptr;
    return slot.ptr;
}

void HandleTable::free(Handle handle) noexcept {
    if (handle == kInvalidHandle || !may_access_handles("HandleTable::free")) return;
    const uint32_t index = static_cast<uint32_t>(handle & kIndexMask);
    const uint32_t handle_tag = static_cast<uint32_t>((handle >> kTagShift) & 0xFFu);
    const uint32_t generation = static_cast<uint32_t>(handle >> kGenShift);
    if (index == 0 || index > slots_.size()) return;

    Slot& slot = slots_[index - 1];
    if (!slot.used || slot.tag != handle_tag || slot.generation != generation) return;
#if UINTPTR_MAX < UINT64_MAX
    if (slot.user_token) {
        widget_tokens_.erase(slot.user_token);
        slot.user_token = 0;
    }
#endif
    slot.used = false;
    slot.ptr = nullptr;
    slot.generation += 1;                  // 旧句柄立即永久失效
    // 析构时不分配内存。空闲链与句柄低 24 位一样，用槽位索引加一。
    slot.next_free = first_free_;
    first_free_ = index;
    if (alive_ > 0) --alive_;
}

uintptr_t HandleTable::widget_token(Handle widget) {
    if (!get(widget, HandleTag::Widget)) return 0;
#if UINTPTR_MAX < UINT64_MAX
    auto& id = slots_[(widget & kIndexMask) - 1].user_token;
    if (id) return id;
    // Never recycle an issued token. A late callback must not target a newer widget.
    if (!next_token_) {
        report_error(ErrorCode::unavailable, "widget callback token space exhausted");
        return 0;
    }
    widget_tokens_.emplace(next_token_, widget);
    id = next_token_++;
    return id;
#else
    return static_cast<uintptr_t>(widget);
#endif
}

Handle HandleTable::widget_from_token(uintptr_t token) const noexcept {
    if (!token || !may_access_handles("HandleTable::widget_from_token")) return kInvalidHandle;
#if UINTPTR_MAX < UINT64_MAX
    const auto it = widget_tokens_.find(token);
    return it == widget_tokens_.end() ? kInvalidHandle : it->second;
#else
    return get(token, HandleTag::Widget) ? token : kInvalidHandle;
#endif
}

size_t HandleTable::alive_count() const noexcept {
    return may_access_handles("HandleTable::alive_count") ? alive_ : 0;
}

HandleTable& engine_handles() {
    static HandleTable table;
    return table;
}

HandleTable& window_handles() {
    static HandleTable table;
    return table;
}

HandleTable& widget_handles() {
    static HandleTable table;
    return table;
}

HandleTable& image_handles() {
    static HandleTable table;
    return table;
}

} // namespace alg
