// ============================================================================
//  窗口：core 层的窗口对象，同时是平台层的事件接收者
//  它不认识 HWND，也不知道后端是 D2D 还是 Cairo —— 只跟 Platform/Surface 打交道
//
//  承担三件"横切关注点"（这是从 XCGUI 学来的：光标/焦点/时钟不该散落在控件里）：
//    * 悬停命中 → 光标切换
//    * 焦点管理 + Tab 导航 + 键盘激活
//    * 动画帧时钟：Timer 事件 → 控件树 tick → 需要就续帧
// ============================================================================
#pragma once

#include "backend/backend.h"
#include "core/event.h"
#include "core/handles.h"
#include "core/types.h"

#include <memory>
#include <string>

namespace alg {

class Engine;
class Widget;
class Surface;
class Canvas;

struct WindowDesc {
    std::string title_utf8{"AlGUI"};
    int         width = 800;
    int         height = 600;
    bool        resizable = true;
    bool        frameless = false;   ///< 自绘标题栏：客户区 = 整窗，圆角/投影交给系统
};

class Window final : public WindowCallbacks {
public:
    explicit Window(Engine& engine);
    ~Window() override;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool create(const WindowDesc& desc, std::string& err);
    void show();
    void destroy();

    Engine& engine() const noexcept { return engine_; }
    /// 对外句柄（索引 + 世代 + 类型标签）
    Handle  handle() const noexcept { return handle_; }
    /// 平台原生窗口句柄（Windows: HWND，Linux: X11 Window）—— 仅用于与平台 API 互操作
    void*   native_handle() const noexcept { return native_; }
    Widget& root() const noexcept { return *root_; }
    SizeF   client_size() const { return client_; }
    void    invalidate();
    /// 只失效指定区域（脏矩形重绘；由系统合并重叠区域）
    void    invalidate_rect(const RectF& region);
    void    set_background(Color c) noexcept { background_ = c; }

    /// 焦点管理
    void    set_focus(Widget* widget);
    Widget* focused() const noexcept { return focus_; }
    void    focus_step(bool backward);

    /// 帧调度：动画控件通过它要下一帧
    void request_frame(float delay_ms = 16.0f);
    void cancel_frame();

    // ---- 无边框窗口（自绘标题栏）----
    /// 拖拽带（客户区坐标）：按住这条带子 = 拖窗口。传空矩形关掉
    void set_drag_band(const RectF& band);
    void set_resize_border(int pixels);
    void minimize();
    void toggle_maximize();
    bool is_maximized() const;
    void request_close();
    void set_topmost(bool topmost);
    bool toggle_topmost();

    /// 离屏渲染成 PNG（无头自检 / 截图）；w/h <= 0 时取客户区尺寸
    bool render_offscreen_png(const std::string& path_utf8, int w, int h);

    /// 测试钩子：注入鼠标 / 按键 / 字符 / 帧（无头验证交互、文本输入与动画路径）
    void inject_mouse(int evt, float x, float y);
    void inject_key(Key key, bool shift);
    void inject_text(const char* text_utf8);
    void inject_wheel(float x, float y, float notches);
    void inject_tick(float dt_ms);

    // ---- WindowCallbacks：单一入口 ----
    void on_event(const Event& ev) override;

    // ---- 控件销毁的收尾（ABI 层要用）--------------------------------------
    /// 事件投递期间为真：此时销毁控件只能**延后**（上层正在遍历控件树）
    bool in_delivery() const noexcept { return delivery_depth_ > 0; }
    /// 把控件从窗口的裸指针登记处摘掉（悬停/按下/焦点），销毁前必须调
    void forget_widget(Widget* w) noexcept;

private:
    void ensure_surface(int w, int h);
    void apply_cursor_for(Widget* hovered);
    /// 重绘（region 为空 = 整窗）
    void repaint_region(const RectF& region);
    void repaint() { repaint_region(RectF{0.0f, 0.0f, client_.w, client_.h}); }

    void handle_paint(const Event& ev);
    void handle_resize(int w, int h);
    void handle_pointer_move(float x, float y, bool leaving);
    void handle_pointer_down(float x, float y);
    void handle_pointer_up(float x, float y);
    void handle_key_down(Key key, bool shift);
    /// 滚轮（指针下的控件优先，没人认领就沿父链上浮）
    void handle_wheel(float x, float y, float notches);
    /// 字符输入（只投给焦点控件）
    void handle_text_input(const char* text_utf8);
    void advance_animation(float dt_ms);
    /// 进入/离开一次事件投递（可嵌套）。离开最外层时统一处理"延后销毁"的控件
    void begin_delivery();
    void end_delivery();
    /// 在安全点析构"申请了延后销毁"的控件（见 Widget::request_destroy）
    void sweep_destroyed();

    Engine&  engine_;
    void*    native_ = nullptr;
    std::unique_ptr<Surface> surface_;
    std::unique_ptr<Widget>  root_;
    Widget*  hover_ = nullptr;
    Widget*  pressed_ = nullptr;
    Widget*  focus_ = nullptr;
    Color    background_{rgba(32, 33, 36)};
    SizeF    client_{};
    int32_t  delivery_depth_ = 0;   ///< 事件投递嵌套层数（>0 时销毁控件要延后）
    bool     destroyed_ = false;
    bool     animating_ = false;
    Handle   handle_ = kInvalidHandle;
};

} // namespace alg
