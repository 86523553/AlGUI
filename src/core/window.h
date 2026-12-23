// 窗口管理控件树、输入派发和动画帧调度，统一维护光标与焦点。
#pragma once

#include "backend/backend.h"
#include "core/event.h"
#include "core/handles.h"
#include "core/pointer.h"
#include "core/types.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace alg {

class Engine;
class NativeHost;
class Widget;
class Surface;
class Canvas;

class Window;

/// 窗口级快捷键标志位（与公共 ABI 的 ALG_ACCEL_* 逐位一致；`algui_abi.cpp` 用 static_assert 钉死）。
constexpr uint32_t kAccelShift    = 1u << 0;
constexpr uint32_t kAccelCtrl     = 1u << 1;
constexpr uint32_t kAccelAlt      = 1u << 2;
constexpr uint32_t kAccelFallback = 1u << 4;

struct AccelEntry {
    uint32_t command_id = 0;
    Key      key = Key::Unknown;
    int32_t  key_code = 0;
    uint32_t flags = 0;
};

struct WindowDesc {
    std::string title_utf8{"AlGUI"};
    int         width = 800;
    int         height = 600;
    bool        resizable = true;
    bool        frameless = false;   ///< 自绘标题栏：客户区 = 整窗，圆角/投影交给系统
    bool        popup     = false;   ///< 跨窗口非激活置顶弹出窗口
    bool        modal     = false;   ///< 模态对话框（配合 owner 使用）
    bool        touch_input = false;
    Window*     owner     = nullptr; ///< 可选父窗口
};

class Window final : public WindowCallbacks {
public:
    explicit Window(Engine& engine);
    ~Window() override;

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool create(const WindowDesc& desc, std::string& err);
    void show(bool activate = true);
    void destroy();

    Engine& engine() const noexcept { return engine_; }
    /// 对外句柄（索引 + 世代 + 类型标签）
    Handle  handle() const noexcept { return handle_; }
    /// 平台原生窗口句柄（Windows: HWND，Linux: X11 Window）—— 仅用于与平台 API 互操作
    void*   native_handle() const noexcept { return native_; }
    /// 标准化跨平台原生窗口句柄（Win32: HWND; X11: 真实 Window XID + Display*; macOS: NSView*）
    NativeHandle native_handle_info() const;
    void    register_native_host(NativeHost* host);
    void    unregister_native_host(NativeHost* host);
    bool    has_native_hosts() const noexcept { return !native_hosts_.empty(); }
    void    sync_native_hosts();
    Widget& root() const noexcept { return *body_; }
    SizeF   client_size() const { return {client_.w, std::max(0.0f, client_.h - title_height_)}; }
    float   dpi_scale() const noexcept { return dpi_scale_; }
    bool    resize_host(SizeF logical, float scale);
    void    inject_dpi_scale(float scale);
    PointF client_origin_on_screen();
    bool move_client_origin(PointF screen);
    Widget* configure_title_bar(bool centered, float custom_width, unsigned buttons = 7);
    Widget* title_custom_slot(float width);
    Widget* title_part(int part) const;
    bool is_builtin_part(const Widget* w) const noexcept;
    void title_style_changed(Widget* part, std::string_view key);
    Widget* title_icon_slot() const noexcept { return title_icon_; }
    using CaptionTooltip = void (*)(Widget&, const char*, bool);
    void set_caption_tooltip(CaptionTooltip fn) { caption_tooltip_ = fn; }
    void caption_tooltip(Widget& button, int command, bool dismiss);
    void    invalidate();
    /// 只失效指定区域（脏矩形重绘；由系统合并重叠区域）
    void    invalidate_rect(const RectF& region);
    void    set_background(Color c) noexcept { background_ = c; }
    Color   background() const noexcept { return background_; }
    bool    is_active() const noexcept { return active_; }

    /// 焦点管理
    void    set_focus(Widget* widget);
    Widget* focused() const noexcept { return focus_; }
    void    focus_step(bool backward);

    /// 指针"真正指向的控件"（优先交互控件，见 window.cpp 里的理由）：悬停与光标共用一条判据
    Widget* pointer_target(float x, float y);
    /// 按位置裁决光标（窗口坐标）：从指针下最深的控件沿父链问 ALG_WE_CURSOR_QUERY，
    /// 第一个有意见的说了算，都没意见就退回那个控件的类光标。返回值是 alg::Cursor。
    int     cursor_at(float x, float y);

    /// 指针最后所在的窗口坐标。弹层遮挡后，菜单仍可据此更新悬停项。
    PointF  pointer_pos() const noexcept { return PointF{pointer_x_, pointer_y_}; }

    /// 非绘制期的文本测量沿用目标控件的 TextStyle 与窗口 DPI，供弹出窗口等计算尺寸。
    SizeF   measure_text(Widget& owner, std::string_view utf8, float max_width = 0.0f);

    /// 返回后端排版得到的行数及最宽行的宽度。lines <= 0 表示后端不提供行数。
    /// 换行判定应直接使用排版结果，避免根据文本总宽度估算。
    TextLineMetrics measure_text_lines(Widget& owner, std::string_view utf8, float max_width);

    /// 系统剪贴板（P2）：纯文本 UTF-8，转发给平台层
    /// （Win32 `CF_UNICODETEXT` / X11 `CLIPBOARD` selection）。
    /// 返回 false = 平台侧不可用/没内容 ⇒ 调用方自己决定退回什么（编辑框退回进程内缓冲）。
    bool    clipboard_get_text(std::string& out_utf8);
    bool    clipboard_set_text(std::string_view utf8);

    /// 帧调度：动画控件通过它要下一帧
    void request_frame(float delay_ms = 16.0f);
    void cancel_frame();

    // 无边框窗口（自绘标题栏）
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
    /// 指针事件的实际投递。`keep_mods` 为假时先清修饰键状态（"无修饰键的注入"必须整份写）；
    /// `inject_mouse_ex` 先写好状态再传 true —— 否则它设的值会被这里自己抹掉。
    void dispatch_mouse(int evt, float x, float y, bool keep_mods = false);
    /// 带修饰键的鼠标注入（多选/框选/编辑器的验证要用 Shift/Ctrl）。
    /// 修饰键状态收在 Window 里（见 mod_*），平台事件与注入都写它，指针处理器只管读。
    void inject_mouse_ex(int evt, float x, float y, bool shift, bool ctrl, bool alt);
    /// 显式注入一次双击（测试/自检）：不依赖"两次点击之间没超时"这种时间差。
    /// 序列仍是 down/up + 这一条双击事件 —— 与真实输入同形（见 EventKind::PointerDoubleClick）。
    void inject_double_click(float x, float y);
    void inject_key(Key key, bool shift, int32_t key_code = 0);
    /// 注入按键并显式指定修饰键，独立于当前平台状态。
    void inject_key_ex(Key key, bool shift, bool ctrl, bool alt, int32_t key_code = 0);    void inject_text(const char* text_utf8);
    /// 带修饰键的字符注入（Ctrl+A/C/X/V 这类"控制字符码 + Ctrl"必须能一起表达）。
    /// 理由与 inject_mouse_ex / inject_key_ex 完全一样：修饰键是事件的组成部分。
    void inject_text_ex(const char* text_utf8, bool shift, bool ctrl, bool alt);
    void inject_wheel(float x, float y, float notches);
    void inject_tick(float dt_ms);
    /// 注入输入法组字事件。
    void inject_ime_start(int32_t flags);
    void inject_ime_composition(const char* text_utf8, int32_t caret, int32_t flags);
    void inject_ime_cancel();

    /// 沿焦点控件的父链查询插入符，输出窗口客户区坐标。无响应者时返回 false。
    bool caret_rect_xywh(RectF& out, Widget** who = nullptr);
    /// 将插入符位置同步至平台输入法。组字、焦点或布局发生变化时重新查询。
    void ime_update_spot();
    /// 应用主动提交/取消组字（见 `Platform::ime_notify` 的说明）。Esc 取消、失焦收尾用它。
    void ime_notify(bool commit);

    // WindowCallbacks：单一入口
    void on_event(const Event& ev) override;
    bool on_pointer(const PointerSample&) override;
    bool inject_pointer(const PointerSample&);
    void cancel_contacts() override;
    bool accept_close_request() override;
    bool caption_drag_at(float x, float y) override;

    // 控件销毁的收尾（ABI 层要用）
    /// 事件投递期间为真：此时销毁控件只能延后（上层正在遍历控件树）
    bool in_delivery() const noexcept { return delivery_depth_ > 0; }
    /// 把控件从窗口的裸指针登记处摘掉（悬停/按下/焦点），销毁前必须调
    void forget_widget(Widget* w);
    /// 把整棵子树都摘掉（销毁的是"带孩子的容器"时只摘顶层会留下悬空后代）
    void forget_subtree(Widget* w);
    bool transfer_content(Widget& content, Widget& parent);
    void set_close_request_hook(std::function<bool()> hook) { close_request_hook_ = std::move(hook); }
    void set_close_hook(std::function<void()> hook) { close_hook_ = std::move(hook); }
    void set_resize_hook(std::function<void(float, float)> hook) { resize_hook_ = std::move(hook); }
    void set_activate_hook(std::function<void(bool)> hook) { activate_hook_ = std::move(hook); }
    void set_accelerators(const AccelEntry* entries, size_t count);
    void clear_accelerators();
    void set_command_hook(std::function<bool(uint32_t)> hook) { command_hook_ = std::move(hook); }
    static int32_t     normalize_raw_key_code(int32_t raw_key_code) noexcept;
    static int32_t     normalize_entry_key_code(int32_t key_code) noexcept;
    static std::string format_accel_hint(const AccelEntry& entry);
    void inject_resize(int w, int h);
    void inject_activate(bool active);

private:
    void ensure_surface(float w, float h);
    /// 量文本专用的离屏画布（懒建；只在"还没画过第一帧"时才会用到）
    Canvas* measure_canvas();
    /// 把裁决结果推给平台（同一个光标不重复推 —— 每次移动都推会在 X11 上白白 Flush）
    void apply_cursor_for(Widget* hovered, float x, float y);
    /// 指针移动/离开沿父链广播（见 window.cpp 里的理由：控件的镶边常被自己的孩子盖住）
    void deliver_pointer_chain(Widget* w, float x, float y, bool leave);
    /// 重绘（region 为空 = 整窗）
    void repaint_region(const RectF& region);
    void repaint() { repaint_region(RectF{0.0f, 0.0f, client_.w, client_.h}); }

    void handle_paint(const Event& ev);
    void handle_resize(float w, float h);
    void handle_dpi_changed(float scale);
    void handle_pointer_move(float x, float y, bool leaving);
    void handle_pointer_down(float x, float y);
    /// 右键按下：不发 Activate（不翻转 checked、不跑点击回调），只投事件。
    void handle_pointer_down_right(float x, float y);
    /// 双击投给命中控件，不触发额外激活。
    void handle_pointer_double_click(float x, float y);
    void handle_pointer_up(float x, float y);
    void handle_capture_lost();
    /// Shift 和 Ctrl 由原生事件或注入调用显式传入，不依赖缓存的修饰键状态。
    void handle_key_down(Key key, bool shift, bool ctrl, int32_t key_code = 0);
    bool handle_back(Widget* target);
    struct AccelTextSuppress {
        bool    active = false;
        Key     key = Key::Unknown;
        int32_t norm_key_code = 0;
        bool    shift = false;
        bool    ctrl = false;
        bool    alt = false;
    };

    bool try_dispatch_accelerators(Key key, int32_t norm_key_code, bool shift, bool ctrl, bool alt,
                                   bool fallback_pass);
    void arm_accel_text_suppress(Key key, int32_t norm_key_code, bool shift, bool ctrl,
                                 bool alt) noexcept;
    static bool matches_suppressed_accel_text(const AccelTextSuppress& sup,
                                              const char* text_utf8) noexcept;

    /// 滚轮（指针下的控件优先，没人认领就沿父链上浮）
    void handle_wheel(float x, float y, float notches);
    /// 字符输入（只投给焦点控件）
    void handle_text_input(const char* text_utf8);
    /// 输入法组字三条（只投给焦点控件）：开始 / 组字中 / 取消。
    /// 组字提交不单列一条 —— 提交就是一批确定字符，走 `handle_text_input`。
    void handle_ime_start(int32_t flags);
    void handle_ime_composition(const char* text_utf8, int32_t caret, int32_t flags);
    void handle_ime_cancel();
    void advance_animation(float dt_ms, bool injected = false);
    /// 进入/离开一次事件投递（可嵌套）。离开最外层时统一处理"延后销毁"的控件
    void begin_delivery();
    void end_delivery();
    /// 在安全点析构"申请了延后销毁"的控件（见 Widget::request_destroy）
    void sweep_destroyed();

    /// 把当前修饰键写进事件：指针与键盘共用这一处，免得每个 info 各写三行
    void stamp_mods(WidgetEventInfo& info) const noexcept {
        info.shift = mod_shift_;
        info.ctrl = mod_ctrl_;
        info.alt = mod_alt_;
        pointers_.stamp(info);
    }

    friend class PointerRouter;
    PointerRouter pointers_;
    Engine&  engine_;
    void*    native_ = nullptr;
    std::unique_ptr<Surface> surface_;
    Surface* measure_surface_ = nullptr;   ///< 只用来量文本的 1x1 离屏画布（懒建，由 render 拥有）
    float pointer_x_ = 0.0f;               ///< 指针最后的位置（窗口坐标；见 pointer_pos）
    float pointer_y_ = 0.0f;
    void layout_window();
    std::unique_ptr<Widget>  root_;
    Widget* body_ = nullptr;
    Widget* title_bar_ = nullptr;
    Widget* title_icon_ = nullptr;
    Widget* title_custom_ = nullptr;
    Widget* title_controls_ = nullptr;
    bool title_centered_ = false;
    float title_custom_width_ = 0.0f;
    bool caption_maximized_ = false;
    CaptionTooltip caption_tooltip_ = nullptr;
    void sync_caption_state();
    Widget* title_label_ = nullptr;
    Widget* title_buttons_[3]{};
    float title_height_ = 0.0f;
    bool default_drag_band_ = false;
    Widget*  hover_ = nullptr;
    Widget*  pressed_ = nullptr;
    /// 按下的是哪个键（ALG_MOUSE_BUTTON_*）：PointerUp 要据此决定"要不要 activate" ——
    /// 右键松开绝不能触发点击。
    uint32_t pressed_button_ = 0;
    Widget*  focus_ = nullptr;
    /// 仅注入事件使用此状态判定双击。系统双击由后端直接派发。
    Widget*  last_click_widget_ = nullptr;
    float    last_click_x_ = 0.0f;
    float    last_click_y_ = 0.0f;
    double   last_click_ms_ = 0.0;
    /// 单调时钟（毫秒）：只用做双击间隔判定，不参与动画/布局
    static double now_ms();
    Color    background_{rgba(32, 33, 36)};
    SizeF    client_{};
    float    dpi_scale_ = 1.0f;
    int32_t  delivery_depth_ = 0;   ///< 事件投递嵌套层数（>0 时销毁控件要延后）
    // 修饰键状态：平台事件与注入都写它，指针/键盘处理器读它填进 WidgetEventInfo。
    // 放在窗口级而不是每处各取一次，是为了让"鼠标也要 Shift/Ctrl"只有一处实现。
    bool     mod_shift_ = false;
    bool     mod_ctrl_ = false;
    bool     mod_alt_ = false;
    /// 最近一次推给平台的光标：位置裁决是"每次移动都算一遍"，去重能省掉绝大多数平台调用
    int      applied_cursor_ = static_cast<int>(Cursor::Arrow);
    bool     destroyed_ = false;
    bool     active_ = true;
    bool     checking_close_ = false;
    std::function<bool()> close_request_hook_;
    std::function<void()> close_hook_;
    std::function<void(float, float)> resize_hook_;
    std::function<void(bool)> activate_hook_;
    std::vector<AccelEntry> accelerators_;
    std::function<bool(uint32_t)> command_hook_;
    bool     ime_composing_ = false;
    AccelTextSuppress suppress_accel_text_{};
    std::vector<NativeHost*> native_hosts_;
    bool     syncing_native_hosts_ = false;
    bool     animating_ = false;
    bool     in_advance_animation_ = false;
    bool     in_tick_phase_ = false;
    float    deferred_frame_delay_ = 0.0f;
    RectF    tick_invalidated_{};
    Handle   handle_ = kInvalidHandle;
};

} // namespace alg
