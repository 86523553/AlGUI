#include "widgets/widgets.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

ButtonTheme default_button_theme() {
    ButtonTheme theme{};
    auto set = [&theme](WidgetState state, Color bg, Color border, Color text) {
        const int i = state_index(state);
        theme.bg[i] = bg;
        theme.border[i] = border;
        theme.text[i] = text;
    };

    const Color none{0, 0, 0, 0};
    set(WidgetState::Normal,   rgba(62, 102, 168), none, rgba(255, 255, 255));
    set(WidgetState::Hover,    rgba(80, 124, 198), none, rgba(255, 255, 255));
    set(WidgetState::Pressed,  rgba(44, 76, 128),  none, rgba(226, 232, 242));
    set(WidgetState::Checked,  rgba(46, 134, 96),  none, rgba(255, 255, 255));
    set(WidgetState::Disabled, rgba(64, 66, 72),   none, rgba(168, 170, 176));
    set(WidgetState::Focused,  rgba(62, 102, 168), none, rgba(255, 255, 255));

    theme.radius = 6.0f;
    theme.border_width = 0.0f;
    theme.press_offset_x = 0.0f;
    theme.press_offset_y = 1.0f;
    theme.text_padding_x = 10.0f;
    return theme;
}

/// 主题 → 命名样式属性。
/// 相同值重复写不会动 revision、也不会触发重绘，所以这里可以放心全量写。
void apply_button_theme(StyleValues& values, const ButtonTheme& theme) {
    for (int i = 0; i < state_index(WidgetState::Count); ++i) {
        values.set_color(style_names::kBackground, theme.bg[i], i);
        values.set_color(style_names::kBorderColor, theme.border[i], i);
        values.set_color(style_names::kTextColor, theme.text[i], i);
    }
    values.set_number(style_names::kBorderRadius, theme.radius);
    values.set_number(style_names::kBorderWidth, theme.border_width);
    values.set_number(style_names::kPaddingX, theme.text_padding_x);
    values.set_number(style_names::kPressOffsetX, theme.press_offset_x);
    values.set_number(style_names::kPressOffsetY, theme.press_offset_y);
    values.set_color(style_names::kGradientStart, theme.gradient_begin);
    values.set_color(style_names::kGradientEnd, theme.gradient_end);
    values.set_number(style_names::kGradientAxis, theme.gradient_horizontal ? 1.0f : 0.0f);
}

ButtonTheme read_button_theme(const StyleValues& values) {
    ButtonTheme theme{};
    for (int i = 0; i < state_index(WidgetState::Count); ++i) {
        theme.bg[i] = values.color(style_names::kBackground, Color{0, 0, 0, 0}, i);
        theme.border[i] = values.color(style_names::kBorderColor, Color{0, 0, 0, 0}, i);
        theme.text[i] = values.color(style_names::kTextColor, Color{0, 0, 0, 0}, i);
    }
    theme.radius = values.number(style_names::kBorderRadius, 6.0f);
    theme.border_width = values.number(style_names::kBorderWidth, 0.0f);
    theme.text_padding_x = values.number(style_names::kPaddingX, 10.0f);
    theme.press_offset_x = values.number(style_names::kPressOffsetX, 0.0f);
    theme.press_offset_y = values.number(style_names::kPressOffsetY, 1.0f);
    theme.gradient_begin = values.color(style_names::kGradientStart, Color{0, 0, 0, 0});
    theme.gradient_end = values.color(style_names::kGradientEnd, Color{0, 0, 0, 0});
    theme.gradient_horizontal = values.number(style_names::kGradientAxis, 0.0f) != 0.0f;
    return theme;
}

Button::Button(Engine& engine) : Widget(engine, WidgetKind::Button) {
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
    // 默认主题写进命名样式属性：之后"改主题"和"改样式"走的是同一条路
    apply_button_theme(style_values_, default_button_theme());
    set_text_align(HAlign::Center, VAlign::Middle);

    // 对应 ExDUIR 的 OBJECT_STYLE_EX_FOCUSABLE|TABSTOP、XCGUI 的 SetFocus/KillFocus + KeyDown
    set_focusable(true);
    // 对应 XBtn_EnableCursorHand / SetCursor(IDC_HAND)
    set_cursor(Cursor::Hand);
}

/// 内置按钮只画"状态 + 几何 + 文本"：
/// 状态 → 样式属性查值 → 圆角/边框/渐变 + focus-visible 焦点环。
/// 动效（涟漪、缩放、发光）一律交给扩展层，不在这里硬编码。
///
/// 关键：这里读的是**命名样式属性**，不是某个私有结构体。所以样式层写一句
/// `button { background-color: … } button:hover { … }` 就能改它 ——
/// 不需要给按钮加 setter，更不用改内核重编译。
void Button::paint(Canvas& c) {
    const WidgetState state = visual_state();
    const int32_t slot = state_index(state);
    const StyleValues& v = style_values_;

    const Color bg = v.color(style_names::kBackground, Color{0, 0, 0, 0}, slot);
    const Color fg = v.color(style_names::kTextColor, rgba(232, 234, 238), slot);
    const Color border = v.color(style_names::kBorderColor, Color{0, 0, 0, 0}, slot);

    const float radius = v.number(style_names::kBorderRadius, 6.0f);
    const float border_width = v.number(style_names::kBorderWidth, 0.0f);
    const float padding_x = v.number(style_names::kPaddingX, 10.0f);
    const float press_x = v.number(style_names::kPressOffsetX, 0.0f);
    const float press_y = v.number(style_names::kPressOffsetY, 1.0f);

    const Color gradient_begin = v.color(style_names::kGradientStart, Color{0, 0, 0, 0});
    const Color gradient_end = v.color(style_names::kGradientEnd, Color{0, 0, 0, 0});
    const bool gradient_horizontal = v.number(style_names::kGradientAxis, 0.0f) != 0.0f;

    const bool use_gradient = gradient_begin.a > 0 && gradient_end.a > 0 &&
                              state != WidgetState::Disabled;

    if (use_gradient) {
        c.fill_round_rect_gradient(bounds_, radius, gradient_begin, gradient_end,
                                   gradient_horizontal);
        // 渐变之上叠一层半透明状态色做反馈（ExDUIR 渐变按钮的 hover 覆盖层思路）
        uint8_t overlay_alpha = 0;
        if (state == WidgetState::Pressed)      overlay_alpha = 70;
        else if (state == WidgetState::Checked) overlay_alpha = 90;
        else if (state == WidgetState::Hover)   overlay_alpha = 40;
        if (overlay_alpha > 0) {
            c.fill_round_rect(bounds_, radius, Color{bg.r, bg.g, bg.b, overlay_alpha});
        }
    } else if (bg.a > 0) {
        c.fill_round_rect(bounds_, radius, bg);
    }

    if (border_width > 0.0f && border.a > 0) {
        c.stroke_round_rect(bounds_, radius, border, border_width);
    }

    // 焦点环：只在 focus-visible（键盘导航）时画，鼠标点击不留环
    if (focused() && focus_visible() && enabled_) {
        const float ring_radius = radius > 3.0f ? radius - 2.0f : 0.0f;
        c.stroke_round_rect(inset(bounds_, 2.5f), ring_radius, Color{fg.r, fg.g, fg.b, 150}, 1.5f);
    }

    if (!text_.empty()) {
        RectF text_rect = bounds_;
        text_rect.x += padding_x;
        text_rect.w -= padding_x * 2.0f;
        if (state == WidgetState::Pressed) {
            text_rect.x += press_x;
            text_rect.y += press_y;
        }
        const TextRun run{&text_, &style_};
        c.draw_text(run, text_rect, fg, halign_, valign_);
    }
}

} // namespace alg
