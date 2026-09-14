/* ============================================================================
 * AlGUI —— 纯 C 公共 ABI
 *
 * 这是 AlGUI 唯一的对外头文件，规则（不可谈判）：
 *   1. 只允许 C：不依赖 C++、不出现 windows.h / d2d1.h / IUnknown / std:: 任何东西
 *   2. 句柄全部是不透明结构体指针，不用 size_t / void* 语义
 *   3. 文本一律 UTF-8（NUL 结尾或显式长度），内核在调用 D2D/DWrite 边界才转 UTF-16
 *   4. 颜色字段顺序固定 RGBA（后端是 BGRA 由内核内部转换，调用方不需要知道）
 *   5. 所有 desc 结构体首字段是 struct_size，用于跨版本 ABI 兼容
 * ==========================================================================*/
#ifndef ALGUI_ALGUI_H
#define ALGUI_ALGUI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 导出宏与调用约定：必须区分平台。
 * __stdcall 只存在于 Windows；Linux/GCC 用 visibility 控制导出。 */
#if defined(_WIN32)
#  if defined(ALGUI_BUILD_SHARED)
#    define ALG_API __declspec(dllexport)
#  elif defined(ALGUI_USE_SHARED)
#    define ALG_API __declspec(dllimport)
#  else
#    define ALG_API
#  endif
#  define ALG_CALL __stdcall
#else
#  if defined(ALGUI_BUILD_SHARED)
#    define ALG_API __attribute__((visibility("default")))
#  else
#    define ALG_API
#  endif
#  define ALG_CALL
#endif

/* ---- 不透明句柄 -------------------------------------------------------- */
typedef struct alg_engine alg_engine;
typedef struct alg_window alg_window;
typedef struct alg_widget alg_widget;

/* ---- 基础类型 ---------------------------------------------------------- */
typedef struct alg_rect  { float x, y, w, h; } alg_rect;
typedef struct alg_size  { float w, h; } alg_size;
typedef struct alg_point { float x, y; } alg_point;
typedef struct alg_color { uint8_t r, g, b, a; } alg_color;   /* RGBA，非预乘 */

typedef enum alg_widget_kind {
    ALG_WIDGET_CONTAINER = 0,
    ALG_WIDGET_LABEL     = 1,
    ALG_WIDGET_BUTTON    = 2,
    /* 扩展控件类的实例（alg_widget_create_ex 建的）。kind 一直就返回 3，
       只是这个常量原先没在公共头里 —— 调用方要判断"这是不是扩展控件"只能写裸数字。 */
    ALG_WIDGET_CUSTOM    = 3
} alg_widget_kind;

typedef enum alg_halign { ALG_ALIGN_LEFT = 0, ALG_ALIGN_CENTER = 1, ALG_ALIGN_RIGHT = 2 } alg_halign;
typedef enum alg_valign { ALG_VALIGN_TOP = 0, ALG_VALIGN_MIDDLE = 1, ALG_VALIGN_BOTTOM = 2 } alg_valign;

/* 控件视觉状态（按此索引按钮调色板；解决顺序见 README） */
typedef enum alg_widget_state {
    ALG_STATE_NORMAL   = 0,
    ALG_STATE_HOVER    = 1,
    ALG_STATE_PRESSED  = 2,
    ALG_STATE_CHECKED  = 3,
    ALG_STATE_DISABLED = 4,
    ALG_STATE_FOCUSED  = 5,
    ALG_STATE_COUNT    = 6
} alg_widget_state;

/* 鼠标光标（跨平台抽象，平台后端各自映射） */
typedef enum alg_cursor {
    ALG_CURSOR_ARROW = 0,
    ALG_CURSOR_HAND  = 1,
    ALG_CURSOR_TEXT  = 2
} alg_cursor;

/* 归一化按键（平台后端负责把原生键码映射过来） */
typedef enum alg_key {
    ALG_KEY_NONE   = 0,
    ALG_KEY_TAB    = 1,
    ALG_KEY_SPACE  = 2,
    ALG_KEY_ENTER  = 3,
    ALG_KEY_ESCAPE = 4,
    ALG_KEY_LEFT   = 5,
    ALG_KEY_RIGHT  = 6,
    ALG_KEY_UP     = 7,
    ALG_KEY_DOWN   = 8,
    /* 编辑类控件需要的键（追加在末尾，旧值一个没动 —— 句柄/事件/键都是稳定编号）。
       注意：这些键**不会**产生 ALG_WE_TEXT_INPUT（它们是控制键，不是字符）。 */
    ALG_KEY_BACKSPACE = 9,
    ALG_KEY_DELETE    = 10,
    ALG_KEY_HOME      = 11,
    ALG_KEY_END       = 12
} alg_key;

/* ---- 描述结构体（首字段 struct_size 用于版本演进） --------------------- */
typedef struct alg_engine_desc {
    uint32_t    struct_size;        /* = sizeof(alg_engine_desc) */
    const char* default_font_utf8;  /* 可为 NULL → "Microsoft YaHei UI" */
    float       default_font_size;  /* <=0 → 14.0 */
} alg_engine_desc;

#define ALG_WINDOW_RESIZABLE 0x1u
/* 无边框窗口（自绘标题栏）：客户区 = 整个窗口，系统标题栏/边框不再绘制。
   圆角与投影交给**系统**（Windows 上是 DWM，Win11 起有效；X11 上去掉窗口管理器装饰）——
   这样画布仍是不透明的，ClearType 文字清晰度不受影响。
   自己画标题栏时用 alg_window_set_drag_band 标出可拖拽的那条带子。 */
#define ALG_WINDOW_FRAMELESS 0x2u

typedef struct alg_window_desc {
    uint32_t    struct_size;        /* = sizeof(alg_window_desc) */
    const char* title_utf8;
    int32_t     width;
    int32_t     height;
    uint32_t    flags;              /* ALG_WINDOW_* */
} alg_window_desc;

/* ---- 引擎（实例化，没有全局单例） -------------------------------------- */
ALG_API alg_engine* ALG_CALL alg_engine_create(const alg_engine_desc* desc);
ALG_API void        ALG_CALL alg_engine_destroy(alg_engine* engine);
/* 失败信息 UTF-8；engine 可为 NULL（此时返回线程内最近一次全局错误） */
ALG_API const char* ALG_CALL alg_last_error(const alg_engine* engine);
ALG_API int         ALG_CALL alg_run(alg_engine* engine);   /* 消息循环，窗口全关后返回 0 */
ALG_API void        ALG_CALL alg_quit(alg_engine* engine);

/* ---- 窗口 -------------------------------------------------------------- */
ALG_API alg_window* ALG_CALL alg_window_create(alg_engine* engine, const alg_window_desc* desc);
ALG_API void        ALG_CALL alg_window_show(alg_window* window);
ALG_API void        ALG_CALL alg_window_destroy(alg_window* window);
ALG_API alg_widget* ALG_CALL alg_window_root(alg_window* window);
ALG_API alg_size    ALG_CALL alg_window_client_size(alg_window* window);
ALG_API void        ALG_CALL alg_window_invalidate(alg_window* window);
/* 离屏渲染到 PNG（测试 / 截图用；width/height <=0 取客户区尺寸） */
ALG_API int         ALG_CALL alg_window_render_to_png(alg_window* window, const char* path_utf8,
                                                     int32_t width, int32_t height);
/* 测试钩子：注入鼠标事件，evt: 0=move 1=down 2=up（用于无头自检） */
ALG_API void        ALG_CALL alg_window_inject_mouse(alg_window* window, int32_t evt, float x, float y);
/* 平台原生窗口句柄（Windows: HWND；Linux: **后端内部的窗口对象指针，还不是 XID**）。
   仅用于与平台 API 互操作，跨平台代码不要依赖它的具体形态。
   已知缺口：X11 侧要给输入法候选窗定位/设置 WM 属性时需要真 XID，那一步等 XIC 一起做，
   所以现在 Linux 上这个返回值只在后端内部有意义（测试里是用 XQueryTree 认领自己那个窗口的）。 */
ALG_API void*       ALG_CALL alg_window_native_handle(alg_window* window);

/* ---- 无边框窗口（自绘标题栏）--------------------------------------------
   典型用法：
     window = alg_window_create(engine, &desc{ .flags = ALG_WINDOW_FRAMELESS });
     alg_window_set_drag_band(window, &(alg_rect){0, 0, client_w - 96, 40});   // 标题栏那条带子
     画三个按钮 → 分别调 alg_window_minimize / alg_window_toggle_maximize / alg_window_request_close
   客户区坐标（不含任何系统装饰）。传 NULL 关掉拖拽区。 */
ALG_API void ALG_CALL alg_window_set_drag_band(alg_window* window, const alg_rect* band);
/* 边缘缩放带的宽度（像素，0 = 不可缩放）。默认 8；只有当窗口带 ALG_WINDOW_RESIZABLE 时生效 */
ALG_API void ALG_CALL alg_window_set_resize_border(alg_window* window, int32_t pixels);

/* 窗口动作（标题栏按钮用）。桌面环境没有窗口管理器时（比如 Xvfb）尽力而为，失败不报错 */
ALG_API void ALG_CALL alg_window_minimize(alg_window* window);
ALG_API void ALG_CALL alg_window_toggle_maximize(alg_window* window);
ALG_API int  ALG_CALL alg_window_is_maximized(alg_window* window);
/* 请求关闭：会走正常的 Close 事件（引擎据此退出），**不是** 立刻销毁 —— 销毁用 alg_window_destroy */
ALG_API void ALG_CALL alg_window_request_close(alg_window* window);
/* 置顶（监控类工具常驻前台）。toggle 版本返回**切换后**的状态 */
ALG_API void ALG_CALL alg_window_set_topmost(alg_window* window, int topmost);
ALG_API int  ALG_CALL alg_window_toggle_topmost(alg_window* window);

/* ---- 控件 -------------------------------------------------------------- */
ALG_API alg_widget* ALG_CALL alg_container_create(alg_widget* parent, const alg_rect* rect);
ALG_API alg_widget* ALG_CALL alg_label_create(alg_widget* parent, const alg_rect* rect, const char* text_utf8);
ALG_API alg_widget* ALG_CALL alg_button_create(alg_widget* parent, const alg_rect* rect, const char* text_utf8);
ALG_API void        ALG_CALL alg_widget_destroy(alg_widget* widget);

ALG_API void ALG_CALL alg_widget_set_text(alg_widget* widget, const char* text_utf8);
ALG_API void ALG_CALL alg_widget_set_bounds(alg_widget* widget, const alg_rect* rect);
ALG_API void ALG_CALL alg_widget_set_visible(alg_widget* widget, int visible);
ALG_API void ALG_CALL alg_widget_set_enabled(alg_widget* widget, int enabled);
ALG_API void ALG_CALL alg_widget_set_bg_color(alg_widget* widget, alg_color color);
ALG_API void ALG_CALL alg_widget_set_text_color(alg_widget* widget, alg_color color);
ALG_API void ALG_CALL alg_widget_set_font_size(alg_widget* widget, float size);
/* 排版分级：字体族 / 字重 / 斜体。**这四个都是命名样式属性**（font-size / font-family /
   font-weight / font-italic），所以样式表里写它们和调这几个 setter 是同一件事。
   图标字体就是这么用的：把字体族设成 "Segoe Fluent Icons"、文本写码位（如 "\xE921"）
   就得到一个矢量图标 —— 不用素材、任意 DPI 清晰、颜色跟着文字色走。
   注意：排版**不随状态变化**（不参与 :hover 那种状态槽），实现上按"任意状态"读。 */
#define ALG_STYLE_FONT_FAMILY   "font-family"     /* 串：字体族（UTF-8） */
#define ALG_STYLE_FONT_WEIGHT   "font-weight"     /* 数：400 常规 / 600 半粗 / 700 粗 */
#define ALG_STYLE_FONT_ITALIC   "font-italic"     /* 数：非 0 = 斜体 */
/* 单行裁成"…"：不裁的话长文案会硬切半个字，看起来像画错了（那个 dashboard 用 DT_END_ELLIPSIS） */
#define ALG_STYLE_TEXT_ELLIPSIS "text-ellipsis"   /* 数：非 0 = 超出可用宽度就省略号 */

ALG_API void ALG_CALL alg_widget_set_font_family(alg_widget* widget, const char* family_utf8);
ALG_API void ALG_CALL alg_widget_set_font_weight(alg_widget* widget, int32_t weight);
ALG_API void ALG_CALL alg_widget_set_font_italic(alg_widget* widget, int italic);
ALG_API void ALG_CALL alg_widget_set_text_ellipsis(alg_widget* widget, int ellipsis);
ALG_API void ALG_CALL alg_widget_set_text_wrap(alg_widget* widget, int wrap);
ALG_API void ALG_CALL alg_widget_set_text_align(alg_widget* widget, alg_halign h, alg_valign v);
ALG_API int  ALG_CALL alg_widget_kind_of(const alg_widget* widget);   /* alg_widget_kind，非法句柄返回 -1 */
/* 视觉状态裁决结果（禁用 > 按下 > 选中 > 悬停 > 焦点 > 正常）。
   内置控件用自家调色板；**自定义控件也用它**，这样状态判断只有一处实现。
   注意命名：这个函数**不能**叫 alg_widget_state —— 那会与上面的 alg_widget_state
   类型同名，在 C++ 里函数名会把类型名遮住（C 里更是直接冲突），调用方就再也拿不到
   alg_widget_state 这个类型了。C ABI 头里"类型名与函数名不得重名"是硬规矩。 */
ALG_API int32_t ALG_CALL alg_widget_get_state(const alg_widget* widget);

typedef void (ALG_CALL *alg_click_fn)(alg_widget* widget, void* user);
ALG_API void ALG_CALL alg_widget_on_click(alg_widget* widget, alg_click_fn fn, void* user);

/* ---- 按钮主题（按状态调色板；替代"用亮度系数猜"的做法） ---------------- */
typedef struct alg_button_theme {
    uint32_t  struct_size;                        /* = sizeof(alg_button_theme) */
    alg_color bg[ALG_STATE_COUNT];                /* 背景，按 alg_widget_state 索引 */
    alg_color border[ALG_STATE_COUNT];            /* 边框 */
    alg_color text[ALG_STATE_COUNT];              /* 文本 */

    float     radius;                             /* 圆角 */
    float     border_width;                       /* 0 = 不画边框 */

    /* 渐变背景：begin/end 的 alpha 均 > 0 时启用（覆盖 bg[state]，
       并按状态叠一层半透明反馈色 —— 与 ExDUIR 的渐变按钮同思路） */
    alg_color bg_gradient_begin;
    alg_color bg_gradient_end;
    uint32_t  gradient_axis;                      /* 0 = 竖直, 1 = 水平 */

    float     press_offset_x, press_offset_y;     /* 按下时内容偏移（按下手感） */
    float     text_padding_x;                     /* 文本左右内边距 */
} alg_button_theme;

ALG_API void ALG_CALL alg_button_get_default_theme(alg_button_theme* out_theme);
ALG_API int  ALG_CALL alg_button_set_theme(alg_widget* widget, const alg_button_theme* theme);

/* ---- 选中态（ExDUIR 的 CHECKBUTTON 样式位 / XCGUI 的 bCheck） ---------- */
ALG_API void ALG_CALL alg_button_set_checkable(alg_widget* widget, int checkable);
ALG_API void ALG_CALL alg_button_set_checked(alg_widget* widget, int checked);
ALG_API int  ALG_CALL alg_button_is_checked(alg_widget* widget);

/* ---- 焦点与键盘（ExDUIR 的 FOCUSABLE|TABSTOP / XCGUI 的 SetFocus 事件） */
ALG_API void        ALG_CALL alg_widget_set_focusable(alg_widget* widget, int focusable);
ALG_API void        ALG_CALL alg_widget_set_focus(alg_widget* widget);
ALG_API alg_widget* ALG_CALL alg_window_focused_widget(alg_window* window);

/* ---- 光标 ------------------------------------------------------------- */
ALG_API void ALG_CALL alg_widget_set_cursor(alg_widget* widget, alg_cursor cursor);

/* ---- 测试钩子：注入按键/字符（用于无头验证 Tab/空格 激活与文本输入路径） */
ALG_API void ALG_CALL alg_window_inject_key(alg_window* window, alg_key key, int shift);
/* 注入一批字符输入（等价于键盘或输入法送来了一段文本）。UTF-8、NUL 结尾。
   为什么需要它：字符输入的真源头在平台层（Win32 的 WM_CHAR、X11 的 XLookupString），
   无头自检里敲不了键盘；把"平台 → 焦点控件"这一段留成可注入的，测试才能覆盖
   "字符真的进了控件"这条链路，而不是只覆盖控件自己的插入逻辑。 */
ALG_API void ALG_CALL alg_window_inject_text(alg_window* window, const char* text_utf8);
ALG_API void ALG_CALL alg_window_inject_tick(alg_window* window, float dt_ms);
/* 注入滚轮（格数，正 = 向上/向前；窗口坐标）。无头自检里滚不了轮，靠它覆盖
   "滚轮 → 指针下的控件 → 没人认领就上浮"这条链路 */
ALG_API void ALG_CALL alg_window_inject_wheel(alg_window* window, float x, float y, float notches);

/* ==========================================================================
 *  下面这一整段是"不改内核就能扩控件"所需要的全部东西
 *  —— 自定义控件只用这些公共函数即可绘制、收事件、跑动画
 * ========================================================================*/

/* ---- 画布：后端无关的不透明句柄（内部是 D2D 设备上下文 / Cairo 上下文） -- */
typedef struct alg_canvas alg_canvas;

ALG_API void ALG_CALL alg_canvas_clear(alg_canvas* canvas, alg_color color);
ALG_API void ALG_CALL alg_canvas_fill_rect(alg_canvas* canvas, const alg_rect* rect, alg_color color);
ALG_API void ALG_CALL alg_canvas_fill_round_rect(alg_canvas* canvas, const alg_rect* rect,
                                                float radius, alg_color color);
ALG_API void ALG_CALL alg_canvas_stroke_round_rect(alg_canvas* canvas, const alg_rect* rect,
                                                  float radius, alg_color color, float width);
ALG_API void ALG_CALL alg_canvas_fill_round_rect_gradient(alg_canvas* canvas, const alg_rect* rect,
                                                         float radius, alg_color begin,
                                                         alg_color end, int32_t horizontal);
ALG_API void ALG_CALL alg_canvas_fill_ellipse(alg_canvas* canvas, const alg_rect* rect, alg_color color);
/* 径向渐变椭圆：内圈 inner → 外圈 outer（软边涟漪 / 发光效果） */
ALG_API void ALG_CALL alg_canvas_fill_ellipse_gradient(alg_canvas* canvas, const alg_rect* rect,
                                                       alg_color inner, alg_color outer);
/* 填充多边形（自相交/凹多边形按后端各自的填充规则处理；count < 3 时什么都不做）。
   为什么画布要有它：勾号、箭头、下划线、刻度、折线这些**形状**用矩形拼不出来。
   ExDUIR 的 canvas 有 drawline/fillpolygon/drawpath 一整套；这里先补最小的一块 ——
   一个填充多边形就够画勾号（三点的折角）与箭头，而且两个后端都只要几行。 */
ALG_API void ALG_CALL alg_canvas_fill_polygon(alg_canvas* canvas, const alg_point* points,
                                              int32_t count, alg_color color);
/* 裁剪栈：成对使用（涟漪等效果必须裁到圆角内，否则溢出边界） */
ALG_API void ALG_CALL alg_canvas_push_clip_rect(alg_canvas* canvas, const alg_rect* rect);
ALG_API void ALG_CALL alg_canvas_push_clip_round_rect(alg_canvas* canvas, const alg_rect* rect, float radius);
ALG_API void ALG_CALL alg_canvas_pop_clip(alg_canvas* canvas);
/* 文本：字体族/字号/粗斜体取自 owner 控件（用 alg_widget_set_font_size 等设置） */
ALG_API void   ALG_CALL alg_canvas_draw_text(alg_canvas* canvas, alg_widget* owner,
                                            const char* text_utf8, const alg_rect* rect,
                                            alg_color color, alg_halign h, alg_valign v);
ALG_API alg_size ALG_CALL alg_canvas_measure_text(alg_canvas* canvas, alg_widget* owner,
                                                 const char* text_utf8, float max_width);

/* ---- 控件级事件与可注册控件类（对应 ExDUIR 的 Ex_ObjRegister + ClsPROC） -- */
typedef enum alg_widget_event {
    ALG_WE_PAINT = 0,      /* info->canvas 有效，控件自己画自己 */
    ALG_WE_POINTER_DOWN,   /* info->x / info->y 为控件内局部坐标 */
    ALG_WE_POINTER_UP,
    ALG_WE_POINTER_MOVE,
    ALG_WE_POINTER_LEAVE,
    ALG_WE_KEY_DOWN,       /* info->key + 修饰键（仅焦点控件） */
    ALG_WE_TICK,           /* info->delta = dt(ms)；返回非 0 = 还需下一帧 */
    ALG_WE_ACTIVATE,       /* 点击 / 空格 / 回车 触发的激活 */
    ALG_WE_DESTROY,        /* 即将销毁：在这里释放自定义资源 */
    /* 实例初始化（对应 ExDUIR 的 WM_CREATE、易语言的 #事件_创建）。
       重要：user_data 是**零初始化的原始内存**，C++ 默认成员初始化器不会执行，
       自定义状态请在这里初始化。
       事件 id 是稳定编号，不代表时间顺序。 */
    ALG_WE_INIT,
    /* 字符输入（v0.7 追加，id 排在末尾所以旧值不受影响）：
       info->text_utf8 是这一批字符（UTF-8，NUL 结尾），**只投给焦点控件**。
       与 ALG_WE_KEY_DOWN 的分工（这是两个库都没分清楚的那条线）：
         * KeyDown 只带归一化按键（方向键/退格/删除/Home/End/Tab/回车…），用来做导航与删除；
         * TextInput 只带**字符**，用来插入。
       可打印字符（含空格）两条都会到：Win32 是 WM_KEYDOWN + WM_CHAR，X11 是同一次 KeyPress
       既映射键又产出字符。编辑控件因此必须"在 KeyDown 里认领控制键并返回非 0"，
       否则空格会被窗口的默认逻辑当成按钮激活。
       指针生命周期只到回调返回为止（后端栈上的缓冲）。 */
    ALG_WE_TEXT_INPUT,
    /* 焦点进/出（v0.7 追加）：控件拿到/失去焦点时各来一次。
       为什么控件级事件里必须有它：窗口级早就有 FocusGained/FocusLost，但那只告诉你
       "窗口"被激活了。文本类控件要的是"**我**被聚焦了"—— 光标该开始闪、该停止闪，
       而且要覆盖所有聚焦来源（鼠标点击 / Tab / alg_widget_set_focus），
       不能只在自己收到 PointerDown 时猜。ExDUIR 用 WM_SETFOCUS/KILLFOCUS 投给对象过程、
       XCGUI 用 XE_FOCUS/XE_KILLFOCUS，都是同一个位置的东西。
       时序：FocusOut 时 focused() 已经是 0，FocusIn 时已经是 1（先改状态再投事件）。 */
    ALG_WE_FOCUS_IN,
    ALG_WE_FOCUS_OUT,
    /* 滚轮（v0.9 ③ 追加）：info->delta 是**格数**（正 = 向上/向前），info->x/y 是局部坐标。
       投递规则：先给指针下的那个控件；**它返回 0 就沿父链上浮**，直到有控件认领 ——
       嵌套滚动区（卡片里再放一个可滚动的列表）靠这条才不会"滚外面那层"。
       与 ALG_WE_TICK 共用 delta 字段：Tick 是毫秒，Wheel 是格数。 */
    ALG_WE_WHEEL
} alg_widget_event;

typedef struct alg_widget_event_info {
    alg_canvas* canvas;       /* 仅 ALG_WE_PAINT 有效 */
    float       x, y;         /* 控件内局部坐标 */
    int32_t     key;          /* alg_key */
    int32_t     shift, ctrl, alt;
    float       delta;        /* ALG_WE_TICK 的帧间隔(ms) */
    /* 仅 ALG_WE_TEXT_INPUT 有效：这一批字符（UTF-8，NUL 结尾）。
       追加在结构体**末尾**并保持 struct_size 语义 —— 老调用方按旧结构体读前几个字段仍然正确，
       新字段只在收到 ALG_WE_TEXT_INPUT 时才被读。生命周期只到回调返回。 */
    const char* text_utf8;
} alg_widget_event_info;

/* 控件过程：返回非 0 表示"已处理"；ALG_WE_TICK 返回非 0 表示"还要下一帧" */
typedef int32_t (ALG_CALL *alg_widget_proc)(alg_widget* self, int32_t event,
                                            const alg_widget_event_info* info, void* user);

#define ALG_WCF_INTERACTIVE 0x1u   /* 参与鼠标命中 */
#define ALG_WCF_FOCUSABLE   0x2u   /* 可聚焦（Tab 导航 + 收键盘） */

typedef struct alg_widget_class {
    uint32_t        struct_size;      /* = sizeof(alg_widget_class) */
    const char*     class_name_utf8;
    uint32_t        user_data_size;   /* 每实例私有字节数（ExDUIR 的 cbObjextra） */
    uint32_t        flags;            /* ALG_WCF_* */
    int32_t         cursor;           /* alg_cursor */
    alg_widget_proc proc;
    void*           user;
} alg_widget_class;

ALG_API int32_t     ALG_CALL alg_widget_class_register(alg_engine* engine, const alg_widget_class* cls);
/* 注册过同名类之后，用类名创建实例（返回的句柄就是普通 alg_widget，所有通用 API 都能用） */
ALG_API alg_widget* ALG_CALL alg_widget_create_ex(alg_widget* parent, const char* class_name_utf8,
                                                 const alg_rect* rect);
/* 每实例私有数据（大小 = 类定义里的 user_data_size），自定义控件在这里放自己的状态 */
ALG_API void*       ALG_CALL alg_widget_user_data(alg_widget* widget);
/* ---- 控件树查询（v0.9 ③）----------------------------------------------
   为什么需要它：扩展控件（滚动区、布局容器、单选组）都得**看到自己的孩子**才能干活 ——
   滚动区要把孩子整体平移、布局容器要按规则摆孩子、单选组要知道同组有谁。
   没有这两个函数，这些东西只能靠 extras 里的全局表 + 自己记账，生命周期会很难管
   （引擎销毁、控件销毁都要手动同步）。返回的是普通 alg_widget 句柄，照样过句柄表校验。
   顺序 = 添加顺序；越界返回 NULL。 */
ALG_API int32_t     ALG_CALL alg_widget_child_count(alg_widget* widget);
ALG_API alg_widget* ALG_CALL alg_widget_child_at(alg_widget* widget, int32_t index);
/* 父控件；根控件（窗口的那一层）返回 NULL */
ALG_API alg_widget* ALG_CALL alg_widget_parent(alg_widget* widget);
/* 把孩子裁在自己的矩形内（圆角容器、滚动区用）。默认关闭：不裁时子控件可以画到外面
   （label 溢出、阴影这类"故意的越界"很常见，所以做成 opt-in 而不是默认行为） */
ALG_API void        ALG_CALL alg_widget_set_clip_children(alg_widget* widget, int clip);
ALG_API alg_rect    ALG_CALL alg_widget_get_bounds(alg_widget* widget);
ALG_API const char* ALG_CALL alg_widget_get_text(alg_widget* widget);
/* 让控件要下一帧（动画）—— 内部用平台定时器/select 超时驱动 */
ALG_API void        ALG_CALL alg_widget_request_frame(alg_widget* widget, float delay_ms);
/* 只失效该控件矩形（状态变化时用；由系统合并脏区，避免整窗重绘） */
ALG_API void        ALG_CALL alg_widget_invalidate(alg_widget* widget);

/* 图像句柄（不透明）。定义在下面的"图像资源"段，这里先声明：样式属性也能存图像 */
typedef struct alg_image alg_image;

/* ---- 命名样式属性（声明式样式层的落点）---------------------------------
   控件持有"名字 → 纯值（数/色/串/图像句柄）"的小表，色值可带状态维度。
   内置控件与扩展控件都按名字读自己的绘制参数，于是样式层不需要认识任何控件的 setter：
   写名字就行。这正是 XCGUI 那套"每个属性硬编码进 80 个函数"要避免的东西。

   写值返回 void，但**值没变时不会动版本号、也不会重绘**（内核自己做差异判断，
   不让调用方去记"改完要 InvalidateRect"—— ExDUIR 就把这件事留给了调用方）。

   **内核不做层叠**：查找顺序固定为「状态精确项 > 任意状态项 > 调用方给的 fallback」。
   "哪条规则赢"属于声明式层（选择器/特异性/伪类）的职责，内核只负责存与取。
   所以：只想覆盖某一状态就写该状态；想让某属性**所有状态同值**就用
   alg_widget_set_style_color_all（它会清掉该属性的按状态项）。 */
#define ALG_STYLE_ANY_STATE (-1)          /* 该值对所有状态生效；具体状态项优先 */
#define ALG_STYLE_BACKGROUND    "background-color"
#define ALG_STYLE_TEXT_COLOR    "color"
#define ALG_STYLE_BORDER_COLOR  "border-color"
#define ALG_STYLE_BORDER_RADIUS "border-radius"
#define ALG_STYLE_BORDER_WIDTH  "border-width"
#define ALG_STYLE_PADDING_X     "padding-x"
#define ALG_STYLE_PADDING_Y     "padding-y"
#define ALG_STYLE_GRADIENT_START "gradient-start"
#define ALG_STYLE_GRADIENT_END   "gradient-end"
#define ALG_STYLE_GRADIENT_AXIS  "gradient-axis"    /* 0 = 纵向，非 0 = 横向 */
#define ALG_STYLE_PRESS_OFFSET_X "press-offset-x"
#define ALG_STYLE_PRESS_OFFSET_Y "press-offset-y"
#define ALG_STYLE_FONT_SIZE      "font-size"
/* 图像属性：值可以是图像句柄（下面两个函数），声明式层会把 `background-image: @名字`
   解析成图像再写进来。支持它的控件：内置按钮暂未使用，extras 的图标/图片按钮用 */
#define ALG_STYLE_BACKGROUND_IMAGE "background-image"

ALG_API void ALG_CALL alg_widget_set_style_number(alg_widget* widget, const char* name_utf8,
                                                 float value, int32_t state);
ALG_API void ALG_CALL alg_widget_set_style_color(alg_widget* widget, const char* name_utf8,
                                                alg_color color, int32_t state);
/* 该属性所有状态同色：写"任意状态"项并清掉按状态项（内置控件的默认主题会预填 6 个状态，
   所以不加这一条时，"只写任意状态"会被状态项盖住 —— 这是确定的查找顺序，不是 bug） */
ALG_API void ALG_CALL alg_widget_set_style_color_all(alg_widget* widget, const char* name_utf8,
                                                     alg_color color);
ALG_API void ALG_CALL alg_widget_set_style_string(alg_widget* widget, const char* name_utf8,
                                                 const char* value_utf8, int32_t state);
/* 图像值：传 nullptr = 清掉该状态上的图像。取回时若句柄已失效（图像被销毁）返回 fallback，
   不会给出野指针 —— 这是"值只存句柄、不存指针"的直接好处 */
ALG_API void ALG_CALL alg_widget_set_style_image(alg_widget* widget, const char* name_utf8,
                                                alg_image* image, int32_t state);
ALG_API float ALG_CALL alg_widget_style_number(const alg_widget* widget, const char* name_utf8,
                                              float fallback, int32_t state);
ALG_API alg_color ALG_CALL alg_widget_style_color(const alg_widget* widget, const char* name_utf8,
                                                 alg_color fallback, int32_t state);
/* 返回的指针在下次改该属性前有效（内核里的字符串视图，不是调用方要释放的东西） */
ALG_API const char* ALG_CALL alg_widget_style_string(const alg_widget* widget,
                                                    const char* name_utf8,
                                                    const char* fallback_utf8, int32_t state);
/* 取图像值；句柄失效（图像已销毁）或该状态没设过 → 返回 fallback（通常是 nullptr） */
ALG_API alg_image* ALG_CALL alg_widget_style_image(const alg_widget* widget, const char* name_utf8,
                                                  alg_image* fallback, int32_t state);
/* 该属性在该状态下**是否被显式设置过**（精确判断，不做"任意状态"回退）。
   声明式层做"先比差异再写"时要用它区分"没设过"和"设成了同一个值"；
   需要回退语义的地方请直接用取值函数 + fallback —— 别用 has 去猜。
   （判据就是这条：has(name, HOVER) 在只设过任意状态时应当返回 0。） */
ALG_API int ALG_CALL alg_widget_style_has(const alg_widget* widget, const char* name_utf8,
                                          int32_t state);
/* 删掉某属性的全部状态项。换肤必须用它：新样式表里没有的规则要让旧值消失，
   否则上一套主题的值会残留（ExDUIR 是靠"换主题就重建控件"绕开的） */
ALG_API void ALG_CALL alg_widget_reset_style(alg_widget* widget, const char* name_utf8);
ALG_API void ALG_CALL alg_widget_clear_style(alg_widget* widget);
/* 版本号：每次真实变化 +1。样式层用它判断"要不要重新求值/是否发生战斗" */
ALG_API uint32_t ALG_CALL alg_widget_style_revision(const alg_widget* widget);

/* ---- 图像资源 ---------------------------------------------------------- */

/* 从文件加载（UTF-8 路径）。Windows/WIC 支持 PNG/JPEG/BMP/GIF；Linux/cairo 自带只有 PNG，
   能力差异用 alg_engine_backend_info 的 ALG_CAP_PNG / ALG_CAP_JPEG 查询 */
ALG_API alg_image*  ALG_CALL alg_image_load(alg_engine* engine, const char* path_utf8);
ALG_API alg_image*  ALG_CALL alg_image_load_memory(alg_engine* engine, const void* data, size_t size);
ALG_API void        ALG_CALL alg_image_destroy(alg_image* image);
ALG_API alg_size    ALG_CALL alg_image_size(alg_image* image);
/* 取控件所属引擎（自定义控件里加载图像需要它） */
ALG_API alg_engine* ALG_CALL alg_widget_engine(alg_widget* widget);

/* 图像绘制 */
ALG_API void ALG_CALL alg_canvas_draw_image(alg_canvas* canvas, alg_image* image,
                                           const alg_rect* dst, uint8_t opacity);
ALG_API void ALG_CALL alg_canvas_draw_image_rect(alg_canvas* canvas, alg_image* image,
                                                const alg_rect* dst, const alg_rect* src,
                                                uint8_t opacity);
/* 九宫格拉伸：四角不缩放、四边单向缩放、中心双向缩放。
   src 可为 NULL（用整张图）；给 src 就能对"精灵图里的某一格"做九宫格。
   实现在核外（拼 9 次 draw_image_rect），后端不必各写一遍 */
ALG_API void ALG_CALL alg_canvas_draw_image_nine(alg_canvas* canvas, alg_image* image,
                                                const alg_rect* dst, const alg_rect* src,
                                                float margin_left, float margin_top,
                                                float margin_right, float margin_bottom,
                                                uint8_t opacity);

/* ---- 缓动（自定义动画直接用；对应 ExDUIR 的 Easing 库） ---------------- */
ALG_API float ALG_CALL alg_easing_linear(float t);
ALG_API float ALG_CALL alg_easing_in_cubic(float t);
ALG_API float ALG_CALL alg_easing_out_cubic(float t);
ALG_API float ALG_CALL alg_easing_in_out_quad(float t);
ALG_API float ALG_CALL alg_easing_out_back(float t);

/* ---- 后端能力：把平台差异做成运行期数据，而不是散落的 #ifdef ---------- */
#define ALG_CAP_GPU         0x1u
#define ALG_CAP_COLOR_EMOJI 0x2u
#define ALG_CAP_TIMERS      0x4u   /* 支持动画帧调度 */
#define ALG_CAP_DPI_AWARE   0x8u
#define ALG_CAP_PNG         0x10u  /* 能解码 PNG */
#define ALG_CAP_JPEG        0x20u  /* 能解码 JPEG */

typedef struct alg_backend_info {
    uint32_t struct_size;      /* = sizeof(alg_backend_info) */
    char     name[64];         /* 形如 "direct2d-1.1 + directwrite + win32 + comctl32 v6" */
    uint32_t flags;            /* ALG_CAP_* */
} alg_backend_info;

ALG_API int32_t ALG_CALL alg_engine_backend_info(const alg_engine* engine, alg_backend_info* out_info);

/* ---- 线程与 DPI -------------------------------------------------------- */
/* 所有 UI 调用必须在创建引擎的那个线程上；跨线程请自行 PostMessage 回主线程 */
ALG_API uint32_t ALG_CALL alg_engine_thread_id(const alg_engine* engine);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_ALGUI_H */
