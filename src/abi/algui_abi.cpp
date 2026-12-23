// 公共 C 布局与内核约定。公开导出及异常边界在 exports.cpp。
#include "access.h"
#include "core/engine.h"
#include "core/image.h"
#include "core/native_host.h"
#include "core/spring.h"
#include "core/style_names.h"
#include "core/widget.h"
#include "core/widget_class.h"
#include "core/window.h"

// 公共样式宏与内核常量必须逐字一致。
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
static_assert(std::string_view(ALG_STYLE_BORDER_GRADIENT) == alg::style_names::kBorderGradient);
static_assert(std::string_view(ALG_STYLE_BORDER_GLOW) == alg::style_names::kBorderGlow);
static_assert(std::string_view(ALG_STYLE_BORDER_SPIN) == alg::style_names::kBorderSpin);
static_assert(std::string_view(ALG_STYLE_PRESS_OFFSET_X) == alg::style_names::kPressOffsetX);
static_assert(std::string_view(ALG_STYLE_PRESS_OFFSET_Y) == alg::style_names::kPressOffsetY);
static_assert(std::string_view(ALG_STYLE_FONT_SIZE) == alg::style_names::kFontSize);
static_assert(std::string_view(ALG_STYLE_BACKGROUND_IMAGE) == alg::style_names::kBackgroundImage);
static_assert(std::string_view(ALG_STYLE_BG_ANIM_FRAMES) == alg::style_names::kBgAnimFrames);
static_assert(std::string_view(ALG_STYLE_BG_ANIM_FPS) == alg::style_names::kBgAnimFps);
static_assert(std::string_view(ALG_STYLE_BG_ANIM_MODE) == alg::style_names::kBgAnimMode);
static_assert(static_cast<int>(alg::Widget::FrameAnimMode::Loop) == ALG_FRAME_ANIM_LOOP);
static_assert(static_cast<int>(alg::Widget::FrameAnimMode::Once) == ALG_FRAME_ANIM_ONCE);
static_assert(static_cast<int>(alg::Widget::FrameAnimMode::HoverPingPong) == ALG_FRAME_ANIM_HOVER_PINGPONG);
static_assert(std::string_view(ALG_STYLE_FONT_FAMILY) == alg::style_names::kFontFamily);
static_assert(std::string_view(ALG_STYLE_FONT_WEIGHT) == alg::style_names::kFontWeight);
static_assert(std::string_view(ALG_STYLE_FONT_ITALIC) == alg::style_names::kFontItalic);
static_assert(std::string_view(ALG_STYLE_TEXT_ELLIPSIS) == alg::style_names::kTextEllipsis);
static_assert(ALG_STYLE_ANY_STATE == alg::kAnyState);

// 事件和按键跨 C 接口直接转换，枚举值必须一致。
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
static_assert(static_cast<int>(alg::WidgetEventKind::CursorQuery)  == ALG_WE_CURSOR_QUERY);
static_assert(static_cast<int>(alg::WidgetEventKind::PointerDownRight) == ALG_WE_POINTER_DOWN_RIGHT);
static_assert(static_cast<int>(alg::WidgetEventKind::PointerDoubleClick) == ALG_WE_DOUBLE_CLICK);
// 插入符和组字事件也使用直接转换。
static_assert(static_cast<int>(alg::WidgetEventKind::CaretQuery)     == ALG_WE_CARET_RECT);
static_assert(static_cast<int>(alg::WidgetEventKind::ImeStart)       == ALG_WE_IME_START);
static_assert(static_cast<int>(alg::WidgetEventKind::ImeComposition) == ALG_WE_IME_COMPOSITION);
static_assert(static_cast<int>(alg::WidgetEventKind::ImeCancel)      == ALG_WE_IME_CANCEL);
static_assert(static_cast<int>(alg::WidgetEventKind::Resize)         == ALG_WE_RESIZE);
static_assert(static_cast<int>(alg::WidgetEventKind::ContactDown) == ALG_WE_CONTACT_DOWN);
static_assert(static_cast<int>(alg::WidgetEventKind::ContactMove) == ALG_WE_CONTACT_MOVE);
static_assert(static_cast<int>(alg::WidgetEventKind::ContactUp) == ALG_WE_CONTACT_UP);
static_assert(static_cast<int>(alg::WidgetEventKind::ContactCancel) == ALG_WE_CONTACT_CANCEL);
static_assert(static_cast<int>(alg::WidgetEventKind::PanBegin) == ALG_WE_PAN_BEGIN);
static_assert(static_cast<int>(alg::WidgetEventKind::PanUpdate) == ALG_WE_PAN_UPDATE);
static_assert(static_cast<int>(alg::WidgetEventKind::PanEnd) == ALG_WE_PAN_END);
static_assert(static_cast<int>(alg::WidgetEventKind::PanCancel) == ALG_WE_PAN_CANCEL);
static_assert(static_cast<int>(alg::WidgetEventKind::LongPress) == ALG_WE_LONG_PRESS);
static_assert(static_cast<int>(alg::WidgetEventKind::PinchBegin) == ALG_WE_PINCH_BEGIN);
static_assert(static_cast<int>(alg::WidgetEventKind::PinchUpdate) == ALG_WE_PINCH_UPDATE);
static_assert(static_cast<int>(alg::WidgetEventKind::PinchEnd) == ALG_WE_PINCH_END);
static_assert(static_cast<int>(alg::WidgetEventKind::PinchCancel) == ALG_WE_PINCH_CANCEL);
static_assert(ALG_IME_SYSTEM_DRAWN == alg::kImeSystemDrawn);

// WidgetKind 与 alg_widget_kind 数值一一对应。新增控件类型只能追加，保留既有 ABI。
static_assert(static_cast<int>(alg::WidgetKind::Container) == ALG_WIDGET_CONTAINER);
static_assert(static_cast<int>(alg::WidgetKind::Label)     == ALG_WIDGET_LABEL);
static_assert(static_cast<int>(alg::WidgetKind::Button)    == ALG_WIDGET_BUTTON);
static_assert(static_cast<int>(alg::WidgetKind::Custom)     == ALG_WIDGET_CUSTOM);
static_assert(static_cast<int>(alg::WidgetKind::EditBox)    == ALG_WIDGET_EDIT_BOX);
static_assert(static_cast<int>(alg::WidgetKind::NativeHost) == ALG_WIDGET_NATIVE_HOST);
static_assert(static_cast<int>(alg::NativeKind::None)       == ALG_NATIVE_NONE);
static_assert(static_cast<int>(alg::NativeKind::Win32)      == ALG_NATIVE_WIN32);
static_assert(static_cast<int>(alg::NativeKind::X11)        == ALG_NATIVE_X11);
static_assert(static_cast<int>(alg::NativeKind::Wayland)    == ALG_NATIVE_WAYLAND);
static_assert(static_cast<int>(alg::NativeKind::MacosView)  == ALG_NATIVE_MACOS_VIEW);
static_assert(static_cast<int>(alg::NativeKind::Custom)     == ALG_NATIVE_CUSTOM);
static_assert(static_cast<uint32_t>(alg::kNativeAttachFree)            == static_cast<uint32_t>(ALG_NATIVE_ATTACH_FREE));
static_assert(static_cast<uint32_t>(alg::kNativeAttachFill)            == static_cast<uint32_t>(ALG_NATIVE_ATTACH_FILL));
static_assert(static_cast<uint32_t>(alg::kNativeAttachStripFrame)      == static_cast<uint32_t>(ALG_NATIVE_ATTACH_STRIP_FRAME));
static_assert(static_cast<uint32_t>(alg::kNativeAttachRestoreOnDetach) == static_cast<uint32_t>(ALG_NATIVE_ATTACH_RESTORE_ON_DETACH));
static_assert(static_cast<uint32_t>(alg::kNativeAttachDestroyOnClose)  == static_cast<uint32_t>(ALG_NATIVE_ATTACH_DESTROY_ON_CLOSE));
// `ALG_WE_CARET_RECT` 把内核的 `RectF` 地址直接交给控件（避免多一层拷贝），
// 所以两者的内存布局必须逐字段一致 —— 钉在编译期（x/y/w/h 四个 float 的顺序）。
static_assert(sizeof(alg::RectF) == sizeof(alg_rect));
static_assert(offsetof(alg::RectF, x) == offsetof(alg_rect, x));
static_assert(offsetof(alg::RectF, y) == offsetof(alg_rect, y));
static_assert(offsetof(alg::RectF, w) == offsetof(alg_rect, w));
static_assert(offsetof(alg::RectF, h) == offsetof(alg_rect, h));
static_assert(static_cast<uint32_t>(alg::MouseButton::MouseButtonLeft)   == ALG_MOUSE_BUTTON_LEFT);
static_assert(static_cast<uint32_t>(alg::MouseButton::MouseButtonRight)  == ALG_MOUSE_BUTTON_RIGHT);
static_assert(static_cast<uint32_t>(alg::MouseButton::MouseButtonMiddle) == ALG_MOUSE_BUTTON_MIDDLE);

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
static_assert(static_cast<int>(alg::Key::PageUp)    == ALG_KEY_PAGE_UP);
static_assert(static_cast<int>(alg::Key::PageDown)  == ALG_KEY_PAGE_DOWN);
static_assert(static_cast<int>(alg::Key::Shift)     == ALG_KEY_SHIFT);
static_assert(static_cast<int>(alg::Key::Control)   == ALG_KEY_CONTROL);
static_assert(static_cast<int>(alg::Key::Menu)      == ALG_KEY_MENU);

static_assert(alg::kAccelShift    == ALG_ACCEL_SHIFT);
static_assert(alg::kAccelCtrl     == ALG_ACCEL_CTRL);
static_assert(alg::kAccelAlt      == ALG_ACCEL_ALT);
static_assert(alg::kAccelFallback == ALG_ACCEL_FALLBACK);

// 矢量路径 / 图层滤镜 / 弹簧 ABI 布局与枚举对齐
static_assert(static_cast<int>(alg::PathOp::MoveTo)  == ALG_PATH_MOVE_TO);
static_assert(static_cast<int>(alg::PathOp::LineTo)  == ALG_PATH_LINE_TO);
static_assert(static_cast<int>(alg::PathOp::QuadTo)  == ALG_PATH_QUAD_TO);
static_assert(static_cast<int>(alg::PathOp::CubicTo) == ALG_PATH_CUBIC_TO);
static_assert(static_cast<int>(alg::PathOp::ArcTo)   == ALG_PATH_ARC_TO);
static_assert(static_cast<int>(alg::PathOp::Close)   == ALG_PATH_CLOSE);
static_assert(sizeof(alg::PathCmd) == sizeof(alg_path_cmd));
static_assert(offsetof(alg::PathCmd, op) == offsetof(alg_path_cmd, op));
static_assert(offsetof(alg::PathCmd, x0) == offsetof(alg_path_cmd, x0));
static_assert(offsetof(alg::PathCmd, y0) == offsetof(alg_path_cmd, y0));
static_assert(offsetof(alg::PathCmd, x1) == offsetof(alg_path_cmd, x1));
static_assert(offsetof(alg::PathCmd, y1) == offsetof(alg_path_cmd, y1));
static_assert(offsetof(alg::PathCmd, x2) == offsetof(alg_path_cmd, x2));
static_assert(offsetof(alg::PathCmd, y2) == offsetof(alg_path_cmd, y2));

static_assert(static_cast<int>(alg::StrokeCap::Butt)    == ALG_CAP_BUTT);
static_assert(static_cast<int>(alg::StrokeCap::Round)   == ALG_CAP_ROUND);
static_assert(static_cast<int>(alg::StrokeCap::Square)  == ALG_CAP_SQUARE);
static_assert(static_cast<int>(alg::StrokeJoin::Miter)  == ALG_JOIN_MITER);
static_assert(static_cast<int>(alg::StrokeJoin::Round)  == ALG_JOIN_ROUND);
static_assert(static_cast<int>(alg::StrokeJoin::Bevel)  == ALG_JOIN_BEVEL);
static_assert(static_cast<int>(alg::FillRule::Winding)  == ALG_FILL_WINDING);
static_assert(static_cast<int>(alg::FillRule::EvenOdd)  == ALG_FILL_EVEN_ODD);

static_assert(static_cast<uint32_t>(alg::kFilterNone)           == static_cast<uint32_t>(ALG_FILTER_NONE));
static_assert(static_cast<uint32_t>(alg::kFilterBlur)           == static_cast<uint32_t>(ALG_FILTER_BLUR));
static_assert(static_cast<uint32_t>(alg::kFilterDropShadow)     == static_cast<uint32_t>(ALG_FILTER_DROP_SHADOW));
static_assert(static_cast<uint32_t>(alg::kFilterDropShadowOnly) == static_cast<uint32_t>(ALG_FILTER_DROP_SHADOW_ONLY));
static_assert(static_cast<uint32_t>(alg::kFilterColorMatrix)    == static_cast<uint32_t>(ALG_FILTER_COLOR_MATRIX));
static_assert(static_cast<uint32_t>(alg::kFilterBackdrop)       == static_cast<uint32_t>(ALG_FILTER_BACKDROP));
static_assert(static_cast<uint32_t>(alg::kFilterOpacity)        == static_cast<uint32_t>(ALG_FILTER_OPACITY));

static_assert(sizeof(alg::spring::State) == sizeof(alg_spring));
static_assert(offsetof(alg::spring::State, value) == offsetof(alg_spring, value));
static_assert(offsetof(alg::spring::State, velocity) == offsetof(alg_spring, velocity));
static_assert(offsetof(alg::spring::State, target) == offsetof(alg_spring, target));
static_assert(offsetof(alg::spring::State, response) == offsetof(alg_spring, response));
static_assert(offsetof(alg::spring::State, damping_ratio) == offsetof(alg_spring, damping_ratio));
static_assert(offsetof(alg::spring::State, rest_epsilon) == offsetof(alg_spring, rest_epsilon));

namespace algui::abi {
void set_global_error(std::string_view msg) noexcept { alg::report_message(msg); }

alg::ErrorCode handle_failure() noexcept {
    return !alg::on_ui_thread() && alg::ui_thread_active()
        ? alg::ErrorCode::wrong_thread : alg::ErrorCode::invalid_handle;
}

// 句柄包含槽位索引、世代号和类型标签。查表时拒绝已释放、过期及类型不符的句柄。
alg::Engine* as_engine(alg_engine e) noexcept {
    auto* engine = static_cast<alg::Engine*>(
        alg::engine_handles().get(e, alg::HandleTag::Engine));
    if (!engine) alg::report_error(handle_failure(), "engine");
    return engine;
}

alg::Window* as_window(alg_window w) {
    auto* win = reinterpret_cast<alg::Window*>(
        alg::window_handles().get(w, alg::HandleTag::Window));
    if (!win) alg::report_error(handle_failure(), "window");
    return win;
}

alg::Widget* as_widget(alg_widget w) {
    auto* widget = reinterpret_cast<alg::Widget*>(
        alg::widget_handles().get(w, alg::HandleTag::Widget));
    if (!widget) alg::report_error(handle_failure(), "widget");
    return widget;
}

// 内部对象 → 对外句柄
alg_engine engine_handle(alg::Engine* e) noexcept {
    return e != nullptr ? e->handle() : alg::kInvalidHandle;
}
alg_window window_handle(alg::Window* w) noexcept {
    return w != nullptr ? w->handle() : alg::kInvalidHandle;
}
alg_widget widget_handle(alg::Widget* w) noexcept {
    return w != nullptr ? w->handle() : alg::kInvalidHandle;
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

alg::Canvas* as_canvas(alg_canvas* canvas) noexcept {
    return canvas == nullptr ? nullptr : reinterpret_cast<alg::Canvas*>(canvas);
}

alg::ImageResource* as_image(alg_image image) {
    if (image == 0) return nullptr;
    auto* resource = reinterpret_cast<alg::ImageResource*>(
        alg::image_handles().get(image, alg::HandleTag::Image));
    if (!resource) alg::report_error(handle_failure(), "image");
    return resource;
}

alg_image image_handle(alg::ImageResource* image) noexcept {
    return image != nullptr ? image->handle() : alg::kInvalidHandle;
}
} // namespace algui::abi
