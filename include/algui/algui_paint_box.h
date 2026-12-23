/* AlGUI 扩展控件 · 通用自定义绘制画布（algui.paint_box）
 *
 * 为上层应用、动效微交互、数据可视化与脚本/语言绑定提供轻量自绘表面：
 *   - 控件自身按样式渲染背景/圆角边框，并将坐标系自动裁剪并平移至局部原点 (0, 0) 后回调 paint_fn；
 *   - 内置线程安全的指针状态快照（坐标、悬停、按下、按键掩码、滚轮增量），便于异步渲染线程安全读取；
 *   - 完整转发帧时钟（ALG_WE_TICK）与指针交互事件（按下/抬起/移动/离开/滚轮/双击/右键）。 */
#ifndef ALGUI_PAINT_BOX_H
#define ALGUI_PAINT_BOX_H

#include <algui/algui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_PAINT_BOX "algui.paint_box"

typedef enum algui_paint_box_pointer_event {
    ALGUI_PBOX_PTR_DOWN         = 1,
    ALGUI_PBOX_PTR_UP           = 2,
    ALGUI_PBOX_PTR_MOVE         = 3,
    ALGUI_PBOX_PTR_LEAVE        = 4,
    ALGUI_PBOX_PTR_WHEEL        = 5,
    ALGUI_PBOX_PTR_DOUBLE_CLICK = 6,
    ALGUI_PBOX_PTR_RIGHT_DOWN   = 7
} algui_paint_box_pointer_event;

typedef struct algui_paint_box_pointer_state {
    float    x;
    float    y;
    float    wheel_delta;
    uint32_t buttons;
    int32_t  pressed;
    int32_t  hovered;
} algui_paint_box_pointer_state;

typedef void (ALG_CALL *algui_paint_box_paint_fn)(alg_widget widget, alg_canvas* canvas,
                                                  float width, float height, void* user);
typedef int32_t (ALG_CALL *algui_paint_box_tick_fn)(alg_widget widget, float dt_ms, void* user);
typedef void (ALG_CALL *algui_paint_box_pointer_fn)(alg_widget widget, int32_t event_kind,
                                                    float x, float y, uint32_t buttons,
                                                    float wheel_delta, void* user);

ALG_API alg_widget ALG_CALL algui_paint_box_create(alg_widget parent, const alg_rect* rect);
ALG_API void ALG_CALL algui_paint_box_set_paint_cb(alg_widget widget,
                                                   algui_paint_box_paint_fn fn, void* user);
ALG_API void ALG_CALL algui_paint_box_set_tick_cb(alg_widget widget,
                                                  algui_paint_box_tick_fn fn, void* user);
ALG_API void ALG_CALL algui_paint_box_set_pointer_cb(alg_widget widget,
                                                     algui_paint_box_pointer_fn fn, void* user);
ALG_API void ALG_CALL algui_paint_box_set_event_cb(alg_widget widget, int32_t event_kind,
                                                   alg_click_fn fn, void* user);
ALG_API int32_t ALG_CALL algui_paint_box_pointer_state_get(alg_widget widget,
                                                           algui_paint_box_pointer_state* out_state);
ALG_API void ALG_CALL algui_paint_box_set_placeholder(alg_widget widget, const char* text_utf8);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_PAINT_BOX_H */
