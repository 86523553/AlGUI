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
 * ==========================================================================*/
#ifndef ALGUI_EXTRAS_H
#define ALGUI_EXTRAS_H

#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_ICON_BUTTON  "algui.icon_button"
#define ALGUI_CLASS_IMAGE_BUTTON "algui.image_button"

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

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_EXTRAS_H */
