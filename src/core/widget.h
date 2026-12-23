// 控件基类负责树结构、状态与样式。子类实现绘制、命中和事件处理。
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

enum class WidgetKind { Container, Label, Button, Custom,
                        /// 编辑框类型追加在已有枚举之后，保持原有 ABI 编号。
                        EditBox,
                        /// 跨平台原生客户区宿主（末尾追加 = 5）
                        NativeHost };

class Widget {
public:
    Widget(Engine& engine, WidgetKind kind);
    virtual ~Widget();

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;

    // 属性（类型化访问器）
    WidgetKind    kind() const noexcept { return kind_; }
    /// 注册类创建后，由 ABI 层指定内置类型。分类不改变实例实现与状态存储。
    void set_kind(WidgetKind k) noexcept { kind_ = k; }
    const RectF&  bounds() const noexcept { return bounds_; }
    void          set_bounds(const RectF& r) noexcept { bounds_ = r; }
    void          set_text(std::string_view utf8) { text_.assign(utf8); }
    const TextStore& text() const noexcept { return text_; }
    TextStyle&       style() noexcept { return style_; }
    const TextStyle& style() const noexcept { return style_; }
    void          set_visible(bool v);
    void          set_enabled(bool v) noexcept { enabled_ = v; }
    void          set_bg(Color c) noexcept { bg_ = c; }
    Color         bg() const noexcept { return bg_; }
    void          set_fg(Color c) noexcept { fg_ = c; }
    void          set_text_align(HAlign h, VAlign v) noexcept { halign_ = h; valign_ = v; }
    HAlign        halign() const noexcept { return halign_; }
    VAlign        valign() const noexcept { return valign_; }
    bool          visible() const noexcept { return visible_; }
    bool          enabled() const noexcept { return enabled_; }
    bool          hovered() const noexcept { return hovered_; }
    bool          pressed() const noexcept { return pressed_; }
    void          set_hovered(bool v) noexcept { hovered_ = v; }
    void          set_pressed(bool v) noexcept { pressed_ = v; }
    // A tentative touch must not capture the mouse or activate a button.
    void          preview_touch(bool active) {
        if (!press_preview_ || touch_pressed_ == active) return;
        touch_pressed_ = active;
        invalidate();
    }

    // 选中状态
    bool checkable() const noexcept { return checkable_; }
    void set_checkable(bool v) noexcept { checkable_ = v; }
    bool checked() const noexcept { return checked_; }
    void set_checked(bool v) noexcept { checked_ = v; }

    // 焦点
    bool focusable() const noexcept { return focusable_; }
    bool pointer_focusable() const noexcept { return focusable_ && !keep_child_pointer_focus_; }
    void keep_child_pointer_focus(bool keep) noexcept { keep_child_pointer_focus_ = keep; }
    void set_focusable(bool v) noexcept { focusable_ = v; }
    bool focused() const noexcept { return focused_; }
    void set_focused(bool v) noexcept { focused_ = v; }
    /// focus-visible：键盘导航来的焦点才画焦点环（鼠标点击不画），与平台惯例一致
    bool focus_visible() const noexcept { return focus_visible_; }
    void set_focus_visible(bool v) noexcept { focus_visible_ = v; }

    // 光标
    Cursor cursor() const noexcept { return cursor_; }
    void   set_cursor(Cursor c) noexcept { cursor_ = c; }

    /// 视觉状态裁决（优先级）：禁用 > 按下 > 选中(未悬停) > 悬停 > 焦点 > 正常
    WidgetState visual_state() const noexcept;
    /// 当前状态在调色板里的下标（= alg_widget_get_state 的返回值，0..5）
    int32_t state_slot() const noexcept { return state_index(visual_state()); }

    // 命名样式属性（声明式样式层的落点）
    // 内置控件把调色板与几何都读自这里，扩展控件照做就能被样式化；
    // 内核不认识任何具体属性名，只提供"名字 → 纯值"的存储与状态回退。
    StyleValues&       style_values() noexcept { return style_values_; }
    const StyleValues& style_values() const noexcept { return style_values_; }

    // 反射层按需创建。事件派发可在回调销毁控件时短暂保留事件槽。
    std::shared_ptr<void>& reflect_events() noexcept { return reflect_events_; }

    // 控件树
    Widget* add_child(std::unique_ptr<Widget> child);
    void raise_to_front();
    Widget* parent() const noexcept { return parent_; }
    const std::vector<std::unique_ptr<Widget>>& children() const noexcept { return children_; }
    /// 从父节点摘除并返回所有权（用于 alg_widget_destroy）
    std::unique_ptr<Widget> detach_from_parent();
    bool reparent_to(Widget& parent);
    /// 深度优先收集可聚焦控件（Tab 导航用）
    void collect_focusable(std::vector<Widget*>& out);

    /// 延后销毁：在事件回调里销毁自己（或别的控件）时只能这么干 ——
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

    // 绘制与命中
    /// 把样式属性里的排版（font-size / font-family / font-weight / font-italic /
    /// text-ellipsis）落进 `style_`：绘制与测量前各调一次，于是 CSS 能改排版、
    /// 而内核只认一个 TextStyle（后端也只需要一套缓存键）。
    void sync_typography();
    /// clip 非空时做脏矩形剔除：与 clip 不相交的子树直接跳过
    virtual void paint_tree(Canvas& c, const RectF* clip = nullptr);
    /// 窗口尺寸变化时自顶向下派发 Resize 事件（让布局容器在绘制之前先落定几何）
    void notify_resize_tree();
    virtual void paint(Canvas& c) { (void)c; }
    /// 返回最深处接受鼠标的控件（用于按下/焦点/光标）；都不命中则 nullptr
    Widget* hit_test(float x, float y);
    /// 返回最深处任意可见控件（用于 PointerMove/Leave 投递到所有控件）
    Widget* hit_test_any(float x, float y);
    /// 是否接受鼠标（Button = true，Label/Container = false）
    virtual bool interactive() const noexcept { return false; }
    /// 控件级事件（局部坐标）。返回 true 表示已处理；
    /// 自定义控件类在这里收全部事件 —— 内置控件也可以按需重写
    virtual bool on_widget_event(const WidgetEventInfo& info) { (void)info; return false; }
    /// 按位置问光标（对应 ALG_WE_CURSOR_QUERY）：返回 `Cursor` 的值，-1 = 这里我没意见。
    /// 默认没意见 —— 大多数控件一个类光标就够了（见 `set_cursor`），
    /// 只有"同一控件里不同区域不同光标"的（滚动条 / 列宽边界 / 分割条）才重写它。
    /// 与 `on_widget_event` 分开，是因为它要返回值而不是"处理没处理"（0 是合法光标）。
    virtual int query_cursor(float lx, float ly) { (void)lx; (void)ly; return -1; }
    /// 对应 ALG_WE_CARET_RECT。提供插入符的控件填写局部矩形并返回 true，
    /// 默认返回 false，允许继续向父控件查询。
    virtual bool query_caret_rect(RectF& out) { (void)out; return false; }
    /// 滚轮投递（窗口坐标）：指针下的控件优先，没认领就沿父链上浮。返回是否有人认领
    bool deliver_wheel(float x, float y, float notches);

    // 动画
    /// 推进动画；返回 true 表示"还需要下一帧"（由 Window 负责续帧）
    virtual bool tick(float dt_ms) { (void)dt_ms; return false; }
    /// 递归推帧；dirty 收集"仍在动画中"的控件矩形（供脏区重绘）
    bool tick_tree(float dt_ms, RectF* dirty);
    /// 请求下一帧（默认约 60fps）—— 动画控件在状态变化时调用
    void request_frame(float delay_ms = 16.0f);
    /// 使自己的矩形失效（状态变化的控件调用；交给系统合并脏区）
    void invalidate();
    void redirect_invalidation_to_parent() { invalidate_parent_ = true; }
    /// 将控件的局部脏矩形转换到窗口坐标后合并，避免列表行更新时重绘整个控件。
    void invalidate_local_rect(const RectF& local);
    // 事件
    using ClickHandler = std::function<void(Widget&)>;
    using MeasureHandler = std::function<SizeF(float)>;
    void on_measure(MeasureHandler fn) { measure_ = std::move(fn); }
    const MeasureHandler& measure_hook() const noexcept { return measure_; }
    void on_click(ClickHandler fn) { on_click_ = std::move(fn); }
    /// 应用的按键钩子优先于控件的默认键盘行为执行，返回 true 表示事件已处理。
    using KeyHandler = std::function<bool(Widget&, Key key, bool shift, bool ctrl, bool alt)>;
    void on_key(KeyHandler fn) { on_key_ = std::move(fn); }
    const KeyHandler& key_hook() const noexcept { return on_key_; }
    /// Window::set_focus 派发 FocusIn 或 FocusOut 后调用对应钩子。
    using FocusHandler = std::function<void(Widget&, bool focused)>;
    void on_focus(FocusHandler fn) { on_focus_ = std::move(fn); }
    const FocusHandler& focus_hook() const noexcept { return on_focus_; }
    // Composite hosts observe activation of arbitrary descendants without replacing their hooks.
    using DescendantHandler = void (*)(Handle host, Handle target, bool focused);
    using BackHandler = void (*)(Handle host);
    void on_back(BackHandler fn) { back_handler_ = fn; }
    BackHandler back_handler() const { return back_handler_; }
    void observe_descendants(DescendantHandler handler) { descendant_handler_ = handler; }
    void notify_ancestors(bool focused) {
        for (Widget* host = parent_; host; host = host->parent_)
            if (host->descendant_handler_) host->descendant_handler_(host->handle(), handle(), focused);
    }
    void invoke_click();
    /// 鼠标点击 / 空格 / 回车 都走这里：可选中控件先翻转选中态再通知
    virtual bool activate();

    uint64_t id() const noexcept { return id_; }
    /// 对外句柄（索引 + 世代 + 类型标签）：ABI 层唯一对外的身份，不是地址
    Handle handle() const noexcept { return handle_; }

    /// 返回控件提供的实例状态。默认返回空，注册控件返回由引擎分配的状态块。
    virtual void* native_user_data() noexcept { return nullptr; }

    /// 通用边框渐变/流光装饰缓存（按 style_values_.revision() 与状态槽懒解析，绘制期零字符串解析）
    struct BorderEffectSpec {
        enum class Kind : uint8_t { None, Linear, Sweep };
        Kind               kind = Kind::None;
        float              base_angle = 90.0f;
        std::vector<float> positions;
        std::vector<Color> colors;
        uint32_t           cached_rev = 0;
        int32_t            cached_slot = -99;
        bool               has_positions = false;
    };

    /// 多帧背景动画支持显式帧序列与横向精灵图。
    enum class FrameAnimMode : uint8_t { Loop = 0, Once = 1, HoverPingPong = 2 };
    struct AnimFrame {
        Handle image = kInvalidHandle;
        float  duration_ms = 100.0f;
    };
    struct FrameAnimState {
        std::vector<AnimFrame> frames;
        Handle                 sprite_sheet = kInvalidHandle;
        int32_t                sprite_frames = 0;
        float                  sprite_fps = 12.0f;
        FrameAnimMode          mode = FrameAnimMode::Loop;
        bool                   playing = true;
        bool                   finished = false;
        bool                   has_api_mode = false;
        int32_t                frame_index = 0;
        float                  elapsed_ms = 0.0f;
    };

    int32_t add_anim_frame(Handle image, float duration_ms);
    void    set_sprite_anim(Handle sheet, int32_t frame_count, float fps, FrameAnimMode mode);
    void    set_anim_mode(FrameAnimMode mode, bool playing);
    void    clear_anim_frames();
    int32_t anim_frame_index() const noexcept;

protected:
    virtual void on_window_changed(Window* prev, Window* next) {
        (void)prev;
        (void)next;
    }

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
    /// 上一帧是否在动画（tick 返回过 true）。只用于"收尾那一帧要补重绘"的判定：
    /// 否则动画结束的那一帧不会进脏区，画面会停在倒数第二帧（开关滑到 99% 的元凶）。
    bool   ticking_ = false;
    BorderEffectSpec border_effect_{};
    float            border_spin_angle_ = 0.0f;
    float            last_glow_pad_ = 0.0f;
    bool             effect_ticking_ = false;
    FrameAnimState   frame_anim_{};
    bool             anim_ticking_ = false;
    void             refresh_border_effect(int32_t slot);
    void             paint_border_effect(Canvas& c);
    bool             tick_border_effect(float dt_ms);
    bool             paint_frame_anim_bg(Canvas& c);
    bool             tick_frame_anim(float dt_ms, bool& frame_changed);
    bool   enabled_ = true;
    bool   hovered_ = false;
    bool   pressed_ = false;
    bool   press_preview_ = false;
    bool   touch_pressed_ = false;
    bool   checkable_ = false;
    bool   checked_ = false;
    bool   focusable_ = false;
    bool   keep_child_pointer_focus_ = false;
    bool   focused_ = false;
    bool   focus_visible_ = false;
    bool   invalidate_parent_ = false;
    bool   clip_children_ = false;   ///< 把孩子裁在自己的矩形内（滚动区/圆角卡）
    bool   destroy_pending_ = false; ///< 申请了延后销毁（见 request_destroy）
    Cursor cursor_ = Cursor::Arrow;
    StyleValues style_values_{};
    std::shared_ptr<void> reflect_events_;

    ClickHandler on_click_{};
    MeasureHandler measure_{};
    KeyHandler   on_key_{};
    FocusHandler on_focus_{};
    DescendantHandler descendant_handler_ = nullptr;
    BackHandler back_handler_ = nullptr;
    const uint64_t id_ = 0;
    Handle handle_ = kInvalidHandle;
};

} // namespace alg
