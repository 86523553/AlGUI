//  AlGUI C++ 便捷封装（header-only，只依赖公共 C ABI）
//
// 两种调用方式：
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
// C++ 封装与 C API 共用句柄。

// Engine 管理引擎生命周期，Widget 和 Window 仅借用句柄。

#pragma once

#include <algui/algui.h>

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <utility>
#include <vector>

namespace algui {

// CRTP 基类。链式设置方法返回派生类型。

template <typename Derived>
class WidgetApi {
public:
    WidgetApi() = default;
    explicit WidgetApi(alg_widget handle) : handle_(handle) {}

    alg_widget handle() const noexcept { return handle_; }
    bool        valid() const noexcept { return handle_ != 0; }
    int         kind() const { return handle_ != 0 ? alg_widget_kind_of(handle_) : -1; }

    // 链式 setter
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
    Derived& style_color(const char* name_utf8, alg_color c, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_color(handle_, name_utf8, c, state);
        return me();
    }
    Derived& style_color_all(const char* name_utf8, alg_color c) {
        alg_widget_set_style_color_all(handle_, name_utf8, c);
        return me();
    }
    Derived& style_number(const char* name_utf8, float v, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_number(handle_, name_utf8, v, state);
        return me();
    }
    Derived& style_string(const char* name_utf8, const char* v, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_string(handle_, name_utf8, v, state);
        return me();
    }
    Derived& border_radius(float r, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_number(handle_, ALG_STYLE_BORDER_RADIUS, r, state);
        return me();
    }
    Derived& border_width(float w, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_number(handle_, ALG_STYLE_BORDER_WIDTH, w, state);
        return me();
    }
    Derived& border_gradient(std::initializer_list<alg_color> colors, float angle_deg = 90.0f,
                             int32_t state = ALG_STYLE_ANY_STATE) {
        if (colors.size() >= 2) {
            alg_widget_set_border_gradient(handle_, colors.begin(),
                                           static_cast<int32_t>(colors.size()), angle_deg, state);
        }
        return me();
    }
    Derived& border_sweep(std::initializer_list<alg_color> colors, float spin_deg_per_sec = 120.0f,
                          float glow_sigma = 2.5f, float start_angle_deg = 0.0f,
                          int32_t state = ALG_STYLE_ANY_STATE) {
        if (colors.size() >= 2) {
            alg_widget_set_border_sweep(handle_, colors.begin(),
                                        static_cast<int32_t>(colors.size()), start_angle_deg,
                                        spin_deg_per_sec, glow_sigma, state);
        }
        return me();
    }
    Derived& border_glow(float sigma, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_number(handle_, ALG_STYLE_BORDER_GLOW, sigma, state);
        return me();
    }
    Derived& border_spin(float deg_per_sec, int32_t state = ALG_STYLE_ANY_STATE) {
        alg_widget_set_style_number(handle_, ALG_STYLE_BORDER_SPIN, deg_per_sec, state);
        return me();
    }
    Derived& clear_border_effect() {
        alg_widget_clear_border_effect(handle_);
        return me();
    }

    // 通用多帧背景动画（显式帧序列或横向精灵图，对任意控件生效）
    Derived& add_anim_frame(alg_image image, float duration_ms = 80.0f) {
        alg_widget_add_anim_frame(handle_, image, duration_ms);
        return me();
    }
    Derived& sprite_anim(alg_image sheet, int32_t frame_count, float fps = 12.0f,
                         alg_frame_anim_mode mode = ALG_FRAME_ANIM_LOOP) {
        alg_widget_set_sprite_anim(handle_, sheet, frame_count, fps, mode);
        return me();
    }
    Derived& anim_mode(alg_frame_anim_mode mode, bool playing = true) {
        alg_widget_set_anim_mode(handle_, mode, playing ? 1 : 0);
        return me();
    }
    Derived& clear_anim_frames() {
        alg_widget_clear_anim_frames(handle_);
        return me();
    }
    int32_t anim_frame_index() const {
        return handle_ != 0 ? alg_widget_anim_frame_index(handle_) : -1;
    }

    // 事件与重绘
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

    // 查询
    alg_rect    bounds() const { return handle_ != 0 ? alg_widget_get_bounds(handle_) : alg_rect{0, 0, 0, 0}; }
    bool        is_visible() const { return handle_ != 0 && alg_widget_is_visible(handle_) != 0; }
    const char* text_utf8() const { return handle_ != 0 ? alg_widget_get_text(handle_) : ""; }
    void*       user_data() const { return handle_ != 0 ? alg_widget_user_data(handle_) : nullptr; }

protected:
    alg_widget handle_ =  0;
    Derived&    me() noexcept { return static_cast<Derived&>(*this); }
};

//  按钮主题：链式构造（对应 alg_button_theme）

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

//  控件包装

class Widget : public WidgetApi<Widget> {
public:
    Widget() = default;
    explicit Widget(alg_widget handle) : WidgetApi<Widget>(handle) {}
};

class Button : public WidgetApi<Button> {
public:
    Button() = default;
    explicit Button(alg_widget handle) : WidgetApi<Button>(handle) {}

    Button& theme(const ButtonTheme& t) { alg_button_set_theme(handle_, &t.get()); return *this; }
    Button& checkable(bool on = true) { alg_button_set_checkable(handle_, on ? 1 : 0); return *this; }
    Button& checked(bool on = true) { alg_button_set_checked(handle_, on ? 1 : 0); return *this; }
    bool    is_checked() const { return alg_button_is_checked(handle_) != 0; }
};

class Window {
public:
    Window() = default;
    explicit Window(alg_window handle) : handle_(handle) {}

    alg_window handle() const noexcept { return handle_; }
    bool        valid() const noexcept { return handle_ != 0; }

    Window& show() { alg_window_show(handle_); return *this; }
    Window& invalidate() { alg_window_invalidate(handle_); return *this; }
    Window& on_resize(alg_window_resize_fn fn, void* user = nullptr) {
        alg_window_on_resize(handle_, fn, user);
        return *this;
    }
    Window& set_accelerators(const alg_accel_entry* entries, int32_t count) {
        alg_window_set_accelerators(handle_, entries, count);
        return *this;
    }
    Window& set_accelerators(std::initializer_list<alg_accel_entry> entries) {
        alg_window_set_accelerators(handle_, entries.size() > 0 ? entries.begin() : nullptr,
                                    static_cast<int32_t>(entries.size()));
        return *this;
    }
    Window& clear_accelerators() {
        alg_window_clear_accelerators(handle_);
        return *this;
    }
    Window& on_command(alg_command_fn fn, void* user = nullptr) {
        alg_window_on_command(handle_, fn, user);
        return *this;
    }
    Widget  root() const { return Widget(alg_window_root(handle_)); }
    alg_size client_size() const { return alg_window_client_size(handle_); }
    float    dpi_scale() const { return alg_window_dpi_scale(handle_); }
    void*    native_handle() const { return alg_window_native_handle(handle_); }

private:
    alg_window handle_ =  0;
};

//  从根控件出发的便捷入口：ui.button(...).text(...).on_click(...)

class Ui {
public:
    explicit Ui(alg_widget root) : root_(root) {}
    explicit Ui(const Widget& root) : root_(root.handle()) {}

    alg_widget handle() const noexcept { return root_; }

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
    alg_widget root_ =  0;
};

//  引擎：唯一拥有生命周期的对象（RAII）

class Engine {
public:
    Engine() = default;
    explicit Engine(const alg_engine_desc& desc) : handle_(alg_engine_create(&desc)) {}
    ~Engine() { reset(); }

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    Engine(Engine&& other) noexcept : handle_(other.handle_) { other.handle_ = 0; }
    Engine& operator=(Engine&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.handle_;
            other.handle_ = 0;
        }
        return *this;
    }

    bool        valid() const noexcept { return handle_ != 0; }
    alg_engine handle() const noexcept { return handle_; }
    const char* last_error() const { return alg_last_error(handle_); }

    Window window(const char* title_utf8, int width, int height,
                  uint32_t flags = ALG_WINDOW_RESIZABLE) {
        alg_window_desc desc{};
        desc.struct_size = sizeof(desc);
        desc.title_utf8 = title_utf8;
        desc.width = width;
        desc.height = height;
        desc.flags = flags;
        return Window(alg_window_create(handle_, &desc));
    }

    int  run() { return alg_run(handle_); }
    void quit() { alg_quit(handle_); }
    bool post(alg_task_fn fn, void* user = nullptr, alg_task_fn release = nullptr) const {
        return alg_engine_post_ex(handle_, fn, user, release) != 0;
    }
    alg_timer start_timer(uint32_t delay_ms, uint32_t interval_ms, alg_timer_fn fn, void* user = nullptr) {
        return alg_timer_start(handle_, delay_ms, interval_ms, fn, user);
    }
    bool cancel_timer(alg_timer id) { return alg_timer_cancel(handle_, id) != 0; }

    alg_backend_info backend_info() const {
        alg_backend_info info{};
        info.struct_size = sizeof(info);
        alg_engine_backend_info(handle_, &info);
        return info;
    }

    /// 注册自定义控件类。
    bool register_class(const alg_widget_class& cls) {
        return alg_widget_class_register(handle_, &cls) != 0;
    }

private:
    void reset() {
        if (handle_ != 0) {
            alg_engine_destroy(handle_);
            handle_ = 0;
        }
    }

    alg_engine handle_ =  0;
};

// 可中断并重新指定目标值的阻尼弹簧。

struct Spring {
    alg_spring raw{};

    explicit Spring(float initial = 0.0f, float response = 0.35f, float damping_ratio = 0.75f) {
        alg_spring_init(&raw, initial, response, damping_ratio);
    }

    Spring& target(float t) { alg_spring_set_target(&raw, t); return *this; }
    Spring& impulse(float dv) { alg_spring_impulse(&raw, dv); return *this; }
    Spring& snap(float v) { alg_spring_snap(&raw, v); return *this; }
    bool    step(float dt_ms) { return alg_spring_step(&raw, dt_ms) != 0; }
    bool    active() const { return alg_spring_is_active(&raw) != 0; }
    float   value() const noexcept { return raw.value; }
    float   velocity() const noexcept { return raw.velocity; }
};

//  矢量路径构造器（链式拼接 alg_path_cmd，直接送进 fill / stroke / clip）

class PathBuilder {
public:
    PathBuilder& move_to(float x, float y) {
        cmds_.push_back(alg_path_cmd{ALG_PATH_MOVE_TO, x, y, 0.0f, 0.0f, 0.0f, 0.0f});
        return *this;
    }
    PathBuilder& line_to(float x, float y) {
        cmds_.push_back(alg_path_cmd{ALG_PATH_LINE_TO, x, y, 0.0f, 0.0f, 0.0f, 0.0f});
        return *this;
    }
    PathBuilder& quad_to(float cx, float cy, float x, float y) {
        cmds_.push_back(alg_path_cmd{ALG_PATH_QUAD_TO, cx, cy, x, y, 0.0f, 0.0f});
        return *this;
    }
    PathBuilder& cubic_to(float c1x, float c1y, float c2x, float c2y, float x, float y) {
        cmds_.push_back(alg_path_cmd{ALG_PATH_CUBIC_TO, c1x, c1y, c2x, c2y, x, y});
        return *this;
    }
    PathBuilder& arc_to(const alg_rect& oval, float start_deg, float sweep_deg) {
        cmds_.push_back(alg_path_cmd{ALG_PATH_ARC_TO, oval.x, oval.y, oval.w, oval.h,
                                     start_deg, sweep_deg});
        return *this;
    }
    PathBuilder& close() {
        cmds_.push_back(alg_path_cmd{ALG_PATH_CLOSE, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f});
        return *this;
    }
    void clear() { cmds_.clear(); }
    const alg_path_cmd* data() const noexcept { return cmds_.empty() ? nullptr : cmds_.data(); }
    int32_t count() const noexcept { return static_cast<int32_t>(cmds_.size()); }

    void fill(alg_canvas* canvas, alg_color color, alg_fill_rule rule = ALG_FILL_WINDING) const {
        alg_canvas_fill_path(canvas, data(), count(), color, static_cast<int32_t>(rule));
    }
    void stroke(alg_canvas* canvas, alg_color color,
                const alg_path_stroke_desc* desc = nullptr) const {
        alg_canvas_stroke_path(canvas, data(), count(), color, desc);
    }
    void push_clip(alg_canvas* canvas, alg_fill_rule rule = ALG_FILL_WINDING) const {
        alg_canvas_push_clip_path(canvas, data(), count(), static_cast<int32_t>(rule));
    }

private:
    std::vector<alg_path_cmd> cmds_;
};

//  图层滤镜构造器（模糊 / 阴影 / ColorMatrix / Gooey 液态融合 / 毛玻璃）

struct LayerFilter {
    alg_layer_filter_desc raw{};

    LayerFilter() {
        raw.struct_size = sizeof(raw);
        raw.opacity = 1.0f;
        raw.color_matrix[0] = 1.0f;
        raw.color_matrix[6] = 1.0f;
        raw.color_matrix[12] = 1.0f;
        raw.color_matrix[18] = 1.0f;
    }

    LayerFilter& blur(float sigma_x, float sigma_y = 0.0f) {
        raw.flags |= ALG_FILTER_BLUR;
        raw.blur_sigma_x = sigma_x;
        raw.blur_sigma_y = sigma_y;
        return *this;
    }
    LayerFilter& drop_shadow(float dx, float dy, float sigma, alg_color color,
                             bool shadow_only = false) {
        raw.flags |= shadow_only ? ALG_FILTER_DROP_SHADOW_ONLY : ALG_FILTER_DROP_SHADOW;
        raw.shadow_dx = dx;
        raw.shadow_dy = dy;
        raw.shadow_sigma_x = sigma;
        raw.shadow_sigma_y = sigma;
        raw.shadow_color = color;
        return *this;
    }
    LayerFilter& color_matrix(const float m20[20]) {
        if (m20 != nullptr) {
            raw.flags |= ALG_FILTER_COLOR_MATRIX;
            std::memcpy(raw.color_matrix, m20, sizeof(raw.color_matrix));
        }
        return *this;
    }
    /// 一步构造 DawnUI / SVG 同款 Gooey 液态融合（先高斯模糊，再陡峭拉高 Alpha 阈值）
    LayerFilter& gooey(float blur_sigma = 8.0f, float alpha_scale = 22.0f,
                       float alpha_offset = -9.0f) {
        blur(blur_sigma);
        raw.flags |= ALG_FILTER_COLOR_MATRIX;
        std::memset(raw.color_matrix, 0, sizeof(raw.color_matrix));
        raw.color_matrix[0] = 1.0f;
        raw.color_matrix[6] = 1.0f;
        raw.color_matrix[12] = 1.0f;
        raw.color_matrix[18] = alpha_scale;
        raw.color_matrix[19] = alpha_offset;
        return *this;
    }
    /// 背景毛玻璃（backdrop-filter: blur）
    LayerFilter& backdrop_blur(float sigma) {
        raw.flags |= ALG_FILTER_BACKDROP | ALG_FILTER_BLUR;
        raw.blur_sigma_x = sigma;
        raw.blur_sigma_y = sigma;
        return *this;
    }
    LayerFilter& opacity(float a) {
        raw.flags |= ALG_FILTER_OPACITY;
        raw.opacity = a;
        return *this;
    }

    const alg_layer_filter_desc& get() const noexcept { return raw; }
};

//  3D 透视变换描述构造器（对应 alg_transform_3d）

struct Transform3D {
    alg_transform_3d raw{};

    Transform3D(float cx = 0.0f, float cy = 0.0f, float perspective = 600.0f) {
        raw.struct_size = sizeof(raw);
        raw.cx = cx;
        raw.cy = cy;
        raw.perspective = perspective;
    }

    Transform3D& pivot(float cx, float cy) { raw.cx = cx; raw.cy = cy; return *this; }
    Transform3D& perspective(float d) { raw.perspective = d; return *this; }
    Transform3D& rotate_x(float deg) { raw.rotate_x_deg = deg; return *this; }
    Transform3D& rotate_y(float deg) { raw.rotate_y_deg = deg; return *this; }
    Transform3D& rotate_z(float deg) { raw.rotate_z_deg = deg; return *this; }
    Transform3D& translate(float x, float y, float z = 0.0f) {
        raw.translate_x = x;
        raw.translate_y = y;
        raw.translate_z = z;
        return *this;
    }
    const alg_transform_3d& get() const noexcept { return raw; }
};

} // namespace algui
