#include "core/widget.h"

#include "backend/backend.h"
#include "core/engine.h"
#include "core/style_names.h"
#include "core/window.h"

#include <cstdio>

namespace alg {

namespace {
uint64_t next_widget_id() noexcept {
    static uint64_t counter = 0;
    return ++counter;
}
} // namespace

Widget::Widget(Engine& engine, WidgetKind kind)
    : engine_(engine), kind_(kind), id_(next_widget_id()) {
    // 句柄表登记：对外只给"编号"，不给地址
    handle_ = widget_handles().alloc(HandleTag::Widget, this);
}

Widget::~Widget() {
    widget_handles().free(handle_);      // 世代自增：旧句柄立即永久失效
    handle_ = kInvalidHandle;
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

/// 把"申请了延后销毁"的后代摘下来（深度优先，先摘子孙再摘自己）。
/// 只在安全点调用：这时没有任何地方正拿着 children_ 的迭代器。
int32_t Widget::take_destroy_pending(std::vector<std::unique_ptr<Widget>>& out) {
    int32_t taken = 0;
    for (size_t i = 0; i < children_.size();) {
        Widget* child = children_[i].get();
        taken += child->take_destroy_pending(out);      // 先把它的子孙摘掉
        if (children_[i]->destroy_pending_) {
            std::unique_ptr<Widget> owned = std::move(children_[i]);
            children_.erase(children_.begin() + static_cast<ptrdiff_t>(i));
            owned->parent_ = nullptr;
            out.push_back(std::move(owned));
            ++taken;
            continue;                                        // 位置 i 已经是下一个孩子
        }
        ++i;
    }
    return taken;
}

void Widget::paint_tree(Canvas& c, const RectF* clip) {
    if (!visible_) return;
    if (clip != nullptr && !intersects(bounds_, *clip)) return;   // 脏矩形剔除
    sync_typography();                                            // 样式里的排版 → TextStyle
    paint(c);
    // 裁剪孩子：滚动区（内容比视口高）与圆角卡片都要它。默认关闭 ——
    // 子控件画到父矩形外面是常见且有用的（label 溢出、阴影），所以是 opt-in。
    if (clip_children_) c.push_clip_rect(bounds_);
    for (const auto& ch : children_) ch->paint_tree(c, clip);
    if (clip_children_) c.pop_clip();
}

/// 滚轮投递：先给指针下那个控件；返回 0（没认领）就**沿父链上浮**。
/// 为什么要有上浮：卡片里放一个可滚动列表时，指针在列表的空白处滚，列表没内容可滚
/// 就应该让外层接管 —— 否则用户会觉得"滚不动"。
/// 用 hit_test（**只认参与命中的控件**）而不是 hit_test_any：透明的装饰面板/提示挂载区
/// 盖在上面时不该把滚轮吃掉（它自己不会滚，而它的父链里也没有底下的表格）。
bool Widget::deliver_wheel(float x, float y, float notches) {
    if (!visible_ || !enabled_) return false;
    Widget* target = hit_test(x, y);
    for (Widget* w = target; w != nullptr; w = w->parent_) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::Wheel;
        info.x = x - w->bounds_.x;          // 局部坐标：每个控件的 proc 只认自己的坐标系
        info.y = y - w->bounds_.y;
        info.delta = notches;
        if (w->on_widget_event(info)) return true;
    }
    return false;
}

/// 样式属性 → TextStyle。
/// 为什么要这一层：`TextStyle` 是**后端唯一认的东西**（D2D 建 IDWriteTextFormat、pango 建
/// PangoFontDescription，两边的缓存键都用它），而"排版分级"必须能被样式表表达
/// （大数字换 Bahnschrift、路径换等宽、图标按钮换图标字体）。
/// 所以规则是：**样式属性是唯一真源**，绘制/测量前同步一次到 `style_`。
/// 直接调 setter 也是写这些属性（见 ABI 层），于是 CSS 与代码不会各说各话。
void Widget::sync_typography() {
    style_.size = style_values_.number(style_names::kFontSize, style_.size);
    const float weight = style_values_.number(style_names::kFontWeight,
                                              static_cast<float>(style_.weight));
    style_.weight = static_cast<int>(weight + 0.5f);
    style_.italic = style_values_.number(style_names::kFontItalic, style_.italic ? 1.0f : 0.0f) != 0.0f;
    style_.ellipsis = style_values_.number(style_names::kTextEllipsis,
                                           style_.ellipsis ? 1.0f : 0.0f) != 0.0f;
    // 字体族只在真写过的时候覆盖：默认族来自引擎配置，写成空串会让后端去找空字体名
    const std::string_view family = style_values_.string(style_names::kFontFamily, {});
    if (!family.empty()) style_.font_family_utf8.assign(family.data(), family.size());
}

bool Widget::tick_tree(float dt_ms, RectF* dirty) {
    if (!visible_) return false;
    bool more = tick(dt_ms);
    if (more && dirty != nullptr) *dirty = unite(*dirty, bounds_);   // 在动画的控件要重绘
    for (const auto& ch : children_) {
        if (ch->tick_tree(dt_ms, dirty)) more = true;                // 不短路：所有子树都要推帧
    }
    return more;
}

void Widget::request_frame(float delay_ms) {
    if (window_ != nullptr) window_->request_frame(delay_ms);
}

void Widget::invalidate() {
    if (window_ != nullptr) window_->invalidate_rect(bounds_);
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

Widget* Widget::hit_test_any(float x, float y) {
    if (!visible_) return nullptr;
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        if (Widget* hit = (*it)->hit_test_any(x, y)) return hit;
    }
    return contains(bounds_, x, y) ? this : nullptr;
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
