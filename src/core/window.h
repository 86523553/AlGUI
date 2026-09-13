// ============================================================================
//  窗口：core 层的窗口对象，同时是平台层的回调接收者
//  它不认识 HWND，也不知道后端是 D2D 还是 Cairo —— 只跟 Platform/Surface 打交道
//
//  同时承担两件"横切关注点"（这是从 XCGUI 学来的：光标/焦点不该散落在控件里）：
//    * 悬停命中 → 光标切换
//    * 焦点管理 + Tab 导航 + 键盘激活
// ============================================================================
#pragma once

#include "backend/backend.h"
#include "core/abi_types.h"
#include "core/types.h"

#include <memory>
#include <string>

namespace alg {

class Engine;
class Widget;
class Surface;

struct WindowDesc {
    std::string title_utf8{"AlGUI"};
    int         width = 800;
    int         height = 600;
};

class Window final : public alg_window, public WindowCallbacks {
public:
    explicit Window(Engine& engine);
    ~Window() override;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool create(const WindowDesc& desc, std::string& err);
    void show();
    void destroy();

    Engine& engine() const noexcept { return engine_; }
    Widget& root() const noexcept { return *root_; }
    SizeF   client_size() const { return client_; }
    void    invalidate();
    void    set_background(Color c) noexcept { background_ = c; }

    /// 焦点管理
    void    set_focus(Widget* widget);
    Widget* focused() const noexcept { return focus_; }
    void    focus_step(bool backward);

    /// 离屏渲染成 PNG（无头自检 / 截图）；w/h <= 0 时取客户区尺寸
    bool render_offscreen_png(const std::string& path_utf8, int w, int h);

    /// 测试钩子：注入鼠标 / 按键（无头验证交互路径）
    void inject_mouse(int evt, float x, float y);
    void inject_key(Key key, bool shift);

    // ---- WindowCallbacks ----
    void on_paint() override;
    void on_resize(int w, int h) override;
    void on_mouse_move(float x, float y, bool leaving) override;
    void on_mouse_down(float x, float y) override;
    void on_mouse_up(float x, float y) override;
    void on_key_down(Key key, bool shift) override;
    void on_close() override;

private:
    void ensure_surface(int w, int h);
    void apply_cursor_for(Widget* hovered);

    Engine&  engine_;
    void*    native_ = nullptr;
    std::unique_ptr<Surface> surface_;
    std::unique_ptr<Widget>  root_;
    Widget*  hover_ = nullptr;
    Widget*  pressed_ = nullptr;
    Widget*  focus_ = nullptr;
    Color    background_{rgba(32, 33, 36)};
    SizeF    client_{};
    bool     destroyed_ = false;
};

} // namespace alg
