/* ============================================================================
 * AlGUI 扩展控件集合（可选模块）
 *
 * 存在的意义：证明"**不改内核也能加控件**"。
 * 这个头文件里的控件全部只用公共 C ABI 实现：
 *   alg_widget_class_register / alg_widget_create_ex / alg_widget_user_data /
 *   alg_widget_state / alg_canvas_* / alg_image_* / alg_easing_*
 * 内核（src/core、src/backend）一行都没动。
 *
 * 目前包含：
 *   algui.icon_button   图标 + 文本按钮（图标可左/右/上），状态调色板
 *   algui.image_button  状态图片按钮（对应 XCGUI 的五态图 + bStretch 九宫格）
 *   algui.edit_box      编辑框（字符输入 + 字符簇光标 + 密码掩码 + 占位文字 + 闪烁光标）
 * ==========================================================================*/
#ifndef ALGUI_EXTRAS_H
#define ALGUI_EXTRAS_H

#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_ICON_BUTTON  "algui.icon_button"
#define ALGUI_CLASS_IMAGE_BUTTON "algui.image_button"
#define ALGUI_CLASS_EDIT_BOX     "algui.edit_box"

/* 注册全部扩展控件类；返回注册成功的个数（引擎销毁前调用一次即可） */
ALG_API int32_t ALG_CALL algui_extras_register(alg_engine* engine);

/* ---- 图标按钮 ---------------------------------------------------------- */
typedef enum algui_icon_align {
    ALGUI_ICON_LEFT = 0,
    ALGUI_ICON_RIGHT = 1,
    ALGUI_ICON_TOP = 2
} algui_icon_align;

ALG_API void ALG_CALL algui_icon_button_set_icon(alg_widget* widget, alg_image* icon);
ALG_API void ALG_CALL algui_icon_button_set_icon_align(alg_widget* widget, int32_t align);
ALG_API void ALG_CALL algui_icon_button_set_icon_size(alg_widget* widget, float side);
ALG_API void ALG_CALL algui_icon_button_set_gap(alg_widget* widget, float gap);
ALG_API void ALG_CALL algui_icon_button_set_radius(alg_widget* widget, float radius);
ALG_API void ALG_CALL algui_icon_button_set_padding(alg_widget* widget, float padding_x);
/* 按状态设底色（state 见 alg_widget_state） */
ALG_API void ALG_CALL algui_icon_button_set_bg(alg_widget* widget, int32_t state, alg_color color);
ALG_API void ALG_CALL algui_icon_button_set_fg(alg_widget* widget, int32_t state, alg_color color);
/* 激活次数（点击/空格），便于测试断言 */
ALG_API int32_t ALG_CALL algui_icon_button_activations(alg_widget* widget);

/* ---- 状态图片按钮 ------------------------------------------------------ */
/* 五态图：一张横排精灵图（5 格）或每态一张图 */
ALG_API void ALG_CALL algui_image_button_set_image(alg_widget* widget, int32_t state, alg_image* image);
/* 一张横排精灵图里有几格（默认 1）；设成 5 就按状态取对应格 */
ALG_API void ALG_CALL algui_image_button_set_states_in_row(alg_widget* widget, int32_t count);
/* 九宫格边距（对应 XCGUI 的 bStretch）；全 0 则直接拉伸 */
ALG_API void ALG_CALL algui_image_button_set_nine_margins(alg_widget* widget, float left, float top,
                                                          float right, float bottom);
ALG_API void ALG_CALL algui_image_button_set_text_color(alg_widget* widget, alg_color normal,
                                                        alg_color disabled);
ALG_API int32_t ALG_CALL algui_image_button_activations(alg_widget* widget);

/* ---- 编辑框 ------------------------------------------------------------ */
/* 值就用控件**自己的文本**：alg_widget_get_text 拿到真实值、alg_widget_set_text 设初值。
   于是 JSON 文档里的 "text" 天然就是初值，不需要另发明一套 set_value/get_value
   （XCGUI 的 edit 是 SetText/GetText 两套并存，还分 UTF-8/宽字符版本）。
   密码模式下取回的**仍然是明文** —— 掩码只发生在绘制时。 */

/* 光标位置按**字符簇**计数（不是字节、也不是 wchar_t）：0 = 文本开头。
   "簇"= 用户眼里的一个字符：组合音标、变体选择符、ZWJ 连字、肤色修饰、旗帜都对。
   按 wchar_t 数格子会把非 BMP 的 emoji 劈成两半 —— 那正是 XCGUI 编辑框的老毛病。 */
ALG_API int32_t ALG_CALL algui_edit_box_caret(alg_widget* widget);
ALG_API void    ALG_CALL algui_edit_box_set_caret(alg_widget* widget, int32_t cluster_index);
/* 文本长度（按字符簇） */
ALG_API int32_t ALG_CALL algui_edit_box_length(alg_widget* widget);
/* 发生过多少次**真实修改**（插入/删除成功才算；测试断言用） */
ALG_API int32_t ALG_CALL algui_edit_box_edit_count(alg_widget* widget);
/* 光标当前是否画着（闪烁相位）。不是"有没有焦点" —— 那个用 alg_widget_get_state /
   ALG_WE_FOCUS_IN 判断。截图与自检要断言"光标这一刻在不在"时用它 */
ALG_API int32_t ALG_CALL algui_edit_box_caret_visible(alg_widget* widget);

/* 下面几个既是 setter，也是**样式属性名**：CSS 里照写同名属性即可
     edit { readonly: 1; password: 1; max-length: 20; placeholder: "请输入"; }
   这是"命名样式属性"设计的好处：控件的新属性不需要给样式层加任何映射代码。 */
#define ALGUI_STYLE_READONLY           "readonly"          /* 数字：非 0 = 只读 */
#define ALGUI_STYLE_PASSWORD           "password"          /* 数字：非 0 = 显示为掩码 */
#define ALGUI_STYLE_MAX_LENGTH         "max-length"        /* 数字：字符簇上限，<=0 = 不限 */
#define ALGUI_STYLE_PLACEHOLDER        "placeholder"       /* 串：文本为空时显示的提示 */
#define ALGUI_STYLE_PLACEHOLDER_COLOR  "placeholder-color" /* 色：提示文字颜色 */
#define ALGUI_STYLE_CARET_COLOR        "caret-color"       /* 色：光标颜色（缺省同文本色） */
#define ALGUI_STYLE_CARET_BLINK        "caret-blink"       /* 数字：闪烁半周期(ms)，0 = 常亮 */

ALG_API void ALG_CALL algui_edit_box_set_readonly(alg_widget* widget, int32_t readonly);
ALG_API void ALG_CALL algui_edit_box_set_password(alg_widget* widget, int32_t password);
ALG_API void ALG_CALL algui_edit_box_set_max_length(alg_widget* widget, int32_t clusters);
ALG_API void ALG_CALL algui_edit_box_set_placeholder(alg_widget* widget, const char* text_utf8);
/* 聚焦（等价于 alg_widget_set_focus；单独给一个是因为编辑框最常见的动作就是它） */
ALG_API void ALG_CALL algui_edit_box_focus(alg_widget* widget);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_EXTRAS_H */
