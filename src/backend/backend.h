// ============================================================================
//  后端抽象层（AlGUI 的核心架构接缝）
//
//  规则：这个文件里**不允许**出现 windows.h / d2d1.h / HWND / IUnknown /
//  IDWriteTextLayout 等任何具体后端的类型。所有后端实现（目前的 D2D+Win32，
//  将来的 Skia+X11）都只实现这里的纯虚接口。
//
//  这正是 ExDUIR 的教训：它在内部已经抽象出 Canvas/Wnd，却把 ID2D1DeviceContext
//  和 HWND 漏进了公共签名，于是"可替换后端"变成空话。这里从接口处就锁死。
// ============================================================================
#pragma once

#include "core/text.h"
#include "core/types.h"

#include <memory>
#include <string>

namespace alg {

/// 一次绘制用的文本引用（不拥有文本与样式）
struct TextRun {
    const TextStore* text  = nullptr;
    const TextStyle* style = nullptr;
};

/// 绘制画布：所有坐标是**像素**（v0.1 不做逻辑坐标系缩放），左上角为原点
class Canvas {
public:
    virtual ~Canvas() = default;

    virtual void clear(Color c) = 0;
    virtual void fill_rect(const RectF& r, Color c) = 0;
    virtual void fill_round_rect(const RectF& r, float radius, Color c) = 0;
    virtual void stroke_rect(const RectF& r, Color c, float width) = 0;
    /// 圆角描边（按钮焦点环 / 圆角边框用）
    virtual void stroke_round_rect(const RectF& r, float radius, Color c, float width) = 0;
    /// 线性渐变填充（按钮渐变背景用）。begin/end 为端点色
    virtual void fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                          bool horizontal) = 0;

    virtual SizeF measure_text(const TextRun& run, float max_width) = 0;
    virtual void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) = 0;
};

/// 绘制目标：窗口表面（交换链）或离屏表面（WIC 位图）
class Surface {
public:
    virtual ~Surface() = default;

    virtual bool  resize(int w, int h) = 0;
    virtual SizeF size() const = 0;

    virtual void  begin() = 0;      ///< 开始一帧（含 SetTarget）
    virtual Canvas& canvas() = 0;
    virtual void  end() = 0;        ///< 结束一帧（EndDraw）
    virtual void  present() = 0;    ///< 窗口表面：Present；离屏表面：无操作
    virtual bool  save_png(const std::string& path_utf8) = 0;
};

/// 平台（窗口/消息/输入）回调 —— core 的 Window 实现它，平台层不反向依赖 core
struct WindowCallbacks {
    virtual ~WindowCallbacks() = default;
    virtual void on_paint() = 0;
    virtual void on_resize(int w, int h) = 0;
    virtual void on_mouse_move(float x, float y, bool leaving) = 0;
    virtual void on_mouse_down(float x, float y) = 0;
    virtual void on_mouse_up(float x, float y) = 0;
    /// 归一化按键（平台层负责把 VK_* / XK_* 映射过来）
    virtual void on_key_down(Key key, bool shift) = 0;
    virtual void on_close() = 0;
};

/// 平台后端：窗口生命周期 + 消息泵
class Platform {
public:
    virtual ~Platform() = default;

    virtual bool  init(std::string& err) = 0;
    virtual void  shutdown() = 0;

    /// 返回原生窗口句柄（以 void* 传递，core 不解释它）
    virtual void* create_window(const std::string& title_utf8, int w, int h,
                                WindowCallbacks& cb, std::string& err) = 0;
    virtual void  destroy_window(void* native) = 0;
    virtual void  show_window(void* native) = 0;
    virtual void  invalidate(void* native) = 0;
    /// 设置窗口当前光标（值语义为 alg::Cursor）
    virtual void  set_cursor(void* native, int cursor) = 0;
    virtual SizeF client_size(void* native) = 0;

    virtual int   run() = 0;
    virtual void  quit() = 0;
    virtual uint32_t thread_id() const = 0;
};

/// 渲染后端：设备与表面的生命周期
class RenderBackend {
public:
    virtual ~RenderBackend() = default;

    virtual bool     init(std::string& err) = 0;
    virtual void     shutdown() = 0;
    virtual Surface* create_window_surface(void* native_window, int w, int h) = 0;
    virtual Surface* create_offscreen_surface(int w, int h) = 0;
    virtual void     destroy_surface(Surface* s) = 0;
};

// ---- 后端的工厂函数：core 只认识这两个签名，不认识任何平台头 ----------------
std::unique_ptr<Platform>      create_platform();
std::unique_ptr<RenderBackend> create_render_backend();

} // namespace alg
