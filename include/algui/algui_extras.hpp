//  AlGUI 扩展控件的 C++ 链式封装（header-only，可选）
//
// C++ 接口通过 C ABI 操作扩展控件。
// 仅需基础控件时可单独引入 algui.hpp。

// 编辑框使用 .text("初值") 设置文本，使用 .text_utf8() 读取文本。
//
//      algui::Extras extras(engine);            // 自动 algui_extras_register
//      algui::Ui ui(root);
//      algui::icon_button(ui, r, "图标").icon(img).icon_size(20).bg(ALG_STATE_NORMAL, purple);
//      algui::image_button(ui, r, "五态").states_image(strip, 5);
//      algui::edit_box(ui, r, "初值").password().max_length(12).placeholder("口令");
//
// algui_extras.h 与 algui.hpp 共用相同的句柄。

#pragma once

#include <algui/algui.h>
#include <algui/algui.hpp>
#include <algui/algui_extras.h>

#include <cstdio>

namespace algui {

//  图标按钮

class IconButton : public WidgetApi<IconButton> {
public:
    IconButton() = default;
    explicit IconButton(alg_widget handle) : WidgetApi<IconButton>(handle) {}

    // 同时提供基类的单色重载和按状态设置颜色的重载。

    using WidgetApi<IconButton>::bg;
    using WidgetApi<IconButton>::fg;

    IconButton& icon(alg_image image) { algui_icon_button_set_icon(handle_, image); return *this; }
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

    /// 按状态顺序一次设置五种底色。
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

// 可拉伸的五态图片按钮

class ImageButton : public WidgetApi<ImageButton> {
public:
    ImageButton() = default;
    explicit ImageButton(alg_widget handle) : WidgetApi<ImageButton>(handle) {}

    ImageButton& image(alg_widget_state state, alg_image img) {
        algui_image_button_set_image(handle_, static_cast<int32_t>(state), img);
        return *this;
    }
    /// 一张横排精灵图，每格一个状态
    ImageButton& states_image(alg_image strip, int32_t count) {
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

//  编辑框

class EditBox : public WidgetApi<EditBox> {
public:
    EditBox() = default;
    explicit EditBox(alg_widget handle) : WidgetApi<EditBox>(handle) {}

    /// 值就用控件文本：.text("初值") / .text_utf8() 直接读写真实值（密码模式下也是明文）
    EditBox& placeholder(const char* text_utf8) {
        algui_edit_box_set_placeholder(handle_, text_utf8);
        return *this;
    }
    EditBox& readonly(bool on = true) { algui_edit_box_set_readonly(handle_, on ? 1 : 0); return *this; }
    EditBox& password(bool on = true) { algui_edit_box_set_password(handle_, on ? 1 : 0); return *this; }
    EditBox& multiline(bool on = true) { algui_edit_box_set_multiline(handle_, on ? 1 : 0); return *this; }
    EditBox& on_change(alg_click_fn fn, void* user = nullptr) {
        algui_edit_box_on_change(handle_, fn, user);
        return *this;
    }
    EditBox& max_length(int32_t clusters) {
        algui_edit_box_set_max_length(handle_, clusters);
        return *this;
    }
    /// 光标按字符簇计数（0 = 开头）
    EditBox& caret(int32_t cluster_index) {
        algui_edit_box_set_caret(handle_, cluster_index);
        return *this;
    }
    /// 启用/关闭搜索框视觉模式（左侧放大镜 + 右侧清除按钮 + 聚焦光环）
    EditBox& search_mode(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_SEARCH_MODE, on ? 1.0f : 0.0f,
                                    ALG_STYLE_ANY_STATE);
        return *this;
    }
    /// 触发阻尼弹簧水平抖动与红色边框闪光（不丢失焦点）
    EditBox& shake() {
        algui_edit_box_shake(handle_);
        return *this;
    }

    int32_t caret() const { return algui_edit_box_caret(handle_); }
    int32_t length() const { return algui_edit_box_length(handle_); }
    int32_t edit_count() const { return algui_edit_box_edit_count(handle_); }
    bool    caret_visible() const { return algui_edit_box_caret_visible(handle_) != 0; }
};

// 复选框、开关、进度条、滑块和分组框

class CheckBox : public WidgetApi<CheckBox> {
public:
    CheckBox() = default;
    explicit CheckBox(alg_widget handle) : WidgetApi<CheckBox>(handle) {}

    CheckBox& checked(bool on = true) { algui_check_box_set_checked(handle_, on ? 1 : 0); return *this; }
    bool      is_checked() const { return algui_check_box_is_checked(handle_) != 0; }
};

class Switch : public WidgetApi<Switch> {
public:
    Switch() = default;
    explicit Switch(alg_widget handle) : WidgetApi<Switch>(handle) {}

    /// on 为 true 时开启，控件自动启用 checkable。
    Switch& on(bool value = true) { algui_switch_set_on(handle_, value ? 1 : 0); return *this; }
    bool    is_on() const { return algui_switch_is_on(handle_) != 0; }
    /// 视觉进度 0..1（动画途中是中间值）
    float   anim() const { return algui_switch_anim(handle_); }
    /// 动画时长（毫秒）—— 走样式属性，等于 CSS 里的 switch-duration
    Switch& duration(float ms) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_SWITCH_DURATION, ms, ALG_STYLE_ANY_STATE);
        return *this;
    }
    /// 形态切换（ALGUI_SWITCH_DEFAULT / ALGUI_SWITCH_DAY_NIGHT）
    Switch& variant(algui_switch_variant v) {
        algui_switch_set_variant(handle_, static_cast<int32_t>(v));
        return *this;
    }
    /// 立即同步状态与视觉进度（无动画）
    Switch& snap_on(bool value) {
        algui_switch_snap_on(handle_, value ? 1 : 0);
        return *this;
    }
};

class ProgressBar : public WidgetApi<ProgressBar> {
public:
    ProgressBar() = default;
    explicit ProgressBar(alg_widget handle) : WidgetApi<ProgressBar>(handle) {}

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
    explicit Slider(alg_widget handle) : WidgetApi<Slider>(handle) {}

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
    explicit GroupBox(alg_widget handle) : WidgetApi<GroupBox>(handle) {}
};

// 选项卡控件（algui.tab）的链式接口

class Tab : public WidgetApi<Tab> {
public:
    Tab() = default;
    explicit Tab(alg_widget handle) : WidgetApi<Tab>(handle) {}

    Tab& placement(algui_tab_placement side) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_PLACEMENT,
                                    static_cast<float>(side), ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& overflow(algui_tab_overflow mode) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_OVERFLOW,
                                    static_cast<float>(mode), ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& variant(algui_tab_variant style) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_VARIANT,
                                    static_cast<float>(style), ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& tab_height(float h) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_HEIGHT, h, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& min_width(float w) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_MIN_WIDTH, w, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& fixed_width(float w) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_FIXED_WIDTH, w, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& side_width(float w) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_SIDE_WIDTH, w, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& pad_x(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_PAD_X, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& gap(float g) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_GAP, g, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& icon_size(float sz) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_ICON_SIZE, sz, ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& closeable(bool on = true, int32_t close_mode = 0) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_CLOSEABLE, on ? 1.0f : 0.0f,
                                    ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_CLOSE_MODE,
                                    static_cast<float>(close_mode), ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& reorderable(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_REORDERABLE, on ? 1.0f : 0.0f,
                                    ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& frame_border(float width) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_TAB_FRAME_BORDER, width,
                                    ALG_STYLE_ANY_STATE);
        return *this;
    }
    Tab& anim_ms(float ms) {
        algui_tab_set_anim_ms(handle_, ms);
        return *this;
    }
    Tab& accent(alg_color focused, alg_color unfocused) {
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_ACCENT, focused);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_UNFOCUSED_ACCENT, unfocused);
        return *this;
    }
    Tab& palette(alg_color track, alg_color pill, alg_color page_bg, alg_color hover,
                 alg_color text, alg_color text_active, alg_color line) {
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_TRACK, track);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_PILL, pill);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_PAGE_BG, page_bg);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_HOVER, hover);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_TEXT, text);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_TEXT_ACTIVE, text_active);
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_TAB_LINE, line);
        return *this;
    }

    alg_widget add_page(const char* title_utf8, alg_image icon =  0, uint32_t flags = 0) {
        alg_widget page = algui_tab_add_page(handle_, title_utf8);
        if (page != 0) {
            const int32_t idx = algui_tab_count(handle_) - 1;
            if (icon != 0) algui_tab_set_page_icon(handle_, idx, icon);
            if (flags != 0u) algui_tab_set_page_flags(handle_, idx, flags);
        }
        return page;
    }
    alg_widget insert_page(int32_t index, const char* title_utf8) {
        return algui_tab_insert_page(handle_, index, title_utf8);
    }
    Tab& select(int32_t index) { algui_tab_set_selected(handle_, index); return *this; }
    Tab& page_icon(int32_t index, alg_image icon) {
        algui_tab_set_page_icon(handle_, index, icon);
        return *this;
    }
    Tab& page_flags(int32_t index, uint32_t flags) {
        algui_tab_set_page_flags(handle_, index, flags);
        return *this;
    }
    Tab& page_title(int32_t index, const char* title_utf8) {
        algui_tab_set_page_title(handle_, index, title_utf8);
        return *this;
    }
    Tab& move_page(int32_t from_index, int32_t to_index) {
        (void)algui_tab_move_page(handle_, from_index, to_index);
        return *this;
    }
    Tab& scroll_to(int32_t index) { algui_tab_scroll_to(handle_, index); return *this; }
    bool remove_page(int32_t index) { return algui_tab_remove_page(handle_, index) != 0; }
    bool close_page(int32_t index) { return algui_tab_close_page(handle_, index) != 0; }

    Tab& on_changing(algui_tab_changing_fn fn, void* user = nullptr) {
        algui_tab_on_changing(handle_, fn, user);
        return *this;
    }
    Tab& on_change(algui_tab_change_fn fn, void* user = nullptr) {
        algui_tab_on_change(handle_, fn, user);
        return *this;
    }
    Tab& on_closing(algui_tab_closing_fn fn, void* user = nullptr) {
        algui_tab_on_closing(handle_, fn, user);
        return *this;
    }
    Tab& on_reorder(algui_tab_reorder_fn fn, void* user = nullptr) {
        algui_tab_on_reorder(handle_, fn, user);
        return *this;
    }
    Tab& on_context(algui_tab_context_fn fn, void* user = nullptr) {
        algui_tab_on_context(handle_, fn, user);
        return *this;
    }

    int32_t     count() const { return algui_tab_count(handle_); }
    int32_t     selected() const { return algui_tab_selected(handle_); }
    int32_t     row_count() const { return algui_tab_row_count(handle_); }
    int32_t     first_visible() const { return algui_tab_first_visible(handle_); }
    alg_widget page(int32_t index) const { return algui_tab_page(handle_, index); }
    const char* page_title(int32_t index) const { return algui_tab_page_title(handle_, index); }
    uint32_t    page_flags(int32_t index) const { return algui_tab_page_flags(handle_, index); }
};

//  属性框（algui.property_grid）：经典两列属性网格 + 现代主题切换 C++20 链式封装

class PropertyGrid : public WidgetApi<PropertyGrid> {
public:
    PropertyGrid() = default;
    explicit PropertyGrid(alg_widget handle) : WidgetApi<PropertyGrid>(handle) {}

    PropertyGrid& clear() { algui_prop_grid_clear(handle_); return *this; }
    PropertyGrid& row_height(float h) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROP_ROW_HEIGHT, h, ALG_STYLE_ANY_STATE);
        return *this;
    }
    PropertyGrid& name_width(float w) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROP_NAME_WIDTH, w, ALG_STYLE_ANY_STATE);
        return *this;
    }
    PropertyGrid& border_style(int32_t style) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROP_BORDER_STYLE,
                                    static_cast<float>(style), ALG_STYLE_ANY_STATE);
        return *this;
    }
    PropertyGrid& empty_text(const char* text_utf8) {
        algui_prop_grid_set_empty_text(handle_, text_utf8);
        return *this;
    }
    PropertyGrid& classic_theme() {
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BG, alg_color{208, 222, 227, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CELL_BG, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_LINE_COLOR, alg_color{158, 162, 180, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_TEXT_COLOR, alg_color{0, 0, 128, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_VALUE_COLOR, alg_color{0, 0, 0, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SEL_BG, alg_color{0, 96, 192, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SEL_TEXT, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_DISABLED_COLOR, alg_color{96, 96, 96, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SCROLL_BG, alg_color{240, 240, 240, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SCROLL_THUMB, alg_color{120, 120, 120, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BTN_BG, alg_color{192, 192, 192, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BTN_FG, alg_color{0, 0, 0, 255});
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROP_BORDER_STYLE, 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    PropertyGrid& vs2026_dark_theme() {
        // 纯中性炭黑阶梯（B-R = 0），与真 VS 2026 Dark 像素基准对齐
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BG, alg_color{41, 41, 41, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CELL_BG, alg_color{41, 41, 41, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_GUTTER_BG, alg_color{46, 46, 46, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CATEGORY_BG, alg_color{46, 46, 46, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CATEGORY_FG, alg_color{242, 242, 242, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_LINE_COLOR, alg_color{56, 56, 56, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_TEXT_COLOR, alg_color{220, 220, 220, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_VALUE_COLOR, alg_color{237, 237, 237, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SEL_BG, alg_color{113, 96, 232, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SEL_TEXT, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_DISABLED_COLOR, alg_color{136, 136, 136, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SCROLL_BG, alg_color{35, 35, 35, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SCROLL_THUMB, alg_color{100, 100, 100, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BTN_BG, alg_color{58, 58, 58, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BTN_FG, alg_color{237, 237, 237, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_POPUP_BG, alg_color{43, 43, 43, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_POPUP_BORDER, alg_color{69, 69, 69, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_ACCENT, alg_color{145, 132, 238, 255});
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROP_BORDER_STYLE, 1.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    PropertyGrid& vs2026_light_theme() {
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BG, alg_color{250, 251, 254, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CELL_BG, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_GUTTER_BG, alg_color{236, 239, 247, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CATEGORY_BG, alg_color{236, 239, 247, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_CATEGORY_FG, alg_color{24, 26, 38, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_LINE_COLOR, alg_color{214, 219, 232, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_TEXT_COLOR, alg_color{36, 40, 56, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_VALUE_COLOR, alg_color{24, 26, 36, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SEL_BG, alg_color{112, 72, 232, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SEL_TEXT, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_DISABLED_COLOR, alg_color{140, 146, 166, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SCROLL_BG, alg_color{242, 244, 249, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_SCROLL_THUMB, alg_color{172, 178, 196, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BTN_BG, alg_color{230, 234, 246, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_BTN_FG, alg_color{36, 40, 56, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_POPUP_BG, alg_color{255, 255, 255, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_POPUP_BORDER, alg_color{196, 202, 220, 255});
        alg_widget_set_style_color_all(handle_, ALGUI_STYLE_PROP_ACCENT, alg_color{112, 72, 232, 255});
        alg_widget_set_style_number(handle_, ALGUI_STYLE_PROP_BORDER_STYLE, 1.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }

    int32_t add_row(const algui_prop_row_desc& desc) {
        return algui_prop_grid_add_row(handle_, &desc);
    }
    PropertyGrid& add_category(const char* title_utf8, bool collapsed = false,
                               const char* desc_utf8 = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = title_utf8;
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_CATEGORY;
        d.flags = collapsed ? ALGUI_PROP_FLAG_COLLAPSED : 0u;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& add_text(const char* name_utf8, const char* value_utf8,
                           const char* desc_utf8 = nullptr, uint32_t flags = 0u,
                           int32_t indent = 0, void* user = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = name_utf8;
        d.value_utf8 = value_utf8;
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_TEXT;
        d.flags = flags;
        d.indent = indent;
        d.user_data = user;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& add_int(const char* name_utf8, const char* value_utf8,
                          const char* desc_utf8 = nullptr, uint32_t flags = 0u,
                          int32_t indent = 0, void* user = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = name_utf8;
        d.value_utf8 = value_utf8;
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_INT;
        d.flags = flags;
        d.indent = indent;
        d.user_data = user;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& add_bool(const char* name_utf8, bool value,
                           const char* desc_utf8 = nullptr, uint32_t flags = 0u,
                           int32_t indent = 0, void* user = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = name_utf8;
        d.value_utf8 = value ? "真" : "假";
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_BOOL;
        d.flags = flags;
        d.indent = indent;
        d.user_data = user;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& add_enum(const char* name_utf8, const char* value_utf8,
                           const char* options_utf8, const char* desc_utf8 = nullptr,
                           uint32_t flags = 0u, int32_t indent = 0, void* user = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = name_utf8;
        d.value_utf8 = value_utf8;
        d.options_utf8 = options_utf8;
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_ENUM;
        d.flags = flags;
        d.indent = indent;
        d.user_data = user;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& add_color(const char* name_utf8, uint32_t color_argb,
                            const char* desc_utf8 = nullptr, uint32_t flags = 0u,
                            int32_t indent = 0, void* user = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = name_utf8;
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_COLOR;
        d.flags = flags;
        d.color_argb = color_argb;
        d.indent = indent;
        d.user_data = user;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& add_ellipsis(const char* name_utf8, const char* value_utf8,
                               const char* desc_utf8 = nullptr, uint32_t flags = 0u,
                               int32_t indent = 0, void* user = nullptr) {
        algui_prop_row_desc d{};
        d.struct_size = sizeof(d);
        d.name_utf8 = name_utf8;
        d.value_utf8 = value_utf8;
        d.description_utf8 = desc_utf8;
        d.kind = ALGUI_PROP_ELLIPSIS;
        d.flags = flags;
        d.indent = indent;
        d.user_data = user;
        (void)algui_prop_grid_add_row(handle_, &d);
        return *this;
    }
    PropertyGrid& select(int32_t row) { algui_prop_grid_set_selected(handle_, row); return *this; }
    PropertyGrid& scroll_row(int32_t row) { algui_prop_grid_set_scroll_row(handle_, row); return *this; }
    PropertyGrid& on_select(algui_prop_grid_select_fn fn, void* user = nullptr) {
        algui_prop_grid_on_select(handle_, fn, user);
        return *this;
    }
    PropertyGrid& on_change(algui_prop_grid_change_fn fn, void* user = nullptr) {
        algui_prop_grid_on_change(handle_, fn, user);
        return *this;
    }
    PropertyGrid& on_action(algui_prop_grid_action_fn fn, void* user = nullptr) {
        algui_prop_grid_on_action(handle_, fn, user);
        return *this;
    }
    PropertyGrid& on_context_menu(algui_prop_grid_context_menu_fn fn, void* user = nullptr) {
        algui_prop_grid_on_context_menu(handle_, fn, user);
        return *this;
    }

    int32_t    row_count() const { return algui_prop_grid_row_count(handle_); }
    int32_t    selected() const { return algui_prop_grid_selected(handle_); }
    int32_t    scroll_row() const { return algui_prop_grid_scroll_row(handle_); }
    int32_t    editing_row() const { return algui_prop_grid_editing_row(handle_); }
    alg_widget edit_box() const { return algui_prop_grid_edit_box(handle_); }
    uint32_t   color(int32_t row) const { return algui_prop_grid_get_color(handle_, row); }
};

// 布局项、弹性容器、网格、锚定容器和滚动区。

namespace detail {
inline void set_layout_pct(alg_widget w, const char* prop, float pct) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.6g%%", static_cast<double>(pct));
    alg_widget_set_style_string(w, prop, buf, ALG_STYLE_ANY_STATE);
}
} // namespace detail

/// 任意控件的布局子项属性链式包装（用于 Flex / Grid / Anchor 的子控件）
class LayoutItem {
public:
    LayoutItem() = default;
    explicit LayoutItem(alg_widget handle) : handle_(handle) {}

    alg_widget handle() const noexcept { return handle_; }

    LayoutItem& width(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_WIDTH, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& width(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_WIDTH, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& width_pct(float pct) { detail::set_layout_pct(handle_, ALGUI_STYLE_WIDTH, pct); return *this; }
    LayoutItem& height(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_HEIGHT, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& height(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_HEIGHT, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& height_pct(float pct) { detail::set_layout_pct(handle_, ALGUI_STYLE_HEIGHT, pct); return *this; }
    LayoutItem& min_width(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MIN_WIDTH, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& max_width(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MAX_WIDTH, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& min_height(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MIN_HEIGHT, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& max_height(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MAX_HEIGHT, px, ALG_STYLE_ANY_STATE); return *this; }

    LayoutItem& flex_grow(float g) { alg_widget_set_style_number(handle_, ALGUI_STYLE_FLEX_GROW, g, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& flex_shrink(float s) { alg_widget_set_style_number(handle_, ALGUI_STYLE_FLEX_SHRINK, s, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& flex_basis(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_FLEX_BASIS, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& flex_basis(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_FLEX_BASIS, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& align_self(algui_align_items a) { alg_widget_set_style_number(handle_, ALGUI_STYLE_ALIGN_SELF, static_cast<float>(a), ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& align_self(const char* a) { alg_widget_set_style_string(handle_, ALGUI_STYLE_ALIGN_SELF, a, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& order(int32_t o) { alg_widget_set_style_number(handle_, ALGUI_STYLE_FLEX_ORDER, static_cast<float>(o), ALG_STYLE_ANY_STATE); return *this; }

    LayoutItem& margin(float all) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN, all, ALG_STYLE_ANY_STATE);
        return *this;
    }
    LayoutItem& margin(float tb, float lr) {
        return margin(tb, lr, tb, lr);
    }
    LayoutItem& margin(float t, float r, float b, float l) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_TOP, t, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_RIGHT, r, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_BOTTOM, b, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_LEFT, l, ALG_STYLE_ANY_STATE);
        return *this;
    }
    LayoutItem& margin_left(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_LEFT, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& margin_right(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_RIGHT, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& margin_top(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_TOP, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& margin_bottom(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_MARGIN_BOTTOM, px, ALG_STYLE_ANY_STATE); return *this; }

    LayoutItem& grid_cell(int32_t col, int32_t row, int32_t col_span = 1, int32_t row_span = 1) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_GRID_COL, static_cast<float>(col), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_GRID_ROW, static_cast<float>(row), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_GRID_COL_SPAN, static_cast<float>(col_span), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_GRID_ROW_SPAN, static_cast<float>(row_span), ALG_STYLE_ANY_STATE);
        return *this;
    }

    LayoutItem& left(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_LEFT, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& left(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_LEFT, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& top(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_TOP, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& top(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_TOP, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& right(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_RIGHT, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& right(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_RIGHT, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& bottom(float px) { alg_widget_set_style_number(handle_, ALGUI_STYLE_BOTTOM, px, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& bottom(const char* len) { alg_widget_set_style_string(handle_, ALGUI_STYLE_BOTTOM, len, ALG_STYLE_ANY_STATE); return *this; }
    LayoutItem& inset(float all) { return top(all).right(all).bottom(all).left(all); }
    LayoutItem& inset(float tb, float lr) { return top(tb).right(lr).bottom(tb).left(lr); }
    LayoutItem& anchor(float ax, float ay) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_ANCHOR_X, ax, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_ANCHOR_Y, ay, ALG_STYLE_ANY_STATE);
        return *this;
    }

private:
    alg_widget handle_ =  0;
};

inline LayoutItem layout_item(alg_widget w) { return LayoutItem(w); }
template <typename Derived>
inline LayoutItem layout_item(const WidgetApi<Derived>& w) { return LayoutItem(w.handle()); }
inline void layout_apply(alg_widget w) { algui_layout_apply(w); }

template <typename Derived>
class LayoutContainerApi : public WidgetApi<Derived> {
public:
    LayoutContainerApi() = default;
    explicit LayoutContainerApi(alg_widget handle) : WidgetApi<Derived>(handle) {}

    Derived& fill_parent(bool on = true, float margin = 0.0f) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_FILL_PARENT, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        if (margin != 0.0f) {
            alg_widget_set_style_number(this->handle_, ALGUI_STYLE_FILL_MARGIN, margin, ALG_STYLE_ANY_STATE);
        }
        return this->me();
    }
    Derived& gap(float px) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_GAP, px, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& row_gap(float px) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_ROW_GAP, px, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& column_gap(float px) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_COLUMN_GAP, px, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& padding(float all) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_PADDING, all, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& padding(float tb, float lr) { return padding(tb, lr, tb, lr); }
    Derived& padding(float t, float r, float b, float l) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_PADDING_TOP, t, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_PADDING_RIGHT, r, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_PADDING_BOTTOM, b, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_PADDING_LEFT, l, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& background(alg_color c) {
        alg_widget_set_style_color_all(this->handle_, ALG_STYLE_BACKGROUND, c);
        return this->me();
    }
    Derived& radius(float r) {
        alg_widget_set_style_number(this->handle_, ALG_STYLE_BORDER_RADIUS, r, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& border(float width, alg_color color) {
        alg_widget_set_style_number(this->handle_, ALG_STYLE_BORDER_WIDTH, width, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color_all(this->handle_, ALG_STYLE_BORDER_COLOR, color);
        return this->me();
    }
    Derived& width(float px) { alg_widget_set_style_number(this->handle_, ALGUI_STYLE_WIDTH, px, ALG_STYLE_ANY_STATE); return this->me(); }
    Derived& height(float px) { alg_widget_set_style_number(this->handle_, ALGUI_STYLE_HEIGHT, px, ALG_STYLE_ANY_STATE); return this->me(); }
    Derived& flex_grow(float g) { alg_widget_set_style_number(this->handle_, ALGUI_STYLE_FLEX_GROW, g, ALG_STYLE_ANY_STATE); return this->me(); }
    Derived& margin(float t, float r, float b, float l) {
        LayoutItem(this->handle_).margin(t, r, b, l);
        return this->me();
    }
    Derived& apply() { algui_layout_apply(this->handle_); return this->me(); }
};

template <typename Derived>
class FlexApi : public LayoutContainerApi<Derived> {
public:
    FlexApi() = default;
    explicit FlexApi(alg_widget handle) : LayoutContainerApi<Derived>(handle) {}

    Derived& justify(algui_justify_content j) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_JUSTIFY_CONTENT, static_cast<float>(j), ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& justify(const char* j) {
        alg_widget_set_style_string(this->handle_, ALGUI_STYLE_JUSTIFY_CONTENT, j, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& align_items(algui_align_items a) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_ALIGN_ITEMS, static_cast<float>(a), ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& align_items(const char* a) {
        alg_widget_set_style_string(this->handle_, ALGUI_STYLE_ALIGN_ITEMS, a, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& flex_wrap(bool on = true) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_FLEX_WRAP, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return this->me();
    }
    Derived& direction(algui_flex_direction d) {
        alg_widget_set_style_number(this->handle_, ALGUI_STYLE_FLEX_DIRECTION, static_cast<float>(d), ALG_STYLE_ANY_STATE);
        return this->me();
    }
};

class Column : public FlexApi<Column> {
public:
    Column() = default;
    explicit Column(alg_widget handle) : FlexApi<Column>(handle) {}
};

class Row : public FlexApi<Row> {
public:
    Row() = default;
    explicit Row(alg_widget handle) : FlexApi<Row>(handle) {}
};

class Grid : public LayoutContainerApi<Grid> {
public:
    Grid() = default;
    explicit Grid(alg_widget handle) : LayoutContainerApi<Grid>(handle) {}

    Grid& columns(int32_t cols) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_GRID_COLUMNS, static_cast<float>(cols), ALG_STYLE_ANY_STATE);
        return *this;
    }
    Grid& row_height(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_GRID_ROW_HEIGHT, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
};

class Anchor : public LayoutContainerApi<Anchor> {
public:
    Anchor() = default;
    explicit Anchor(alg_widget handle) : LayoutContainerApi<Anchor>(handle) {}
};

class ScrollView : public LayoutContainerApi<ScrollView> {
public:
    ScrollView() = default;
    explicit ScrollView(alg_widget handle) : LayoutContainerApi<ScrollView>(handle) {}

    ScrollView& content_height(float h) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_CONTENT_HEIGHT, h, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ScrollView& scroll_step(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_SCROLL_STEP, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ScrollView& scrollbar_mode(int32_t mode) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_SCROLLBAR_MODE, static_cast<float>(mode), ALG_STYLE_ANY_STATE);
        return *this;
    }
    float offset() const { return algui_scroll_view_offset(handle_); }
    ScrollView& set_offset(float y) { algui_scroll_view_set_offset(handle_, y); return *this; }
    bool scroll_to(alg_widget child) { return algui_scroll_view_scroll_to(handle_, child) != 0; }
};

// 停靠面板、列表、树、状态栏、组合框、控制台与代码编辑器。

class DockPane : public WidgetApi<DockPane> {
public:
    DockPane() = default;
    explicit DockPane(alg_widget handle) : WidgetApi<DockPane>(handle) {}

    DockPane& tabs_bottom(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_DOCK_TABS_BOTTOM, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    DockPane& divider_width(float px) {
        alg_widget_set_style_number(handle_, "dock-divider-line-width", px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    DockPane& new_pane_share(float ratio) {
        alg_widget_set_style_number(handle_, "dock-new-pane-share", ratio, ALG_STYLE_ANY_STATE);
        return *this;
    }
    DockPane& fill_parent(bool on = true, float margin = 0.0f) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_FILL_PARENT, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_FILL_MARGIN, margin, ALG_STYLE_ANY_STATE);
        return *this;
    }
    alg_widget add(const char* title_utf8, alg_widget relative =  0,
                    algui_dock_side side = ALGUI_DOCK_CENTER) {
        return algui_dock_add(handle_, title_utf8, relative, side);
    }
    DockPane& select(alg_widget body) { algui_dock_select(handle_, body); return *this; }
    DockPane& set_pane_visible(alg_widget body, bool vis) {
        algui_dock_set_pane_visible(handle_, body, vis ? 1 : 0);
        return *this;
    }
    alg_widget selected(alg_widget body) const { return algui_dock_selected(handle_, body); }
};

class ListView : public WidgetApi<ListView> {
public:
    ListView() = default;
    explicit ListView(alg_widget handle) : WidgetApi<ListView>(handle) {}

    ListView& view_mode(alg_list_view_mode mode) {
        algui_list_view_set_view_mode(handle_, static_cast<int32_t>(mode));
        return *this;
    }
    alg_list_view_mode view_mode() const {
        return static_cast<alg_list_view_mode>(algui_list_view_view_mode(handle_));
    }
    ListView& group_full_toggle(bool on = true) {
        algui_list_view_set_group_header_full_toggle(handle_, on ? 1 : 0);
        return *this;
    }
    ListView& row_height(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_LIST_ROW_HEIGHT, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ListView& header_height(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_LIST_HEADER_HEIGHT, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ListView& tile_size(float w, float h) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_LIST_TILE_WIDTH, w, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(handle_, ALGUI_STYLE_LIST_TILE_HEIGHT, h, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ListView& icon_size(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_LIST_ICON_SIZE, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ListView& item_gap(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_LIST_ITEM_GAP, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    ListView& column_defs(const alg_list_column* cols, int32_t count) {
        algui_list_view_set_column_defs(handle_, cols, count);
        return *this;
    }
    ListView& columns(const float* widths, const char* const* titles, int32_t count) {
        algui_list_view_set_columns(handle_, widths, titles, count);
        return *this;
    }
    int32_t add_group(const char* title_utf8) { return algui_list_view_add_group(handle_, title_utf8); }
    int32_t add_row(const char* const* cells, int32_t count) {
        return algui_list_view_add_row(handle_, cells, count);
    }
    int32_t add_item(const char* label_utf8, alg_image icon =  0, int32_t group = -1) {
        const int32_t row = algui_list_view_add_row(handle_, &label_utf8, 1);
        if (row >= 0) {
            if (group >= 0) algui_list_view_set_row_group(handle_, row, group);
            if (icon != 0) algui_list_view_set_row_icon(handle_, row, icon);
        }
        return row;
    }
    ListView& clear_rows() { algui_list_view_clear_rows(handle_); return *this; }
    ListView& set_selected(int32_t row) { algui_list_view_set_selected(handle_, row); return *this; }
    int32_t   selected() const { return algui_list_view_selected(handle_); }
    ListView& on_select(algui_list_select_fn fn, void* user = nullptr) {
        algui_list_view_on_select(handle_, fn, user);
        return *this;
    }
    ListView& on_activate(algui_list_select_fn fn, void* user = nullptr) {
        algui_list_view_on_activate(handle_, fn, user);
        return *this;
    }
};

class Tree : public WidgetApi<Tree> {
public:
    Tree() = default;
    explicit Tree(alg_widget handle) : WidgetApi<Tree>(handle) {}

    Tree& model(const alg_item_model* m) { algui_tree_set_model(handle_, m); return *this; }
    Tree& expand_all() { algui_tree_expand_all(handle_); return *this; }
    Tree& collapse_all() { algui_tree_collapse_all(handle_); return *this; }
    Tree& node_icon(int32_t id, alg_image icon) {
        algui_tree_set_node_icon(handle_, id, icon);
        return *this;
    }
    Tree& select(int32_t id) { algui_tree_set_selected(handle_, id); return *this; }
    Tree& on_select(algui_tree_select_fn fn, void* user = nullptr) {
        algui_tree_on_select(handle_, fn, user);
        return *this;
    }
    Tree& on_activate(algui_tree_activate_fn fn, void* user = nullptr) {
        algui_tree_on_activate(handle_, fn, user);
        return *this;
    }
    Tree& on_double_click(algui_tree_activate_fn fn, void* user = nullptr) {
        algui_tree_on_double_click(handle_, fn, user);
        return *this;
    }
};

class StatusBar : public WidgetApi<StatusBar> {
public:
    StatusBar() = default;
    explicit StatusBar(alg_widget handle) : WidgetApi<StatusBar>(handle) {}

    StatusBar& size_grip(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_STATUSBAR_SIZE_GRIP, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    StatusBar& item_pad(float px) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_BAR_ITEM_PAD, px, ALG_STYLE_ANY_STATE);
        return *this;
    }
    int32_t add_spring(const char* text_utf8 = "") { return algui_status_bar_add_spring(handle_, text_utf8); }
    int32_t add_panel(const char* text_utf8, float width = 0.0f) {
        return algui_status_bar_add_panel(handle_, text_utf8, width);
    }
    StatusBar& panel_text(int32_t idx, const char* text_utf8) {
        algui_status_bar_set_panel_text(handle_, idx, text_utf8);
        return *this;
    }
    StatusBar& panel_icon(int32_t idx, alg_image icon) {
        algui_status_bar_set_panel_icon(handle_, idx, icon);
        return *this;
    }
    StatusBar& panel_flags(int32_t idx, uint32_t flags) {
        algui_status_bar_set_panel_flags(handle_, idx, flags);
        return *this;
    }
    StatusBar& panel_tooltip(int32_t idx, const char* tip_utf8) {
        algui_status_bar_set_panel_tooltip(handle_, idx, tip_utf8);
        return *this;
    }
    StatusBar& simple(bool on) { algui_status_bar_set_simple(handle_, on ? 1 : 0); return *this; }
    StatusBar& simple_text(const char* text_utf8) {
        algui_status_bar_set_simple_text(handle_, text_utf8);
        return *this;
    }
    StatusBar& on_click(algui_status_bar_click_fn fn, void* user = nullptr) {
        algui_status_bar_on_click(handle_, fn, user);
        return *this;
    }
};

class ComboBox : public WidgetApi<ComboBox> {
public:
    ComboBox() = default;
    explicit ComboBox(alg_widget handle) : WidgetApi<ComboBox>(handle) {}

    ComboBox& add(const char* text_utf8) { algui_combo_box_add_item(handle_, text_utf8); return *this; }
    ComboBox& select(int32_t idx) { algui_combo_box_set_selected(handle_, idx); return *this; }
    int32_t   selected() const { return algui_combo_box_selected(handle_); }
    ComboBox& editable(bool on = true) { algui_combo_box_set_editable(handle_, on ? 1 : 0); return *this; }
    bool      is_editable() const { return algui_combo_box_editable(handle_) != 0; }
    ComboBox& edit_text(const char* text_utf8) { algui_combo_box_set_text(handle_, text_utf8); return *this; }
    ComboBox& on_change(algui_combo_box_change_fn fn, void* user = nullptr) {
        algui_combo_box_on_change(handle_, fn, user);
        return *this;
    }
    ComboBox& on_text_change(algui_combo_box_text_fn fn, void* user = nullptr) {
        algui_combo_box_on_text_change(handle_, fn, user);
        return *this;
    }
};

class Console : public WidgetApi<Console> {
public:
    Console() = default;
    explicit Console(alg_widget handle) : WidgetApi<Console>(handle) {}

    Console& add(int32_t lvl, const char* text_utf8, const char* tag_utf8 = nullptr) {
        algui_console_add(handle_, lvl, tag_utf8, text_utf8);
        return *this;
    }
    Console& clear() { algui_console_clear(handle_); return *this; }
};

class CodeEditor : public WidgetApi<CodeEditor> {
public:
    CodeEditor() = default;
    explicit CodeEditor(alg_widget handle) : WidgetApi<CodeEditor>(handle) {}

    bool load_source(const char* src_utf8, int32_t* err_line = nullptr) {
        return algui_code_editor_load_source(handle_, src_utf8, err_line) != 0;
    }
    CodeEditor& show_grid(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_CODE_SHOW_GRID, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    CodeEditor& show_line_numbers(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_CODE_SHOW_LINE_NUMBERS, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    CodeEditor& show_folds(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_CODE_SHOW_FOLDS, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    CodeEditor& show_gutter_marks(bool on = true) {
        alg_widget_set_style_number(handle_, ALGUI_STYLE_CODE_SHOW_GUTTER_MARKS, on ? 1.0f : 0.0f, ALG_STYLE_ANY_STATE);
        return *this;
    }
    CodeEditor& on_change(algui_code_editor_change_fn fn, void* user = nullptr) {
        algui_code_editor_on_change(handle_, fn, user);
        return *this;
    }
    CodeEditor& on_draft(algui_code_editor_change_fn fn, void* user = nullptr) {
        algui_code_editor_on_draft(handle_, fn, user);
        return *this;
    }
    CodeEditor& on_gutter_click(algui_code_editor_gutter_fn fn, void* user = nullptr) {
        algui_code_editor_on_gutter_click(handle_, fn, user);
        return *this;
    }
    CodeEditor& set_row_flags(int32_t row, uint32_t flags) {
        algui_code_editor_set_row_flags(handle_, row, flags);
        return *this;
    }
    CodeEditor& fold_all(bool folded) {
        algui_code_editor_fold_all(handle_, folded ? 1 : 0);
        return *this;
    }
    CodeEditor& scroll_to_row(int32_t row) {
        algui_code_editor_scroll_to_row(handle_, row);
        return *this;
    }
    CodeEditor& decl_insert_defaults(bool enable) {
        algui_code_editor_set_decl_insert_defaults(handle_, enable ? 1 : 0);
        return *this;
    }
    bool decl_insert_defaults() const {
        return algui_code_editor_decl_insert_defaults(handle_) != 0;
    }
    CodeEditor& on_param_provider(algui_code_editor_param_provider_fn fn, void* user = nullptr) {
        algui_code_editor_set_param_provider(handle_, fn, user);
        return *this;
    }
    int32_t toggle_param_expand(int32_t row) {
        return algui_code_editor_toggle_param_expand(handle_, row);
    }
    bool is_param_expanded(int32_t row) const {
        return algui_code_editor_is_param_expanded(handle_, row) != 0;
    }
    int32_t param_count(int32_t row) const {
        return algui_code_editor_param_count(handle_, row);
    }
    CodeEditor& set_search_highlight(const char* query_utf8, bool match_case = false,
                                     bool whole_word = false, int32_t cur_row = -1,
                                     int32_t cur_col = -1, int32_t cur_byte_start = -1,
                                     int32_t cur_byte_len = 0) {
        algui_code_editor_set_search_highlight(handle_, query_utf8, match_case ? 1 : 0,
                                               whole_word ? 1 : 0, cur_row, cur_col,
                                               cur_byte_start, cur_byte_len);
        return *this;
    }
    bool select_cell_range(int32_t row, int32_t col, int32_t byte_start, int32_t byte_len) {
        return algui_code_editor_select_cell_range(handle_, row, col, byte_start, byte_len) != 0;
    }
};

class FindReplace : public WidgetApi<FindReplace> {
public:
    FindReplace() = default;
    explicit FindReplace(alg_widget handle) : WidgetApi<FindReplace>(handle) {}

    FindReplace& find_text(const char* text_utf8) {
        algui_find_replace_set_find_text(handle_, text_utf8);
        return *this;
    }
    FindReplace& replace_text(const char* text_utf8) {
        algui_find_replace_set_replace_text(handle_, text_utf8);
        return *this;
    }
    FindReplace& resize_to_content() {
        algui_find_replace_resize_to_content(handle_);
        return *this;
    }
    alg_widget part(int32_t id) const { return algui_find_replace_part(handle_, id); }
    void close() { algui_find_replace_close(handle_); }
};

class FileDialog : public WidgetApi<FileDialog> {
public:
    FileDialog() = default;
    explicit FileDialog(alg_widget handle) : WidgetApi<FileDialog>(handle) {}

    FileDialog& navigate(const char* dir_utf8) {
        algui_file_dialog_navigate(handle_, dir_utf8);
        return *this;
    }
    FileDialog& view_mode(int32_t mode) {
        algui_file_dialog_set_view_mode(handle_, mode);
        return *this;
    }
    FileDialog& filter_index(int32_t idx) {
        algui_file_dialog_set_filter_index(handle_, idx);
        return *this;
    }
    int32_t selected_count() const { return algui_file_dialog_selected_count(handle_); }
    alg_widget part(int32_t id) const { return algui_file_dialog_part(handle_, id); }
    void accept() { algui_file_dialog_accept(handle_); }
    void cancel() { algui_file_dialog_cancel(handle_); }
};

class EditFile : public WidgetApi<EditFile> {
public:
    EditFile() = default;
    explicit EditFile(alg_widget handle) : WidgetApi<EditFile>(handle) {}

    EditFile& mode(int32_t m) { algui_edit_file_set_mode(handle_, m); return *this; }
    EditFile& filters(const char* f, int32_t idx = 0) {
        algui_edit_file_set_filters(handle_, f, idx);
        return *this;
    }
    EditFile& default_dir(const char* dir_utf8) {
        algui_edit_file_set_default_dir(handle_, dir_utf8);
        return *this;
    }
    EditFile& relative_dir(const char* base_dir_utf8) {
        algui_edit_file_set_relative_dir(handle_, base_dir_utf8);
        return *this;
    }
    EditFile& editable(bool on) { algui_edit_file_set_editable(handle_, on ? 1 : 0); return *this; }
    EditFile& path(const char* p) { algui_edit_file_set_path(handle_, p); return *this; }
    EditFile& on_change(algui_edit_file_change_fn fn, void* user = nullptr) {
        algui_edit_file_on_change(handle_, fn, user);
        return *this;
    }
    void browse() { algui_edit_file_browse(handle_); }
};

// 注册扩展控件。

class Extras {
public:
    explicit Extras(alg_engine engine) : registered_(algui_extras_register(engine)) {}
    explicit Extras(const Engine& engine) : Extras(engine.handle()) {}

    /// 扩展控件类的数量。
    static constexpr int kClassCount = ALGUI_EXTRAS_CLASS_COUNT;
    bool ok() const noexcept { return registered_ == kClassCount; }
    int  registered() const noexcept { return registered_; }

private:
    int registered_ = 0;
};

// 使用 Ui 创建扩展控件。

inline IconButton icon_button(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_ICON_BUTTON, &r);
    IconButton button(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') button.text(text_utf8);
    return button;
}

inline ImageButton image_button(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_IMAGE_BUTTON, &r);
    ImageButton button(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') button.text(text_utf8);
    return button;
}

inline EditBox edit_box(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_EDIT_BOX, &r);
    EditBox box(w);
    if (text_utf8 != nullptr && text_utf8[0] != '\0') box.text(text_utf8);
    return box;
}

inline CheckBox check_box(const Ui& ui, const alg_rect& r, const char* text_utf8 = "") {
    alg_widget w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_CHECK_BOX, &r);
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
    alg_widget w = alg_widget_create_ex(ui.handle(), ALGUI_CLASS_GROUP_BOX, &r);
    GroupBox box(w);
    if (title_utf8 != nullptr && title_utf8[0] != '\0') box.text(title_utf8);
    return box;
}

inline Tab tab(const Ui& ui, const alg_rect& r) {
    return Tab(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_TAB, &r));
}

inline PropertyGrid property_grid(const Ui& ui, const alg_rect& r) {
    return PropertyGrid(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_PROPERTY_GRID, &r));
}

inline Column column(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return Column(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_COLUMN, &r));
}

inline Row row(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return Row(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_ROW, &r));
}

inline Grid grid(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return Grid(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_GRID, &r));
}

inline Anchor anchor(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return Anchor(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_ANCHOR, &r));
}

inline ScrollView scroll_view(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return ScrollView(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_SCROLL_VIEW, &r));
}

inline DockPane dock_pane(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return DockPane(algui_dock_create(ui.handle(), &r));
}

inline ListView list_view(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return ListView(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_LIST_VIEW, &r));
}

inline Tree tree(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return Tree(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_TREE, &r));
}

inline StatusBar status_bar(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return StatusBar(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_STATUSBAR, &r));
}

inline ComboBox combo_box(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return ComboBox(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_COMBO_BOX, &r));
}

inline Console console(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return Console(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_CONSOLE, &r));
}

inline CodeEditor code_editor(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return CodeEditor(alg_widget_create_ex(ui.handle(), ALGUI_CLASS_CODE_EDITOR, &r));
}

inline EditFile edit_file(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return EditFile(algui_edit_file_create(ui.handle(), &r));
}

//  卷帘导航菜单（algui.roll_menu）

class RollMenu : public WidgetApi<RollMenu> {
public:
    RollMenu() = default;
    explicit RollMenu(alg_widget handle) : WidgetApi<RollMenu>(handle) {}

    RollMenu& single_expand(bool on = true) {
        algui_roll_menu_set_single_expand(handle_, on ? 1 : 0);
        return *this;
    }
    RollMenu& layout_mode(int32_t mode) {
        algui_roll_menu_set_layout_mode(handle_, mode);
        return *this;
    }
    int32_t add_group(const char* title_utf8, bool expanded = false) {
        return algui_roll_menu_add_group(handle_, title_utf8, expanded ? 1 : 0);
    }
    int32_t insert_group(int32_t index, const char* title_utf8, bool expanded = false) {
        return algui_roll_menu_insert_group(handle_, index, title_utf8, expanded ? 1 : 0);
    }
    bool remove_group(int32_t group_id) {
        return algui_roll_menu_remove_group(handle_, group_id) != 0;
    }
    int32_t add_item(int32_t group_id, const char* title_utf8) {
        return algui_roll_menu_add_item(handle_, group_id, title_utf8);
    }
    int32_t insert_item(int32_t group_id, int32_t index, const char* title_utf8) {
        return algui_roll_menu_insert_item(handle_, group_id, index, title_utf8);
    }
    bool remove_item(int32_t group_id, int32_t item_id) {
        return algui_roll_menu_remove_item(handle_, group_id, item_id) != 0;
    }
    RollMenu& select_item(int32_t group_id, int32_t item_id) {
        algui_roll_menu_select_item(handle_, group_id, item_id);
        return *this;
    }
    int32_t selected_group() const { return algui_roll_menu_selected_group(handle_); }
    int32_t selected_item() const { return algui_roll_menu_selected_item(handle_); }
    RollMenu& on_group_change(algui_roll_group_fn fn, void* user = nullptr) {
        algui_roll_menu_on_group_change(handle_, fn, user);
        return *this;
    }
    RollMenu& on_item_select(algui_roll_item_fn fn, void* user = nullptr) {
        algui_roll_menu_on_item_select(handle_, fn, user);
        return *this;
    }
    RollMenu& on_item_click(algui_roll_item_fn fn, void* user = nullptr) {
        algui_roll_menu_on_item_click(handle_, fn, user);
        return *this;
    }
};

inline RollMenu roll_menu(const Ui& ui, const alg_rect& r = alg_rect{0, 0, 0, 0}) {
    return RollMenu(algui_roll_menu_create(ui.handle(), &r));
}

} // namespace algui
