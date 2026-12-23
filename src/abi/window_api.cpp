#include "access.h"
#include "backend/backend.h"
#ifdef ALGUI_HOSTED
#include "backend/host/host_platform.h"
#endif
#include <algui/algui_popup.h>
#include "../../extras/extras_components.h"
#include "core/engine.h"
#include "core/widget.h"
#include "core/window.h"
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

using namespace algui::abi;

static alg_host_frame public_frame(const alg::HostFrame& f) {
    return {f.bgra, f.width, f.height, f.stride, f.serial,
            {f.dirty.x, f.dirty.y, f.dirty.w, f.dirty.h}};
}

extern "C" {

// 窗口
alg_window ALG_CALL alg_window_create(alg_engine engine, const alg_window_desc* desc) {
    alg::Engine* e = as_engine(engine);
    if (!e) return 0;
    const size_t min_desc_size = offsetof(alg_window_desc, flags) + sizeof(desc->flags);
    if (desc != nullptr && desc->struct_size != 0 && desc->struct_size < min_desc_size) {
        set_global_error("alg_window_create: struct_size 过小");
        return 0;
    }

    alg::WindowDesc window{};
    if (desc != nullptr) {
        if (desc->title_utf8 != nullptr) window.title_utf8 = desc->title_utf8;
        if (desc->width > 0) window.width = desc->width;
        if (desc->height > 0) window.height = desc->height;
        window.popup = (desc->flags & ALG_WINDOW_POPUP) != 0;
        window.touch_input = (desc->flags & ALG_WINDOW_TOUCH_INPUT) != 0;
        window.frameless = ((desc->flags & ALG_WINDOW_FRAMELESS) != 0) || window.popup;
        window.modal = ((desc->flags & ALG_WINDOW_MODAL) != 0) && !window.popup;
        if (window.popup || ((desc->flags & ALG_WINDOW_FIXED_SIZE) != 0)) {
            window.resizable = false;
        }
        const bool has_owner_field =
            (desc->struct_size == 0 ||
             desc->struct_size >= offsetof(alg_window_desc, owner) + sizeof(desc->owner));
        if (has_owner_field && desc->owner != 0) {
            window.owner = as_window(desc->owner);
        }
    }
#ifdef ALGUI_HOSTED
    if (alg::host_compositing(e->platform()) && window.modal) {
        window.resizable = false;
        window.touch_input = true;
    } else {
        window.frameless = true;
    }
#endif
    alg::Window* win = e->create_window(window);
    if (win) win->set_caption_tooltip([](alg::Widget& button, const char* text, bool dismiss) {
        auto& engine_ref = button.window()->engine();
        if (text && !dismiss && !engine_ref.find_widget_class(ALGUI_CLASS_TOOLTIP))
            algui_tooltip_ctl_register_self(engine_handle(&engine_ref));
        algui_caption_tooltip_update(widget_handle(&button), text, dismiss);
    });
    return window_handle(win);
}

int32_t ALG_CALL alg_host_resize(alg_window window, int32_t width, int32_t height, float scale) {
    auto* w = as_window(window);
    if (!w) return 0;
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384 ||
        width * height > 16777216 || !(scale >= 0.5f && scale <= 4.0f)) {
        alg::report_error(alg::ErrorCode::invalid_argument, "alg_host_resize");
        return 0;
    }
    return w->resize_host({width / scale, height / scale}, scale);
}

int32_t ALG_CALL alg_host_get_frame(alg_window window, alg_host_frame* out) {
    if (!out) return 0;
    *out = {};
    auto* w = as_window(window);
    if (!w || !w->native_handle()) return 0;
    const auto f = w->engine().platform().host_frame(w->native_handle());
    if (!f.bgra) return 0;
    *out = public_frame(f);
    return 1;
}

int32_t ALG_CALL alg_host_set_present(alg_window window, alg_host_present_fn fn, void* user) {
#ifdef ALGUI_HOSTED
    auto* w = as_window(window);
    if (!w || !w->native_handle()) return 0;
    auto& platform = w->engine().platform();
    if (!fn) return alg::host_present(platform, w->native_handle(), {});
    return alg::host_present(platform, w->native_handle(), [fn, user](const alg::HostFrame& f) {
        const auto frame = public_frame(f);
        fn(&frame, user);
    });
#else
    (void)window; (void)fn; (void)user;
    return 0;
#endif
}

int32_t ALG_CALL alg_host_back(alg_window window) {
#ifdef ALGUI_HOSTED
    auto* w = as_window(window);
    return w && w->native_handle() && alg::host_back(w->engine().platform(), w->native_handle());
#else
    (void)window;
    return 0;
#endif
}

alg_window ALG_CALL alg_host_input_window(alg_window root) {
#ifdef ALGUI_HOSTED
    auto* w = as_window(root);
    if (!w || !w->native_handle()) return 0;
    auto* target = alg::host_input_window(w->engine().platform(), w->native_handle());
    return window_handle(dynamic_cast<alg::Window*>(target));
#else
    (void)root;
    return 0;
#endif
}

// 无边框窗口（自绘标题栏）
void ALG_CALL alg_window_set_drag_band(alg_window window, const alg_rect* band) {
    if (alg::Window* w = as_window(window)) {
        w->set_drag_band(band != nullptr ? to_rect(*band) : alg::RectF{});
    }
}

void ALG_CALL alg_window_set_resize_border(alg_window window, int32_t pixels) {
    if (alg::Window* w = as_window(window)) w->set_resize_border(pixels);
}

void ALG_CALL alg_window_minimize(alg_window window) {
    if (alg::Window* w = as_window(window)) w->minimize();
}

void ALG_CALL alg_window_toggle_maximize(alg_window window) {
    if (alg::Window* w = as_window(window)) w->toggle_maximize();
}

int ALG_CALL alg_window_is_maximized(alg_window window) {
    alg::Window* w = as_window(window);
    return w != nullptr && w->is_maximized() ? 1 : 0;
}

void ALG_CALL alg_window_request_close(alg_window window) {
    if (alg::Window* w = as_window(window)) w->request_close();
}

alg_widget ALG_CALL alg_window_title_custom_slot(alg_window window, float width) {
    auto* w = as_window(window);
    return w ? widget_handle(w->title_custom_slot(width)) : 0;
}

alg_widget ALG_CALL alg_window_title_part(alg_window window, int32_t part) {
    auto* w = as_window(window);
    return w ? widget_handle(w->title_part(part)) : 0;
}

void ALG_CALL alg_window_set_background_color(alg_window window, alg_color color) {
    if (alg::Window* w = as_window(window)) {
        w->set_background(alg::Color{color.r, color.g, color.b, color.a});
    }
}

void ALG_CALL alg_window_set_topmost(alg_window window, int topmost) {
    if (alg::Window* w = as_window(window)) w->set_topmost(topmost != 0);
}

int ALG_CALL alg_window_toggle_topmost(alg_window window) {
    alg::Window* w = as_window(window);
    return w != nullptr && w->toggle_topmost() ? 1 : 0;
}

void ALG_CALL alg_window_show(alg_window window) {
    if (alg::Window* w = as_window(window)) w->show();
}

void ALG_CALL alg_window_destroy(alg_window window) {
    if (alg::Window* w = as_window(window)) {
        // 事件派发期间绝不原位析构当前窗口（避免 delete this 造成 UAF），交由引擎安全点延后回收
        if (w->in_delivery()) {
            w->engine().on_window_close(w);
            return;
        }
        w->engine().destroy_window(w);
    }
}

alg_widget ALG_CALL alg_window_root(alg_window window) {
    alg::Window* w = as_window(window);
    return w == 0 ? 0 : widget_handle(&w->root());
}

alg_size ALG_CALL alg_window_client_size(alg_window window) {
    alg::Window* w = as_window(window);
    if (w == nullptr) return alg_size{0.0f, 0.0f};
    const alg::SizeF s = w->client_size();
    return alg_size{s.w, s.h};
}

float ALG_CALL alg_window_dpi_scale(alg_window window) {
    alg::Window* w = as_window(window);
    return w == nullptr ? 1.0f : w->dpi_scale();
}

void ALG_CALL alg_window_inject_dpi_scale(alg_window window, float scale) {
    if (alg::Window* w = as_window(window)) w->inject_dpi_scale(scale);
}

void ALG_CALL alg_window_on_resize(alg_window window, alg_window_resize_fn fn, void* user) {
    if (alg::Window* w = as_window(window)) {
        if (fn != nullptr) {
            w->set_resize_hook([window, fn, user](float width, float height) {
                alg::invoke_callback("resize", [&] { return fn(window, width, height, user); });
            });
        } else {
            w->set_resize_hook(nullptr);
        }
    }
}

void ALG_CALL alg_window_inject_resize(alg_window window, int32_t width, int32_t height) {
    if (alg::Window* w = as_window(window)) w->inject_resize(width, height);
}

int ALG_CALL alg_window_is_active(alg_window window) {
    const alg::Window* w = as_window(window);
    return w && w->is_active();
}

void ALG_CALL alg_window_on_activate(alg_window window, alg_window_activate_fn fn, void* user) {
    if (alg::Window* w = as_window(window)) {
        if (fn != nullptr) {
            w->set_activate_hook([window, fn, user](bool active) {
                alg::invoke_callback("active", [&] { return fn(window, active ? 1 : 0, user); });
            });
        } else {
            w->set_activate_hook(nullptr);
        }
    }
}

void ALG_CALL alg_window_inject_activate(alg_window window, int32_t active) {
    if (alg::Window* w = as_window(window)) w->inject_activate(active != 0);
}

void ALG_CALL alg_window_on_close_request(alg_window window, alg_window_close_request_fn fn, void* user) {
    if (alg::Window* w = as_window(window)) {
        if (fn != nullptr) {
            w->set_close_request_hook([window, fn, user]() { return alg::invoke_callback("close_request", [&] { return fn(window, user) != 0; }); });
        } else {
            w->set_close_request_hook(nullptr);
        }
    }
}

void ALG_CALL alg_window_on_close(alg_window window, alg_window_close_fn fn, void* user) {
    if (alg::Window* w = as_window(window)) {
        if (fn != nullptr) {
            w->set_close_hook([window, fn, user]() { alg::invoke_callback("close", [&] { fn(window, user); }); });
        } else {
            w->set_close_hook(nullptr);
        }
    }
}

void ALG_CALL alg_window_set_accelerators(alg_window win, const alg_accel_entry* entries,
                                          int32_t count) {
    try {
        alg::Window* w = as_window(win);
        if (w == nullptr) return;
        if (entries == nullptr || count <= 0) {
            w->clear_accelerators();
            return;
        }
        std::vector<alg::AccelEntry> list;
        list.reserve(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i) {
            int32_t raw_key = entries[i].key;
            if (raw_key < ALG_KEY_NONE || raw_key > ALG_KEY_MENU) raw_key = ALG_KEY_NONE;
            alg::AccelEntry e{};
            e.command_id = entries[i].command_id;
            e.key = static_cast<alg::Key>(raw_key);
            e.key_code = entries[i].key_code;
            e.flags = entries[i].flags;
            list.push_back(e);
        }
        w->set_accelerators(list.data(), list.size());
    } catch (...) {
        set_global_error("alg_window_set_accelerators 异常");
    }
}

void ALG_CALL alg_window_clear_accelerators(alg_window win) {
    if (alg::Window* w = as_window(win)) w->clear_accelerators();
}

void ALG_CALL alg_window_on_command(alg_window win, alg_command_fn fn, void* user) {
    if (alg::Window* w = as_window(win)) {
        if (fn != nullptr) {
            w->set_command_hook([win, fn, user](uint32_t command_id) -> bool {
                return alg::invoke_callback("command", [&] { return fn(win, command_id, user); }) != 0;
            });
        } else {
            w->set_command_hook(nullptr);
        }
    }
}

int32_t ALG_CALL alg_accel_normalize_key_code(int32_t raw_key_code) {
    return alg::Window::normalize_raw_key_code(raw_key_code);
}

int32_t ALG_CALL alg_accel_format_hint(const alg_accel_entry* entry, char* buf, int32_t cap) {
    if (entry == nullptr) {
        if (buf != nullptr && cap > 0) buf[0] = '\0';
        return 0;
    }
    try {
        int32_t raw_key = entry->key;
        if (raw_key < ALG_KEY_NONE || raw_key > ALG_KEY_MENU) raw_key = ALG_KEY_NONE;
        alg::AccelEntry e{};
        e.command_id = entry->command_id;
        e.key = static_cast<alg::Key>(raw_key);
        e.key_code = entry->key_code;
        e.flags = entry->flags;
        const std::string text = alg::Window::format_accel_hint(e);
        const int32_t n = static_cast<int32_t>(text.size());
        if (buf != nullptr && cap > 0) {
            const int32_t copy = (n < cap) ? n : (cap - 1);
            if (copy > 0) std::memcpy(buf, text.data(), static_cast<size_t>(copy));
            buf[copy] = '\0';
        }
        return n;
    } catch (...) {
        if (buf != nullptr && cap > 0) buf[0] = '\0';
        set_global_error("alg_accel_format_hint 异常");
        return 0;
    }
}

void ALG_CALL alg_window_invalidate(alg_window window) {
    if (alg::Window* w = as_window(window)) w->invalidate();
}

int ALG_CALL alg_window_render_to_png(alg_window window, const char* path_utf8,
                                     int32_t width, int32_t height) {
    alg::Window* w = as_window(window);
    if (w == nullptr || path_utf8 == nullptr) return 0;
    try {
        return w->render_offscreen_png(path_utf8, width, height) ? 1 : 0;
    } catch (...) {
        set_global_error("alg_window_render_to_png 异常");
        return 0;
    }
}

int32_t ALG_CALL alg_window_inject_pointer(alg_window window, const alg_pointer_event* event) {
    auto* w = as_window(window);
    if (!w || !event || event->struct_size < sizeof(alg_pointer_event) ||
        event->device < ALG_POINTER_MOUSE || event->device > ALG_POINTER_PEN ||
        event->phase < ALG_POINTER_DOWN || event->phase > ALG_POINTER_CANCEL ||
        !std::isfinite(event->x) || !std::isfinite(event->y) ||
        !std::isfinite(event->pressure) || event->pressure < 0 || event->pressure > 1) return 0;
    const alg::PointerSample sample{static_cast<alg::PointerDevice>(event->device),
                          static_cast<alg::PointerPhase>(event->phase), event->pointer_id,
                          event->x, event->y, event->pressure, event->buttons, event->timestamp_ms};
#ifdef ALGUI_HOSTED
    return w->native_handle() && alg::host_pointer(w->engine().platform(), w->native_handle(), sample);
#else
    return w->inject_pointer(sample);
#endif
}

void ALG_CALL alg_window_cancel_contacts(alg_window window) {
    if (auto* w = as_window(window)) {
#ifdef ALGUI_HOSTED
        if (w->native_handle()) alg::host_cancel(w->engine().platform(), w->native_handle());
#else
        w->cancel_contacts();
#endif
    }
}

void ALG_CALL alg_window_inject_mouse(alg_window window, int32_t evt, float x, float y) {
    if (alg::Window* w = as_window(window)) w->inject_mouse(evt, x, y);
}

void ALG_CALL alg_window_inject_mouse_ex(alg_window window, int32_t evt, float x, float y,
                                        int32_t shift, int32_t ctrl, int32_t alt) {
    if (alg::Window* w = as_window(window)) {
        w->inject_mouse_ex(evt, x, y, shift != 0, ctrl != 0, alt != 0);
    }
}

void ALG_CALL alg_window_inject_double_click(alg_window window, float x, float y) {
    if (alg::Window* w = as_window(window)) w->inject_double_click(x, y);
}

alg_widget ALG_CALL alg_window_focused_widget(alg_window window) {
    alg::Window* win = as_window(window);
    if (win == 0) return 0;
    return widget_handle(win->focused());
}

int32_t ALG_CALL alg_window_cursor_at(alg_window window, float x, float y) {
    alg::Window* w = as_window(window);
    if (w == nullptr) return ALG_CURSOR_ARROW;
    return w->cursor_at(x, y);
}

void ALG_CALL alg_window_inject_right_click(alg_window window, float x, float y) {
    alg::Window* win = as_window(window);
    if (win == nullptr) return;
    win->inject_mouse(3, x, y);        // 3 = 右键按下（与 inject_mouse 的 evt 约定一致）
}

void ALG_CALL alg_window_inject_key(alg_window window, alg_key key, int shift) {
    alg::Window* win = as_window(window);
    if (win == nullptr) return;
    // 键值范围包含 Shift、Ctrl 和 Alt。各按键注入入口须采用相同的枚举上界。
    if (key < ALG_KEY_NONE || key > ALG_KEY_MENU) key = ALG_KEY_NONE;
    win->inject_key(static_cast<alg::Key>(key), shift != 0);
}

void ALG_CALL alg_window_inject_key_ex(alg_window window, alg_key key, int shift, int ctrl,
                                       int alt) {
    alg::Window* win = as_window(window);
    if (win == nullptr) return;
    if (key < ALG_KEY_NONE || key > ALG_KEY_MENU) key = ALG_KEY_NONE;   // 与上面同一条范围规矩
    win->inject_key_ex(static_cast<alg::Key>(key), shift != 0, ctrl != 0, alt != 0);
}

void ALG_CALL alg_window_inject_key_code(alg_window window, alg_key key, int32_t key_code,
                                         int shift, int ctrl, int alt) {
    alg::Window* win = as_window(window);
    if (win == nullptr) return;
    if (key < ALG_KEY_NONE || key > ALG_KEY_MENU) key = ALG_KEY_NONE;
    win->inject_key_ex(static_cast<alg::Key>(key), shift != 0, ctrl != 0, alt != 0, key_code);
}

void ALG_CALL alg_window_inject_text(alg_window window, const char* text_utf8) {
    alg::Window* win = as_window(window);
    if (win == nullptr || text_utf8 == nullptr) return;
    win->inject_text(text_utf8);
}

void ALG_CALL alg_window_inject_text_ex(alg_window window, const char* text_utf8, int shift,
                                        int ctrl, int alt) {
    alg::Window* win = as_window(window);
    if (win == nullptr || text_utf8 == nullptr) return;
    win->inject_text_ex(text_utf8, shift != 0, ctrl != 0, alt != 0);
}

void* ALG_CALL alg_window_native_handle(alg_window window) {
    alg::Window* w = as_window(window);
    return w == nullptr ? nullptr : w->native_handle();
}

void ALG_CALL alg_window_inject_tick(alg_window window, float dt_ms) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->inject_tick(dt_ms);
}

void ALG_CALL alg_window_inject_wheel(alg_window window, float x, float y, float notches) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->inject_wheel(x, y, notches);
}

void ALG_CALL alg_window_inject_close(alg_window window) {
    alg::Window* w = as_window(window);
    if (w == nullptr || !w->accept_close_request()) return;
    alg::Event ev{};
    ev.kind = alg::EventKind::Close;      // 与平台"用户点关闭按钮"派发的是同一种事件
    w->on_event(ev);
}

// 输入法组字事件注入
void ALG_CALL alg_window_inject_ime_start(alg_window window, int32_t flags) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->inject_ime_start(flags);
}

void ALG_CALL alg_window_inject_ime_composition(alg_window window, const char* text_utf8,
                                                int32_t caret, int32_t flags) {
    alg::Window* w = as_window(window);
    if (w == nullptr) return;
    // 组字串允许为空串（"输入法把串改没了"是合法状态），但不允许 NULL
    w->inject_ime_composition(text_utf8 != nullptr ? text_utf8 : "", caret, flags);
}

void ALG_CALL alg_window_inject_ime_cancel(alg_window window) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->inject_ime_cancel();
}

void ALG_CALL alg_window_ime_notify(alg_window window, int32_t commit) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->ime_notify(commit != 0);
}

int32_t ALG_CALL alg_window_pointer_pos(alg_window window, float* x, float* y) {
    alg::Window* w = as_window(window);
    if (w == nullptr) return 0;
    const alg::PointF p = w->pointer_pos();
    if (x != nullptr) *x = p.x;
    if (y != nullptr) *y = p.y;
    return 1;
}

alg_size ALG_CALL alg_window_measure_text(alg_window window, alg_widget owner,
                                          const char* text_utf8, float max_width) {
    alg::Window* w = as_window(window);
    alg::Widget* o = as_widget(owner);
    if (w == nullptr || o == nullptr || text_utf8 == nullptr) return alg_size{0.0f, 0.0f};
    const alg::SizeF size = w->measure_text(*o, text_utf8, max_width);
    return alg_size{size.w, size.h};
}

int32_t ALG_CALL alg_window_measure_text_lines(alg_window window, alg_widget owner,
                                               const char* text_utf8, float max_width,
                                               int32_t* out_lines, float* out_widest) {
    if (out_lines != nullptr) *out_lines = 0;
    if (out_widest != nullptr) *out_widest = 0.0f;
    alg::Window* w = as_window(window);
    alg::Widget* o = as_widget(owner);
    if (w == nullptr || o == nullptr || text_utf8 == nullptr) return 0;
    const alg::TextLineMetrics m = w->measure_text_lines(*o, text_utf8, max_width);
    if (m.lines <= 0) return 0;          // 后端给不出（默认实现就是 0）
    if (out_lines != nullptr) *out_lines = m.lines;
    if (out_widest != nullptr) *out_widest = m.widest;
    return 1;
}

} // extern "C"
