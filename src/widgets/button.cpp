#include "widgets/widgets.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

Button::Button(Engine& engine) : Widget(engine, WidgetKind::Button) {
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
    set_bg(rgba(62, 102, 168));
    set_fg(rgba(255, 255, 255));
    set_text_align(HAlign::Center, VAlign::Middle);
}

void Button::paint(Canvas& c) {
    Color background = bg_;
    if (!enabled_) {
        background = rgba(64, 66, 72);
    } else if (pressed_) {
        background = scale_rgb(background, 0.78f);
    } else if (hovered_) {
        background = scale_rgb(background, 1.22f);
    }

    c.fill_round_rect(bounds_, radius_, background);

    if (pressed_) {
        c.stroke_rect(inset(bounds_, 1.5f), rgba(255, 255, 255, 70), 1.0f);
    }

    if (!text_.empty()) {
        const TextRun run{&text_, &style_};
        c.draw_text(run, bounds_, enabled_ ? fg_ : rgba(170, 172, 178), halign_, valign_);
    }
}

} // namespace alg
