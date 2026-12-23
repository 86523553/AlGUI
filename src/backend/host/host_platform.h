#pragma once

#include "backend/backend.h"
#include <functional>

namespace alg {

bool host_compositing(Platform&);
bool host_present(Platform&, void* native, std::function<void(const HostFrame&)> fn);
bool host_back(Platform&, void* native);
WindowCallbacks* host_input_window(Platform&, void* native);
bool host_pointer(Platform&, void* native, const PointerSample& sample);
void host_cancel(Platform&, void* native);

} // namespace alg
