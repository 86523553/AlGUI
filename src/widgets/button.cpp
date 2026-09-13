#include "widgets/widgets.h"

#include "backend/backend.h"
#include "core/easing.h"
#include "core/engine.h"

#include <algorithm>
#include <cmath>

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
    theme.ripple = rgba(255, 255, 255, 110);
    theme.ripple_duration_ms = 380.0f;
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

void Button::start_ripple(float lx, float ly) {
    ripple_.x = std::clamp(lx, 0.0f, bounds_.w);
    ripple_.y = std::clamp(ly, 0.0f, bounds_.h);
    ripple_.progress = 0.0f;
    ripple_.active = true;
    request_frame();                 // 交给 Window 的帧调度（平台定时器）
}

bool Button::on_widget_event(const WidgetEventInfo& info) {
    // 内置控件与自定义控件走同一条事件路径：这里是"从点击点起涟漪"
    if (info.kind == WidgetEventKind::PointerDown) {
        start_ripple(info.x, info.y);
        return false;                 // 不拦事件，让默认的按下/焦点逻辑继续
    }
    return false;
}

bool Button::activate() {
    // 键盘激活没有点击点，从中心起涟漪，反馈更自然
    if (enabled_) start_ripple(bounds_.w * 0.5f, bounds_.h * 0.5f);
    return Widget::activate();
}

bool Button::tick(float dt_ms) {
    if (!ripple_.active) return false;
    const float duration = theme_.ripple_duration_ms > 1.0f ? theme_.ripple_duration_ms : 380.0f;
    ripple_.progress += dt_ms / duration;
    if (ripple_.progress >= 1.0f) {
        ripple_.progress = 0.0f;
        ripple_.active = false;
        return false;
    }
    return true;
}

void Button::paint_ripple(Canvas& c) {
    if (!ripple_.active) return;

    // 尺寸用 out_cubic（扩张快、收尾缓），淡出用 in_cubic —— 与 易语言 版的
    // "缓动1 管大小 / Alpha = 120 - 120×缓动2" 是同一套思路，只是这里全程矢量绘制，
    // 不需要预先渲染成 PNG 圆再贴图
    const float t_size = easing::out_cubic(ripple_.progress);
    const float t_fade = easing::in_cubic(ripple_.progress);

    Color rc = theme_.ripple;
    const float alpha = static_cast<float>(rc.a) * (1.0f - t_fade);
    if (alpha < 1.0f) return;
    rc.a = static_cast<uint8_t>(std::lround(std::clamp(alpha, 0.0f, 255.0f)));

    // 半径：从点击点到四个角的最远距离 —— 保证能铺满整个按钮
    const float dx0 = ripple_.x;
    const float dy0 = ripple_.y;
    const float dx1 = bounds_.w - ripple_.x;
    const float dy1 = bounds_.h - ripple_.y;
    const float max_r = std::max({std::sqrt(dx0 * dx0 + dy0 * dy0),
                                  std::sqrt(dx1 * dx1 + dy0 * dy0),
                                  std::sqrt(dx0 * dx0 + dy1 * dy1),
                                  std::sqrt(dx1 * dx1 + dy1 * dy1)});
    const float r = max_r * t_size;
    if (r <= 0.5f) return;

    // 关键：裁剪到圆角矩形，否则涟漪会溢出按钮边界
    c.push_clip_round_rect(bounds_, theme_.radius);
    c.fill_ellipse(RectF{bounds_.x + ripple_.x - r, bounds_.y + ripple_.y - r, r * 2.0f, r * 2.0f}, rc);
    c.pop_clip();
}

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

    paint_ripple(c);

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
        if (state == WidgetState::Pressed && !ripple_.active) {
            text_rect.x += theme_.press_offset_x;
            text_rect.y += theme_.press_offset_y;
        }
        const TextRun run{&text_, &style_};
        c.draw_text(run, text_rect, fg, halign_, valign_);
    }
}

} // namespace alg
