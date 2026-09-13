// ============================================================================
//  Linux 后端：Xlib（窗口/消息/光标）+ Cairo（绘制）+ Pango（文本）
//
//  存在的意义不是"支持 Linux"，而是**验证后端抽象是否真的成立**：
//  这个文件之外的 core / widgets / ABI 一行都没改，公共 algui.h 也基本没动。
//
//  与 Windows 后端的差异（都是后端内部的事，上层不可见）：
//    * 文本：Pango 直接吃 UTF-8，所以 Linux 后端连边界转换都不需要，
//      直接读 TextStore::utf8() —— 内核以 UTF-8 为唯一事实来源的红利
//    * 窗口：没有 HWND，用 Xlib Window；**延迟 realize**，
//      因此 DISPLAY 未设置时无头离屏渲染照样可用
//    * 双缓冲：窗口表面先把帧画到 image surface，present 时一次性贴到 X 窗口（避免闪烁）
//
//  注意：X11 的头文件定义了一批与 C++ 撞名的宏/类型（X.h 的 `None`、XID 的
//  `Window`/`Cursor`）。所以这里宁可写 `::Window` / `::Cursor`，并且 core 的
//  枚举值刻意避开 `None` 这个名字。
// ============================================================================
#include "backend/backend.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace alg {
namespace {

constexpr double kPi = 3.14159265358979323846;

/// 平台层与渲染层共享的窗口句柄（就是给 core 的那个 void* native 所指之物）
struct X11Window {
    Display*          display = nullptr;
    ::Window          id = 0;
    Visual*           visual = nullptr;
    WindowCallbacks*  cb = nullptr;
    ::Cursor          x_cursor = 0;      ///< 当前 X 光标（XID，与 alg::Cursor 无关）
    int               width = 800;
    int               height = 600;
    bool              realized = false;
    bool              alive = true;
};

/// Cairo 的 rgb 是 0..1 非预乘；AlGUI 的 Color 是 0..255 RGBA
void apply_color(cairo_t* cr, Color c) {
    cairo_set_source_rgba(cr, static_cast<double>(c.r) / 255.0,
                          static_cast<double>(c.g) / 255.0,
                          static_cast<double>(c.b) / 255.0,
                          static_cast<double>(c.a) / 255.0);
}

void round_rect_path(cairo_t* cr, double x, double y, double w, double h, double r) {
    const double radius = std::min(r, std::min(w, h) * 0.5);
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - radius, y + radius, radius, -kPi / 2.0, 0.0);
    cairo_arc(cr, x + w - radius, y + h - radius, radius, 0.0, kPi / 2.0);
    cairo_arc(cr, x + radius, y + h - radius, radius, kPi / 2.0, kPi);
    cairo_arc(cr, x + radius, y + radius, radius, kPi, 3.0 * kPi / 2.0);
    cairo_close_path(cr);
}

uint64_t hash_bytes(std::string_view s) {
    uint64_t h = 1469598103934665603ull;   // FNV-1a
    for (const char c : s) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        h *= 1099511628211ull;
    }
    return h;
}

uint64_t style_key(const TextStyle& style) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); };
    for (const char ch : style.font_family_utf8) mix(static_cast<unsigned char>(ch));
    mix(static_cast<uint64_t>(style.size * 4.0f));
    mix(static_cast<uint64_t>(style.weight));
    mix(style.italic ? 1u : 0u);
    mix(style.wrap ? 1u : 0u);
    return h;
}

/// 排版缓存键：**必须含内容哈希**。
/// 踩过的坑：只用 TextStore::revision 当键会跨控件撞号 ——
/// revision 是每个 TextStore 各自从 1 开始计数的，不同控件之间并不唯一，
/// 结果按钮复用了标签的 PangoLayout（Linux 首次出图就是这个问题）。
uint64_t text_key(const TextRun& run, uint64_t style_hash, float width) {
    uint64_t h = hash_bytes(run.text->utf8());
    h ^= style_hash + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    h ^= static_cast<uint64_t>(width * 4.0f) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h;
}

} // namespace

// ===========================================================================
//  渲染后端：Cairo + Pango
// ===========================================================================
class CairoSurface final : public Surface, public Canvas {
public:
    CairoSurface(void* native_window, int w, int h);
    ~CairoSurface() override;

    CairoSurface(const CairoSurface&) = delete;
    CairoSurface& operator=(const CairoSurface&) = delete;

    // ---- Surface ----
    bool  resize(int w, int h) override;
    SizeF size() const override { return SizeF{static_cast<float>(width_), static_cast<float>(height_)}; }
    void  begin() override;
    Canvas& canvas() override { return *this; }
    void  end() override;
    void  present() override;
    bool  save_png(const std::string& path_utf8) override;

    // ---- Canvas ----
    void  clear(Color c) override;
    void  fill_rect(const RectF& r, Color c) override;
    void  fill_round_rect(const RectF& r, float radius, Color c) override;
    void  stroke_rect(const RectF& r, Color c, float width) override;
    void  stroke_round_rect(const RectF& r, float radius, Color c, float width) override;
    void  fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                   bool horizontal) override;
    SizeF measure_text(const TextRun& run, float max_width) override;
    void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) override;

private:
    bool rebuild();
    /// 文本只在 (内容, 样式, 可用宽度) 变化时重新交给 Pango 排版
    void sync_text(const TextRun& run, float max_width);

    X11Window*       window_ = nullptr;
    bool             offscreen_ = true;
    cairo_surface_t* back_ = nullptr;      // 帧缓冲（离屏就是最终结果）
    cairo_surface_t* xlib_ = nullptr;      // 窗口呈现目标
    cairo_t*         cr_ = nullptr;
    PangoContext*    pango_ctx_ = nullptr;
    PangoLayout*     layout_ = nullptr;
    uint64_t         text_key_ = ~0ull;    // 内容 + 样式 + 可用宽度
    uint64_t         text_rev_ = ~0ull;    // TextStore 版本（内容变化的快速判断）
    int              width_ = 1;
    int              height_ = 1;
    bool             frame_ok_ = false;
};

CairoSurface::CairoSurface(void* native_window, int w, int h)
    : window_(static_cast<X11Window*>(native_window)),
      offscreen_(native_window == nullptr),
      width_(w > 0 ? w : 1), height_(h > 0 ? h : 1) {
    rebuild();
}

CairoSurface::~CairoSurface() {
    if (layout_ != nullptr) g_object_unref(layout_);
    if (pango_ctx_ != nullptr) g_object_unref(pango_ctx_);
    if (cr_ != nullptr) cairo_destroy(cr_);
    if (xlib_ != nullptr) cairo_surface_destroy(xlib_);
    if (back_ != nullptr) cairo_surface_destroy(back_);
}

bool CairoSurface::rebuild() {
    if (layout_ != nullptr) { g_object_unref(layout_); layout_ = nullptr; }
    if (pango_ctx_ != nullptr) { g_object_unref(pango_ctx_); pango_ctx_ = nullptr; }
    if (cr_ != nullptr) { cairo_destroy(cr_); cr_ = nullptr; }
    if (xlib_ != nullptr) { cairo_surface_destroy(xlib_); xlib_ = nullptr; }
    if (back_ != nullptr) { cairo_surface_destroy(back_); back_ = nullptr; }

    text_rev_ = ~0ull;
    text_key_ = ~0ull;

    back_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width_, height_);
    if (cairo_surface_status(back_) != CAIRO_STATUS_SUCCESS) return false;

    if (!offscreen_ && window_ != nullptr && window_->display != nullptr && window_->id != 0) {
        xlib_ = cairo_xlib_surface_create(window_->display, window_->id, window_->visual,
                                         width_, height_);
    }

    cr_ = cairo_create(back_);
    pango_ctx_ = pango_cairo_create_context(cr_);
    layout_ = pango_layout_new(pango_ctx_);
    return cr_ != nullptr && layout_ != nullptr;
}

bool CairoSurface::resize(int w, int h) {
    if (w <= 0 || h <= 0) return false;
    if (w == width_ && h == height_) return true;
    width_ = w;
    height_ = h;
    if (!offscreen_ && window_ != nullptr) {
        window_->width = w;
        window_->height = h;
    }
    return rebuild();
}

void CairoSurface::begin() {
    if (cr_ == nullptr) { frame_ok_ = false; return; }
    cairo_set_operator(cr_, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr_, 0, 0, 0, 0);
    cairo_paint(cr_);
    cairo_set_operator(cr_, CAIRO_OPERATOR_OVER);
    frame_ok_ = true;
}

void CairoSurface::end() {
    if (cr_ == nullptr) return;
    cairo_surface_flush(back_);
}

void CairoSurface::present() {
    if (offscreen_ || xlib_ == nullptr || cr_ == nullptr) return;
    cairo_surface_flush(back_);
    cairo_t* wcr = cairo_create(xlib_);
    cairo_set_source_surface(wcr, back_, 0, 0);
    cairo_set_operator(wcr, CAIRO_OPERATOR_SOURCE);
    cairo_paint(wcr);
    cairo_destroy(wcr);
    cairo_surface_flush(xlib_);
    if (window_ != nullptr && window_->display != nullptr) XFlush(window_->display);
}

bool CairoSurface::save_png(const std::string& path_utf8) {
    if (back_ == nullptr || !frame_ok_) return false;
    return cairo_surface_write_to_png(back_, path_utf8.c_str()) == CAIRO_STATUS_SUCCESS;
}

void CairoSurface::clear(Color c) {
    if (cr_ == nullptr) return;
    cairo_save(cr_);
    cairo_set_operator(cr_, CAIRO_OPERATOR_SOURCE);
    apply_color(cr_, c);
    cairo_paint(cr_);
    cairo_restore(cr_);
}

void CairoSurface::fill_rect(const RectF& r, Color c) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    cairo_rectangle(cr_, r.x, r.y, r.w, r.h);
    cairo_fill(cr_);
}

void CairoSurface::fill_round_rect(const RectF& r, float radius, Color c) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    round_rect_path(cr_, r.x, r.y, r.w, r.h, radius);
    cairo_fill(cr_);
}

void CairoSurface::stroke_rect(const RectF& r, Color c, float width) {
    if (cr_ == nullptr) return;
    apply_color(cr_, c);
    cairo_set_line_width(cr_, width > 0.0f ? width : 1.0);
    cairo_rectangle(cr_, r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0);
    cairo_stroke(cr_);
}

void CairoSurface::stroke_round_rect(const RectF& r, float radius, Color c, float width) {
    if (cr_ == nullptr) return;
    const double w = width > 0.0f ? width : 1.0;
    apply_color(cr_, c);
    cairo_set_line_width(cr_, w);
    // 线宽向外扩张，内缩半个线宽让描边落在矩形内（与 D2D 行为一致）
    round_rect_path(cr_, r.x + w * 0.5, r.y + w * 0.5, r.w - w, r.h - w, radius);
    cairo_stroke(cr_);
}

void CairoSurface::fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                           bool horizontal) {
    if (cr_ == nullptr) return;
    cairo_pattern_t* pattern =
        horizontal ? cairo_pattern_create_linear(r.x, r.y, r.x + r.w, r.y)
                   : cairo_pattern_create_linear(r.x, r.y, r.x, r.y + r.h);
    if (pattern == nullptr) return;

    cairo_pattern_add_color_stop_rgba(pattern, 0.0, begin.r / 255.0, begin.g / 255.0,
                                      begin.b / 255.0, begin.a / 255.0);
    cairo_pattern_add_color_stop_rgba(pattern, 1.0, end.r / 255.0, end.g / 255.0,
                                      end.b / 255.0, end.a / 255.0);

    round_rect_path(cr_, r.x, r.y, r.w, r.h, radius);
    cairo_set_source(cr_, pattern);
    cairo_fill(cr_);
    cairo_pattern_destroy(pattern);
}

void CairoSurface::sync_text(const TextRun& run, float max_width) {
    if (layout_ == nullptr || run.text == nullptr || run.style == nullptr) return;

    const TextStyle& style = *run.style;
    const uint64_t style_hash = style_key(style);
    const float width = style.wrap ? (max_width > 1.0f ? max_width : 1.0f) : -1.0f;
    const uint64_t key = text_key(run, style_hash, width);

    if (key == text_key_ && run.text->revision() == text_rev_) {
        return;                                  // 内容、样式、可用宽度都没变，跳过重新排版
    }

    PangoFontDescription* desc = pango_font_description_new();
    pango_font_description_set_family(desc, style.font_family_utf8.c_str());
    pango_font_description_set_absolute_size(desc, static_cast<double>(style.size) * PANGO_SCALE);
    pango_font_description_set_weight(desc, style.weight >= 600 ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
    pango_font_description_set_style(desc, style.italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
    pango_layout_set_font_description(layout_, desc);
    pango_font_description_free(desc);

    pango_layout_set_text(layout_, run.text->utf8().c_str(), -1);
    if (style.wrap) {
        pango_layout_set_width(layout_, static_cast<int>(width * PANGO_SCALE));
        pango_layout_set_wrap(layout_, PANGO_WRAP_WORD_CHAR);
    } else {
        pango_layout_set_width(layout_, -1);
    }

    text_rev_ = run.text->revision();
    text_key_ = key;
}

SizeF CairoSurface::measure_text(const TextRun& run, float max_width) {
    sync_text(run, max_width);
    if (layout_ == nullptr) return SizeF{};
    int w = 0;
    int h = 0;
    pango_layout_get_pixel_size(layout_, &w, &h);
    return SizeF{static_cast<float>(w), static_cast<float>(h)};
}

void CairoSurface::draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) {
    if (cr_ == nullptr) return;
    sync_text(run, rect.w);
    if (layout_ == nullptr) return;

    int tw = 0;
    int th = 0;
    pango_layout_get_pixel_size(layout_, &tw, &th);

    double x = rect.x;
    double y = rect.y;
    switch (h) {
        case HAlign::Center: x += (rect.w - static_cast<double>(tw)) * 0.5; break;
        case HAlign::Right:  x += rect.w - static_cast<double>(tw); break;
        case HAlign::Left:   break;
    }
    switch (v) {
        case VAlign::Middle: y += (rect.h - static_cast<double>(th)) * 0.5; break;
        case VAlign::Bottom: y += rect.h - static_cast<double>(th); break;
        case VAlign::Top:    break;
    }

    apply_color(cr_, c);
    cairo_move_to(cr_, x, y);
    pango_cairo_show_layout(cr_, layout_);
}

class CairoBackend final : public RenderBackend {
public:
    bool init(std::string& err) override {
        err.clear();
        return true;                     // Cairo/Pango 不需要全局设备初始化
    }
    void shutdown() override {}

    Surface* create_window_surface(void* native_window, int w, int h) override {
        return new CairoSurface(native_window, w, h);
    }
    Surface* create_offscreen_surface(int w, int h) override {
        return new CairoSurface(nullptr, w, h);
    }
    void destroy_surface(Surface* s) override { delete s; }
};

// ===========================================================================
//  平台后端：Xlib
// ===========================================================================
class X11Platform final : public Platform {
public:
    bool init(std::string& err) override;
    void shutdown() override;

    void* create_window(const std::string& title_utf8, int w, int h,
                        WindowCallbacks& cb, std::string& err) override;
    void destroy_window(void* native) override;
    void show_window(void* native) override;
    void invalidate(void* native) override;
    void set_cursor(void* native, int cursor) override;
    SizeF client_size(void* native) override;

    int  run() override;
    void quit() override;
    uint32_t thread_id() const override;

private:
    bool realize(X11Window& w, std::string& err);
    void dispatch(XEvent& ev);

    Display* display_ = nullptr;
    int      screen_ = 0;
    Atom     wm_delete_ = 0;
    Atom     utf8_string_ = 0;
    Atom     net_wm_name_ = 0;
    ::Cursor cursors_[3]{};          ///< Arrow / Hand / Text
    std::vector<std::unique_ptr<X11Window>> windows_;
    bool     quit_ = false;
};

bool X11Platform::init(std::string& err) {
    // 延迟语义：没有 DISPLAY 也能建引擎（无头离屏渲染/自检需要）
    display_ = XOpenDisplay(nullptr);
    if (display_ != nullptr) {
        screen_ = DefaultScreen(display_);
        wm_delete_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
        utf8_string_ = XInternAtom(display_, "UTF8_STRING", False);
        net_wm_name_ = XInternAtom(display_, "_NET_WM_NAME", False);
        // 光标表：与 alg::Cursor 的顺序一致（Arrow / Hand / Text）
        cursors_[0] = XCreateFontCursor(display_, XC_left_ptr);
        cursors_[1] = XCreateFontCursor(display_, XC_hand2);
        cursors_[2] = XCreateFontCursor(display_, XC_xterm);
    } else {
        err = "无 X display（DISPLAY 未设置）：仅离屏渲染可用";
    }
    return true;
}

void X11Platform::shutdown() {
    windows_.clear();
    if (display_ != nullptr) {
        XCloseDisplay(display_);
        display_ = nullptr;
    }
}

void* X11Platform::create_window(const std::string& title_utf8, int w, int h,
                                 WindowCallbacks& cb, std::string& err) {
    (void)title_utf8;
    (void)err;
    auto win = std::make_unique<X11Window>();
    win->cb = &cb;
    win->width = w > 0 ? w : 800;
    win->height = h > 0 ? h : 600;
    X11Window* raw = win.get();
    windows_.push_back(std::move(win));
    return raw;
}

bool X11Platform::realize(X11Window& w, std::string& err) {
    if (display_ == nullptr) {
        err = "无 X display，无法创建可见窗口";
        return false;
    }
    w.display = display_;
    w.visual = DefaultVisual(display_, screen_);
    w.id = XCreateSimpleWindow(display_, RootWindow(display_, screen_), 0, 0,
                               static_cast<unsigned>(w.width), static_cast<unsigned>(w.height),
                               0, BlackPixel(display_, screen_), BlackPixel(display_, screen_));
    if (w.id == 0) {
        err = "XCreateSimpleWindow 失败";
        return false;
    }
    XSelectInput(display_, w.id,
                 ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask |
                 PointerMotionMask | EnterWindowMask | LeaveWindowMask | KeyPressMask);
    XSetWMProtocols(display_, w.id, &wm_delete_, 1);
    if (cursors_[0] != 0) XDefineCursor(display_, w.id, cursors_[0]);
    w.realized = true;
    return true;
}

void X11Platform::destroy_window(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    if (w->display != nullptr && w->id != 0 && w->realized) {
        XDestroyWindow(w->display, w->id);
        XFlush(w->display);
    }
    w->alive = false;
    for (auto it = windows_.begin(); it != windows_.end(); ++it) {
        if (it->get() == w) { windows_.erase(it); break; }
    }
}

void X11Platform::show_window(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return;
    if (!w->realized) {
        std::string err;
        if (!realize(*w, err)) return;      // 无 display：静默降级为"逻辑窗口"
    }
    if (utf8_string_ != 0 && net_wm_name_ != 0) {
        const char* title = "AlGUI";
        XChangeProperty(w->display, w->id, net_wm_name_, utf8_string_, 8, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(title), 5);
    }
    XMapWindow(w->display, w->id);
    XFlush(w->display);
}

void X11Platform::invalidate(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || !w->realized) return;
    XClearArea(w->display, w->id, 0, 0, 0, 0, True);   // exposures=True -> 触发 Expose -> on_paint
}

void X11Platform::set_cursor(void* native, int cursor) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr || !w->realized || w->display == nullptr) return;
    const int index = (cursor >= 0 && cursor <= 2) ? cursor : 0;
    if (cursors_[index] == 0) return;
    w->x_cursor = cursors_[index];
    XDefineCursor(w->display, w->id, w->x_cursor);
    XFlush(w->display);
}

SizeF X11Platform::client_size(void* native) {
    auto* w = static_cast<X11Window*>(native);
    if (w == nullptr) return SizeF{};
    return SizeF{static_cast<float>(w->width), static_cast<float>(w->height)};
}

void X11Platform::dispatch(XEvent& ev) {
    for (auto& up : windows_) {
        X11Window& w = *up;
        if (!w.realized || w.id != ev.xany.window) continue;
        switch (ev.type) {
            case Expose:
                if (ev.xexpose.count == 0 && w.cb != nullptr) w.cb->on_paint();
                break;
            case ConfigureNotify:
                if (ev.xconfigure.width != w.width || ev.xconfigure.height != w.height) {
                    w.width = ev.xconfigure.width;
                    w.height = ev.xconfigure.height;
                    if (w.cb != nullptr) w.cb->on_resize(w.width, w.height);
                }
                break;
            case MotionNotify:
                if (w.cb != nullptr) w.cb->on_mouse_move(static_cast<float>(ev.xmotion.x),
                                                         static_cast<float>(ev.xmotion.y), false);
                break;
            case LeaveNotify:
                if (w.cb != nullptr) w.cb->on_mouse_move(-1.0f, -1.0f, true);
                break;
            case ButtonPress:
                if (ev.xbutton.button == Button1 && w.cb != nullptr) {
                    w.cb->on_mouse_down(static_cast<float>(ev.xbutton.x),
                                        static_cast<float>(ev.xbutton.y));
                }
                break;
            case ButtonRelease:
                if (ev.xbutton.button == Button1 && w.cb != nullptr) {
                    w.cb->on_mouse_up(static_cast<float>(ev.xbutton.x),
                                      static_cast<float>(ev.xbutton.y));
                }
                break;
            case KeyPress:
                if (w.cb != nullptr) {
                    const KeySym keysym = XLookupKeysym(&ev.xkey, 0);
                    Key key = Key::Unknown;
                    switch (keysym) {
                        case XK_Tab:      key = Key::Tab; break;
                        case XK_space:    key = Key::Space; break;
                        case XK_Return:
                        case XK_KP_Enter: key = Key::Enter; break;
                        case XK_Escape:   key = Key::Escape; break;
                        case XK_Left:     key = Key::Left; break;
                        case XK_Right:    key = Key::Right; break;
                        case XK_Up:       key = Key::Up; break;
                        case XK_Down:     key = Key::Down; break;
                        default: break;
                    }
                    if (key != Key::Unknown) {
                        const bool shift = (ev.xkey.state & ShiftMask) != 0;
                        w.cb->on_key_down(key, shift);
                    }
                }
                break;
            case ClientMessage:
                if (static_cast<Atom>(ev.xclient.data.l[0]) == wm_delete_) {
                    if (w.cb != nullptr) w.cb->on_close();
                    quit_ = true;
                }
                break;
            case DestroyNotify:
                w.realized = false;
                break;
            default:
                break;
        }
        return;
    }
}

int X11Platform::run() {
    if (display_ == nullptr) return 0;      // 无头：没有可见窗口，也就没有消息循环
    while (!quit_) {
        XEvent ev{};
        XNextEvent(display_, &ev);
        dispatch(ev);
    }
    return 0;
}

void X11Platform::quit() {
    quit_ = true;
    if (display_ != nullptr) {
        // 唤醒阻塞中的 XNextEvent
        XEvent ev{};
        ev.type = ClientMessage;
        ev.xclient.window = DefaultRootWindow(display_);
        XSendEvent(display_, DefaultRootWindow(display_), False, NoEventMask, &ev);
        XFlush(display_);
    }
}

uint32_t X11Platform::thread_id() const {
    return 0;                               // TODO(v0.2): pthread_self()
}

} // namespace

namespace alg {

std::unique_ptr<Platform> create_platform() {
    return std::make_unique<X11Platform>();
}

std::unique_ptr<RenderBackend> create_render_backend() {
    return std::make_unique<CairoBackend>();
}

} // namespace alg
