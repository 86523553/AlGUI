// ============================================================================
//  ABI 实现层：公共 C 头 → 内部 C++ 内核
//
//  这一层只做四件事：
//    1. 指针转换（static_cast，靠 abi_types.h 的继承关系，不用 reinterpret_cast 赌）
//    2. 句柄合法性校验（引擎注册表，挡住野指针/已释放句柄）
//    3. UTF-8 → 内核字符串（内核只认 UTF-8）
//    4. 兜住异常，绝不让 C++ 异常穿过 C ABI 边界
// ============================================================================
#include <algui/algui.h>

#include "core/easing.h"
#include "core/engine.h"
#include "core/image.h"
#include "core/style_names.h"
#include "core/widget.h"
#include "core/widget_class.h"
#include "core/window.h"
#include "widgets/widgets.h"

#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

thread_local std::string g_last_error;

void set_global_error(std::string msg) { g_last_error = std::move(msg); }

} // namespace

// ---- 公共宏与内核常量必须逐字一致 ------------------------------------------
// 公共头不能 include core（core 也不认识 alg_widget），所以名字有两份；
// 这里用 static_assert 钉死，写错在编译期报，而不是运行时静默查不到值。
static_assert(std::string_view(ALG_STYLE_BACKGROUND) == alg::style_names::kBackground);
static_assert(std::string_view(ALG_STYLE_TEXT_COLOR) == alg::style_names::kTextColor);
static_assert(std::string_view(ALG_STYLE_BORDER_COLOR) == alg::style_names::kBorderColor);
static_assert(std::string_view(ALG_STYLE_BORDER_RADIUS) == alg::style_names::kBorderRadius);
static_assert(std::string_view(ALG_STYLE_BORDER_WIDTH) == alg::style_names::kBorderWidth);
static_assert(std::string_view(ALG_STYLE_PADDING_X) == alg::style_names::kPaddingX);
static_assert(std::string_view(ALG_STYLE_PADDING_Y) == alg::style_names::kPaddingY);
static_assert(std::string_view(ALG_STYLE_GRADIENT_START) == alg::style_names::kGradientStart);
static_assert(std::string_view(ALG_STYLE_GRADIENT_END) == alg::style_names::kGradientEnd);
static_assert(std::string_view(ALG_STYLE_GRADIENT_AXIS) == alg::style_names::kGradientAxis);
static_assert(std::string_view(ALG_STYLE_PRESS_OFFSET_X) == alg::style_names::kPressOffsetX);
static_assert(std::string_view(ALG_STYLE_PRESS_OFFSET_Y) == alg::style_names::kPressOffsetY);
static_assert(std::string_view(ALG_STYLE_FONT_SIZE) == alg::style_names::kFontSize);
static_assert(std::string_view(ALG_STYLE_FONT_FAMILY) == alg::style_names::kFontFamily);
static_assert(std::string_view(ALG_STYLE_FONT_WEIGHT) == alg::style_names::kFontWeight);
static_assert(std::string_view(ALG_STYLE_FONT_ITALIC) == alg::style_names::kFontItalic);
static_assert(std::string_view(ALG_STYLE_TEXT_ELLIPSIS) == alg::style_names::kTextEllipsis);
static_assert(ALG_STYLE_ANY_STATE == alg::kAnyState);

// ---- 控件级事件与归一化按键也必须逐值一致 -----------------------------------
// 这两组不是"查表翻译"而是**直接强转**过 C 边界的：
//   custom_proc_thunk: static_cast<int32_t>(info.kind)；alg_window_inject_key 同理。
// 于是"加一个事件/键时只改了一边"会静默错位（调用方收到的是另一个事件），
// 这类 bug 属于最难查的那种。钉在编译期，成本是零。
static_assert(static_cast<int>(alg::WidgetEventKind::Paint)        == ALG_WE_PAINT);
static_assert(static_cast<int>(alg::WidgetEventKind::PointerDown)  == ALG_WE_POINTER_DOWN);
static_assert(static_cast<int>(alg::WidgetEventKind::PointerUp)    == ALG_WE_POINTER_UP);
static_assert(static_cast<int>(alg::WidgetEventKind::PointerMove)  == ALG_WE_POINTER_MOVE);
static_assert(static_cast<int>(alg::WidgetEventKind::PointerLeave) == ALG_WE_POINTER_LEAVE);
static_assert(static_cast<int>(alg::WidgetEventKind::KeyDown)      == ALG_WE_KEY_DOWN);
static_assert(static_cast<int>(alg::WidgetEventKind::Tick)         == ALG_WE_TICK);
static_assert(static_cast<int>(alg::WidgetEventKind::Activate)     == ALG_WE_ACTIVATE);
static_assert(static_cast<int>(alg::WidgetEventKind::Destroy)      == ALG_WE_DESTROY);
static_assert(static_cast<int>(alg::WidgetEventKind::Init)         == ALG_WE_INIT);
static_assert(static_cast<int>(alg::WidgetEventKind::TextInput)    == ALG_WE_TEXT_INPUT);
static_assert(static_cast<int>(alg::WidgetEventKind::FocusIn)      == ALG_WE_FOCUS_IN);
static_assert(static_cast<int>(alg::WidgetEventKind::FocusOut)     == ALG_WE_FOCUS_OUT);
static_assert(static_cast<int>(alg::WidgetEventKind::Wheel)        == ALG_WE_WHEEL);

static_assert(static_cast<int>(alg::Key::Unknown)   == ALG_KEY_NONE);
static_assert(static_cast<int>(alg::Key::Tab)       == ALG_KEY_TAB);
static_assert(static_cast<int>(alg::Key::Space)     == ALG_KEY_SPACE);
static_assert(static_cast<int>(alg::Key::Enter)     == ALG_KEY_ENTER);
static_assert(static_cast<int>(alg::Key::Escape)    == ALG_KEY_ESCAPE);
static_assert(static_cast<int>(alg::Key::Left)      == ALG_KEY_LEFT);
static_assert(static_cast<int>(alg::Key::Right)     == ALG_KEY_RIGHT);
static_assert(static_cast<int>(alg::Key::Up)        == ALG_KEY_UP);
static_assert(static_cast<int>(alg::Key::Down)      == ALG_KEY_DOWN);
static_assert(static_cast<int>(alg::Key::Backspace) == ALG_KEY_BACKSPACE);
static_assert(static_cast<int>(alg::Key::Delete)    == ALG_KEY_DELETE);
static_assert(static_cast<int>(alg::Key::Home)      == ALG_KEY_HOME);
static_assert(static_cast<int>(alg::Key::End)       == ALG_KEY_END);

namespace {

// ---- 句柄 = 索引 + 世代 + 类型标签（不是地址）------------------------------
// 对照 ExDUIR 的 HandleTable + _handle_validate：失效句柄（已销毁 / 世代过期 /
// 类型不符）在这里被确定性拒绝，不会野指针崩溃，也不会误指到被复用的新对象。
alg::Engine* as_engine(alg_engine* e) noexcept {
    return reinterpret_cast<alg::Engine*>(
        alg::engine_handles().get(reinterpret_cast<alg::Handle>(e), alg::HandleTag::Engine));
}

alg::Window* as_window(alg_window* w) {
    auto* win = reinterpret_cast<alg::Window*>(
        alg::window_handles().get(reinterpret_cast<alg::Handle>(w), alg::HandleTag::Window));
    if (win == nullptr && w != nullptr) set_global_error("window 句柄无效（已销毁或类型不符）");
    return win;
}

alg::Widget* as_widget(alg_widget* w) {
    auto* widget = reinterpret_cast<alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(w), alg::HandleTag::Widget));
    if (widget == nullptr && w != nullptr) set_global_error("widget 句柄无效（已销毁或类型不符）");
    return widget;
}

// ---- 内部对象 → 对外句柄 ---------------------------------------------------
alg_engine* engine_handle(alg::Engine* e) noexcept {
    return reinterpret_cast<alg_engine*>(e != nullptr ? e->handle() : alg::kInvalidHandle);
}
alg_window* window_handle(alg::Window* w) noexcept {
    return reinterpret_cast<alg_window*>(w != nullptr ? w->handle() : alg::kInvalidHandle);
}
alg_widget* widget_handle(alg::Widget* w) noexcept {
    return reinterpret_cast<alg_widget*>(w != nullptr ? w->handle() : alg::kInvalidHandle);
}

alg::Color to_color(alg_color c) noexcept { return alg::Color{c.r, c.g, c.b, c.a}; }
alg::RectF to_rect(const alg_rect& r) noexcept { return alg::RectF{r.x, r.y, r.w, r.h}; }
alg::HAlign to_halign(int v) noexcept {
    return v == ALG_ALIGN_CENTER ? alg::HAlign::Center
         : v == ALG_ALIGN_RIGHT  ? alg::HAlign::Right
                                 : alg::HAlign::Left;
}
alg::VAlign to_valign(int v) noexcept {
    return v == ALG_VALIGN_MIDDLE ? alg::VAlign::Middle
         : v == ALG_VALIGN_BOTTOM ? alg::VAlign::Bottom
                                  : alg::VAlign::Top;
}

alg_widget* create_widget(alg_widget* parent, const alg_rect* rect, int kind, const char* text) {
    alg::Widget* p = as_widget(parent);
    if (p == nullptr) return nullptr;

    alg::Engine& engine = p->engine();
    std::unique_ptr<alg::Widget> widget;
    switch (kind) {
        case ALG_WIDGET_CONTAINER: widget = std::make_unique<alg::Container>(engine); break;
        case ALG_WIDGET_LABEL:     widget = std::make_unique<alg::Label>(engine); break;
        case ALG_WIDGET_BUTTON:    widget = std::make_unique<alg::Button>(engine); break;
        default: set_global_error("未知控件类型"); return nullptr;
    }
    if (rect != nullptr) widget->set_bounds(to_rect(*rect));
    if (text != nullptr) widget->set_text(text);

    alg::Widget* added = p->add_child(std::move(widget));
    return widget_handle(added);
}

struct ClickBridge {
    alg_click_fn fn = nullptr;
    void*        user = nullptr;
};

/// 自定义控件类：把 C 的 proc 桥接到 core 的 C++ 回调签名。
/// C 函数指针没法携带闭包，所以桥对象单独分配，并挂在类定义上保证生命周期。
struct ProcBridge {
    alg_widget_proc fn = nullptr;
    void*           user = nullptr;
};

int custom_proc_thunk(alg::Widget& self, const alg::WidgetEventInfo& info, void* user) {
    auto* bridge = static_cast<ProcBridge*>(user);
    if (bridge == nullptr || bridge->fn == nullptr) return 0;

    alg_widget_event_info api{};
    // 必须用 static_cast：alg_canvas 是 Canvas 的空基类，但**不在偏移 0**
    // （vfptr 在前，空基类被排到 +8）。用 reinterpret_cast 会跳过偏移调整，
    // 回到 ABI 侧再 static_cast 回来就会指错子对象 —— 曾经因此跳到空槽地址 0 崩溃。
    api.canvas = reinterpret_cast<alg_canvas*>(info.canvas);
    api.x = info.x;
    api.y = info.y;
    api.key = static_cast<int32_t>(info.key);
    api.shift = info.shift ? 1 : 0;
    api.ctrl = info.ctrl ? 1 : 0;
    api.alt = info.alt ? 1 : 0;
    api.delta = info.delta;
    // 仅 TextInput 有效；指针由窗口/后端持有，生命周期到这次回调返回为止（公共头里写明了）
    api.text_utf8 = info.text_utf8;

    return bridge->fn(widget_handle(&self), static_cast<int32_t>(info.kind), &api,
                      bridge->user);
}

alg::Canvas* as_canvas(alg_canvas* canvas) noexcept {
    return canvas == nullptr ? nullptr : reinterpret_cast<alg::Canvas*>(canvas);
}

alg::ImageResource* as_image(alg_image* image) {
    if (image == nullptr) return nullptr;
    auto* resource = reinterpret_cast<alg::ImageResource*>(
        alg::image_handles().get(reinterpret_cast<alg::Handle>(image), alg::HandleTag::Image));
    if (resource == nullptr) set_global_error("image 句柄无效（已销毁或类型不符）");
    return resource;
}

alg_image* image_handle(alg::ImageResource* image) noexcept {
    return reinterpret_cast<alg_image*>(image != nullptr ? image->handle()
                                                         : alg::kInvalidHandle);
}

} // namespace

extern "C" {

// ---------------------------------------------------------------- 引擎 ----
alg_engine* ALG_CALL alg_engine_create(const alg_engine_desc* desc) {
    try {
        alg::EngineConfig cfg;
        if (desc != nullptr && desc->default_font_utf8 != nullptr) cfg.default_font_utf8 = desc->default_font_utf8;
        if (desc != nullptr && desc->default_font_size > 0.0f) cfg.default_font_size = desc->default_font_size;

        auto engine = std::make_unique<alg::Engine>();
        if (!engine->init(cfg)) {
            set_global_error(engine->last_error());
            return nullptr;
        }
        return engine_handle(engine.release());
    } catch (const std::exception& e) {
        set_global_error(std::string("alg_engine_create 异常: ") + e.what());
    } catch (...) {
        set_global_error("alg_engine_create 未知异常");
    }
    return nullptr;
}

void ALG_CALL alg_engine_destroy(alg_engine* engine) {
    delete as_engine(engine);
}

const char* ALG_CALL alg_last_error(const alg_engine* engine) {
    if (engine != nullptr) {
        const auto* e = reinterpret_cast<const alg::Engine*>(
            alg::engine_handles().get(reinterpret_cast<alg::Handle>(engine), alg::HandleTag::Engine));
        if (e == nullptr) return "engine 句柄无效（已销毁或类型不符）";
        const std::string& msg = e->last_error();
        return msg.empty() ? "" : msg.c_str();
    }
    return g_last_error.empty() ? "" : g_last_error.c_str();
}

int ALG_CALL alg_run(alg_engine* engine) {
    alg::Engine* e = as_engine(engine);
    if (e == nullptr) { set_global_error("engine 句柄为 NULL"); return -1; }
    return e->run();
}

void ALG_CALL alg_quit(alg_engine* engine) {
    if (alg::Engine* e = as_engine(engine)) e->quit();
}

uint32_t ALG_CALL alg_engine_thread_id(const alg_engine* engine) {
    const auto* e = reinterpret_cast<const alg::Engine*>(
        alg::engine_handles().get(reinterpret_cast<alg::Handle>(engine), alg::HandleTag::Engine));
    return e == nullptr ? 0u : e->thread_id();
}

// ---------------------------------------------------------------- 窗口 ----
alg_window* ALG_CALL alg_window_create(alg_engine* engine, const alg_window_desc* desc) {
    alg::Engine* e = as_engine(engine);
    if (e == nullptr) { set_global_error("engine 句柄为 NULL"); return nullptr; }

    alg::WindowDesc window{};
    if (desc != nullptr) {
        if (desc->title_utf8 != nullptr) window.title_utf8 = desc->title_utf8;
        if (desc->width > 0) window.width = desc->width;
        if (desc->height > 0) window.height = desc->height;
        window.frameless = (desc->flags & ALG_WINDOW_FRAMELESS) != 0;
        // 无边框窗口默认就带缩放边（WS_THICKFRAME / 边缘拖拽）——除非显式说不要
        window.resizable = window.frameless || (desc->flags & ALG_WINDOW_RESIZABLE) != 0;
    } else {
        window.resizable = true;
    }
    alg::Window* win = e->create_window(window);
    return window_handle(win);
}

// ---- 无边框窗口（自绘标题栏）---------------------------------------------
void ALG_CALL alg_window_set_drag_band(alg_window* window, const alg_rect* band) {
    if (alg::Window* w = as_window(window)) {
        w->set_drag_band(band != nullptr ? to_rect(*band) : alg::RectF{});
    }
}

void ALG_CALL alg_window_set_resize_border(alg_window* window, int32_t pixels) {
    if (alg::Window* w = as_window(window)) w->set_resize_border(pixels);
}

void ALG_CALL alg_window_minimize(alg_window* window) {
    if (alg::Window* w = as_window(window)) w->minimize();
}

void ALG_CALL alg_window_toggle_maximize(alg_window* window) {
    if (alg::Window* w = as_window(window)) w->toggle_maximize();
}

int ALG_CALL alg_window_is_maximized(alg_window* window) {
    alg::Window* w = as_window(window);
    return w != nullptr && w->is_maximized() ? 1 : 0;
}

void ALG_CALL alg_window_request_close(alg_window* window) {
    if (alg::Window* w = as_window(window)) w->request_close();
}

void ALG_CALL alg_window_set_topmost(alg_window* window, int topmost) {
    if (alg::Window* w = as_window(window)) w->set_topmost(topmost != 0);
}

int ALG_CALL alg_window_toggle_topmost(alg_window* window) {
    alg::Window* w = as_window(window);
    return w != nullptr && w->toggle_topmost() ? 1 : 0;
}

void ALG_CALL alg_window_show(alg_window* window) {
    if (alg::Window* w = as_window(window)) w->show();
}

void ALG_CALL alg_window_destroy(alg_window* window) {
    if (alg::Window* w = as_window(window)) w->engine().destroy_window(w);
}

alg_widget* ALG_CALL alg_window_root(alg_window* window) {
    alg::Window* w = as_window(window);
    return w == nullptr ? nullptr : widget_handle(&w->root());
}

alg_size ALG_CALL alg_window_client_size(alg_window* window) {
    alg::Window* w = as_window(window);
    if (w == nullptr) return alg_size{0.0f, 0.0f};
    const alg::SizeF s = w->client_size();
    return alg_size{s.w, s.h};
}

void ALG_CALL alg_window_invalidate(alg_window* window) {
    if (alg::Window* w = as_window(window)) w->invalidate();
}

int ALG_CALL alg_window_render_to_png(alg_window* window, const char* path_utf8,
                                     int32_t width, int32_t height) {
    alg::Window* w = as_window(window);
    if (w == nullptr || path_utf8 == nullptr) return 0;
    try {
        return w->render_offscreen_png(path_utf8, width, height) ? 1 : 0;
    } catch (...) {
        set_global_error("alg_window_render_to_png 异常");
        return 0;
    }
}

void ALG_CALL alg_window_inject_mouse(alg_window* window, int32_t evt, float x, float y) {
    if (alg::Window* w = as_window(window)) w->inject_mouse(evt, x, y);
}

// ---------------------------------------------------------------- 控件 ----
alg_widget* ALG_CALL alg_container_create(alg_widget* parent, const alg_rect* rect) {
    return create_widget(parent, rect, ALG_WIDGET_CONTAINER, nullptr);
}

alg_widget* ALG_CALL alg_label_create(alg_widget* parent, const alg_rect* rect, const char* text_utf8) {
    return create_widget(parent, rect, ALG_WIDGET_LABEL, text_utf8);
}

alg_widget* ALG_CALL alg_button_create(alg_widget* parent, const alg_rect* rect, const char* text_utf8) {
    return create_widget(parent, rect, ALG_WIDGET_BUTTON, text_utf8);
}

void ALG_CALL alg_widget_destroy(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr) return;
    alg::Window* win = w->window();
    // 事件投递期间（控件在自己的回调里销毁自己）**不能立刻析构**：
    // 那一刻上层正在遍历 children_，删掉就把迭代器弄坏了 —— 交给窗口在安全点收尾。
    if (win != nullptr && w->parent() != nullptr && win->in_delivery()) {
        w->request_destroy();
        return;
    }
    // 被销毁的控件如果正拿着焦点/悬停/按下，先把窗口里的裸指针摘掉：
    // 留着它就是下一次投递时的 use-after-free（控件自己收到 FocusOut，也才有机会收尾）。
    if (win != nullptr) win->forget_widget(w);
    if (auto owned = w->detach_from_parent()) {
        owned.reset();          // 析构 → 从引擎注册表注销
    } else {
        set_global_error("alg_widget_destroy: 该控件没有父节点（根容器不能这样销毁）");
    }
}

void ALG_CALL alg_widget_set_text(alg_widget* widget, const char* text_utf8) {
    if (alg::Widget* w = as_widget(widget)) w->set_text(text_utf8 != nullptr ? text_utf8 : "");
}

void ALG_CALL alg_widget_set_bounds(alg_widget* widget, const alg_rect* rect) {
    if (alg::Widget* w = as_widget(widget); w != nullptr && rect != nullptr) w->set_bounds(to_rect(*rect));
}

void ALG_CALL alg_widget_set_visible(alg_widget* widget, int visible) {
    if (alg::Widget* w = as_widget(widget)) w->set_visible(visible != 0);
}

void ALG_CALL alg_widget_set_enabled(alg_widget* widget, int enabled) {
    if (alg::Widget* w = as_widget(widget)) w->set_enabled(enabled != 0);
}

void ALG_CALL alg_widget_set_bg_color(alg_widget* widget, alg_color color) {
    if (alg::Widget* w = as_widget(widget)) w->set_bg(to_color(color));
}

void ALG_CALL alg_widget_set_text_color(alg_widget* widget, alg_color color) {
    if (alg::Widget* w = as_widget(widget)) w->set_fg(to_color(color));
}

void ALG_CALL alg_widget_set_font_size(alg_widget* widget, float size) {
    // 排版四个属性都走**命名样式属性**：这样"代码里设的"和"样式表里写的"是同一件事，
    // 不会出现"CSS 改了字号，但某个 setter 记的旧值又把它盖回去"。
    if (alg::Widget* w = as_widget(widget); w != nullptr && size > 0.0f) {
        w->style_values().set_number(alg::style_names::kFontSize, size);
        w->sync_typography();
        w->invalidate();
    }
}

void ALG_CALL alg_widget_set_font_family(alg_widget* widget, const char* family_utf8) {
    if (alg::Widget* w = as_widget(widget); w != nullptr && family_utf8 != nullptr) {
        w->style_values().set_string(alg::style_names::kFontFamily, family_utf8);
        w->sync_typography();
        w->invalidate();
    }
}

void ALG_CALL alg_widget_set_font_weight(alg_widget* widget, int32_t weight) {
    if (alg::Widget* w = as_widget(widget)) {
        w->style_values().set_number(alg::style_names::kFontWeight, static_cast<float>(weight));
        w->sync_typography();
        w->invalidate();
    }
}

void ALG_CALL alg_widget_set_font_italic(alg_widget* widget, int italic) {
    if (alg::Widget* w = as_widget(widget)) {
        w->style_values().set_number(alg::style_names::kFontItalic, italic ? 1.0f : 0.0f);
        w->sync_typography();
        w->invalidate();
    }
}

void ALG_CALL alg_widget_set_text_ellipsis(alg_widget* widget, int ellipsis) {
    if (alg::Widget* w = as_widget(widget)) {
        w->style_values().set_number(alg::style_names::kTextEllipsis, ellipsis ? 1.0f : 0.0f);
        w->sync_typography();
        w->invalidate();
    }
}

void ALG_CALL alg_widget_set_text_wrap(alg_widget* widget, int wrap) {
    if (alg::Widget* w = as_widget(widget)) w->style().wrap = (wrap != 0);
}

void ALG_CALL alg_widget_set_text_align(alg_widget* widget, alg_halign h, alg_valign v) {
    if (alg::Widget* w = as_widget(widget)) w->set_text_align(to_halign(h), to_valign(v));
}

int ALG_CALL alg_widget_kind_of(const alg_widget* widget) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    if (w == nullptr) return -1;
    return static_cast<int>(w->kind());
}

void ALG_CALL alg_widget_on_click(alg_widget* widget, alg_click_fn fn, void* user) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr) return;
    if (fn == nullptr) {
        w->on_click(nullptr);
        return;
    }
    auto bridge = std::make_shared<ClickBridge>(ClickBridge{fn, user});
    w->on_click([bridge](alg::Widget& self) {
        bridge->fn(widget_handle(&self), bridge->user);
    });
}

// ------------------------------------------------------------ 按钮主题 ----
namespace {

alg::Color from_api(alg_color c) noexcept { return alg::Color{c.r, c.g, c.b, c.a}; }
alg_color to_api(alg::Color c) noexcept { return alg_color{c.r, c.g, c.b, c.a}; }

} // namespace

void ALG_CALL alg_button_get_default_theme(alg_button_theme* out_theme) {
    if (out_theme == nullptr) return;
    const alg::ButtonTheme defaults = alg::default_button_theme();

    *out_theme = alg_button_theme{};
    out_theme->struct_size = sizeof(alg_button_theme);
    for (int i = 0; i < ALG_STATE_COUNT; ++i) {
        out_theme->bg[i] = to_api(defaults.bg[i]);
        out_theme->border[i] = to_api(defaults.border[i]);
        out_theme->text[i] = to_api(defaults.text[i]);
    }
    out_theme->radius = defaults.radius;
    out_theme->border_width = defaults.border_width;
    out_theme->bg_gradient_begin = to_api(defaults.gradient_begin);
    out_theme->bg_gradient_end = to_api(defaults.gradient_end);
    out_theme->gradient_axis = defaults.gradient_horizontal ? 1u : 0u;
    out_theme->press_offset_x = defaults.press_offset_x;
    out_theme->press_offset_y = defaults.press_offset_y;
    out_theme->text_padding_x = defaults.text_padding_x;
}

int ALG_CALL alg_button_set_theme(alg_widget* widget, const alg_button_theme* theme) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || theme == nullptr) return 0;
    if (w->kind() != alg::WidgetKind::Button) {
        set_global_error("alg_button_set_theme: 该控件不是按钮");
        return 0;
    }

    alg::ButtonTheme t{};
    for (int i = 0; i < ALG_STATE_COUNT; ++i) {
        t.bg[i] = from_api(theme->bg[i]);
        t.border[i] = from_api(theme->border[i]);
        t.text[i] = from_api(theme->text[i]);
    }
    t.radius = theme->radius >= 0.0f ? theme->radius : 0.0f;
    t.border_width = theme->border_width >= 0.0f ? theme->border_width : 0.0f;
    t.gradient_begin = from_api(theme->bg_gradient_begin);
    t.gradient_end = from_api(theme->bg_gradient_end);
    t.gradient_horizontal = theme->gradient_axis == 1u;
    t.press_offset_x = theme->press_offset_x;
    t.press_offset_y = theme->press_offset_y;
    t.text_padding_x = theme->text_padding_x >= 0.0f ? theme->text_padding_x : 0.0f;

    static_cast<alg::Button*>(w)->set_theme(t);
    return 1;
}

// -------------------------------------------------------------- 选中态 ----
void ALG_CALL alg_button_set_checkable(alg_widget* widget, int checkable) {
    if (alg::Widget* w = as_widget(widget)) w->set_checkable(checkable != 0);
}

void ALG_CALL alg_button_set_checked(alg_widget* widget, int checked) {
    if (alg::Widget* w = as_widget(widget)) w->set_checked(checked != 0);
}

int ALG_CALL alg_button_is_checked(alg_widget* widget) {
    const alg::Widget* w = as_widget(widget);
    return w != nullptr && w->checked() ? 1 : 0;
}

// ---------------------------------------------------------- 焦点与光标 ----
void ALG_CALL alg_widget_set_focusable(alg_widget* widget, int focusable) {
    if (alg::Widget* w = as_widget(widget)) w->set_focusable(focusable != 0);
}

void ALG_CALL alg_widget_set_focus(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || w->window() == nullptr) return;
    w->window()->set_focus(w);
    w->set_focus_visible(true);          // 程序化聚焦按键盘聚焦处理，画焦点环
    w->window()->invalidate();
}

alg_widget* ALG_CALL alg_window_focused_widget(alg_window* window) {
    alg::Window* win = as_window(window);
    if (win == nullptr) return nullptr;
    return widget_handle(win->focused());
}

void ALG_CALL alg_widget_set_cursor(alg_widget* widget, alg_cursor cursor) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr) return;
    if (cursor < ALG_CURSOR_ARROW || cursor > ALG_CURSOR_TEXT) cursor = ALG_CURSOR_ARROW;
    w->set_cursor(static_cast<alg::Cursor>(cursor));
}

void ALG_CALL alg_window_inject_key(alg_window* window, alg_key key, int shift) {
    alg::Window* win = as_window(window);
    if (win == nullptr) return;
    // 范围用**最后一个合法值**而不是某个中间值：加键时只改这一处（曾经写成 ALG_KEY_DOWN，
    // 于是新加的 Home/End/退格 注入进来就被当成非法值吃掉了）
    if (key < ALG_KEY_NONE || key > ALG_KEY_END) key = ALG_KEY_NONE;
    win->inject_key(static_cast<alg::Key>(key), shift != 0);
}

void ALG_CALL alg_window_inject_text(alg_window* window, const char* text_utf8) {
    alg::Window* win = as_window(window);
    if (win == nullptr || text_utf8 == nullptr) return;
    win->inject_text(text_utf8);
}

void* ALG_CALL alg_window_native_handle(alg_window* window) {
    alg::Window* w = as_window(window);
    return w == nullptr ? nullptr : w->native_handle();
}

void ALG_CALL alg_window_inject_tick(alg_window* window, float dt_ms) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->inject_tick(dt_ms);
}

void ALG_CALL alg_window_inject_wheel(alg_window* window, float x, float y, float notches) {
    alg::Window* w = as_window(window);
    if (w != nullptr) w->inject_wheel(x, y, notches);
}

// ===========================================================================
//  自定义控件：画布绘制 + 类注册 + 私有数据
// ===========================================================================

void ALG_CALL alg_canvas_clear(alg_canvas* canvas, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas)) c->clear(to_color(color));
}

void ALG_CALL alg_canvas_fill_rect(alg_canvas* canvas, const alg_rect* rect, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_rect(to_rect(*rect), to_color(color));
    }
}

void ALG_CALL alg_canvas_fill_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius,
                                        alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_round_rect(to_rect(*rect), radius, to_color(color));
    }
}

void ALG_CALL alg_canvas_stroke_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius,
                                          alg_color color, float width) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->stroke_round_rect(to_rect(*rect), radius, to_color(color), width);
    }
}

void ALG_CALL alg_canvas_fill_round_rect_gradient(alg_canvas* canvas, const alg_rect* rect,
                                                 float radius, alg_color begin, alg_color end,
                                                 int32_t horizontal) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_round_rect_gradient(to_rect(*rect), radius, to_color(begin), to_color(end),
                                    horizontal != 0);
    }
}

void ALG_CALL alg_canvas_fill_ellipse(alg_canvas* canvas, const alg_rect* rect, alg_color color) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_ellipse(to_rect(*rect), to_color(color));
    }
}

void ALG_CALL alg_canvas_fill_ellipse_gradient(alg_canvas* canvas, const alg_rect* rect,
                                              alg_color inner, alg_color outer) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->fill_ellipse_gradient(to_rect(*rect), to_color(inner), to_color(outer));
    }
}

void ALG_CALL alg_canvas_fill_polygon(alg_canvas* canvas, const alg_point* points, int32_t count,
                                      alg_color color) {
    alg::Canvas* c = as_canvas(canvas);
    if (c == nullptr || points == nullptr || count < 3) return;
    // alg_point 与内部 PointF 字段一样，但**不**用 reinterpret_cast 赌布局：
    // 逐点转一次。多边形点数很少（勾号 6 个点），这点开销不值得换一次别名风险。
    std::vector<alg::PointF> converted;
    converted.reserve(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        converted.push_back(alg::PointF{points[i].x, points[i].y});
    }
    c->fill_polygon(converted.data(), count, to_color(color));
}

void ALG_CALL alg_canvas_push_clip_rect(alg_canvas* canvas, const alg_rect* rect) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->push_clip_rect(to_rect(*rect));
    }
}

void ALG_CALL alg_canvas_push_clip_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius) {
    if (alg::Canvas* c = as_canvas(canvas); c != nullptr && rect != nullptr) {
        c->push_clip_round_rect(to_rect(*rect), radius);
    }
}

void ALG_CALL alg_canvas_pop_clip(alg_canvas* canvas) {
    if (alg::Canvas* c = as_canvas(canvas)) c->pop_clip();
}

void ALG_CALL alg_canvas_draw_text(alg_canvas* canvas, alg_widget* owner, const char* text_utf8,
                                  const alg_rect* rect, alg_color color, alg_halign h,
                                  alg_valign v) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr || rect == nullptr) return;

    // 临时 TextStore：字体族/字号/字重/斜体取自 owner 控件的样式
    w->sync_typography();      // 样式表可能刚改过排版：测量前先落进 TextStyle
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    c->draw_text(run, to_rect(*rect), to_color(color), to_halign(h), to_valign(v));
}

alg_size ALG_CALL alg_canvas_measure_text(alg_canvas* canvas, alg_widget* owner,
                                         const char* text_utf8, float max_width) {
    alg::Canvas* c = as_canvas(canvas);
    alg::Widget* w = as_widget(owner);
    if (c == nullptr || w == nullptr || text_utf8 == nullptr) return alg_size{0.0f, 0.0f};

    w->sync_typography();
    const alg::TextStore text(text_utf8);
    const alg::TextRun run{&text, &w->style()};
    const alg::SizeF size = c->measure_text(run, max_width);
    return alg_size{size.w, size.h};
}

int32_t ALG_CALL alg_widget_class_register(alg_engine* engine, const alg_widget_class* cls) {
    alg::Engine* e = as_engine(engine);
    if (e == nullptr || cls == nullptr || cls->proc == nullptr || cls->class_name_utf8 == nullptr) {
        set_global_error("alg_widget_class_register: 参数不完整");
        return 0;
    }

    alg::WidgetClassDef def;
    def.name = cls->class_name_utf8;
    def.user_data_size = cls->user_data_size;
    def.interactive = (cls->flags & ALG_WCF_INTERACTIVE) != 0;
    def.focusable = (cls->flags & ALG_WCF_FOCUSABLE) != 0;
    def.cursor = (cls->cursor >= 0 && cls->cursor <= 2) ? static_cast<alg::Cursor>(cls->cursor)
                                                       : alg::Cursor::Arrow;
    def.proc = &custom_proc_thunk;

    auto bridge = std::make_shared<ProcBridge>();
    bridge->fn = cls->proc;
    bridge->user = cls->user;
    def.user = bridge.get();
    def.keepalive = bridge;          // 桥对象活得比类定义久

    std::string err;
    if (!e->register_widget_class(std::move(def), err)) {
        set_global_error(err);
        return 0;
    }
    return 1;
}

alg_widget* ALG_CALL alg_widget_create_ex(alg_widget* parent, const char* class_name_utf8,
                                         const alg_rect* rect) {
    alg::Widget* p = as_widget(parent);
    if (p == nullptr || class_name_utf8 == nullptr) {
        set_global_error("alg_widget_create_ex: 父控件或类名无效");
        return nullptr;
    }
    const alg::RectF box = rect != nullptr ? to_rect(*rect) : alg::RectF{0, 0, 0, 0};
    alg::Widget* created = p->engine().create_widget_of_class(class_name_utf8, p, box);
    return widget_handle(created);
}

int32_t ALG_CALL alg_widget_get_state(const alg_widget* widget) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    if (w == nullptr) return ALG_STATE_NORMAL;
    return static_cast<int32_t>(w->visual_state());
}

void* ALG_CALL alg_widget_user_data(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr) return nullptr;
    if (w->kind() != alg::WidgetKind::Custom) {
        set_global_error("alg_widget_user_data: 该控件不是自定义类实例");
        return nullptr;
    }
    return static_cast<alg::CustomWidget*>(w)->user_data();
}

int32_t ALG_CALL alg_widget_child_count(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    return w == nullptr ? 0 : static_cast<int32_t>(w->children().size());
}

alg_widget* ALG_CALL alg_widget_child_at(alg_widget* widget, int32_t index) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || index < 0) return nullptr;
    const auto& children = w->children();
    if (static_cast<size_t>(index) >= children.size()) return nullptr;
    return widget_handle(children[static_cast<size_t>(index)].get());
}

alg_widget* ALG_CALL alg_widget_parent(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    return w == nullptr ? nullptr : widget_handle(w->parent());
}

void ALG_CALL alg_widget_set_clip_children(alg_widget* widget, int clip) {
    if (alg::Widget* w = as_widget(widget)) {
        if (w->clip_children() == (clip != 0)) return;
        w->set_clip_children(clip != 0);
        w->invalidate();
    }
}

alg_rect ALG_CALL alg_widget_get_bounds(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr) return alg_rect{0, 0, 0, 0};
    const alg::RectF& b = w->bounds();
    return alg_rect{b.x, b.y, b.w, b.h};
}

const char* ALG_CALL alg_widget_get_text(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    return w == nullptr ? "" : w->text().utf8().c_str();
}

void ALG_CALL alg_widget_request_frame(alg_widget* widget, float delay_ms) {
    if (alg::Widget* w = as_widget(widget)) w->request_frame(delay_ms);
}

void ALG_CALL alg_widget_invalidate(alg_widget* widget) {
    if (alg::Widget* w = as_widget(widget)) w->invalidate();
}

// ===========================================================================
//  命名样式属性
//
//  为什么写值就在这里 invalidate：值真的变了就该重画，这是内核的责任。
//  调用方（样式层/脚本）只需要关心"我想让它是多少"，不必记着"改完要通知重绘"。
// ===========================================================================

namespace {

/// 状态下标校验：-1（任意）或 0..ALG_STATE_COUNT-1 都接受，其余当作"任意"
int32_t style_state(int32_t state) noexcept {
    return (state >= 0 && state < ALG_STATE_COUNT) ? state : ALG_STYLE_ANY_STATE;
}

void style_write_changed(alg::Widget* w, bool changed) {
    if (changed) w->invalidate();
}

} // namespace

void ALG_CALL alg_widget_set_style_number(alg_widget* widget, const char* name_utf8, float value,
                                          int32_t state) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || name_utf8 == nullptr) return;
    style_write_changed(w, w->style_values().set_number(name_utf8, value, style_state(state)));
}

void ALG_CALL alg_widget_set_style_color(alg_widget* widget, const char* name_utf8,
                                         alg_color color, int32_t state) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || name_utf8 == nullptr) return;
    style_write_changed(w, w->style_values().set_color(name_utf8, to_color(color),
                                                      style_state(state)));
}

void ALG_CALL alg_widget_set_style_string(alg_widget* widget, const char* name_utf8,
                                          const char* value_utf8, int32_t state) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || name_utf8 == nullptr) return;
    style_write_changed(w, w->style_values().set_string(name_utf8,
                                                       value_utf8 != nullptr ? value_utf8 : "",
                                                       style_state(state)));
}

void ALG_CALL alg_widget_set_style_color_all(alg_widget* widget, const char* name_utf8,
                                             alg_color color) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || name_utf8 == nullptr) return;
    style_write_changed(w, w->style_values().set_color_all(name_utf8, to_color(color)));
}

float ALG_CALL alg_widget_style_number(const alg_widget* widget, const char* name_utf8,
                                       float fallback, int32_t state) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    if (w == nullptr || name_utf8 == nullptr) return fallback;
    return w->style_values().number(name_utf8, fallback, style_state(state));
}

alg_color ALG_CALL alg_widget_style_color(const alg_widget* widget, const char* name_utf8,
                                          alg_color fallback, int32_t state) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    if (w == nullptr || name_utf8 == nullptr) return fallback;
    const alg::Color c = w->style_values().color(name_utf8, to_color(fallback), style_state(state));
    return alg_color{c.r, c.g, c.b, c.a};
}

const char* ALG_CALL alg_widget_style_string(const alg_widget* widget, const char* name_utf8,
                                             const char* fallback_utf8, int32_t state) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    const char* fallback = fallback_utf8 != nullptr ? fallback_utf8 : "";
    if (w == nullptr || name_utf8 == nullptr) return fallback;
    const std::string_view view =
        w->style_values().string(name_utf8, fallback, style_state(state));
    // 视图指向内核里的 std::string，生命周期与"下次改该属性"绑定，调用方不需要释放
    return view.data() == nullptr ? fallback : view.data();
}

void ALG_CALL alg_widget_set_style_image(alg_widget* widget, const char* name_utf8,
                                         alg_image* image, int32_t state) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || name_utf8 == nullptr) return;
    // 图像句柄先过句柄表：类型不对/已销毁就当"清空"，绝不把无效句柄存进样式值
    alg::ImageResource* res = image != nullptr ? as_image(image) : nullptr;
    const alg::Handle handle = res != nullptr ? res->handle() : alg::kInvalidHandle;
    style_write_changed(w, w->style_values().set_image(name_utf8, handle, style_state(state)));
}

alg_image* ALG_CALL alg_widget_style_image(const alg_widget* widget, const char* name_utf8,
                                           alg_image* fallback, int32_t state) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    if (w == nullptr || name_utf8 == nullptr) return fallback;
    const alg::Handle handle =
        w->style_values().image(name_utf8, alg::kInvalidHandle, style_state(state));
    if (handle == alg::kInvalidHandle) return fallback;
    // 句柄可能因为图像被销毁而失效 → 查表确认；查不到就给 fallback（这正是存句柄的意义）
    auto* res = reinterpret_cast<alg::ImageResource*>(
        alg::image_handles().get(handle, alg::HandleTag::Image));
    return res != nullptr ? image_handle(res) : fallback;
}

int ALG_CALL alg_widget_style_has(const alg_widget* widget, const char* name_utf8, int32_t state) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    if (w == nullptr || name_utf8 == nullptr) return 0;
    return w->style_values().has(name_utf8, style_state(state)) ? 1 : 0;
}

void ALG_CALL alg_widget_reset_style(alg_widget* widget, const char* name_utf8) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || name_utf8 == nullptr) return;
    style_write_changed(w, w->style_values().reset(name_utf8));
}

void ALG_CALL alg_widget_clear_style(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr) return;
    style_write_changed(w, w->style_values().clear());
}

uint32_t ALG_CALL alg_widget_style_revision(const alg_widget* widget) {
    const auto* w = reinterpret_cast<const alg::Widget*>(
        alg::widget_handles().get(reinterpret_cast<alg::Handle>(widget), alg::HandleTag::Widget));
    return w == nullptr ? 0u : w->style_values().revision();
}

// ===========================================================================
//  图像资源与绘制
// ===========================================================================

alg_image* ALG_CALL alg_image_load(alg_engine* engine, const char* path_utf8) {
    alg::Engine* e = as_engine(engine);
    if (e == nullptr || path_utf8 == nullptr) {
        set_global_error("alg_image_load: engine 或路径无效");
        return nullptr;
    }
    return image_handle(e->load_image_file(path_utf8));
}

alg_image* ALG_CALL alg_image_load_memory(alg_engine* engine, const void* data, size_t size) {
    alg::Engine* e = as_engine(engine);
    if (e == nullptr) {
        set_global_error("alg_image_load_memory: engine 无效");
        return nullptr;
    }
    return image_handle(e->load_image_memory(data, size));
}

void ALG_CALL alg_image_destroy(alg_image* image) {
    alg::ImageResource* res = as_image(image);
    if (res == nullptr) return;
    res->owner_engine().destroy_image(res);
}

alg_size ALG_CALL alg_image_size(alg_image* image) {
    const alg::ImageResource* res = as_image(image);
    if (res == nullptr) return alg_size{0.0f, 0.0f};
    const alg::SizeF size = res->size();
    return alg_size{size.w, size.h};
}

alg_engine* ALG_CALL alg_widget_engine(alg_widget* widget) {
    alg::Widget* w = as_widget(widget);
    return w == nullptr ? nullptr : engine_handle(&w->engine());
}

void ALG_CALL alg_canvas_draw_image(alg_canvas* canvas, alg_image* image, const alg_rect* dst,
                                   uint8_t opacity) {
    alg::Canvas* c = as_canvas(canvas);
    alg::ImageResource* res = as_image(image);
    if (c == nullptr || res == nullptr || dst == nullptr) return;
    c->draw_image(*res->backend_image(), to_rect(*dst), opacity);
}

void ALG_CALL alg_canvas_draw_image_rect(alg_canvas* canvas, alg_image* image, const alg_rect* dst,
                                        const alg_rect* src, uint8_t opacity) {
    alg::Canvas* c = as_canvas(canvas);
    alg::ImageResource* res = as_image(image);
    if (c == nullptr || res == nullptr || dst == nullptr || src == nullptr) return;
    c->draw_image_rect(*res->backend_image(), to_rect(*dst), to_rect(*src), opacity);
}

/// 九宫格：把源图按 margin 切成 9 块，四角 1:1、四边单向拉伸、中心双向拉伸。
/// 放在核外层实现 —— 后端只需要会"画一块图"，不必各自实现九宫格。
void ALG_CALL alg_canvas_draw_image_nine(alg_canvas* canvas, alg_image* image, const alg_rect* dst,
                                        const alg_rect* src, float margin_left, float margin_top,
                                        float margin_right, float margin_bottom, uint8_t opacity) {
    alg::Canvas* c = as_canvas(canvas);
    alg::ImageResource* res = as_image(image);
    if (c == nullptr || res == nullptr || dst == nullptr) return;

    const alg::Image* backend_image = res->backend_image();
    // 源矩形：默认整张图；给了 src 就只在那一格里切九宫格（精灵图/状态图用）
    const alg::RectF base = src != nullptr ? to_rect(*src)
                                           : alg::RectF{0.0f, 0.0f, backend_image->size().w,
                                                        backend_image->size().h};
    if (empty(base) || dst->w <= 0.0f || dst->h <= 0.0f) return;

    auto clamp_margin = [](float value, float limit) {
        if (value < 0.0f) return 0.0f;
        return value > limit ? limit : value;
    };
    const float ml = clamp_margin(margin_left, base.w - 1.0f);
    const float mt = clamp_margin(margin_top, base.h - 1.0f);
    const float mr = clamp_margin(margin_right, base.w - ml - 1.0f);
    const float mb = clamp_margin(margin_bottom, base.h - mt - 1.0f);

    // 源/目标在 x、y 方向各切两刀 → 各 4 条边界
    const float sx[4] = {base.x, base.x + ml, base.x + base.w - mr, base.x + base.w};
    const float dx[4] = {dst->x, dst->x + ml, dst->x + dst->w - mr, dst->x + dst->w};
    const float sy[4] = {base.y, base.y + mt, base.y + base.h - mb, base.y + base.h};
    const float dy[4] = {dst->y, dst->y + mt, dst->y + dst->h - mb, dst->y + dst->h};

    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            const alg::RectF src_rect{sx[col], sy[row], sx[col + 1] - sx[col],
                                      sy[row + 1] - sy[row]};
            const alg::RectF dst_rect{dx[col], dy[row], dx[col + 1] - dx[col],
                                      dy[row + 1] - dy[row]};
            if (empty(src_rect) || empty(dst_rect)) continue;
            c->draw_image_rect(*backend_image, dst_rect, src_rect, opacity);
        }
    }
}

// ---------------------------------------------------------------- 缓动 ----
float ALG_CALL alg_easing_linear(float t)       { return alg::easing::linear(t); }
float ALG_CALL alg_easing_in_cubic(float t)     { return alg::easing::in_cubic(t); }
float ALG_CALL alg_easing_out_cubic(float t)    { return alg::easing::out_cubic(t); }
float ALG_CALL alg_easing_in_out_quad(float t)  { return alg::easing::in_out_quad(t); }
float ALG_CALL alg_easing_out_back(float t)     { return alg::easing::out_back(t); }

// ------------------------------------------------------------ 后端能力 ----
int32_t ALG_CALL alg_engine_backend_info(const alg_engine* engine, alg_backend_info* out_info) {
    if (engine == nullptr || out_info == nullptr) return 0;
    const auto* e = reinterpret_cast<const alg::Engine*>(
        alg::engine_handles().get(reinterpret_cast<alg::Handle>(engine), alg::HandleTag::Engine));
    if (e == nullptr) {
        set_global_error("alg_engine_backend_info: engine 句柄无效");
        return 0;
    }
    const alg::Capabilities caps = e->capabilities();

    std::memset(out_info->name, 0, sizeof(out_info->name));
    if (caps.backend_name != nullptr) {
        std::snprintf(out_info->name, sizeof(out_info->name), "%s", caps.backend_name);
    }
    out_info->struct_size = sizeof(alg_backend_info);
    out_info->flags = (caps.gpu_accelerated ? ALG_CAP_GPU : 0u) |
                      (caps.color_emoji ? ALG_CAP_COLOR_EMOJI : 0u) |
                      (caps.frame_scheduling ? ALG_CAP_TIMERS : 0u) |
                      (caps.dpi_awareness ? ALG_CAP_DPI_AWARE : 0u) |
                      (caps.image_png ? ALG_CAP_PNG : 0u) |
                      (caps.image_jpeg ? ALG_CAP_JPEG : 0u);
    return 1;
}

} // extern "C"
