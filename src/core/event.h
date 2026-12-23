// 平台后端将原生消息转换为 Event，内核按事件类型读取负载。
// 调用方通过 Capabilities 查询后端的可选功能。
#pragma once

#include "core/types.h"

namespace alg {

enum class PointerDevice : int32_t { Mouse, Touch, Pen };
enum class PointerPhase : int32_t { Down = 1, Move, Up, Cancel };

struct PointerSample {
    PointerDevice device{};
    PointerPhase phase{};
    uint32_t id{};
    float x{}, y{}, pressure{};
    uint32_t buttons{};
    uint64_t time_ms{};
};

enum class EventKind {
    Unknown = 0,
    Paint,          ///< 需要重绘（Expose/WM_PAINT）
    Resize,         ///< width / height
    Close,          ///< 用户请求关闭窗口
    PointerMove,    ///< x / y（客户区坐标）
    PointerLeave,   ///< 指针离开窗口
    PointerDown,    ///< x / y（左键）
    PointerDownRight, ///< x / y（右键：单独一类 —— 右键不发 Activate，见 window.cpp）
    /// 原生双击事件的坐标见 x、y。Win32 在第二次按下时发送双击消息。
    PointerDoubleClick,
    PointerUp,      ///< x / y
    CaptureLost,    ///< 平台鼠标捕获被外部打断（如 Win32 WM_CAPTURECHANGED）
    Wheel,          ///< delta
    KeyDown,        ///< key + shift/ctrl/alt
    KeyUp,
    TextInput,      ///< 输入法/字符输入（text_utf8）
    FocusGained,
    FocusLost,
    DpiChanged,
    Timer,          ///< 动画帧时钟：delta 为距上一帧的毫秒数
    /// 组字事件只发送给焦点控件，用于维护未提交文本。提交后按 TextInput 派发。
    ImeStart,       ///< 组字开始（还没有内容）：内核借它问一次插入符位置、通知候选窗定位
    ImeComposition, ///< 组字中：text_utf8 = 组字串，caret = 组字串内光标（字节偏移）
    ImeCancel,      ///< 取消组字（Esc / 输入法自己放弃）
    WindowStateChanged,
    NavigateBack
};

struct Event {
    EventKind   kind = EventKind::Unknown;
    float       x = 0.0f;          ///< 指针坐标
    float       y = 0.0f;
    float       delta = 0.0f;      ///< 滚轮增量 / 帧间隔(ms)
    int         width = 0;         ///< Resize
    int         height = 0;
    Key         key = Key::Unknown;
    bool        shift = false;
    bool        ctrl = false;
    bool        alt = false;
    /// 键的平台原生码（Win32 = `WM_KEYDOWN` 的 `wParam`；X11 = keysym）。
    /// 给热键框用：`Key` 只给语义明确的键编号，字母/数字/F1-F24 靠它表达。
    /// 只在 KeyDown 事件里有意义。
    int32_t     key_code = 0;
    const char* text_utf8 = nullptr;   ///< TextInput（生命周期只到回调返回）
    int32_t     caret = 0;             ///< ImeComposition：组字串内的光标（字节偏移）
    /// 组字相关标志位（`ALG_IME_*`）：
    ///   SYSTEM_DRAWN = 组字串由平台自己的组字窗画（Win32 的 IME 窗就是这样），
    ///   控件只用它算光标/滚动，不要自己画（否则会与系统画的重叠）。
    ///   X11/XIM 走的是"应用自己画 preedit"，所以那边不给这一位。
    int32_t     ime_flags = 0;
};

/// 后端能力：把平台差异从"编译期宏"变成"运行期数据"
struct Capabilities {
    const char* backend_name = "unknown";
    bool gpu_accelerated = false;   ///< 是否 GPU 加速渲染
    bool color_emoji = false;       ///< 是否能合成 COLR/CPAL 彩色字体
    bool frame_scheduling = false;  ///< 是否支持动画帧调度
    bool dpi_awareness = false;     ///< 是否支持 DPI 感知
    bool image_png = false;         ///< 能解码 PNG
    bool image_jpeg = false;        ///< 能解码 JPEG（Windows/WIC 有，Linux/cairo 没有）
};

// 控件级事件通过已注册的 proc 接收，按事件类型读取对应负载。
class Canvas;

enum class WidgetEventKind {
    Paint = 0,      ///< 绘制：info.canvas 有效，控件自己画自己
    PointerDown,    ///< 局部坐标 info.x / info.y
    PointerUp,
    PointerMove,
    PointerLeave,
    KeyDown,        ///< info.key + 修饰键（焦点控件才有）
    Tick,           ///< 动画帧：info.delta 为 dt(ms)；返回非 0 表示还需要下一帧
    Activate,       ///< 点击/空格/回车触发的"激活"
    Destroy,        ///< 即将销毁（用来释放自定义资源）
    /// 实例初始化。user_data 是已清零的原始内存，自定义状态需在此构造。
    /// 枚举值保持 ABI 兼容，不表示派发顺序。
    Init,
    /// 字符输入：info.text_utf8 是本批字符（UTF-8），只投给焦点控件。
    /// 与 KeyDown 的分工：KeyDown 管控制键（导航/删除），TextInput 管插入字符。
    /// 公共 ABI 的 ALG_WE_TEXT_INPUT 与本枚举逐值对应（thunk 直接转 int32 传出去），
    /// 所以新事件只能追加在末尾 —— 中间插一个就会把后面所有事件的编号顶掉。
    TextInput,
    /// 焦点进/出：覆盖所有聚焦来源（点击 / Tab / 程序化 set_focus），
    /// 文本类控件靠它启停光标闪烁。投递前先改好 focused() 状态。
    FocusIn,
    FocusOut,
    /// 滚轮：info.delta 为格数（正 = 向上/向前，一格 = 1.0），info.x/y 为指针的局部坐标。
    /// 与 Tick 共用 delta 字段：Tick 是毫秒，Wheel 是格数，按事件类型区分（注释里写清了）。
    /// 投递规则：先给指针下那个控件，没人处理就沿父链上浮（嵌套滚动区靠这条）。
    Wheel,
    /// 按 info.x、info.y 给出的控件局部坐标查询光标。
    /// 返回非负的 alg::Cursor 枚举值，负数表示继续询问父控件。
    CursorQuery,
    /// 右键按下独立派发，可用于选择或打开上下文菜单，不触发 Activate 或切换选中状态。
    PointerDownRight,
    /// 双击事件投给命中控件，info.x 和 info.y 使用局部坐标。
    PointerDoubleClick,
    /// 沿父链查询插入符，使用第一个响应者写入 info.rect 的局部矩形。
    /// x、y 是插入符左上角，h 是行高，用于定位输入法窗口。
    CaretQuery,
    /// 仅焦点控件接收组字事件。ImeStart 时查询插入符，ImeCancel 时丢弃未提交状态。
    /// ImeComposition 的 text_utf8 为组字串，caret 为字节偏移。
    /// ALG_IME_SYSTEM_DRAWN 表示由系统绘制。提交文本通过 TextInput 传递。
    ImeStart,
    ImeComposition,
    ImeCancel,
    /// 窗口尺寸变化时自顶向下广播（info.x = bounds.w，info.y = bounds.h）
    Resize,
    ContactDown, ContactMove, ContactUp, ContactCancel,
    PanBegin, PanUpdate, PanEnd, PanCancel, LongPress,
    PinchBegin, PinchUpdate, PinchEnd, PinchCancel
};

/// 指针按钮位。**值必须与公共 ABI 的 ALG_MOUSE_BUTTON_* 一一对应** ——
/// ABI 层只做 static_cast、不查表（`algui_abi.cpp` 里有 static_assert 钉住）。
enum MouseButton : uint32_t {
    MouseButtonLeft   = 0x1u,
    MouseButtonRight  = 0x2u,
    MouseButtonMiddle = 0x4u
};

/// 组字标志位：**值必须与公共 ABI 的 ALG_IME_* 一一对应**（ABI 层只做 static_cast，
/// `algui_abi.cpp` 里有 static_assert 钉住）。见 `ALG_IME_SYSTEM_DRAWN` 的说明。
constexpr int32_t kImeSystemDrawn = 0x1;

struct WidgetEventInfo {
    WidgetEventKind kind = WidgetEventKind::Paint;   ///< 事件类型
    Canvas* canvas = nullptr;   ///< 仅 Paint 有效
    float   x = 0.0f;           ///< 控件内局部坐标
    float   y = 0.0f;
    Key     key = Key::Unknown;
    bool    shift = false;
    bool    ctrl = false;
    bool    alt = false;
    /// 键的平台原生码（Win32 = `WM_KEYDOWN` 的 `wParam`；X11 = keysym）。
    /// 给热键框用：`Key` 只给语义明确的键编号，字母/数字/F1-F24 靠它表达。
    int32_t key_code = 0;
    float   delta = 0.0f;       ///< Tick 的 dt(ms)
    /// 仅 TextInput 有效：本批字符（UTF-8，NUL 结尾）。
    /// 生命周期只到 proc 返回为止 —— 内容由后端/窗口持有，控件不要保存这个指针。
    const char* text_utf8 = nullptr;
    /// 指针事件的按钮位（ALG_MOUSE_BUTTON_*）：PointerDown 恒为左键，
    /// PointerDownRight 恒为右键。其余事件为 0。
    uint32_t button = 0;
    /// 仅 CaretQuery 有效：内核持有的一块控件局部矩形，控件把插入符位置写进去
    /// （`info` 本身是 const，但它是指针 —— 指向的内存在内核栈上，可以写）。
    /// 不填（保持全 0 / 不动）= "我这里没有插入符"，父链上更外层的控件还有机会回答。
    RectF* rect = nullptr;
    /// 仅 ImeComposition 有效：组字串内的光标（字节偏移，落在这段串里）
    int32_t caret = 0;
    /// 仅 ImeComposition 有效：ALG_IME_* 位（目前只有 SYSTEM_DRAWN）
    int32_t ime_flags = 0;
    int32_t device = 0;
    uint32_t pointer_id = 0;
    float pressure = 0;
    uint64_t timestamp_ms = 0;
    float dx = 0, dy = 0, scale = 1;
    float* remaining_dx = nullptr;
    float* remaining_dy = nullptr;
};

/// 控件类的过程函数：一个函数收全部控件级事件（返回非 0 = 已处理）
class Widget;
using WidgetProc = int (*)(Widget& self, const WidgetEventInfo& info, void* user);

} // namespace alg
