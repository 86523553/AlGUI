// 绘制与窗口后端接口。平台句柄和原生绘图对象由各后端管理，内核只依赖这些接口。
#pragma once

#include "core/event.h"
#include "core/dispatcher.h"
#include "core/text.h"
#include "core/types.h"
#include "backend/transfer.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace alg {

/// 一次绘制用的文本引用（不拥有文本与样式）
struct TextRun {
    const TextStore* text  = nullptr;
    const TextStyle* style = nullptr;
};


//  图像资源：后端无关的图像句柄（内部实现是 D2D 位图 / cairo surface）

class Image {
public:
    virtual ~Image() = default;
    virtual SizeF size() const noexcept = 0;
};

// 文本行度量由排版后端返回。折行位置受字体与字形整形影响，不能仅从总宽度推算。
struct TextLineMetrics {
    int32_t lines = 1;     ///< 排成了几行（<= 0 = "这个后端给不出"）
    float   widest = 0.0f; ///< 最宽一行的宽度（像素）
};

/// 艺术字 / 特效文字样式（与公共 C ABI `alg_text_effect_desc` 一一对应）
struct TextEffectStyle {
    int32_t kind               = 0;     ///< 0=普通, 1=空心描边, 2=投影, 3=3D立体挤出, 4=渐变填充, 5=阳文浮雕, 6=阴文雕刻
    float   size_pt            = 0.0f;  ///< <=0 继承 owner 字号
    int32_t weight             = 0;     ///< <=0 继承 owner 字重（100..900）
    bool    italic             = false;
    Color   fill               = Color{32, 36, 44, 255};
    Color   fill_end           = Color{58, 123, 213, 255};
    Color   stroke             = Color{0, 0, 0, 0};
    float   stroke_width       = 1.5f;
    Color   shadow             = Color{0, 0, 0, 110};
    float   shadow_dx          = 2.0f;
    float   shadow_dy          = 2.0f;
    int32_t extrude_steps      = 4;
    float   gradient_angle_deg = 90.0f;
};

/// 矢量路径命令（与公共 C ABI `alg_path_cmd` 逐字段对齐）
enum class PathOp : int32_t {
    MoveTo  = 0,
    LineTo  = 1,
    QuadTo  = 2,
    CubicTo = 3,
    ArcTo   = 4,
    Close   = 5
};

struct PathCmd {
    int32_t op = 0;
    float   x0 = 0.0f, y0 = 0.0f;
    float   x1 = 0.0f, y1 = 0.0f;
    float   x2 = 0.0f, y2 = 0.0f;
};

enum class StrokeCap : int32_t { Butt = 0, Round = 1, Square = 2 };
enum class StrokeJoin : int32_t { Miter = 0, Round = 1, Bevel = 2 };
enum class FillRule : int32_t { Winding = 0, EvenOdd = 1 };

/// 矢量路径描边参数（含 Trim 截取 / Dash 虚线 / 外辉光）
struct PathStrokeStyle {
    float        width          = 1.0f;
    StrokeCap    cap            = StrokeCap::Butt;
    StrokeJoin   join           = StrokeJoin::Miter;
    float        miter_limit    = 4.0f;
    bool         trim_enable    = false;
    float        trim_start     = 0.0f;
    float        trim_end       = 1.0f;
    bool         trim_inverted  = false;
    const float* dash_intervals = nullptr;
    int32_t      dash_count     = 0;
    float        dash_phase     = 0.0f;
    float        glow_sigma     = 0.0f;
};

/// 3D 透视变换描述（与公共 C ABI `alg_transform_3d` 一一对应）
struct Transform3D {
    float cx           = 0.0f;
    float cy           = 0.0f;
    float perspective  = 0.0f;
    float rotate_x_deg = 0.0f;
    float rotate_y_deg = 0.0f;
    float rotate_z_deg = 0.0f;
    float translate_x  = 0.0f;
    float translate_y  = 0.0f;
    float translate_z  = 0.0f;
};

/// 图层滤镜标志位（与公共 C ABI `alg_layer_filter_flags` 一一对应）
enum LayerFilterFlags : uint32_t {
    kFilterNone           = 0u,
    kFilterBlur           = 1u << 0,
    kFilterDropShadow     = 1u << 1,
    kFilterDropShadowOnly = 1u << 2,
    kFilterColorMatrix    = 1u << 3,
    kFilterBackdrop       = 1u << 4,
    kFilterOpacity        = 1u << 5
};

/// 图层滤镜参数（模糊 / 阴影 / 5x4 归一化 ColorMatrix / 背景毛玻璃）
struct LayerFilterStyle {
    uint32_t flags           = kFilterNone;
    float    opacity         = 1.0f;
    float    blur_sigma_x    = 0.0f;
    float    blur_sigma_y    = 0.0f;
    float    shadow_dx       = 0.0f;
    float    shadow_dy       = 0.0f;
    float    shadow_sigma_x  = 0.0f;
    float    shadow_sigma_y  = 0.0f;
    Color    shadow_color    = Color{0, 0, 0, 0};
    float    color_matrix[20] = {
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f, 0.0f
    };
};

/// 画布以左上角为原点。自定义控件通过不透明的 alg_canvas 访问绘图接口。
class Canvas {
public:
    virtual ~Canvas() = default;

    virtual void clear(Color c) = 0;
    virtual void fill_rect(const RectF& r, Color c) = 0;
    virtual void fill_round_rect(const RectF& r, float radius, Color c) = 0;
    virtual void stroke_rect(const RectF& r, Color c, float width) = 0;
    /// 圆角描边（按钮焦点环 / 圆角边框用）
    virtual void stroke_round_rect(const RectF& r, float radius, Color c, float width) = 0;
    /// 线性渐变填充（按钮渐变背景用）—— 旧的 2 色标 + 水平/垂直版本，保留：
    /// 老调用方与样式属性 `gradient-start` / `gradient-end` / `gradient-axis` 都还走它。
    virtual void fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                          bool horizontal) = 0;
    /// 沿 (x0,y0) 到 (x1,y1) 填充线性渐变，渐变轴端点可在矩形外。
    /// positions 与 colors 各有 n_stops 项，位置递增，末项取 1.0 以保持跨后端一致。
    /// 少于两个色标、数组为空或轴长度为零时不绘制。
    /// extend_wrap 为 true 时轴外重复，否则沿用端点颜色。
    virtual void fill_round_rect_gradient_stops(const RectF& r, float radius,
                                               const float* positions, const Color* colors,
                                               int32_t n_stops, float x0, float y0, float x1,
                                               float y1, bool extend_wrap) = 0;
    /// 仅在本次绘制中用 size_pt 覆盖字号，保留控件的其他字体属性。
    /// 避免在绘制过程中修改控件样式、触发重绘或覆盖 CSS。后端不支持时返回 false。
    virtual bool draw_text_sized(const TextRun& run, const RectF& rect, Color c, HAlign h,
                                 VAlign v, float size_pt) {
        (void)size_pt;
        draw_text(run, rect, c, h, v);
        return false;
    }
    /// 椭圆填充（涟漪按钮的水波纹用；r 是外接矩形）
    virtual void fill_ellipse(const RectF& r, Color c) = 0;
    /// 椭圆径向渐变填充（内圈 inner → 外圈 outer），用于软边涟漪 / 发光
    virtual void fill_ellipse_gradient(const RectF& r, Color inner, Color outer) = 0;
    /// 填充圆环扇区（真圆弧单路径：rect 外接矩形，r_in 内半径，start_deg/sweep_deg 角度制顺时针）
    virtual void fill_ring_sector(const RectF& r, float r_in, float start_deg, float sweep_deg,
                                  Color c) {
        (void)r; (void)r_in; (void)start_deg; (void)sweep_deg; (void)c;
    }
    /// 填充多边形（控制点自绘的形状：勾号 / 箭头 / 折线 / 刻度）
    virtual void fill_polygon(const PointF* points, int count, Color c) = 0;
    /// 矢量路径填充 / 描边（支持 Trim 截取、Dash 虚线、外辉光）/ 裁剪
    virtual void fill_path(const PathCmd* cmds, int32_t count, Color c, FillRule rule) {
        (void)cmds; (void)count; (void)c; (void)rule;
    }
    virtual void stroke_path(const PathCmd* cmds, int32_t count, Color c,
                             const PathStrokeStyle& style) {
        (void)cmds; (void)count; (void)c; (void)style;
    }
    virtual void push_clip_path(const PathCmd* cmds, int32_t count, FillRule rule) {
        (void)cmds; (void)count; (void)rule;
    }

    /// 裁剪栈：把后续绘制限制在矩形 / 圆角矩形内。必须成对调用
    virtual void push_clip_rect(const RectF& r) = 0;
    virtual void push_clip_round_rect(const RectF& r, float radius) = 0;
    virtual void pop_clip() = 0;
    virtual void push_translation(float x, float y) = 0;
    virtual void pop_translation() = 0;
    /// 绕 (cx, cy) 顺时针旋转 angle_deg 度（必须与 pop_rotation 成对调用）。
    virtual void push_rotation(float angle_deg, float cx, float cy) {
        (void)angle_deg; (void)cx; (void)cy;
    }
    virtual void pop_rotation() {}
    /// 绕锚点 (cx, cy) 2D 缩放 / 斜切变换（与 pop_scale / pop_skew 成对调用）。
    virtual void push_scale(float sx, float sy, float cx, float cy) {
        (void)sx; (void)sy; (void)cx; (void)cy;
    }
    virtual void pop_scale() {}
    virtual void push_skew(float skew_x, float skew_y, float cx, float cy) {
        (void)skew_x; (void)skew_y; (void)cx; (void)cy;
    }
    virtual void pop_skew() {}
    /// 3D 透视变换 / 行优先 4x4 变换矩阵（与 pop_transform 成对调用）。
    virtual void push_perspective_3d(const Transform3D& desc) { (void)desc; }
    virtual void push_matrix_44(const float row_major_16[16]) { (void)row_major_16; }
    virtual void pop_transform() {}
    /// 图层透明度 / 滤镜图层（模糊 / 阴影 / ColorMatrix / 背景毛玻璃），与 pop_layer 成对调用。
    virtual void push_opacity(float alpha, const RectF* bounds) {
        (void)alpha; (void)bounds;
    }
    virtual void push_filter_layer(const RectF* bounds, const LayerFilterStyle& filter) {
        (void)bounds; (void)filter;
    }
    virtual void pop_layer() {}
    /// 高性能圆角矩形投影（CSS box-shadow 语义，含 spread 扩张）
    virtual void draw_round_rect_shadow(const RectF& r, float radius, float dx, float dy,
                                        float blur_sigma, float spread, Color c) {
        (void)r; (void)radius; (void)dx; (void)dy; (void)blur_sigma; (void)spread; (void)c;
    }

    virtual SizeF measure_text(const TextRun& run, float max_width) = 0;
    /// 返回给定宽度内的排版行数和最宽行宽。lines 为零表示后端未提供精确度量。
    virtual TextLineMetrics measure_text_lines(const TextRun& run, float max_width) {
        (void)run;
        (void)max_width;
        return TextLineMetrics{0, 0.0f};   // 0 = "这个后端给不出"
    }
    /// 排版后每个可视行的 UTF-8 字节起始偏移；空表示后端不提供。
    virtual std::vector<int32_t> text_line_starts(const TextRun& run, float max_width) {
        (void)run;
        (void)max_width;
        return {};
    }
    virtual void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) = 0;
    virtual void draw_edit_line(const TextRun& run, const RectF& rect, Color color) = 0;

    /// 图像绘制：dst 是目标矩形（自动缩放），opacity 0..255
    virtual void  draw_image(const Image& image, const RectF& dst, uint8_t opacity) = 0;
    /// 图像局部绘制（九宫格拉伸就是在核外层用这个拼 9 次，后端不必各写一遍）
    virtual void  draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                                  uint8_t opacity) = 0;
    /// 指定字重绘制文本（100..900，如 600 半粗 / 700 粗体；其余排版属性取自 owner）。
    virtual bool draw_text_weighted(const TextRun& run, const RectF& rect, Color c, HAlign h,
                                    VAlign v, int32_t weight) {
        (void)weight;
        draw_text(run, rect, c, h, v);
        return false;
    }
    /// 特效文字绘制（空心描边 / 阴影 / 3D 立体挤出 / 渐变字 / 浮雕雕刻）。
    virtual bool draw_text_effect(const TextRun& run, const RectF& rect, HAlign h, VAlign v,
                                  const TextEffectStyle& fx) {
        draw_text_sized(run, rect, fx.fill, h, v, fx.size_pt);
        return false;
    }
    /// 线性渐变圆角矩形描边（支持任意 N 色标、CSS 方向角与可选高斯辉光）。
    virtual void stroke_round_rect_gradient(const RectF& r, float radius, float width,
                                            const float* positions, const Color* colors,
                                            int32_t n_stops, float angle_deg, float glow_sigma) {
        (void)r; (void)radius; (void)width; (void)positions;
        (void)colors; (void)n_stops; (void)angle_deg; (void)glow_sigma;
    }
    /// 旋转扫描渐变圆角矩形描边（流光华彩边框原语，支持长宽比匀速补偿与可选高斯辉光）。
    virtual void stroke_round_rect_sweep(const RectF& r, float radius, float width,
                                         const float* positions, const Color* colors,
                                         int32_t n_stops, float angle_deg, float glow_sigma) {
        (void)r; (void)radius; (void)width; (void)positions;
        (void)colors; (void)n_stops; (void)angle_deg; (void)glow_sigma;
    }
};

/// 绘制目标：窗口表面（交换链）或离屏表面（位图）
class Surface {
public:
    virtual ~Surface() = default;

    virtual bool  resize(int w, int h) = 0;
    virtual SizeF size() const = 0;
    /// 缩放比例为每 DIP 对应的物理像素数，96 DPI 时为 1。表面按该倍率光栅化。
    virtual void  set_scale(float scale) { (void)scale; }
    virtual float scale() const { return 1.0f; }

    virtual void  begin() = 0;      ///< 开始一帧（含 SetTarget）
    virtual Canvas& canvas() = 0;
    virtual void  end() = 0;        ///< 结束一帧（EndDraw）
    virtual void  present() = 0;    ///< 窗口表面：Present；离屏表面：无操作
    /// 只把脏区呈现到窗口 —— "动画不卡"的关键：整窗 900x470x4≈1.7MB/帧，
    /// 只传送按钮那一小块则约 32KB/帧（约 50 倍差距）
    virtual void  present_region(const RectF& region) = 0;
    virtual bool  save_png(const std::string& path_utf8) = 0;

    /// 一段文本在 `max_width` 内排成几行、最宽那行多宽。
    /// 默认实现给不出行数（返回 `lines = 0`）⇒ 调用方应退回自己的近似；
    /// 认识字体的后端（D2D / Cairo）覆写它。
    virtual TextLineMetrics measure_text_lines(const TextRun& run, float max_width) {
        (void)run;
        (void)max_width;
        return TextLineMetrics{0, 0.0f};   // 0 = "这个后端给不出"
    }
};

/// 窗口事件回调：单一入口，事件负载由 core/event.h 定义
struct WindowCallbacks {
    virtual ~WindowCallbacks() = default;
    virtual void on_event(const Event& ev) = 0;
    // Native client coordinates use the same logical units as EventKind::PointerDown.
    virtual bool on_pointer(const PointerSample&) { return false; }
    virtual void cancel_contacts() {}
    virtual bool accept_close_request() { return true; }
    virtual bool caption_drag_at(float, float) { return true; }
};

/// 窗口形态（core 从 alg_window_desc.flags 翻译过来，后端只认这几个布尔）
struct WindowStyle {
    bool  resizable    = true;
    bool  frameless    = false;   ///< 自绘标题栏：客户区 = 整窗，圆角/投影交给系统
    bool  popup        = false;   ///< 跨窗口非激活置顶弹出窗口（Win32 WS_EX_NOACTIVATE|TOOLWINDOW / X11 override_redirect）
    bool  modal        = false;   ///< 模态对话框（配合 owner_native：显示禁父、关闭前归还）
    bool  touch_input = false;
    void* owner_native = nullptr; ///< 可选父窗口原生句柄（与 create_window 返回值同类型）
};

/// 窗口动作（标题栏按钮触发）。值语义，后端各自映射
enum class WindowAction {
    Minimize = 0,
    ToggleMaximize,
    RequestClose,
    ToggleTopmost
};

// 原生宿主使用类型标签、数值句柄及显示连接表示平台窗口，不向内核引入系统头文件。
enum class NativeKind : int32_t {
    None      = 0,
    Win32     = 1,
    X11       = 2,
    Wayland   = 3,
    MacosView = 4,
    Custom    = 100
};

struct NativeHandle {
    NativeKind kind    = NativeKind::None;
    uintptr_t  handle  = 0;
    uintptr_t  display = 0;
};

enum NativeAttachFlags : uint32_t {
    kNativeAttachFree            = 0u,      ///< 自由画布模式：保留子窗自身位置与尺寸
    kNativeAttachFill            = 1u << 0, ///< 铺满模式：子窗跟随宿主视口缩放
    kNativeAttachStripFrame      = 1u << 1, ///< 剥离原标题栏/边框转为纯净子窗
    kNativeAttachRestoreOnDetach = 1u << 2, ///< 脱离或销毁宿主时还原原父窗/样式/位置
    kNativeAttachDestroyOnClose  = 1u << 3, ///< 销毁宿主时关闭/销毁已挂载子窗
};

/// 宿主原生视口同步状态（物理像素坐标均相对顶层原生窗口客户区左上角）
struct NativeHostSyncState {
    RectF        pixel_rect{};       ///< 宿主逻辑区域对应的完整物理像素矩形
    RectF        pixel_clip{};       ///< 经 MDI / 祖先裁剪后的可见视口物理像素矩形
    float        dpi_scale = 1.0f;
    bool         visible   = false;
    int32_t      z_order   = 0;
    Color        background{0, 0, 0, 0}; ///< a > 0 时绘制宿主画布底色
    const RectF* occluders = nullptr;    ///< 盖在宿主之上的自绘遮挡区（物理像素，相对 pixel_clip）
    int32_t      occluder_count = 0;
    /// Z-order 紧邻其上的兄弟原生宿主（nullptr 表示当前宿主位于所有原生宿主最顶层）
    void*        higher_native_host = nullptr;
};

/// 平台原生宿主向上回调（点击激活所属 MDI/焦点链；外部窗口自行销毁通知）
struct NativeHostCallbacks {
    void (*on_activate)(void* user) = nullptr;
    void (*on_attached_destroyed)(void* user) = nullptr;
    void* user = nullptr;
};

/// 引擎级底层原生消息前置过滤（Win32: MSG* / X11: XEvent* / macOS: NSEvent*）
/// 返回 true 时跳过系统的默认消息派发。
using NativeMessageFilter = bool (*)(void* native_event, void* user);

struct HostFrame {
    const uint8_t* bgra{};
    int width{}, height{}, stride{};
    uint64_t serial{};
    RectF dirty{};
};

struct WaitSources {
    struct Entry { uintptr_t value; uint32_t events; };
    // Native display, clipboard, dispatcher and the two desktop buses.
    Entry entries[5]{};
    int count = 0;
};

/// 平台后端：窗口生命周期 + 消息泵 + 帧调度
class Platform {
public:
    virtual ~Platform() = default;

    virtual bool  init(std::string& err) = 0;
    virtual bool chinese_ui() const { return false; }
    virtual void  shutdown() = 0;

    /// 返回原生窗口句柄（以 void* 传递，core 不解释它）
    virtual void* create_window(const std::string& title_utf8, int w, int h,
                                const WindowStyle& style, WindowCallbacks& cb,
                                std::string& err) = 0;
    virtual void  destroy_window(void* native) = 0;
    virtual void  show_window(void* native, bool activate) = 0;
    virtual void  invalidate(void* native) = 0;
    /// 只失效指定区域（交给系统合并：Windows 用 InvalidateRect、X11 用 XClearArea）
    virtual void  invalidate_rect(void* native, const RectF& region) = 0;
    /// 设置窗口当前光标（值语义为 alg::Cursor）
    virtual void  set_cursor(void* native, int cursor) = 0;
    /// 窗口所在显示器的 DPI 缩放倍率（1.0 = 96 DPI）。用于物理像素与逻辑 DIP 双向换算。
    virtual float window_dpi_scale(void* native) const { (void)native; return 1.0f; }
    virtual bool resize_host(void*, SizeF, float) { return false; }
    virtual HostFrame host_frame(void*) const { return {}; }
    virtual SizeF client_size(void* native) = 0;
    virtual PointF client_origin_on_screen(void* native) = 0;
    virtual bool move_client_origin(void* native, PointF screen) = 0;
    virtual void activate_window(void* native) = 0;
    virtual void raise_window(void* native) = 0;

    /// 同步插入符的客户区位置、行高与字体，供输入法定位。字体为空或字号非正时沿用默认值。
    /// Win32 设置组字窗口和字体，X11 更新 XNSpotLocation。没有输入上下文时直接返回。
    virtual void  ime_set_spot(void* native, float x, float y, float line_h,
                               const char* font_family_utf8, float font_size) = 0;
    /// 主动结束组字。commit 为 true 时提交，否则取消。
    /// Win32 使用 ImmNotifyIME，未提供此功能的后端保留默认空实现。
    virtual void  ime_notify(void* native, bool commit) = 0;
    /// 输入法是否可用（X11 上没有输入法服务器时 `XOpenIM` 会失败 → 退回 XLookupString）。
    /// 目前只有自检与文档用它报告事实，不影响事件流。
    virtual bool  ime_available(void* native) const = 0;

    /// 系统剪贴板文本使用 UTF-8，换行符统一为 LF。读取成功时写入 out_utf8。
    /// 读取失败、内容为空或等待超时均返回 false，调用方可回退到进程内缓冲区。
    /// 写入失败也返回 false。等待外部剪贴板响应必须限制时长。
    virtual bool  clipboard_get_text(std::string& out_utf8) = 0;
    virtual bool  clipboard_set_text(void* native, const std::string& utf8) = 0;
    virtual bool clipboard_set_data(void*, ClipboardData) { return false; }
    // An available X11 selection without RTF returns true and an empty string.
    // The rich editor then falls back to the selection's plain text.
    virtual bool clipboard_get_data(const std::string&, std::string&) { return false; }
    virtual bool set_drop_files_handler(void*, FileDropHandler) { return false; }

    /// 无边框窗口的"自绘标题栏"支持：这条带子（客户区坐标）按住 = 拖动窗口
    virtual void  set_drag_band(void* native, const RectF& band) = 0;
    /// 边缘缩放带宽度（0 = 不可缩放）
    virtual void  set_resize_border(void* native, int pixels) = 0;
    /// 窗口动作；ToggleTopmost 返回切换后是否置顶，其余忽略返回值
    virtual int   window_action(void* native, WindowAction action) = 0;
    virtual bool  is_maximized(void* native) = 0;
    virtual bool  is_topmost(void* native) const { (void)native; return false; }

    /// 帧调度：delay_ms 后投递一个 Timer 事件（动画驱动）。0 表示下一帧尽快
    virtual void  request_frame(void* native, float delay_ms) = 0;
    virtual void  cancel_frame(void* native) = 0;

    virtual bool  wake() = 0;
    virtual int   pump(Dispatcher& dispatcher) = 0;
    /// 嵌套模态循环的消息泵：默认沿用 pump，Win32 覆写为完整排空当前线程队列，
    /// 防止队列头部的 IME/非 AlGUI 窗口消息导致模态框输入饿死。
    virtual int   pump_modal(Dispatcher& dispatcher, bool& quit_received) {
        quit_received = false;
        return pump(dispatcher);
    }
    virtual bool  wait_events(int timeout_ms) = 0;
    virtual WaitSources wait_sources() const = 0;
    virtual int   run(Dispatcher& dispatcher) = 0;
    virtual void  quit() = 0;
    virtual uint32_t thread_id() const = 0;

    virtual Capabilities capabilities() const = 0;
    // Some compositors own the outermost pixel of a client-decorated window.
    virtual void set_frame_border_color(void*, const Color*) {}

    // 跨平台原生客户区宿主接缝（默认安全空实现，各平台按需覆写）
    /// 返回顶层窗口的标准化跨平台原生句柄（Win32: HWND; X11: Window XID + Display*; macOS: NSView*）
    virtual NativeHandle window_native_handle(void* native) const {
        (void)native;
        return NativeHandle{};
    }
    /// 在顶层窗口 parent_window 内创建一个受限原生视口容器，并回填标准化句柄 out_handle
    virtual void* create_native_host(void* parent_window, const NativeHostCallbacks& cb,
                                     NativeHandle& out_handle) {
        (void)parent_window;
        (void)cb;
        out_handle = {};
        return nullptr;
    }
    virtual void destroy_native_host(void* host) { (void)host; }
    virtual void sync_native_host(void* host, const NativeHostSyncState& state) {
        (void)host;
        (void)state;
    }
    virtual bool native_host_attach(void* host, const NativeHandle& child, uint32_t flags) {
        (void)host;
        (void)child;
        (void)flags;
        return false;
    }
    virtual void native_host_detach(void* host, bool restore_original) {
        (void)host;
        (void)restore_original;
    }
    virtual NativeHandle native_host_attached(void* host) const {
        (void)host;
        return NativeHandle{};
    }
    virtual void native_host_focus(void* host) { (void)host; }
    /// 安装/卸载底层原生消息前置过滤钩子（传 nullptr 卸载）
    virtual void set_native_message_filter(NativeMessageFilter fn, void* user) {
        (void)fn;
        (void)user;
    }
};

/// 渲染后端：设备与表面的生命周期
class RenderBackend {
public:
    virtual ~RenderBackend() = default;
    // 设备丢失导致整帧作废时递增，让同步离屏导出可按需重绘一次。
    virtual uint64_t device_generation() const noexcept { return 0; }
    // 编辑行的簇边界，输入为 UTF-8 偏移，输出为相对行首的坐标。
    virtual bool edit_line_positions(const TextRun& run, const size_t* offsets, size_t count,
                                     float* positions) = 0;

    virtual bool     init(std::string& err) = 0;
    virtual void     shutdown() = 0;
    virtual Surface* create_window_surface(void* native_window, int w, int h) = 0;
    virtual Surface* create_offscreen_surface(int w, int h) = 0;
    virtual void     destroy_surface(Surface* s) = 0;

    /// 图像解码（UTF-8 路径 / 内存字节 / 原始 BGRA32 帧缓冲）。失败返回 nullptr 并填 err
    virtual Image* load_image_from_file(const std::string& utf8_path, std::string& err) = 0;
    virtual Image* load_image_from_memory(const void* data, size_t size, std::string& err) = 0;
    virtual Image* create_image_bgra(int32_t width, int32_t height, const void* bgra_pixels,
                                     int32_t stride, std::string& err) {
        (void)width; (void)height; (void)bgra_pixels; (void)stride;
        err = "当前渲染后端未实现 create_image_bgra";
        return nullptr;
    }
    virtual void   destroy_image(Image* image) = 0;

    /// 已安装的字体族数量。后端无法提供信息时返回零。
    virtual int32_t font_family_count() { return 0; }
    /// 按序号取第 index 个字体族。`false` = 越界或后端给不出，此时不写 `out`。
    virtual bool    font_family_at(int32_t index, FontFamilyInfo& out) {
        (void)index;
        (void)out;
        return false;
    }

    virtual Capabilities capabilities() const = 0;
};

// 后端的工厂函数：core 只认识这两个签名，不认识任何平台头
std::unique_ptr<Platform>      create_platform();
std::unique_ptr<RenderBackend> create_render_backend();

} // namespace alg
