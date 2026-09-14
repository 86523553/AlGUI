// ============================================================================
//  后端抽象层（AlGUI 的核心架构接缝）
//
//  规则：这个文件里**不允许**出现 windows.h / d2d1.h / X11 / HWND / IUnknown /
//  IDWriteTextLayout 等任何具体后端的类型。所有后端实现（Windows 的 D2D+Win32、
//  Linux 的 Cairo+X11，将来的 Skia）都只实现这里的纯虚接口。
//
//  这正是 ExDUIR 的教训：它在内部已经抽象出 Canvas/Wnd，却把 ID2D1DeviceContext
//  和 HWND 漏进了公共签名，于是"可替换后端"变成空话。这里从接口处就锁死。
// ============================================================================
#pragma once

#include "core/event.h"
#include "core/text.h"
#include "core/types.h"

#include <cstddef>
#include <memory>
#include <string>

namespace alg {

/// 一次绘制用的文本引用（不拥有文本与样式）
struct TextRun {
    const TextStore* text  = nullptr;
    const TextStyle* style = nullptr;
};

// ---------------------------------------------------------------------------
//  图像资源：后端无关的图像句柄（内部实现是 D2D 位图 / cairo surface）
// ---------------------------------------------------------------------------
class Image {
public:
    virtual ~Image() = default;
    virtual SizeF size() const noexcept = 0;
};

/// 绘制画布：所有坐标是**像素**（v0.1 不做逻辑坐标系缩放），左上角为原点。
/// 继承公共 ABI 的不透明句柄 alg_canvas —— 于是自定义控件通过 C ABI 拿到它
/// 就能画，而不需要认识任何后端类型。
class Canvas {
public:
    virtual ~Canvas() = default;

    virtual void clear(Color c) = 0;
    virtual void fill_rect(const RectF& r, Color c) = 0;
    virtual void fill_round_rect(const RectF& r, float radius, Color c) = 0;
    virtual void stroke_rect(const RectF& r, Color c, float width) = 0;
    /// 圆角描边（按钮焦点环 / 圆角边框用）
    virtual void stroke_round_rect(const RectF& r, float radius, Color c, float width) = 0;
    /// 线性渐变填充（按钮渐变背景用）
    virtual void fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                          bool horizontal) = 0;
    /// 椭圆填充（涟漪按钮的水波纹用；r 是外接矩形）
    virtual void fill_ellipse(const RectF& r, Color c) = 0;
    /// 椭圆径向渐变填充（内圈 inner → 外圈 outer），用于软边涟漪 / 发光
    virtual void fill_ellipse_gradient(const RectF& r, Color inner, Color outer) = 0;
    /// 填充多边形（控制点自绘的形状：勾号 / 箭头 / 折线 / 刻度）
    virtual void fill_polygon(const PointF* points, int count, Color c) = 0;

    /// 裁剪栈：把后续绘制限制在矩形 / 圆角矩形内。必须成对调用
    virtual void push_clip_rect(const RectF& r) = 0;
    virtual void push_clip_round_rect(const RectF& r, float radius) = 0;
    virtual void pop_clip() = 0;

    virtual SizeF measure_text(const TextRun& run, float max_width) = 0;
    virtual void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) = 0;

    /// 图像绘制：dst 是目标矩形（自动缩放），opacity 0..255
    virtual void  draw_image(const Image& image, const RectF& dst, uint8_t opacity) = 0;
    /// 图像局部绘制（九宫格拉伸就是在核外层用这个拼 9 次，后端不必各写一遍）
    virtual void  draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                                  uint8_t opacity) = 0;
};

/// 绘制目标：窗口表面（交换链）或离屏表面（位图）
class Surface {
public:
    virtual ~Surface() = default;

    virtual bool  resize(int w, int h) = 0;
    virtual SizeF size() const = 0;

    virtual void  begin() = 0;      ///< 开始一帧（含 SetTarget）
    virtual Canvas& canvas() = 0;
    virtual void  end() = 0;        ///< 结束一帧（EndDraw）
    virtual void  present() = 0;    ///< 窗口表面：Present；离屏表面：无操作
    /// 只把脏区呈现到窗口 —— "动画不卡"的关键：整窗 900x470x4≈1.7MB/帧，
    /// 只传送按钮那一小块则约 32KB/帧（约 50 倍差距）
    virtual void  present_region(const RectF& region) = 0;
    virtual bool  save_png(const std::string& path_utf8) = 0;
};

/// 窗口事件回调：**单一入口**，事件负载由 core/event.h 定义
struct WindowCallbacks {
    virtual ~WindowCallbacks() = default;
    virtual void on_event(const Event& ev) = 0;
};

/// 窗口形态（core 从 alg_window_desc.flags 翻译过来，后端只认这几个布尔）
struct WindowStyle {
    bool resizable = true;
    bool frameless = false;   ///< 自绘标题栏：客户区 = 整窗，圆角/投影交给系统
};

/// 窗口动作（标题栏按钮触发）。值语义，后端各自映射
enum class WindowAction {
    Minimize = 0,
    ToggleMaximize,
    RequestClose,
    ToggleTopmost
};

/// 平台后端：窗口生命周期 + 消息泵 + 帧调度
class Platform {
public:
    virtual ~Platform() = default;

    virtual bool  init(std::string& err) = 0;
    virtual void  shutdown() = 0;

    /// 返回原生窗口句柄（以 void* 传递，core 不解释它）
    virtual void* create_window(const std::string& title_utf8, int w, int h,
                                const WindowStyle& style, WindowCallbacks& cb,
                                std::string& err) = 0;
    virtual void  destroy_window(void* native) = 0;
    virtual void  show_window(void* native) = 0;
    virtual void  invalidate(void* native) = 0;
    /// 只失效指定区域（交给系统合并：Windows 用 InvalidateRect、X11 用 XClearArea）
    virtual void  invalidate_rect(void* native, const RectF& region) = 0;
    /// 设置窗口当前光标（值语义为 alg::Cursor）
    virtual void  set_cursor(void* native, int cursor) = 0;
    virtual SizeF client_size(void* native) = 0;

    /// 无边框窗口的"自绘标题栏"支持：这条带子（客户区坐标）按住 = 拖动窗口
    virtual void  set_drag_band(void* native, const RectF& band) = 0;
    /// 边缘缩放带宽度（0 = 不可缩放）
    virtual void  set_resize_border(void* native, int pixels) = 0;
    /// 窗口动作；ToggleTopmost 返回**切换后**是否置顶，其余忽略返回值
    virtual int   window_action(void* native, WindowAction action) = 0;
    virtual bool  is_maximized(void* native) = 0;

    /// 帧调度：delay_ms 后投递一个 Timer 事件（动画驱动）。0 表示下一帧尽快
    virtual void  request_frame(void* native, float delay_ms) = 0;
    virtual void  cancel_frame(void* native) = 0;

    virtual int   run() = 0;
    virtual void  quit() = 0;
    virtual uint32_t thread_id() const = 0;

    virtual Capabilities capabilities() const = 0;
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

    /// 图像解码（UTF-8 路径 / 内存字节）。失败返回 nullptr 并填 err
    virtual Image* load_image_from_file(const std::string& utf8_path, std::string& err) = 0;
    virtual Image* load_image_from_memory(const void* data, size_t size, std::string& err) = 0;
    virtual void   destroy_image(Image* image) = 0;

    virtual Capabilities capabilities() const = 0;
};

// ---- 后端的工厂函数：core 只认识这两个签名，不认识任何平台头 ----------------
std::unique_ptr<Platform>      create_platform();
std::unique_ptr<RenderBackend> create_render_backend();

} // namespace alg
