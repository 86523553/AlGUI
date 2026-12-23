#pragma once

#include "core/types.h"

#include <cstddef>

namespace alg {

struct NativeHandle;

// X11 windows acquire a display and an XID only when first shown.
NativeHandle x11_window_handle(void* native_window);

// Upload the dirty region of a premultiplied BGRA raster to an X11 window.
void present_x11_bgra(void* native_window, const void* pixels, int width, int height,
                      size_t row_bytes, const RectF& region);

} // namespace alg
