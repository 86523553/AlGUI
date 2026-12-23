// Keep the C ABI linkable when desktop services are excluded.
#include <algui/algui_desktop.h>

extern "C" {
int32_t ALG_CALL alg_window_monitors(alg_window, alg_monitor_info*, int32_t) { return 0; }
int32_t ALG_CALL alg_window_get_bounds_px(alg_window, alg_desktop_rect*) { return 0; }
int32_t ALG_CALL alg_window_restore_bounds(alg_window, const alg_desktop_rect*) { return 0; }
int32_t ALG_CALL alg_window_system_theme(alg_window) { return ALG_THEME_UNKNOWN; }
int32_t ALG_CALL alg_window_on_desktop_event(alg_window, alg_desktop_event_fn, void*) { return 0; }
int32_t ALG_CALL alg_window_set_tray_icon(alg_window, const void*, int32_t, int32_t, const char*) { return 0; }
void ALG_CALL alg_window_remove_tray_icon(alg_window) {}
}
