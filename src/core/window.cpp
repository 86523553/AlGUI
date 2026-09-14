#include "core/window.h"

#include "core/engine.h"
#include "core/widget.h"
#include "widgets/widgets.h"

#include <cstdio>

namespace alg {

Window::Window(Engine& engine) : engine_(engine) {
    handle_ = window_handles().alloc(HandleTag::Window, this);
}

Window::~Window() {
    destroy();
    window_handles().free(handle_);
    handle_ = kInvalidHandle;
}

bool Window::create(const WindowDesc& desc, std::string& err) {
    WindowStyle style{};
    style.resizable = desc.resizable;
    style.frameless = desc.frameless;
    native_ = engine_.platform().create_window(desc.title_utf8, desc.width, desc.height, style,
                                              *this, err);
    if (native_ == nullptr) return false;

    client_ = engine_.platform().client_size(native_);

    auto root = std::make_unique<Container>(engine_);
    root_ = std::move(root);
    root_->set_window(this);
    root_->set_bounds(RectF{0.0f, 0.0f, client_.w, client_.h});
    return true;
}

void Window::show() {
    if (native_ != nullptr) engine_.platform().show_window(native_);
}

void Window::destroy() {
    if (destroyed_) return;
    destroyed_ = true;

    cancel_frame();
    root_.reset();                 // 先拆控件树（控件析构要访问 engine 注册表）
    if (surface_) {
        engine_.render().destroy_surface(surface_.release());
        surface_.reset();
    }
    if (native_ != nullptr) {
        engine_.platform().destroy_window(native_);
        native_ = nullptr;
    }
}

void Window::invalidate() {
    if (native_ != nullptr) engine_.platform().invalidate(native_);
}

void Window::invalidate_rect(const RectF& region) {
    if (native_ == nullptr) return;
    const RectF area = clip_to(align_out(region), RectF{0.0f, 0.0f, client_.w, client_.h});
    if (empty(area)) return;
    // 交给系统合并重叠脏区（Windows: InvalidateRect；X11: XClearArea）
    engine_.platform().invalidate_rect(native_, area);
}

void Window::request_frame(float delay_ms) {
    if (native_ == nullptr) return;
    animating_ = true;
    engine_.platform().request_frame(native_, delay_ms);
}

void Window::cancel_frame() {
    animating_ = false;
    if (native_ != nullptr) engine_.platform().cancel_frame(native_);
}

// ------------------------------------------------------ 无边框窗口动作 ----
void Window::set_drag_band(const RectF& band) {
    if (native_ == nullptr) return;
    engine_.platform().set_drag_band(native_, band);
}

void Window::set_resize_border(int pixels) {
    if (native_ == nullptr) return;
    engine_.platform().set_resize_border(native_, pixels);
}

void Window::minimize() {
    if (native_ != nullptr) engine_.platform().window_action(native_, WindowAction::Minimize);
}

void Window::toggle_maximize() {
    if (native_ == nullptr) return;
    engine_.platform().window_action(native_, WindowAction::ToggleMaximize);
    // 最大化/还原会改变客户区尺寸：系统随后会发 Resize，但无头环境（Xvfb 没有 WM）不会。
    // 这里主动对齐一次，让"点最大化后立刻取尺寸"也拿到正确值。
    const SizeF size = engine_.platform().client_size(native_);
    if (size.w > 0.0f && size.h > 0.0f && (size.w != client_.w || size.h != client_.h)) {
        handle_resize(static_cast<int>(size.w), static_cast<int>(size.h));
    }
}

bool Window::is_maximized() const {
    if (native_ == nullptr) return false;
    return engine_.platform().is_maximized(native_);
}

void Window::request_close() {
    if (native_ != nullptr) engine_.platform().window_action(native_, WindowAction::RequestClose);
}

void Window::set_topmost(bool topmost) {
    if (native_ == nullptr) return;
    if (engine_.platform().window_action(native_, WindowAction::ToggleTopmost) != (topmost ? 1 : 0)) {
        engine_.platform().window_action(native_, WindowAction::ToggleTopmost);   // 只在需要时切
    }
}

bool Window::toggle_topmost() {
    if (native_ == nullptr) return false;
    return engine_.platform().window_action(native_, WindowAction::ToggleTopmost) != 0;
}

void Window::ensure_surface(int w, int h) {
    if (w <= 0 || h <= 0) return;
    // 原生句柄还没拿到时**绝不能**建表面：`create_window` 期间平台可能同步回调 resize
    // （Windows 后端给无边框窗口补 SWP_FRAMECHANGED 就会），而那时 `native_` 还没赋值 ——
    // 传 nullptr 进去会建出一个**离屏**表面，之后只会被 resize、永远不会 present，
    // 窗口于是白得像什么都没画（这个 bug 就是这样现形的：无边框窗口一片空白）。
    // 尺寸已经记在 client_ 里，第一次 WM_PAINT 会用正确的尺寸建窗口表面。
    if (native_ == nullptr) return;
    if (!surface_) {
        surface_.reset(engine_.render().create_window_surface(native_, w, h));
    } else {
        surface_->resize(w, h);
    }
}

// ---------------------------------------------------------------- 焦点 ----
/// 焦点变化必须让**控件自己**知道（不只是画个焦点环）：
/// 文本类控件要用它启停光标闪烁，而且这条路径要覆盖鼠标点击 / Tab / 程序化聚焦三种来源。
/// 顺序刻意是"先改 focused() 状态，再投事件"—— 控件在事件里查询 focused() 得到的
/// 一定是新状态（否则 FocusOut 里还会看到自己"仍然被聚焦"）。
void Window::set_focus(Widget* widget) {
    if (focus_ == widget) return;
    if (focus_ != nullptr) {
        focus_->set_focused(false);
        focus_->set_focus_visible(false);
        WidgetEventInfo info;
        info.kind = WidgetEventKind::FocusOut;
        focus_->on_widget_event(info);
    }
    focus_ = widget;
    if (focus_ != nullptr) {
        focus_->set_focused(true);
        WidgetEventInfo info;
        info.kind = WidgetEventKind::FocusIn;
        focus_->on_widget_event(info);
    }
    invalidate();
}

void Window::focus_step(bool backward) {
    if (root_ == nullptr) return;
    std::vector<Widget*> order;
    root_->collect_focusable(order);
    if (order.empty()) {
        set_focus(nullptr);
        return;
    }

    size_t index = 0;
    bool found = false;
    if (focus_ != nullptr) {
        for (size_t i = 0; i < order.size(); ++i) {
            if (order[i] == focus_) { index = i; found = true; break; }
        }
    }
    if (!found) index = 0;

    const size_t count = order.size();
    const size_t next = backward ? (index + count - 1) % count : (index + 1) % count;
    set_focus(order[next]);
    order[next]->set_focus_visible(true);   // 键盘导航来的焦点才画焦点环
}

// ---------------------------------------------------------------- 光标 ----
void Window::apply_cursor_for(Widget* hovered) {
    if (native_ == nullptr) return;
    const Cursor cursor = hovered != nullptr ? hovered->cursor() : Cursor::Arrow;
    engine_.platform().set_cursor(native_, static_cast<int>(cursor));
}

// ---------------------------------------------------------------- 绘制 ----
/// 只重绘指定区域：清脏区 → 裁剪 → 遍历控件树（不相交的子树会跳过）→ 只传送脏区。
/// 对比整窗重绘：绘制面积从 900x470 降到按钮那一小块，传送量从 1.7MB 降到约 32KB。
void Window::repaint_region(const RectF& region) {
    if (root_ == nullptr) return;

    const RectF full{0.0f, 0.0f, client_.w, client_.h};
    const RectF area = clip_to(align_out(region), full);
    if (empty(area)) return;

    const bool partial = !(area.x <= 0.0f && area.y <= 0.0f &&
                           area.w >= full.w && area.h >= full.h);

    ensure_surface(static_cast<int>(client_.w), static_cast<int>(client_.h));
    if (!surface_) return;

    surface_->begin();
    Canvas& c = surface_->canvas();
    c.fill_rect(area, background_);          // 只清脏区（不能整目标 Clear）
    c.push_clip_rect(area);
    root_->paint_tree(c, partial ? &area : nullptr);
    c.pop_clip();
    surface_->end();

    if (partial) surface_->present_region(area);
    else         surface_->present();
}

void Window::handle_paint(const Event& ev) {
    // 系统给的更新区就是脏区（Windows: rcPaint；X11: 合并后的 Expose 矩形）
    if (ev.width > 0 && ev.height > 0) {
        repaint_region(RectF{ev.x, ev.y, static_cast<float>(ev.width),
                             static_cast<float>(ev.height)});
    } else {
        repaint();
    }
}

void Window::handle_resize(int w, int h) {
    client_ = SizeF{static_cast<float>(w), static_cast<float>(h)};
    if (root_) root_->set_bounds(RectF{0.0f, 0.0f, client_.w, client_.h});
    ensure_surface(w, h);
    invalidate();
}

// ---------------------------------------------------------------- 输入 ----
/// 指针移动。两件事按固定顺序做：
///   1. **捕获**：鼠标按下期间，被按下的那个控件持续收到 PointerMove —— 即使指针已经拖出它的
///      矩形。这就是 Win32 `SetCapture` 的语义，滑块 / 分割条 / 颜色选择器这类"拖拽控件"
///      非它不可（ExDUIR 的对象级拖拽也是靠它）。没有它，拖动时指针一离开控件轨道就断线。
///   2. 悬停状态维护：高亮与光标依旧按"指针**在哪**"算，与捕获互不干扰。
void Window::handle_pointer_move(float x, float y, bool leaving) {
    if (!root_) return;
    // 用 hit_test_any：非交互控件也要收到 Move/Leave（ExDUIR 也是投递给鼠标下的对象）
    Widget* target = leaving ? nullptr : root_->hit_test_any(x, y);

    if (pressed_ != nullptr && !leaving) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::PointerMove;
        info.x = x - pressed_->bounds().x;
        info.y = y - pressed_->bounds().y;
        pressed_->on_widget_event(info);
    }

    if (hover_ != nullptr && hover_ != target) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::PointerLeave;
        hover_->on_widget_event(info);
    }

    if (target == hover_) {
        // 指针下的控件就是刚拿到捕获的那个：上面已经投过一次，别投两遍
        if (target != nullptr && target != pressed_) {
            WidgetEventInfo info;
            info.kind = WidgetEventKind::PointerMove;
            info.x = x - target->bounds().x;
            info.y = y - target->bounds().y;
            target->on_widget_event(info);
        }
        return;
    }

    if (hover_ != nullptr) hover_->set_hovered(false);
    hover_ = target;
    if (hover_ != nullptr) {
        hover_->set_hovered(true);
        WidgetEventInfo info;
        info.kind = WidgetEventKind::PointerMove;
        info.x = x - hover_->bounds().x;
        info.y = y - hover_->bounds().y;
        hover_->on_widget_event(info);
    }
    apply_cursor_for(hover_);
    invalidate();
}

void Window::handle_pointer_down(float x, float y) {
    if (!root_) return;
    Widget* target = root_->hit_test(x, y);

    // 点谁谁拿焦点（可聚焦控件），点空白处清焦点 —— 与两库行为一致
    if (target != nullptr && target->focusable()) {
        set_focus(target);
        target->set_focus_visible(false);      // 鼠标来的焦点不画环（focus-visible 语义）
    } else if (target == nullptr) {
        set_focus(nullptr);
    }

    pressed_ = target;
    if (pressed_ != nullptr) {
        pressed_->set_pressed(true);
        // 局部坐标：涟漪这类"从点击点长出来"的效果需要它
        WidgetEventInfo info;
        info.kind = WidgetEventKind::PointerDown;
        info.x = x - pressed_->bounds().x;
        info.y = y - pressed_->bounds().y;
        pressed_->on_widget_event(info);
        invalidate();
    }
}

void Window::handle_pointer_up(float x, float y) {
    if (pressed_ == nullptr) return;
    Widget* const target = pressed_;
    pressed_ = nullptr;
    target->set_pressed(false);

    WidgetEventInfo info;
    info.kind = WidgetEventKind::PointerUp;
    info.x = x - target->bounds().x;
    info.y = y - target->bounds().y;
    target->on_widget_event(info);

    // activate()：可选中控件在这里翻转选中态，再通知回调
    if (root_ != nullptr && root_->hit_test(x, y) == target) target->activate();
    invalidate();
}

void Window::handle_key_down(Key key, bool shift) {    // 先给焦点控件机会处理（返回非 0 = 已处理，走 ExDUIR 的 proc 语义）
    if (focus_ != nullptr) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::KeyDown;
        info.key = key;
        info.shift = shift;
        if (focus_->on_widget_event(info)) return;
    }

    switch (key) {
        case Key::Tab:
            focus_step(shift);
            break;
        case Key::Space:
        case Key::Enter:
            if (focus_ != nullptr) {
                focus_->set_pressed(true);        // 视觉上模拟一次按下
                focus_->activate();
                focus_->set_pressed(false);
                invalidate();
            }
            break;
        case Key::Escape:
            set_focus(nullptr);
            break;
        default:
            break;
    }
}

/// 滚轮：交给指针下那个控件，没人认领就沿父链上浮（嵌套滚动区靠这条）。
/// 没有控件认领也不算错误 —— 只是"这一滚没人要"。
void Window::handle_wheel(float x, float y, float notches) {
    if (!root_ || notches == 0.0f) return;
    root_->deliver_wheel(x, y, notches);
}

/// 字符输入：只投给焦点控件。
///
/// 与 handle_key_down 的分工是刻意的（两个库都没分清楚这条线）：
///   * KeyDown  → 归一化按键：导航（方向/Home/End/Tab）与删除（退格/Delete）
///   * TextInput→ 字符本身：插入
/// 可打印字符会两条都到（Win32 是 WM_KEYDOWN + WM_CHAR；X11 是同一次 KeyPress）。
/// 编辑类控件必须在 KeyDown 里**认领**它要用的控制键并返回非 0，
/// 否则空格/回车会被下面那套"默认激活"逻辑吃掉（那是给按钮准备的）。
///
/// 没有焦点控件时字符被丢弃：不是错误，只是"没人接收"。
void Window::handle_text_input(const char* text_utf8) {
    if (focus_ == nullptr || text_utf8 == nullptr || text_utf8[0] == '\0') return;
    WidgetEventInfo info;
    info.kind = WidgetEventKind::TextInput;
    info.text_utf8 = text_utf8;
    focus_->on_widget_event(info);
}

/// 进入/离开一次"事件投递"。为什么要计数而不是布尔：投递会嵌套
/// （比如 PointerUp → activate → 回调里又注入事件、Tick 里 repaint 又派发事件）。
void Window::begin_delivery() { ++delivery_depth_; }

void Window::end_delivery() {
    if (delivery_depth_ > 0) --delivery_depth_;
    if (delivery_depth_ == 0) sweep_destroyed();
}

/// 控件被销毁时把它从窗口的"裸指针登记处"清掉。
/// 这三个指针（悬停/按下/焦点）都是裸指针 —— 不清掉就是下一次投递时的 use-after-free
/// （这是"在自己的事件处理里销毁自己"必然要面对的问题，ExDUIR 那边靠 posted message 绕开）。
void Window::forget_widget(Widget* w) noexcept {
    if (focus_ == w) set_focus(nullptr);
    if (hover_ == w) hover_ = nullptr;
    if (pressed_ == w) pressed_ = nullptr;
}

/// 在安全点真正析构"申请了延后销毁"的控件。
/// 为什么需要它：控件在**自己的事件回调里**销毁自己是常见需求（浮动提示到点自毁、
/// 点击后关掉自己），但那一刻上层正在遍历 `children_` —— 直接删就把迭代器弄坏了。
/// 所以一轮投递走完、遍历都退出之后，这里统一摘下来析构。
void Window::sweep_destroyed() {
    if (root_ == nullptr) return;
    std::vector<std::unique_ptr<Widget>> doomed;
    root_->take_destroy_pending(doomed);
    if (doomed.empty()) return;
    for (const auto& w : doomed) forget_widget(w.get());   // 先摘裸指针，再析构
    doomed.clear();                                        // 析构 → 从引擎注册表注销
    invalidate();
}

// ---------------------------------------------------------------- 动画 ----
void Window::advance_animation(float dt_ms) {
    if (root_ == nullptr) return;
    begin_delivery();
    RectF dirty{};
    const bool more = root_->tick_tree(dt_ms, &dirty);
    if (!empty(dirty)) repaint_region(dirty);   // 同步重绘脏区（无头模式也走这条）
    if (more) {
        request_frame(16.0f);                   // 还有动画在跑，续帧
    } else {
        cancel_frame();
    }
    end_delivery();                             // 帧内申请销毁的控件（比如提示到点自毁）在这里落地
}

// ---------------------------------------------------------------- 事件入口 ----
void Window::on_event(const Event& ev) {
    begin_delivery();
    switch (ev.kind) {
        case EventKind::Paint:        handle_paint(ev); break;
        case EventKind::Resize:       handle_resize(ev.width, ev.height); break;
        case EventKind::PointerMove:  handle_pointer_move(ev.x, ev.y, false); break;
        case EventKind::PointerLeave: handle_pointer_move(-1.0f, -1.0f, true); break;
        case EventKind::PointerDown:  handle_pointer_down(ev.x, ev.y); break;
        case EventKind::PointerUp:    handle_pointer_up(ev.x, ev.y); break;
        case EventKind::KeyDown:      handle_key_down(ev.key, ev.shift); break;
        case EventKind::TextInput:    handle_text_input(ev.text_utf8); break;
        case EventKind::Wheel:        handle_wheel(ev.x, ev.y, ev.delta); break;
        case EventKind::Timer:        advance_animation(ev.delta > 0.0f ? ev.delta : 16.0f); break;
        case EventKind::Close:        engine_.quit(); break;
        default:                      break;      // Focus / DPI：v0.3 再接
    }
    end_delivery();
}

// ---------------------------------------------------------------- 测试钩子 ----
void Window::inject_mouse(int evt, float x, float y) {
    begin_delivery();
    switch (evt) {
        case 0: handle_pointer_move(x, y, false); break;
        case 1: handle_pointer_down(x, y); break;
        case 2: handle_pointer_up(x, y); break;
        default: break;
    }
    end_delivery();
}

void Window::inject_key(Key key, bool shift) {
    begin_delivery();
    handle_key_down(key, shift);
    end_delivery();
}

void Window::inject_text(const char* text_utf8) {
    begin_delivery();
    handle_text_input(text_utf8);
    end_delivery();
}

void Window::inject_tick(float dt_ms) {
    advance_animation(dt_ms);        // 里面自己管投递计数
}

void Window::inject_wheel(float x, float y, float notches) {
    begin_delivery();
    handle_wheel(x, y, notches);
    end_delivery();
}

// ---------------------------------------------------------------- 离屏 ----
bool Window::render_offscreen_png(const std::string& path_utf8, int w, int h) {
    if (root_ == nullptr) return false;
    const int width  = w > 0 ? w : static_cast<int>(client_.w);
    const int height = h > 0 ? h : static_cast<int>(client_.h);
    if (width <= 0 || height <= 0) return false;

    Surface* off = engine_.render().create_offscreen_surface(width, height);
    if (off == nullptr) return false;

    off->begin();
    Canvas& c = off->canvas();
    c.clear(background_);
    root_->paint_tree(c);
    off->end();

    const bool ok = off->save_png(path_utf8);
    engine_.render().destroy_surface(off);
    return ok;
}

} // namespace alg
