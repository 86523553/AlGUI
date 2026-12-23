#include "widgets/widgets.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

Label::Label(Engine& engine) : Widget(engine, WidgetKind::Label) {
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
    // 默认使用深灰文字，适配浅色背景。
    set_fg(rgba(34, 38, 43));
    set_text_align(HAlign::Left, VAlign::Middle);
}

void Label::paint(Canvas& c) {
    if (text_.empty()) return;
    // 按当前状态查询 color，未指定时使用 fg_。
    const Color fg = style_values_.color(style_names::kTextColor,
                                         fg_, state_index(visual_state()));
    const TextRun run{&text_, &style_};
    c.draw_text(run, bounds_, fg, halign_, valign_);
}

} // namespace alg
