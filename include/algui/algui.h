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
typedef struct alg_color { uint8_t r, g, b, a; } alg_color;   /* RGBA，非预乘 */

typedef enum alg_widget_kind {
    ALG_WIDGET_CONTAINER = 0,
    ALG_WIDGET_LABEL     = 1,
    ALG_WIDGET_BUTTON    = 2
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
    ALG_KEY_DOWN   = 8
} alg_key;

/* ---- 描述结构体（首字段 struct_size 用于版本演进） --------------------- */
typedef struct alg_engine_desc {
    uint32_t    struct_size;        /* = sizeof(alg_engine_desc) */
    const char* default_font_utf8;  /* 可为 NULL → "Microsoft YaHei UI" */
    float       default_font_size;  /* <=0 → 14.0 */
} alg_engine_desc;

#define ALG_WINDOW_RESIZABLE 0x1u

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
ALG_API void ALG_CALL alg_widget_set_text_wrap(alg_widget* widget, int wrap);
ALG_API void ALG_CALL alg_widget_set_text_align(alg_widget* widget, alg_halign h, alg_valign v);
ALG_API int  ALG_CALL alg_widget_kind_of(const alg_widget* widget);   /* alg_widget_kind，非法句柄返回 -1 */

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

/* ---- 测试钩子：注入按键（用于无头验证 Tab/空格 激活路径） -------------- */
ALG_API void ALG_CALL alg_window_inject_key(alg_window* window, alg_key key, int shift);

/* ---- 线程与 DPI -------------------------------------------------------- */
/* 所有 UI 调用必须在创建引擎的那个线程上；跨线程请自行 PostMessage 回主线程 */
ALG_API uint32_t ALG_CALL alg_engine_thread_id(const alg_engine* engine);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_ALGUI_H */
