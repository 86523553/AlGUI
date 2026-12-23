#pragma once

#include <algui/algui.h>

#include <cstdint>
#include <cstring>
#include <memory>

namespace algui::extras {

// Register with sizeof(State) bytes of zeroed instance storage. The first word
// remains compatible with state_of(). Only a completed construction publishes it.
template<class State, uint32_t Magic, class Handler>
int32_t control_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                     Handler handle) {
    static_assert(Magic != 0 && alignof(State) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__);
    const auto unhandled = event == ALG_WE_CURSOR_QUERY ? -1 : 0;
    void* raw = alg_widget_user_data(self);
    if (!raw || reinterpret_cast<std::uintptr_t>(raw) % alignof(State)) return unhandled;
    uint32_t stamp;
    std::memcpy(&stamp, raw, sizeof stamp);
    auto* state = static_cast<State*>(raw);
    if (event == ALG_WE_INIT) {
        if (stamp != 0) return 0;
        std::construct_at(state);
        state->magic = Magic;
    } else if (stamp != Magic) {
        return unhandled;
    }
    if (event == ALG_WE_DESTROY) {
        state->magic = 0;
        std::destroy_at(state);
        return 0;
    }
    return handle(self, event, info, state);
}

} // namespace algui::extras
