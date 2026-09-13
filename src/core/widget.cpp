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

void Widget::paint_tree(Canvas& c) {
    if (!visible_) return;
    paint(c);
    // 拷贝指针而不是引用：paint 里理论上可能改树，这里按 v0.1 语义简单遍历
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

} // namespace alg
