#pragma once

#include <algui/algui.h>

// Dock and popups share window placement and deferred close operations.
alg_point algui_dock_client_to_screen(alg_window window, alg_point client);
alg_point algui_dock_screen_to_client(alg_window window, alg_point screen);
bool algui_dock_move_window(alg_window window, alg_point screen_client_origin);
void algui_dock_activate_window(alg_window window);
void algui_dock_raise_window(alg_window window);
bool algui_dock_window_active(alg_window window);
void algui_dock_show_drag_window(alg_window window);
alg_color algui_dock_window_background(alg_window window);
void algui_dock_inherit_window_background(alg_window destination, alg_window source);
void algui_dock_set_close_hook(alg_window window, void (*hook)(alg_window, void*), void* user);
void algui_defer_window_close(alg_window window);
void algui_popup_close_os_window(alg_window window);
