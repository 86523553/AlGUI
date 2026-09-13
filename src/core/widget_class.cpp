#include "core/widget_class.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

CustomWidget::CustomWidget(Engine& engine, const WidgetClassDef& def)
    : Widget(engine, WidgetKind::Custom), def_(def) {
    if (def_.user_data_size > 0) user_data_.resize(def_.user_data_size, 0);
    set_focusable(def_.focusable);
    set_cursor(def_.cursor);
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
}

CustomWidget::~CustomWidget() {
    // 给自定义控件一个释放资源的机会（必须在 user_data_ 还活着的时候）
    if (def_.proc != nullptr) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::Destroy;
        def_.proc(*this, info, def_.user);
    }
}

void CustomWidget::deliver_init() {
    if (def_.proc == nullptr) return;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::Init;
    def_.proc(*this, info, def_.user);
}

void CustomWidget::paint(Canvas& c) {
    if (def_.proc == nullptr) return;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::Paint;
    info.canvas = &c;
    def_.proc(*this, info, def_.user);
}

bool CustomWidget::tick(float dt_ms) {
    if (def_.proc == nullptr) return false;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::Tick;
    info.delta = dt_ms;
    // 约定：Tick 返回非 0 = 还要下一帧
    return def_.proc(*this, info, def_.user) != 0;
}

bool CustomWidget::on_widget_event(const WidgetEventInfo& info) {
    if (def_.proc == nullptr) return false;
    return def_.proc(*this, info, def_.user) != 0;
}

bool CustomWidget::activate() {
    if (def_.proc != nullptr) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::Activate;
        def_.proc(*this, info, def_.user);
    }
    return Widget::activate();
}

} // namespace alg
