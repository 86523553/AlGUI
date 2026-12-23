#include "core/widget_class.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

CustomWidget::CustomWidget(Engine& engine, const WidgetClassDef& def)
    : Widget(engine, WidgetKind::Custom), def_(def) {
    if (def_.user_data_size > 0) user_data_.resize(def_.user_data_size, 0);
    press_preview_ = def_.press_preview;
    set_focusable(def_.focusable);
    set_cursor(def_.cursor);
    style_.font_family_utf8 = engine.config().default_font_utf8;
    style_.size = engine.config().default_font_size;
}

CustomWidget::~CustomWidget() {
    // 给自定义控件一个释放资源的机会（必须在 user_data_ 还活着的时候）
    if (init_started_ && def_.proc != nullptr) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::Destroy;
        def_.proc(*this, info, def_.user);
    }
}

void CustomWidget::deliver_init() {
    if (def_.proc == nullptr) return;
    init_started_ = true;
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

/// 旧控件过程通常对未处理事件返回 0。只有显式选择的类才把 0 解释为箭头。
int CustomWidget::query_cursor(float lx, float ly) {
    if (def_.proc == nullptr) return -1;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::CursorQuery;
    info.x = lx;
    info.y = ly;
    const int answer = def_.proc(*this, info, def_.user);
    if (!valid_cursor(answer) || (answer == 0 && !def_.explicit_cursor)) return -1;
    return answer;
}

bool CustomWidget::activate() {
    if (def_.proc != nullptr) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::Activate;
        def_.proc(*this, info, def_.user);
    }
    return Widget::activate();
}

/// 问插入符矩形（`ALG_WE_CARET_RECT`）。形状与 `query_cursor` 一致、只是出参是矩形：
/// 内核把一块自己栈上的矩形地址放进 `info.rect`，控件写进去并返回非 0 = 有意见。
/// 约定与光标那一条故意不同：这里 proc 返回 1 才算回答（"返回 0 = 不关心"，
/// 与所有其它事件同一套），而不是像光标那样"0 也是合法答案" —— 矩形没有"0 值答案"，
/// 只有"填了 / 没填"，所以默认的"没意见"就是返回 0。
bool CustomWidget::query_caret_rect(RectF& out) {
    if (def_.proc == nullptr) return false;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::CaretQuery;
    info.rect = &out;
    return def_.proc(*this, info, def_.user) != 0;
}

} // namespace alg
