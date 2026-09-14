// ============================================================================
//  控件基类与控件树
//
//  设计取舍（参考两库的教训）：
//    * 属性用**类型化访问器**（set_text / set_bg），不用 ExDUIR 的
//      OBJECT_LONG_* 负索引 + offsetof 传参：编译器能查到字段与类型
//    * 控件继承公共 C ABI 的不透明句柄（alg_widget），ABI 层只需上行转换
//    * 控件创建/销毁自动在 Engine 注册表登记，ABI 层据此做句柄合法性校验
//    * 视觉状态由 visual_state() 统一裁决，控件不再自己拼状态判断
// ============================================================================
#pragma once

#include "core/event.h"
#include "core/handles.h"
#include "core/style_names.h"
#include "core/style_values.h"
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

enum class WidgetKind { Container, Label, Button, Custom };

class Widget {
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

    // ---- 选中态（ExDUIR 的 CHECKBUTTON 样式位 / XCGUI 的 bCheck） ----
    bool checkable() const noexcept { return checkable_; }
    void set_checkable(bool v) noexcept { checkable_ = v; }
    bool checked() const noexcept { return checked_; }
    void set_checked(bool v) noexcept { checked_ = v; }

    // ---- 焦点 ----
    bool focusable() const noexcept { return focusable_; }
    void set_focusable(bool v) noexcept { focusable_ = v; }
    bool focused() const noexcept { return focused_; }
    void set_focused(bool v) noexcept { focused_ = v; }
    /// focus-visible：键盘导航来的焦点才画焦点环（鼠标点击不画），与平台惯例一致
    bool focus_visible() const noexcept { return focus_visible_; }
    void set_focus_visible(bool v) noexcept { focus_visible_ = v; }

    // ---- 光标 ----
    Cursor cursor() const noexcept { return cursor_; }
    void   set_cursor(Cursor c) noexcept { cursor_ = c; }

    /// 视觉状态裁决（优先级）：禁用 > 按下 > 选中(未悬停) > 悬停 > 焦点 > 正常
    WidgetState visual_state() const noexcept;
    /// 当前状态在调色板里的下标（= alg_widget_get_state 的返回值，0..5）
    int32_t state_slot() const noexcept { return state_index(visual_state()); }

    // ---- 命名样式属性（声明式样式层的落点）----
    // 内置控件把调色板与几何都读自这里，扩展控件照做就能被样式化；
    // 内核不认识任何具体属性名，只提供"名字 → 纯值"的存储与状态回退。
    StyleValues&       style_values() noexcept { return style_values_; }
    const StyleValues& style_values() const noexcept { return style_values_; }

    // ---- 控件树 ----
    Widget* add_child(std::unique_ptr<Widget> child);
    Widget* parent() const noexcept { return parent_; }
    const std::vector<std::unique_ptr<Widget>>& children() const noexcept { return children_; }
    /// 从父节点摘除并返回所有权（用于 alg_widget_destroy）
    std::unique_ptr<Widget> detach_from_parent();
    /// 深度优先收集可聚焦控件（Tab 导航用）
    void collect_focusable(std::vector<Widget*>& out);

    /// **延后销毁**：在事件回调里销毁自己（或别的控件）时只能这么干 ——
    /// 直接在回调里删会把正在遍历 `children_` 的那一层迭代器弄坏（toast 到点自毁就是这么翻车的）。
    /// 标记之后由 Window 在一轮事件/一帧结束、遍历都退出之后再真正析构。
    void request_destroy() noexcept { destroy_pending_ = true; }
    bool destroy_pending() const noexcept { return destroy_pending_; }
    /// 摘下所有"申请了销毁"的后代（深度优先；返回摘下来的个数）。由 Window 在安全点调用
    int32_t take_destroy_pending(std::vector<std::unique_ptr<Widget>>& out);

    /// 把自己的孩子裁在自己的矩形内（滚动区 / 圆角卡片用）。
    /// 默认关闭：子控件画到父矩形外面是常见且有用的（label 溢出、阴影），所以做成 opt-in
    void set_clip_children(bool clip) noexcept { clip_children_ = clip; }
    bool clip_children() const noexcept { return clip_children_; }

    Window* window() const noexcept { return window_; }
    void    set_window(Window* w) noexcept;
    Engine& engine() const noexcept { return engine_; }

    // ---- 绘制与命中 ----
    /// 把**样式属性里的排版**（font-size / font-family / font-weight / font-italic /
    /// text-ellipsis）落进 `style_`：绘制与测量前各调一次，于是 CSS 能改排版、
    /// 而内核只认一个 TextStyle（后端也只需要一套缓存键）。
    void sync_typography();
    /// clip 非空时做脏矩形剔除：与 clip 不相交的子树直接跳过
    void paint_tree(Canvas& c, const RectF* clip = nullptr);
    virtual void paint(Canvas& c) { (void)c; }
    /// 返回最深处**接受鼠标**的控件（用于按下/焦点/光标）；都不命中则 nullptr
    Widget* hit_test(float x, float y);
    /// 返回最深处**任意可见**控件（用于 PointerMove/Leave 投递到所有控件）
    Widget* hit_test_any(float x, float y);
    /// 是否接受鼠标（Button = true，Label/Container = false）
    virtual bool interactive() const noexcept { return false; }
    /// 控件级事件（局部坐标）。返回 true 表示已处理；
    /// 自定义控件类在这里收全部事件 —— 内置控件也可以按需重写
    virtual bool on_widget_event(const WidgetEventInfo& info) { (void)info; return false; }
    /// 滚轮投递（窗口坐标）：指针下的控件优先，没认领就沿父链上浮。返回是否有人认领
    bool deliver_wheel(float x, float y, float notches);

    // ---- 动画 ----
    /// 推进动画；返回 true 表示"还需要下一帧"（由 Window 负责续帧）
    virtual bool tick(float dt_ms) { (void)dt_ms; return false; }
    /// 递归推帧；dirty 收集"仍在动画中"的控件矩形（供脏区重绘）
    bool tick_tree(float dt_ms, RectF* dirty);
    /// 请求下一帧（默认约 60fps）—— 动画控件在状态变化时调用
    void request_frame(float delay_ms = 16.0f);
    /// 使自己的矩形失效（状态变化的控件调用；交给系统合并脏区）
    void invalidate();
    // ---- 事件 ----
    using ClickHandler = std::function<void(Widget&)>;
    void on_click(ClickHandler fn) { on_click_ = std::move(fn); }
    void invoke_click();
    /// 鼠标点击 / 空格 / 回车 都走这里：可选中控件先翻转选中态再通知
    virtual bool activate();

    uint64_t id() const noexcept { return id_; }
    /// 对外句柄（索引 + 世代 + 类型标签）：ABI 层唯一对外的身份，不是地址
    Handle handle() const noexcept { return handle_; }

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

    bool   visible_ = true;
    bool   enabled_ = true;
    bool   hovered_ = false;
    bool   pressed_ = false;
    bool   checkable_ = false;
    bool   checked_ = false;
    bool   focusable_ = false;
    bool   focused_ = false;
    bool   focus_visible_ = false;
    bool   clip_children_ = false;   ///< 把孩子裁在自己的矩形内（滚动区/圆角卡）
    bool   destroy_pending_ = false; ///< 申请了延后销毁（见 request_destroy）
    Cursor cursor_ = Cursor::Arrow;
    StyleValues style_values_{};

    ClickHandler on_click_{};
    const uint64_t id_ = 0;
    Handle handle_ = kInvalidHandle;
};

} // namespace alg
