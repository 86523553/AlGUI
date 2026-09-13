#include "core/handles.h"

namespace alg {

Handle HandleTable::alloc(HandleTag tag, void* ptr) {
    uint32_t index = 0;
    if (!free_slots_.empty()) {
        index = free_slots_.back();
        free_slots_.pop_back();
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

void* HandleTable::get(Handle handle, HandleTag tag) const {
    if (handle == kInvalidHandle) return nullptr;
    const uint32_t index = static_cast<uint32_t>(handle & kIndexMask);
    const uint32_t handle_tag = static_cast<uint32_t>((handle >> kTagShift) & 0xFFu);
    const uint32_t generation = static_cast<uint32_t>(handle >> kGenShift);
    if (index == 0 || index > slots_.size()) return nullptr;
    if (handle_tag != static_cast<uint32_t>(tag)) return nullptr;      // 类型不符

    const Slot& slot = slots_[index - 1];
    if (!slot.used || slot.generation != generation) return nullptr;    // 已释放 / 世代过期
    return slot.ptr;
}

void HandleTable::free(Handle handle) {
    if (handle == kInvalidHandle) return;
    const uint32_t index = static_cast<uint32_t>(handle & kIndexMask);
    if (index == 0 || index > slots_.size()) return;

    Slot& slot = slots_[index - 1];
    if (!slot.used) return;
    slot.used = false;
    slot.ptr = nullptr;
    slot.generation += 1;                  // 旧句柄立即永久失效
    free_slots_.push_back(index - 1);
    if (alive_ > 0) --alive_;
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
