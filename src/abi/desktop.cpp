#include <algui/algui_desktop.h>
#include "backend/desktop.h"
#include "core/error.h"
#include "core/window.h"

#include <algorithm>
#include <limits>

namespace {
namespace desktop = alg::desktop;

static_assert(static_cast<int>(desktop::Event::ThemeChanged) == ALG_DESKTOP_THEME_CHANGED);
static_assert(static_cast<int>(desktop::Event::DisplayChanged) == ALG_DESKTOP_DISPLAY_CHANGED);
static_assert(static_cast<int>(desktop::Event::Suspend) == ALG_DESKTOP_SUSPEND);
static_assert(static_cast<int>(desktop::Event::Resume) == ALG_DESKTOP_RESUME);
static_assert(static_cast<int>(desktop::Event::Click) == ALG_DESKTOP_TRAY_CLICK);
static_assert(static_cast<int>(desktop::Event::DoubleClick) == ALG_DESKTOP_TRAY_DOUBLE_CLICK);
static_assert(static_cast<int>(desktop::Event::Context) == ALG_DESKTOP_TRAY_CONTEXT);
static_assert(static_cast<int>(desktop::Theme::Unknown) == ALG_THEME_UNKNOWN);
static_assert(static_cast<int>(desktop::Theme::Light) == ALG_THEME_LIGHT);
static_assert(static_cast<int>(desktop::Theme::Dark) == ALG_THEME_DARK);

void* native_window(alg_window handle) {
    auto* w = static_cast<alg::Window*>(alg::window_handles().get(handle, alg::HandleTag::Window));
    return w ? w->native_handle() : nullptr;
}

alg_desktop_rect to_public(desktop::Rect r) {
    return {r.x, r.y, r.w, r.h};
}

// 宽高和坐标可能来自损坏的配置文件。先扩大类型再求交，避免 x + w 溢出。
bool fit(desktop::Rect& rect, const std::vector<desktop::Monitor>& screens) {
    if (rect.w <= 0 || rect.h <= 0) return false;
    desktop::Rect work{};
    int64_t largest = -1;
    double nearest = std::numeric_limits<double>::infinity();
    for (const auto& screen : screens) {
        const auto& r = screen.work;
        if (r.w <= 0 || r.h <= 0) continue;
        const int64_t dx = std::min(int64_t(rect.x) + rect.w, int64_t(r.x) + r.w) - std::max(rect.x, r.x);
        const int64_t dy = std::min(int64_t(rect.y) + rect.h, int64_t(r.y) + r.h) - std::max(rect.y, r.y);
        const int64_t area = std::max<int64_t>(dx, 0) * std::max<int64_t>(dy, 0);
        const double distance = (dx < 0 ? double(dx) * dx : 0) + (dy < 0 ? double(dy) * dy : 0);
        if (area > largest || (area == largest && distance < nearest)) {
            largest = area;
            nearest = distance;
            work = r;
        }
    }
    if (largest < 0) return false;
    rect.w = std::min(rect.w, work.w);
    rect.h = std::min(rect.h, work.h);
    rect.x = std::clamp(rect.x, work.x, work.x + (work.w - rect.w));
    rect.y = std::clamp(rect.y, work.y, work.y + (work.h - rect.h));
    return true;
}
} // namespace

int32_t ALG_CALL alg_window_monitors(alg_window window, alg_monitor_info* out, int32_t capacity) try {
    auto* native = native_window(window);
    if (!native || capacity < 0) return 0;
    const auto screens = desktop::monitors(native);
    const int32_t count = static_cast<int32_t>(screens.size());
    for (int32_t i = 0; out && i < std::min(capacity, count); ++i) {
        const auto& screen = screens[i];
        out[i] = {to_public(screen.bounds), to_public(screen.work), screen.primary ? 1 : 0};
    }
    return count;
} catch (...) { return 0; }

int32_t ALG_CALL alg_window_get_bounds_px(alg_window window, alg_desktop_rect* out) {
    auto* native = native_window(window);
    desktop::Rect rect{};
    if (!native || !out || !desktop::get_bounds(native, rect)) return 0;
    *out = to_public(rect);
    return 1;
}

int32_t ALG_CALL alg_window_restore_bounds(alg_window window, const alg_desktop_rect* saved) try {
    auto* native = native_window(window);
    if (!native) return 0;
    desktop::Rect rect{};
    if (saved) rect = {saved->x, saved->y, saved->w, saved->h};
    else if (!desktop::get_bounds(native, rect)) return 0;
    return fit(rect, desktop::monitors(native)) && desktop::set_bounds(native, rect);
} catch (...) { return 0; }

int32_t ALG_CALL alg_window_system_theme(alg_window window) try {
    auto* native = native_window(window);
    return native ? static_cast<int32_t>(desktop::theme(native)) : ALG_THEME_UNKNOWN;
} catch (...) { return ALG_THEME_UNKNOWN; }

int32_t ALG_CALL alg_window_on_desktop_event(alg_window window, alg_desktop_event_fn fn, void* user) try {
    auto* native = native_window(window);
    if (!native) return 0;
    if (!fn) return desktop::listen(native, {});
    return desktop::listen(native, [window, fn, user](desktop::Event event, int x, int y) {
        if (native_window(window)) alg::invoke_callback("desktop", [&] { fn(window, static_cast<int32_t>(event), x, y, user); });
    });
} catch (...) { return 0; }

int32_t ALG_CALL alg_window_set_tray_icon(alg_window window, const void* bgra,
                                          int32_t width, int32_t height, const char* tooltip_utf8) try {
    auto* native = native_window(window);
    if (!native || !bgra || width <= 0 || width > 256 || height <= 0 || height > 256) return 0;
    return desktop::set_tray(native, static_cast<const uint8_t*>(bgra), width, height,
                             tooltip_utf8 ? tooltip_utf8 : "");
} catch (...) { return 0; }

void ALG_CALL alg_window_remove_tray_icon(alg_window window) {
    if (auto* native = native_window(window)) desktop::remove_tray(native);
}
