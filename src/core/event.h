// ============================================================================
//  归一化事件与后端能力
//
//  为什么要这一层（对照两库）：
//    * ExDUIR 用 Win32 的 uMsg 号，XCGUI 用自己一套 XM_*/XE_* —— 两者的"消息
//      词汇表"都和平台/实现绑死，加一种事件要动很多地方
//    * 这里把事件归一化成 Event{kind, 负载}，**core 不认识任何平台消息号**；
//      后端只负责写一张"原生消息 → Event"的翻译表
//    * 新增事件只改 EventKind + 各后端翻译表，不再需要给每个事件加一个虚函数
//
//  为什么还要 Capabilities：
//    "Windows 能合成彩色 emoji、Linux(cairo 1.16) 不能"这类差异，如果写成
//    #ifdef 就会散落到各处；改成运行期可查询的数据后，调用方可自行降级。
// ============================================================================
#pragma once

#include "core/types.h"

namespace alg {

enum class EventKind {
    Unknown = 0,
    Paint,          ///< 需要重绘（Expose/WM_PAINT）
    Resize,         ///< width / height
    Close,          ///< 用户请求关闭窗口
    PointerMove,    ///< x / y（客户区坐标）
    PointerLeave,   ///< 指针离开窗口
    PointerDown,    ///< x / y
    PointerUp,      ///< x / y
    Wheel,          ///< delta
    KeyDown,        ///< key + shift/ctrl/alt
    KeyUp,
    TextInput,      ///< 输入法/字符输入（text_utf8）
    FocusGained,
    FocusLost,
    DpiChanged,
    Timer           ///< 动画帧时钟：delta 为距上一帧的毫秒数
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
    const char* text_utf8 = nullptr;   ///< TextInput（生命周期只到回调返回）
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

// ---------------------------------------------------------------------------
//  控件级事件
//
//  这是"可扩展"的关键：第三方控件类通过一个 proc 收到全部控件级事件
//  （对应 ExDUIR 的 _ObjProc(uMsg, wParam, lParam)，只是这里负载是带类型的结构体，
//   而不是把参数塞进 wParam/lParam 再取高位低位）。
// ---------------------------------------------------------------------------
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
    /// 实例初始化。对应 ExDUIR 的 WM_CREATE、易语言的 #事件_创建。
    /// 注意：user_data 是**零初始化的原始内存**，C++ 的默认成员初始化器不会执行，
    /// 所以自定义状态请在这里初始化。
    /// （事件 id 是稳定编号，不代表时间顺序，Init 只是排在枚举末尾以免改动旧值）
    Init,
    /// 字符输入：info.text_utf8 是本批字符（UTF-8），**只投给焦点控件**。
    /// 与 KeyDown 的分工：KeyDown 管控制键（导航/删除），TextInput 管插入字符。
    /// 公共 ABI 的 ALG_WE_TEXT_INPUT 与本枚举**逐值对应**（thunk 直接转 int32 传出去），
    /// 所以新事件只能追加在末尾 —— 中间插一个就会把后面所有事件的编号顶掉。
    TextInput,
    /// 焦点进/出：覆盖所有聚焦来源（点击 / Tab / 程序化 set_focus），
    /// 文本类控件靠它启停光标闪烁。投递前先改好 focused() 状态。
    FocusIn,
    FocusOut,
    /// 滚轮：info.delta 为**格数**（正 = 向上/向前，一格 = 1.0），info.x/y 为指针的局部坐标。
    /// 与 Tick 共用 delta 字段：Tick 是毫秒，Wheel 是格数，按事件类型区分（注释里写清了）。
    /// 投递规则：先给指针下那个控件，**没人处理就沿父链上浮**（嵌套滚动区靠这条）。
    Wheel
};

struct WidgetEventInfo {
    WidgetEventKind kind = WidgetEventKind::Paint;   ///< 事件类型
    Canvas* canvas = nullptr;   ///< 仅 Paint 有效
    float   x = 0.0f;           ///< 控件内局部坐标
    float   y = 0.0f;
    Key     key = Key::Unknown;
    bool    shift = false;
    bool    ctrl = false;
    bool    alt = false;
    float   delta = 0.0f;       ///< Tick 的 dt(ms)
    /// 仅 TextInput 有效：本批字符（UTF-8，NUL 结尾）。
    /// 生命周期只到 proc 返回为止 —— 内容由后端/窗口持有，控件**不要**保存这个指针。
    const char* text_utf8 = nullptr;
};

/// 控件类的过程函数：一个函数收全部控件级事件（返回非 0 = 已处理）
class Widget;
using WidgetProc = int (*)(Widget& self, const WidgetEventInfo& info, void* user);

} // namespace alg
