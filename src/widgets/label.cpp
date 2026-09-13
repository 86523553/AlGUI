#include "widgets/widgets.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

Label::Label(Engine& engine) : Widget(engine, WidgetKind::Label) {
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
    set_fg(rgba(226, 229, 235));
    set_text_align(HAlign::Left, VAlign::Middle);
}

void Label::paint(Canvas& c) {
    if (text_.empty()) return;
    const TextRun run{&text_, &style_};
    c.draw_text(run, bounds_, fg_, halign_, valign_);
}

} // namespace alg
