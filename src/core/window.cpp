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
    native_ = engine_.platform().create_window(desc.title_utf8, desc.width, desc.height, *this, err);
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

void Window::request_frame(float delay_ms) {
    if (native_ == nullptr) return;
    animating_ = true;
    engine_.platform().request_frame(native_, delay_ms);
}

void Window::cancel_frame() {
    animating_ = false;
    if (native_ != nullptr) engine_.platform().cancel_frame(native_);
}

void Window::ensure_surface(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (!surface_) {
        surface_.reset(engine_.render().create_window_surface(native_, w, h));
    } else {
        surface_->resize(w, h);
    }
}

// ---------------------------------------------------------------- 焦点 ----
void Window::set_focus(Widget* widget) {
    if (focus_ == widget) return;
    if (focus_ != nullptr) {
        focus_->set_focused(false);
        focus_->set_focus_visible(false);
    }
    focus_ = widget;
    if (focus_ != nullptr) focus_->set_focused(true);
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
void Window::repaint() {
    ensure_surface(static_cast<int>(client_.w), static_cast<int>(client_.h));
    if (!surface_ || !root_) return;

    surface_->begin();
    Canvas& c = surface_->canvas();
    c.clear(background_);
    root_->paint_tree(c);
    surface_->end();
    surface_->present();
}

void Window::handle_paint() {
    repaint();
}

void Window::handle_resize(int w, int h) {
    client_ = SizeF{static_cast<float>(w), static_cast<float>(h)};
    if (root_) root_->set_bounds(RectF{0.0f, 0.0f, client_.w, client_.h});
    ensure_surface(w, h);
    invalidate();
}

// ---------------------------------------------------------------- 输入 ----
void Window::handle_pointer_move(float x, float y, bool leaving) {
    if (!root_) return;
    // 用 hit_test_any：非交互控件也要收到 Move/Leave（ExDUIR 也是投递给鼠标下的对象）
    Widget* target = leaving ? nullptr : root_->hit_test_any(x, y);

    if (hover_ != nullptr && hover_ != target) {
        WidgetEventInfo info;
        info.kind = WidgetEventKind::PointerLeave;
        hover_->on_widget_event(info);
    }

    if (target == hover_) {
        if (target != nullptr) {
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

void Window::handle_key_down(Key key, bool shift) {
    // 先给焦点控件机会处理（返回非 0 = 已处理，走 ExDUIR 的 proc 语义）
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

// ---------------------------------------------------------------- 动画 ----
void Window::advance_animation(float dt_ms) {
    if (root_ == nullptr) return;
    const bool more = root_->tick_tree(dt_ms);
    repaint();
    if (more) {
        request_frame(16.0f);          // 还有动画在跑，续帧
    } else {
        cancel_frame();
    }
}

// ---------------------------------------------------------------- 事件入口 ----
void Window::on_event(const Event& ev) {
    switch (ev.kind) {
        case EventKind::Paint:        handle_paint(); break;
        case EventKind::Resize:       handle_resize(ev.width, ev.height); break;
        case EventKind::PointerMove:  handle_pointer_move(ev.x, ev.y, false); break;
        case EventKind::PointerLeave: handle_pointer_move(-1.0f, -1.0f, true); break;
        case EventKind::PointerDown:  handle_pointer_down(ev.x, ev.y); break;
        case EventKind::PointerUp:    handle_pointer_up(ev.x, ev.y); break;
        case EventKind::KeyDown:      handle_key_down(ev.key, ev.shift); break;
        case EventKind::Timer:        advance_animation(ev.delta > 0.0f ? ev.delta : 16.0f); break;
        case EventKind::Close:        engine_.quit(); break;
        default:                      break;      // Wheel / TextInput / Focus / DPI：v0.3 再接
    }
}

// ---------------------------------------------------------------- 测试钩子 ----
void Window::inject_mouse(int evt, float x, float y) {
    switch (evt) {
        case 0: handle_pointer_move(x, y, false); break;
        case 1: handle_pointer_down(x, y); break;
        case 2: handle_pointer_up(x, y); break;
        default: break;
    }
}

void Window::inject_key(Key key, bool shift) {
    handle_key_down(key, shift);
}

void Window::inject_tick(float dt_ms) {
    advance_animation(dt_ms);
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
