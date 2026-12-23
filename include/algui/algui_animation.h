/* AlGUI 扩展控件 · 动画、遮罩、通知与分段选择 */
#ifndef ALGUI_ANIMATION_H
#define ALGUI_ANIMATION_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 动画控件使用 ALG_WE_TICK 逐帧更新。 */
#define ALGUI_CLASS_SPINNER   "algui.spinner"
#define ALGUI_CLASS_TOAST     "algui.toast"
#define ALGUI_CLASS_OVERLAY   "algui.overlay"
#define ALGUI_CLASS_SEGMENTED "algui.segmented"

/* 转圈（algui.spinner）：纯展示，不参与命中 */
#define ALGUI_STYLE_SPINNER_COLOR   "spinner-color"    /* 色：点色 */
#define ALGUI_STYLE_SPINNER_SPEED   "spinner-speed"    /* 数：每秒转多少圈，默认 1.1 */
#define ALGUI_STYLE_SPINNER_DOTS    "spinner-dots"     /* 数：一共几个点，默认 8 */
#define ALGUI_STYLE_SPINNER_RUNNING "spinner-running"  /* 数：0 = 停（停下来就不再要帧） */

/* 浮动提示（algui.toast）。使用控件文本作为提示内容，到期自动销毁。 */
#define ALGUI_STYLE_TOAST_DURATION "toast-duration"    /* 数：停留多少毫秒，默认 2600 */
#define ALGUI_STYLE_TOAST_ANIM     "toast-anim"        /* 数：淡入/淡出多少毫秒，默认 200 */
/* 在 parent 右下角显示提示，已有提示向上堆叠。成功返回新控件，失败返回 0。
   kind 决定默认底色。0 为信息，1 为成功，2 为警告，3 为错误，可用样式覆盖。 */
ALG_API alg_widget ALG_CALL algui_toast_show(alg_widget parent, const char* text_utf8,
                                              int32_t kind);
/* 立即开始淡出，关闭回调仅触发一次。 */
ALG_API void ALG_CALL algui_toast_dismiss(alg_widget widget);
typedef void (ALG_CALL *algui_toast_close_fn)(alg_widget widget, void* user);
/* 开始淡出时调用一次。回调期间控件句柄仍然有效。 */
ALG_API void ALG_CALL algui_toast_on_close(alg_widget widget, algui_toast_close_fn fn, void* user);
/* 尚未销毁的浮动提示数量。 */
ALG_API int32_t ALG_CALL algui_toast_count(alg_widget parent);

/* 遮罩（algui.overlay）绘制半透明背景，居中排列子控件并拦截点击。 */
#define ALGUI_STYLE_OVERLAY_MASK "overlay-mask"        /* 色：遮罩色（含 alpha） */

/* 分段选择（algui.segmented）。各段等宽且互斥，切换时选中指示器平滑移动。 */
#define ALGUI_STYLE_SEGMENT_PILL        "segment-pill"          /* 色：选中项的底 */
#define ALGUI_STYLE_SEGMENT_TEXT        "segment-text"          /* 色：未选中文字 */
#define ALGUI_STYLE_SEGMENT_TEXT_ACTIVE "segment-text-active"   /* 色：选中文字 */
#define ALGUI_STYLE_SEGMENT_PAD         "segment-pad"           /* 数：内边距，默认 3 */
ALG_API int32_t ALG_CALL algui_segmented_add(alg_widget widget, const char* text_utf8);
ALG_API int32_t ALG_CALL algui_segmented_selected(alg_widget widget);
ALG_API void    ALG_CALL algui_segmented_set_selected(alg_widget widget, int32_t index);
ALG_API int32_t ALG_CALL algui_segmented_count(alg_widget widget);
typedef void (ALG_CALL *algui_segmented_change_fn)(alg_widget widget, int32_t index, void* user);
ALG_API void    ALG_CALL algui_segmented_on_change(alg_widget widget,
                                                   algui_segmented_change_fn fn, void* user);
/* 选中指示器滑动时长，默认 180 毫秒，0 表示立即切换。 */
ALG_API void    ALG_CALL algui_segmented_set_anim_ms(alg_widget widget, float ms);
/* 当前动画进度，范围 0 至 1，1 表示已结束。 */
ALG_API float   ALG_CALL algui_segmented_anim(alg_widget widget);
/* 第 index 段的窗口坐标矩形。越界返回 0。 */
ALG_API int32_t ALG_CALL algui_segmented_segment_rect(alg_widget widget, int32_t index,
                                                      alg_rect* out_rect);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_ANIMATION_H */
