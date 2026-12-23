#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace alg::desktop {

struct Rect { int32_t x, y, w, h; };
struct Monitor { Rect bounds, work; bool primary; };
enum class Theme { Unknown, Light, Dark };
enum class Event { ThemeChanged = 1, DisplayChanged, Suspend, Resume, Click, DoubleClick, Context };

using Listener = std::function<void(Event, int, int)>;

std::vector<Monitor> monitors(void* native);
bool get_bounds(void* native, Rect& rect);
bool set_bounds(void* native, Rect rect);
Theme theme(void* native);
bool listen(void* native, Listener listener);
bool set_tray(void* native, const uint8_t* bgra, int width, int height, const char* tooltip);
void remove_tray(void* native);

} // namespace alg::desktop
