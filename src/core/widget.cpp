#include "core/widget.h"

#include "backend/backend.h"
#include "core/engine.h"

namespace alg {

namespace {
uint64_t next_widget_id() noexcept {
    static uint64_t counter = 0;
    return ++counter;
}
} // namespace

Widget::Widget(Engine& engine, WidgetKind kind)
    : engine_(engine), kind_(kind), id_(next_widget_id()) {
    engine_.register_widget(this);
}

Widget::~Widget() {
    engine_.unregister_widget(this);
}

WidgetState Widget::visual_state() const noexcept {
    if (!enabled_) return WidgetState::Disabled;
    if (pressed_) return WidgetState::Pressed;
    // 选中且未悬停时才用"选中"配色；悬停时仍给悬停反馈
    if (checkable_ && checked_ && !hovered_) return WidgetState::Checked;
    if (hovered_) return WidgetState::Hover;
    if (focused_) return WidgetState::Focused;
    return WidgetState::Normal;
}

Widget* Widget::add_child(std::unique_ptr<Widget> child) {
    if (!child) return nullptr;
    child->parent_ = this;
    child->set_window(window_);
    Widget* raw = child.get();
    children_.push_back(std::move(child));
    return raw;
}

void Widget::set_window(Window* w) noexcept {
    window_ = w;
    for (auto& ch : children_) ch->set_window(w);
}

std::unique_ptr<Widget> Widget::detach_from_parent() {
    if (parent_ == nullptr) return nullptr;
    auto& siblings = parent_->children_;
    for (auto it = siblings.begin(); it != siblings.end(); ++it) {
        if (it->get() == this) {
            std::unique_ptr<Widget> owned = std::move(*it);
            siblings.erase(it);
            owned->parent_ = nullptr;
            return owned;
        }
    }
    return nullptr;
}

void Widget::collect_focusable(std::vector<Widget*>& out) {
    if (!visible_ || !enabled_) return;
    if (focusable_) out.push_back(this);
    for (auto& ch : children_) ch->collect_focusable(out);
}

void Widget::paint_tree(Canvas& c) {
    if (!visible_) return;
    paint(c);
    for (const auto& ch : children_) ch->paint_tree(c);
}

Widget* Widget::hit_test(float x, float y) {
    if (!visible_ || !enabled_) return nullptr;
    // 反向遍历 = 后添加的（画在上层的）优先
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        if (Widget* hit = (*it)->hit_test(x, y)) return hit;
    }
    if (interactive() && contains(bounds_, x, y)) return this;
    return nullptr;
}

void Widget::invoke_click() {
    if (!enabled_) return;
    if (on_click_) on_click_(*this);
}

bool Widget::activate() {
    if (!enabled_) return false;
    if (checkable_) checked_ = !checked_;
    invoke_click();
    return true;
}

} // namespace alg
