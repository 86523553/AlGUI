#pragma once

#include <algui/algui.h>
#include "core/error.h"
#include "core/types.h"

namespace alg {
class Engine;
class Window;
class Widget;
class ImageResource;
class Canvas;
}

// 句柄检查与类型转换在所有 C 入口共用。查表仅借用对象，不延长其生命周期。
namespace algui::abi {
void set_global_error(std::string_view msg) noexcept;
alg::ErrorCode handle_failure() noexcept;
alg::Engine* as_engine(alg_engine e) noexcept;
alg::Window* as_window(alg_window w);
alg::Widget* as_widget(alg_widget w);
alg_engine engine_handle(alg::Engine* e) noexcept;
alg_window window_handle(alg::Window* w) noexcept;
alg_widget widget_handle(alg::Widget* w) noexcept;
alg::Color to_color(alg_color c) noexcept;
alg::RectF to_rect(const alg_rect& r) noexcept;
alg::HAlign to_halign(int v) noexcept;
alg::VAlign to_valign(int v) noexcept;
alg::Canvas* as_canvas(alg_canvas* canvas) noexcept;
alg::ImageResource* as_image(alg_image image);
alg_image image_handle(alg::ImageResource* image) noexcept;
} // namespace algui::abi
