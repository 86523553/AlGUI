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

Button::Button(Engine& engine) : Widget(engine, WidgetKind::Button) {
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
    theme_ = default_button_theme();
    set_text_align(HAlign::Center, VAlign::Middle);

    // 对应 ExDUIR 的 OBJECT_STYLE_EX_FOCUSABLE|TABSTOP、XCGUI 的 SetFocus/KillFocus + KeyDown
    set_focusable(true);
    // 对应 XBtn_EnableCursorHand / SetCursor(IDC_HAND)
    set_cursor(Cursor::Hand);
}

/// 内置按钮只画"状态 + 几何 + 文本"：
/// 调色板按 visual_state() 选色，可选线性渐变背景、可选圆角边框、focus-visible 焦点环。
/// 动效（涟漪、缩放、发光）一律交给扩展层，不在这里硬编码。
void Button::paint(Canvas& c) {
    const WidgetState state = visual_state();
    const int state_i = state_index(state);

    const Color bg = theme_.bg[state_i];
    const Color fg = theme_.text[state_i];
    const Color border = theme_.border[state_i];

    const bool use_gradient = theme_.gradient_begin.a > 0 && theme_.gradient_end.a > 0 &&
                              state != WidgetState::Disabled;

    if (use_gradient) {
        c.fill_round_rect_gradient(bounds_, theme_.radius, theme_.gradient_begin,
                                   theme_.gradient_end, theme_.gradient_horizontal);
        // 渐变之上叠一层半透明状态色做反馈（ExDUIR 渐变按钮的 hover 覆盖层思路）
        uint8_t overlay_alpha = 0;
        if (state == WidgetState::Pressed)      overlay_alpha = 70;
        else if (state == WidgetState::Checked) overlay_alpha = 90;
        else if (state == WidgetState::Hover)   overlay_alpha = 40;
        if (overlay_alpha > 0) {
            c.fill_round_rect(bounds_, theme_.radius,
                              Color{bg.r, bg.g, bg.b, overlay_alpha});
        }
    } else if (bg.a > 0) {
        c.fill_round_rect(bounds_, theme_.radius, bg);
    }

    if (theme_.border_width > 0.0f && border.a > 0) {
        c.stroke_round_rect(bounds_, theme_.radius, border, theme_.border_width);
    }

    // 焦点环：只在 focus-visible（键盘导航）时画，鼠标点击不留环
    if (focused() && focus_visible() && enabled_) {
        const float ring_radius = theme_.radius > 3.0f ? theme_.radius - 2.0f : 0.0f;
        c.stroke_round_rect(inset(bounds_, 2.5f), ring_radius, Color{fg.r, fg.g, fg.b, 150}, 1.5f);
    }

    if (!text_.empty()) {
        RectF text_rect = bounds_;
        text_rect.x += theme_.text_padding_x;
        text_rect.w -= theme_.text_padding_x * 2.0f;
        if (state == WidgetState::Pressed) {
            text_rect.x += theme_.press_offset_x;
            text_rect.y += theme_.press_offset_y;
        }
        const TextRun run{&text_, &style_};
        c.draw_text(run, text_rect, fg, halign_, valign_);
    }
}

} // namespace alg
