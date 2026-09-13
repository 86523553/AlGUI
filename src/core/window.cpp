#include "core/window.h"

#include "core/engine.h"
#include "core/widget.h"
#include "widgets/widgets.h"

namespace alg {

Window::Window(Engine& engine) : engine_(engine) {}

Window::~Window() {
    destroy();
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

void Window::ensure_surface(int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (!surface_) {
        surface_.reset(engine_.render().create_window_surface(native_, w, h));
    } else {
        surface_->resize(w, h);
    }
}

void Window::on_paint() {
    ensure_surface(static_cast<int>(client_.w), static_cast<int>(client_.h));
    if (!surface_ || !root_) return;

    surface_->begin();
    Canvas& c = surface_->canvas();
    c.clear(background_);
    root_->paint_tree(c);
    surface_->end();
    surface_->present();
}

void Window::on_resize(int w, int h) {
    client_ = SizeF{static_cast<float>(w), static_cast<float>(h)};
    if (root_) root_->set_bounds(RectF{0.0f, 0.0f, client_.w, client_.h});
    ensure_surface(w, h);
    invalidate();
}

void Window::on_mouse_move(float x, float y, bool leaving) {
    if (!root_) return;
    Widget* target = leaving ? nullptr : root_->hit_test(x, y);
    if (target == hover_) return;

    if (hover_ != nullptr) hover_->set_hovered(false);
    hover_ = target;
    if (hover_ != nullptr) hover_->set_hovered(true);
    invalidate();
}

void Window::on_mouse_down(float x, float y) {
    if (!root_) return;
    pressed_ = root_->hit_test(x, y);
    if (pressed_ != nullptr) {
        pressed_->set_pressed(true);
        invalidate();
    }
}

void Window::on_mouse_up(float x, float y) {
    if (pressed_ == nullptr) return;
    Widget* const target = pressed_;
    pressed_ = nullptr;
    target->set_pressed(false);
    if (root_ != nullptr && root_->hit_test(x, y) == target) target->invoke_click();
    invalidate();
}

void Window::on_close() {
    engine_.quit();
}

void Window::inject_mouse(int evt, float x, float y) {
    switch (evt) {
        case 0: on_mouse_move(x, y, false); break;
        case 1: on_mouse_down(x, y); break;
        case 2: on_mouse_up(x, y); break;
        default: break;
    }
}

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
