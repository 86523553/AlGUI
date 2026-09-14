// ============================================================================
//  AlGUI 扩展控件的 C++ 链式封装（header-only，可选）
//
//  与 algui.hpp 同样的约定：只是对 C ABI 的薄包装，不引入虚表、不影响 ABI 契约。
//  扩展控件本身不是内核的一部分（见 extras/algui_extras.cpp），所以封装也单独放一个
//  头文件，不用扩展的人不必看到它们。
//  （编辑框的值就用控件文本：`.text("初值")` / `.text_utf8()` —— 与其它控件同一套访问器。）
//
//      algui::Extras extras(engine);            // 自动 algui_extras_register
//      algui::Ui ui(root);
//      ui_extras.icon_button(ui, r, "图标").icon(img).icon_size(20).bg(ALG_STATE_NORMAL, purple);
//      ui_extras.image_button(ui, r, "五态").states_image(strip, 5);
//      ui_extras.edit_box(ui, r, "初值").password().max_length(12).placeholder("口令");
//
//  也可以直接 algui_extras.h 那套 C 函数跟 algui.hpp 混着用，两边是同一批句柄。
// ============================================================================
#pragma once

#include <algui/algui.h>
#include <algui/algui.hpp>
#include <algui/algui_extras.h>

namespace algui {

// ---------------------------------------------------------------------------
//  图标按钮
// ---------------------------------------------------------------------------
class IconButton : public WidgetApi<IconButton> {
public:
    IconButton() = default;
    explicit IconButton(alg_widget* handle) : WidgetApi<IconButton>(handle) {}

    // 下面按状态设色的 bg/fg 会遮住基类"单色 bg/fg"的版本，这里把基类版本重新引进来，
    // 否则 IconButton 上 .bg(color) 会静默编不过（C++ 的名字隐藏规则）
    using WidgetApi<IconButton>::bg;
    using WidgetApi<IconButton>::fg;

    IconButton& icon(alg_image* image) { algui_icon_button_set_icon(handle_, image); return *this; }
    IconButton& icon_align(int32_t align) { algui_icon_button_set_icon_align(handle_, align); return *this; }
    IconButton& icon_size(float side) { algui_icon_button_set_icon_size(handle_, side); return *this; }
    IconButton& gap(float g) { algui_icon_button_set_gap(handle_, g); return *this; }
    IconButton& radius(float r) { algui_icon_button_set_radius(handle_, r); return *this; }
    IconButton& padding(float x) { algui_icon_button_set_padding(handle_, x); return *this; }
    IconButton& bg(alg_widget_state state, alg_color c) {
        algui_icon_button_set_bg(handle_, static_cast<int32_t>(state), c);
        return *this;
    }
    IconButton& fg(alg_widget_state state, alg_color c) {
        algui_icon_button_set_fg(handle_, static_cast<int32_t>(state), c);
        return *this;
    }
    int activations() const { return algui_icon_button_activations(handle_); }

    /// 一次配好五态底色（比逐态调用短，也顺手把"状态顺序"这件事说清楚）
    IconButton& palette(alg_color normal, alg_color hover, alg_color pressed,
                        alg_color checked, alg_color disabled) {
        algui_icon_button_set_bg(handle_, ALG_STATE_NORMAL, normal);
        algui_icon_button_set_bg(handle_, ALG_STATE_HOVER, hover);
        algui_icon_button_set_bg(handle_, ALG_STATE_PRESSED, pressed);
        algui_icon_button_set_bg(handle_, ALG_STATE_CHECKED, checked);
        algui_icon_button_set_bg(handle_, ALG_STATE_DISABLED, disabled);
        return *this;
    }
};

// ---------------------------------------------------------------------------
//  状态图片按钮（对应 XCGUI 的五态图 + bStretch）
// ---------------------------------------------------------------------------
class ImageButton : public WidgetApi<ImageButton> {
public:
    ImageButton() = default;
    explicit ImageButton(alg_widget* handle) : WidgetApi<ImageButton>(handle) {}

    ImageButton& image(alg_widget_state state, alg_image* img) {
        algui_image_button_set_image(handle_, static_cast<int32_t>(state), img);
        return *this;
    }
    /// 一张横排精灵图，每格一个状态
    ImageButton& states_image(alg_image* strip, int32_t count) {
        algui_image_button_set_image(handle_, ALG_STATE_NORMAL, strip);
        algui_image_button_set_states_in_row(handle_, count);
        return *this;
    }
    ImageButton& nine_margins(float l, float t, float r, float b) {
        algui_image_button_set_nine_margins(handle_, l, t, r, b);
        return *this;
    }
    /// 四边同宽（最常见的情况）
    ImageButton& nine_margins(float all) { return nine_margins(all, all, all, all); }
    ImageButton& text_color(alg_color normal, alg_color disabled) {
        algui_image_button_set_text_color(handle_, normal, disabled);
        return *this;
    }
    int activations() const { return algui_image_button_activations(handle_); }
};

// ---------------------------------------------------------------------------
//  编辑框
// ---------------------------------------------------------------------------
class EditBox : public WidgetApi<EditBox> {
public:
    EditBox() = default;
    explicit EditBox(alg_widget* handle) : WidgetApi<EditBox>(handle) {}

    /// 值就用控件文本：.text("初值") / .text_utf8() 直接读写真实值（密码模式下也是明文）
    EditBox& placeholder(const char* text_utf8) {
        algui_edit_box_set_placeholder(handle_, text_utf8);
        return *this;
    }
    EditBox& readonly(bool on = true) { algui_edit_box_set_readonly(handle_, on ? 1 : 0); return *this; }
    EditBox& password(bool on = true) { algui_edit_box_set_password(handle_, on ? 1 : 0); return *this; }
    EditBox& max_length(int32_t clusters) {
        algui_edit_box_set_max_length(handle_, clusters);
        return *this;
    }
    /// 光标按**字符簇**计数（0 = 开头）
    EditBox& caret(int32_t cluster_index) {
        algui_edit_box_set_caret(handle_, cluster_index);
        return *this;
    }

    int32_t caret() const { return algui_edit_box_caret(handle_); }
    int32_t length() const { return algui_edit_box_length(handle_); }
    int32_t edit_count() const { return algui_edit_box_edit_count(handle_); }
    bool    caret_visible() const { return algui_edit_box_caret_visible(handle_) != 0; }
};

// ---------------------------------------------------------------------------
//  第二批：复选 / 开关 / 进度条 / 滑块 / 分组框
// ---------------------------------------------------------------------------
class CheckBox : public WidgetApi<CheckBox> {
public:
    CheckBox() = default;
    explicit CheckBox(alg_widget* handle) : WidgetApi<CheckBox>(handle) {}

    CheckBox& checked(bool on = true) { algui_check_box_set_checked(handle_, on ? 1 : 0); return *this; }
    bool      is_checked() const { return algui_check_box_is_checked(handle_) != 0; }
};

class Switch : public WidgetApi<Switch> {
public:
    Switch() = default;
    explicit Switch(alg_widget* handle) : WidgetApi<Switch>(handle) {}

    /// on = true 时开（checkable 由控件自己设，不需要调用方记得）
    Switch& on(bool value = true) { algui_switch_set_on(handle_, value ? 1 : 0); return *this; }
    bool    is_on() const { return algui_switch_is_on(handle_) != 0; }
    /// 视觉进度 0..1（动画途中是中间值）
    float   anim() const { return algui_switch_anim(handle_); }
    /// 动画时长（毫秒）—— 走样式属性，等于 CSS 里的 switch-duration
    Switch& duration(float ms) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_SWITCH_DURATION, ms, ALG_STYLE_ANY_STATE);
        return *this;
    }
};

class ProgressBar : public WidgetApi<ProgressBar> {
public:
    ProgressBar() = default;
    explicit ProgressBar(alg_widget* handle) : WidgetApi<ProgressBar>(handle) {}

    ProgressBar& progress(float value) { algui_progress_bar_set_progress(handle_, value); return *this; }
    float       progress() const { return algui_progress_bar_progress(handle_); }
    ProgressBar& text(bool show = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROGRESS_TEXT, show ? 1.0f : 0.0f,
                                    ALG_STYLE_ANY_STATE);
        return *this;
    }
};

class Slider : public WidgetApi<Slider> {
public:
    Slider() = default;
    explicit Slider(alg_widget* handle) : WidgetApi<Slider>(handle) {}

    Slider& range(float min_value, float max_value) {
        algui_slider_set_range(handle_, min_value, max_value);
        return *this;
    }
    Slider& value(float v) { algui_slider_set_value(handle_, v); return *this; }
    Slider& step(float s) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_SLIDER_STEP, s, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Slider& on_change(algui_slider_change_fn fn, void* user = nullptr) {
        algui_slider_on_change(handle_, fn, user);
        return *this;
    }
    float value() const { return algui_slider_value(handle_); }
};

/// 分组框：标题就是控件文本，子控件加在它里面
class GroupBox : public WidgetApi<GroupBox> {
public:
    GroupBox() = default;
    explicit GroupBox(alg_widget* handle) : WidgetApi<GroupBox>(handle) {}
};

// ---------------------------------------------------------------------------
//  注册入口：一个对象管住"注册过没注册过"
// ---------------------------------------------------------------------------
class Extras {
public:
    explicit Extras(alg_engine* engine) : registered_(algui_extras_register(engine)) {}
    explicit Extras(const Engine& engine) : Extras(engine.handle()) {}

    /// 扩展控件类的个数（algui_extras_register 全部注册成功时就是这个数）
    static constexpr int kClassCount = 12;
    bool ok() const noexcept { return registered_ == kClassCount; }
    int  registered() const noexcept { return registered_; }

private:
    int registered_ = 0;
};

// ---------------------------------------------------------------------------
//  Ui 的扩展：写成自由函数，避免为了扩展控件去改 algui.hpp 里的 Ui
//  （内核/公共封装不该为了扩展而复编译 —— 这是同一套思路的延续）
// ---------------------------------------------------------------------------
inline IconButton icon_button(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget* w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_ICON_BUTTON, &r);
    IconButton button(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') button.text(text_utf8);
    return button;
}

inline ImageButton image_button(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget* w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_IMAGE_BUTTON, &r);
    ImageButton button(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') button.text(text_utf8);
    return button;
}

inline EditBox edit_box(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget* w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_EDIT_BOX, &r);
    EditBox box(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') box.text(text_utf8);
    return box;
}

inline CheckBox check_box(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget* w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_CHECK_BOX, &r);
    CheckBox box(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') box.text(text_utf8);
    return box;
}

inline Switch toggle(const Ui& ui, const alg_rect& r) {
    return Switch(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_SWITCH, &r));
}

inline ProgressBar progress_bar(const Ui& ui, const alg_rect& r) {
    return ProgressBar(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_PROGRESS_BAR, &r));
}

inline Slider slider(const Ui& ui, const alg_rect& r) {
    return Slider(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_SLIDER, &r));
}

inline GroupBox group_box(const Ui& ui, const alg_rect& r, const char* title_utf8 = "") {
    alg_widget* w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_GROUP_BOX, &r);
    GroupBox box(w);
    if (title_utf8 != nullptr && title_utf8[0] != '\0') box.text(title_utf8);
    return box;
}

} // namespace algui
