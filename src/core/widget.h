// ============================================================================
//  控件基类与控件树
//
//  设计取舍（参考两库的教训）：
//    * 属性用**类型化访问器**（set_text / set_bg），不用 ExDUIR 的
//      OBJECT_LONG_* 负索引 + offsetof 传参：编译器能查到字段与类型
//    * 控件继承公共 C ABI 的不透明句柄（alg_widget），ABI 层只需上行转换
//    * 控件创建/销毁自动在 Engine 注册表登记，ABI 层据此做句柄合法性校验
// ============================================================================
#pragma once

#include "core/abi_types.h"
#include "core/text.h"
#include "core/types.h"

#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace alg {

class Canvas;
class Engine;
class Window;

enum class WidgetKind { Container, Label, Button };

class Widget : public alg_widget {
public:
    Widget(Engine& engine, WidgetKind kind);
    virtual ~Widget();

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;

    // ---- 属性（类型化访问器） ----
    WidgetKind    kind() const noexcept { return kind_; }
    const RectF&  bounds() const noexcept { return bounds_; }
    void          set_bounds(const RectF& r) noexcept { bounds_ = r; }
    void          set_text(std::string_view utf8) { text_.assign(utf8); }
    const TextStore& text() const noexcept { return text_; }
    TextStyle&    style() noexcept { return style_; }
    void          set_visible(bool v) noexcept { visible_ = v; }
    void          set_enabled(bool v) noexcept { enabled_ = v; }
    void          set_bg(Color c) noexcept { bg_ = c; }
    void          set_fg(Color c) noexcept { fg_ = c; }
    void          set_text_align(HAlign h, VAlign v) noexcept { halign_ = h; valign_ = v; }
    bool          visible() const noexcept { return visible_; }
    bool          enabled() const noexcept { return enabled_; }
    bool          hovered() const noexcept { return hovered_; }
    bool          pressed() const noexcept { return pressed_; }
    void          set_hovered(bool v) noexcept { hovered_ = v; }
    void          set_pressed(bool v) noexcept { pressed_ = v; }

    // ---- 控件树 ----
    Widget* add_child(std::unique_ptr<Widget> child);
    Widget* parent() const noexcept { return parent_; }
    const std::vector<std::unique_ptr<Widget>>& children() const noexcept { return children_; }
    /// 从父节点摘除并返回所有权（用于 alg_widget_destroy）
    std::unique_ptr<Widget> detach_from_parent();

    Window* window() const noexcept { return window_; }
    void    set_window(Window* w) noexcept;
    Engine& engine() const noexcept { return engine_; }

    // ---- 绘制与命中 ----
    void paint_tree(Canvas& c);
    virtual void paint(Canvas& c) { (void)c; }
    /// 返回最深处接受鼠标的控件；都不命中则 nullptr
    Widget* hit_test(float x, float y);
    /// 是否接受鼠标（Button = true，Label/Container = false）
    virtual bool interactive() const noexcept { return false; }

    // ---- 事件 ----
    using ClickHandler = std::function<void(Widget&)>;
    void on_click(ClickHandler fn) { on_click_ = std::move(fn); }
    void invoke_click();

    uint64_t id() const noexcept { return id_; }

protected:
    Engine&   engine_;
    WidgetKind kind_;
    Window*   window_ = nullptr;
    Widget*   parent_ = nullptr;
    std::vector<std::unique_ptr<Widget>> children_;

    RectF     bounds_{};
    TextStore text_{};
    TextStyle style_{};
    Color     bg_{0, 0, 0, 0};
    Color     fg_{rgba(232, 234, 238)};
    HAlign    halign_ = HAlign::Left;
    VAlign    valign_ = VAlign::Middle;

    bool visible_ = true;
    bool enabled_ = true;
    bool hovered_ = false;
    bool pressed_ = false;

    ClickHandler on_click_{};
    const uint64_t id_ = 0;
};

} // namespace alg
