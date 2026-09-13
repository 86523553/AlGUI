// ============================================================================
//  AlGUI C++ 便捷封装（header-only，只依赖公共 C ABI）
//
//  两种写法都支持，随便挑：
//
//    1) 链式（builder 风格）
//         algui::Ui ui = win.root();
//         ui.button({28, 92, 180, 44}, "确定")
//             .size(200, 48)
//             .theme(algui::ButtonTheme().radius(10).gradient(blue, dark))
//             .on_click(on_ok);
//
//    2) 直接 C ABI（algui.h）—— 两者可以混用，同一批句柄
//
//  设计要点：
//    * 零开销：只是对 C ABI 的薄包装，不引入虚表/继承，不影响 ABI 契约
//    * 链式不丢类型：用 CRTP 让派生包装的方法返回派生类型
//    * 不藏资源：Engine 才拥有生命周期（RAII），Widget/Window 只是句柄视图
// ============================================================================
#pragma once

#include <algui/algui.h>

#include <cstddef>
#include <utility>

namespace algui {

// ---------------------------------------------------------------------------
//  CRTP 基类：所有 setter 返回派生类型，链式不会退化成基类
// ---------------------------------------------------------------------------
template <typename Derived>
class WidgetApi {
public:
    WidgetApi() = default;
    explicit WidgetApi(alg_widget* handle) : handle_(handle) {}

    alg_widget* handle() const noexcept { return handle_; }
    bool        valid() const noexcept { return handle_ != nullptr; }
    int         kind() const { return handle_ != nullptr ? alg_widget_kind_of(handle_) : -1; }

    // ---- 链式 setter ----
    Derived& text(const char* utf8) { alg_widget_set_text(handle_, utf8 != nullptr ? utf8 : ""); return me(); }
    Derived& rect(const alg_rect& r) { alg_widget_set_bounds(handle_, &r); return me(); }
    Derived& bounds(float x, float y, float w, float h) { return rect(alg_rect{x, y, w, h}); }
    Derived& pos(float x, float y) { const alg_rect b = bounds(); return rect(alg_rect{x, y, b.w, b.h}); }
    Derived& size(float w, float h) { const alg_rect b = bounds(); return rect(alg_rect{b.x, b.y, w, h}); }
    Derived& move(float dx, float dy) { const alg_rect b = bounds(); return rect(alg_rect{b.x + dx, b.y + dy, b.w, b.h}); }

    Derived& visible(bool on = true) { alg_widget_set_visible(handle_, on ? 1 : 0); return me(); }
    Derived& enabled(bool on = true) { alg_widget_set_enabled(handle_, on ? 1 : 0); return me(); }
    Derived& bg(alg_color c) { alg_widget_set_bg_color(handle_, c); return me(); }
    Derived& fg(alg_color c) { alg_widget_set_text_color(handle_, c); return me(); }
    Derived& font_size(float size) { alg_widget_set_font_size(handle_, size); return me(); }
    Derived& wrap(bool on = true) { alg_widget_set_text_wrap(handle_, on ? 1 : 0); return me(); }
    Derived& align(alg_halign h, alg_valign v = ALG_VALIGN_MIDDLE) {
        alg_widget_set_text_align(handle_, h, v);
        return me();
    }
    Derived& focusable(bool on = true) { alg_widget_set_focusable(handle_, on ? 1 : 0); return me(); }
    Derived& cursor(alg_cursor c) { alg_widget_set_cursor(handle_, c); return me(); }

    // ---- 事件与重绘 ----
    Derived& on_click(alg_click_fn fn, void* user = nullptr) {
        alg_widget_on_click(handle_, fn, user);
        return me();
    }
    Derived& focus() { alg_widget_set_focus(handle_); return me(); }
    Derived& refresh() { alg_widget_invalidate(handle_); return me(); }
    Derived& request_frame(float delay_ms = 16.0f) {
        alg_widget_request_frame(handle_, delay_ms);
        return me();
    }

    // ---- 查询 ----
    alg_rect    bounds() const { return handle_ != nullptr ? alg_widget_get_bounds(handle_) : alg_rect{0, 0, 0, 0}; }
    const char* text_utf8() const { return handle_ != nullptr ? alg_widget_get_text(handle_) : ""; }
    void*       user_data() const { return handle_ != nullptr ? alg_widget_user_data(handle_) : nullptr; }

protected:
    alg_widget* handle_ = nullptr;
    Derived&    me() noexcept { return static_cast<Derived&>(*this); }
};

// ---------------------------------------------------------------------------
//  按钮主题：链式构造（对应 alg_button_theme）
// ---------------------------------------------------------------------------
struct ButtonTheme {
    alg_button_theme raw{};

    ButtonTheme() {
        raw.struct_size = sizeof(raw);
        alg_button_get_default_theme(&raw);
    }

    ButtonTheme& bg(alg_widget_state state, alg_color c) { raw.bg[state] = c; return *this; }
    ButtonTheme& text(alg_widget_state state, alg_color c) { raw.text[state] = c; return *this; }
    ButtonTheme& border(alg_widget_state state, alg_color c) { raw.border[state] = c; return *this; }

    ButtonTheme& radius(float r) { raw.radius = r; return *this; }
    ButtonTheme& border_width(float w) { raw.border_width = w; return *this; }
    ButtonTheme& padding(float x) { raw.text_padding_x = x; return *this; }
    ButtonTheme& press_offset(float dx, float dy) {
        raw.press_offset_x = dx;
        raw.press_offset_y = dy;
        return *this;
    }
    /// 线性渐变背景：begin/end 的 alpha 都 > 0 才生效
    ButtonTheme& gradient(alg_color begin, alg_color end, bool horizontal = false) {
        raw.bg_gradient_begin = begin;
        raw.bg_gradient_end = end;
        raw.gradient_axis = horizontal ? 1u : 0u;
        return *this;
    }
    const alg_button_theme& get() const { return raw; }
};

// ---------------------------------------------------------------------------
//  控件包装
// ---------------------------------------------------------------------------
class Widget : public WidgetApi<Widget> {
public:
    Widget() = default;
    explicit Widget(alg_widget* handle) : WidgetApi<Widget>(handle) {}
};

class Button : public WidgetApi<Button> {
public:
    Button() = default;
    explicit Button(alg_widget* handle) : WidgetApi<Button>(handle) {}

    Button& theme(const ButtonTheme& t) { alg_button_set_theme(handle_, &t.get()); return *this; }
    Button& checkable(bool on = true) { alg_button_set_checkable(handle_, on ? 1 : 0); return *this; }
    Button& checked(bool on = true) { alg_button_set_checked(handle_, on ? 1 : 0); return *this; }
    bool    is_checked() const { return alg_button_is_checked(handle_) != 0; }
};

class Window {
public:
    Window() = default;
    explicit Window(alg_window* handle) : handle_(handle) {}

    alg_window* handle() const noexcept { return handle_; }
    bool        valid() const noexcept { return handle_ != nullptr; }

    Window& show() { alg_window_show(handle_); return *this; }
    Window& invalidate() { alg_window_invalidate(handle_); return *this; }
    Widget  root() const { return Widget(alg_window_root(handle_)); }
    alg_size client_size() const { return alg_window_client_size(handle_); }
    void*    native_handle() const { return alg_window_native_handle(handle_); }

private:
    alg_window* handle_ = nullptr;
};

// ---------------------------------------------------------------------------
//  从根控件出发的便捷入口：ui.button(...).text(...).on_click(...)
// ---------------------------------------------------------------------------
class Ui {
public:
    explicit Ui(alg_widget* root) : root_(root) {}
    explicit Ui(const Widget& root) : root_(root.handle()) {}

    alg_widget* handle() const noexcept { return root_; }

    Button button(const alg_rect& r, const char* text_utf8 = "") {
        return Button(alg_button_create(root_, &r, text_utf8));
    }
    Widget label(const alg_rect& r, const char* text_utf8 = "") {
        return Widget(alg_label_create(root_, &r, text_utf8));
    }
    Widget container(const alg_rect& r) { return Widget(alg_container_create(root_, &r)); }
    /// 已注册的自定义控件类（alg_widget_class_register 之后可用）
    Widget custom(const char* class_name, const alg_rect& r) {
        return Widget(alg_widget_create_ex(root_, class_name, &r));
    }

private:
    alg_widget* root_ = nullptr;
};

// ---------------------------------------------------------------------------
//  引擎：唯一拥有生命周期的对象（RAII）
// ---------------------------------------------------------------------------
class Engine {
public:
    Engine() = default;
    explicit Engine(const alg_engine_desc& desc) : handle_(alg_engine_create(&desc)) {}
    ~Engine() { reset(); }

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    Engine(Engine&& other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }
    Engine& operator=(Engine&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }

    bool        valid() const noexcept { return handle_ != nullptr; }
    alg_engine* handle() const noexcept { return handle_; }
    const char* last_error() const { return alg_last_error(handle_); }

    Window window(const char* title_utf8, int width, int height) {
        alg_window_desc desc{};
        desc.struct_size = sizeof(desc);
        desc.title_utf8 = title_utf8;
        desc.width = width;
        desc.height = height;
        return Window(alg_window_create(handle_, &desc));
    }

    int  run() { return alg_run(handle_); }
    void quit() { alg_quit(handle_); }

    alg_backend_info backend_info() const {
        alg_backend_info info{};
        info.struct_size = sizeof(info);
        alg_engine_backend_info(handle_, &info);
        return info;
    }

    /// 注册一个自定义控件类（第三方扩控件用；不需要改内核）
    bool register_class(const alg_widget_class& cls) {
        return alg_widget_class_register(handle_, &cls) != 0;
    }

private:
    void reset() {
        if (handle_ != nullptr) {
            alg_engine_destroy(handle_);
            handle_ = nullptr;
        }
    }

    alg_engine* handle_ = nullptr;
};

} // namespace algui
