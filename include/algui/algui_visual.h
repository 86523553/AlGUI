/* AlGUI 扩展控件 · 图片预览、进度环与折线图 */
#ifndef ALGUI_VISUAL_H
#define ALGUI_VISUAL_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 图片预览（algui.image_view）。支持单图和幻灯片模式。 */
#define ALGUI_CLASS_IMAGE_VIEW "algui.image_view"

/* 缩放模式（数与枚举同值，便于声明式层用数字写） */
#define ALGUI_IMAGE_FIT_NONE    0   /* 原尺寸居中（超出就裁掉） */
#define ALGUI_IMAGE_FIT_CONTAIN 1   /* 等比缩放到装得下（缺省；不裁、可能留白） */
#define ALGUI_IMAGE_FIT_COVER   2   /* 等比缩放到铺满（会裁掉超出部分） */
#define ALGUI_IMAGE_FIT_STRETCH 3   /* 非等比拉伸铺满（会变形） */

/* 数：缩放模式（`ALGUI_IMAGE_FIT_*`，缺省 1 = contain） */
#define ALGUI_STYLE_IMAGE_FIT       "image-fit"
/* 色：留白处的底（缺省 a=0 = 不画，露出宿主底） */
#define ALGUI_STYLE_IMAGE_BG        "image-bg"
/* 色：单图模式下的边框（缺省 a=0 不画） */
#define ALGUI_STYLE_IMAGE_BORDER    "image-border"
/* 数：1 = 幻灯片模式下显示左右箭头（缺省 1） */
#define ALGUI_STYLE_IMAGE_ARROWS    "image-arrows"
/* 数：1 = 幻灯片模式下显示底部圆点（缺省 1） */
#define ALGUI_STYLE_IMAGE_DOTS      "image-dots"
/* 色：圆点/箭头的未选中态与选中态 */
#define ALGUI_STYLE_IMAGE_MARK      "image-mark"
#define ALGUI_STYLE_IMAGE_MARK_ON   "image-mark-on"

/* 创建。`rect` 就是显示区。 */
ALG_API alg_widget ALG_CALL algui_image_view_create(alg_widget parent, const alg_rect* rect);

/* 设置单张图像，传入 0 清空。控件借用图像句柄，调用方应在停止使用后调用 alg_image_destroy 释放图像。 */
ALG_API void       ALG_CALL algui_image_view_set(alg_widget widget, alg_image image);
ALG_API alg_image ALG_CALL algui_image_view_image(alg_widget widget);

/* set_images 在 n 大于 0 时切换到幻灯片模式，图像仍由调用方管理。
   set 切回单图模式，set_images(NULL, 0) 清空图像并切回单图模式。 */
ALG_API int32_t ALG_CALL algui_image_view_set_images(alg_widget widget, alg_image const* images,
                                                     int32_t n);
ALG_API int32_t ALG_CALL algui_image_view_count(alg_widget widget);
ALG_API int32_t ALG_CALL algui_image_view_index(alg_widget widget);
/* 切到第 i 张（越界 = 空操作）。程序化切换不发回调（与选择夹/分段控件同一条约定）。 */
ALG_API void    ALG_CALL algui_image_view_set_index(alg_widget widget, int32_t index);
/* 循环切换上一张和下一张，触发翻页回调。 */
ALG_API void    ALG_CALL algui_image_view_next(alg_widget widget);
ALG_API void    ALG_CALL algui_image_view_prev(alg_widget widget);

/* 几何（绘制与命中共用同一处）
 * 当前图实际画在哪（窗口坐标）。返回 1 = 有图且算得出矩形；0 = 没图 / 控件太小。 */
ALG_API int32_t ALG_CALL algui_image_view_image_rect(alg_widget widget, alg_rect* out_rect);
/* 查询第 i 个指示点的窗口坐标矩形。单图模式或索引越界时返回 0。 */
ALG_API int32_t ALG_CALL algui_image_view_dot_rect(alg_widget widget, int32_t index,
                                                   alg_rect* out_rect);
/* 左右箭头的矩形（窗口坐标）；`which`：0 = 左、1 = 右。 */
ALG_API int32_t ALG_CALL algui_image_view_arrow_rect(alg_widget widget, int32_t which,
                                                     alg_rect* out_rect);
/* 命中测试：这个坐标（窗口坐标）落在哪个可点件上。
 * 返回：`>= 0` = 第 i 个圆点；-2 = 左箭头；-3 = 右箭头；-1 = 都不是。 */
ALG_API int32_t ALG_CALL algui_image_view_hit(alg_widget widget, float x, float y);

/* 用户翻页了（点箭头 / 点圆点 / ←→ 键）。程序化 set_index 不触发。 */
typedef void (ALG_CALL *algui_image_view_change_fn)(alg_widget widget, int32_t index, void* user);
ALG_API void ALG_CALL algui_image_view_on_change(alg_widget widget, algui_image_view_change_fn fn,
                                                 void* user);

/* 环形进度（algui.circle_progress）和折线图（algui.line_chart）。环形进度从正上方开始顺时针绘制，角度为 360 * value / range。 */
#define ALGUI_CLASS_CIRCLE_PROGRESS "algui.circle_progress"
#define ALGUI_CLASS_LINE_CHART      "algui.line_chart"

/* 环形进度：纯展示（不参与命中、不聚焦，与进度条同处置） */
#define ALGUI_STYLE_CIRCLE_THICKNESS "circle-thickness" /* 数：环厚（缺省 = 短边/4） */
#define ALGUI_STYLE_CIRCLE_TRACK     "circle-track"     /* 色：轨道（整圈底） */
#define ALGUI_STYLE_CIRCLE_FILL      "circle-fill"      /* 色：进度色 */
#define ALGUI_STYLE_CIRCLE_TEXT      "circle-text"      /* 色：中心文字 */
/* 中心文字字号，默认 13，覆盖控件的 font-size。字体族、字重和斜体仍沿用控件样式。 */
#define ALGUI_STYLE_CIRCLE_TEXT_SIZE "circle-text-size"

ALG_API alg_widget ALG_CALL algui_circle_progress_create(alg_widget parent,
                                                          const alg_rect* rect);
/* 设/取当前值。值会被夹到 0..range（画的时候按比例，不改存储值）。 */
ALG_API void  ALG_CALL algui_circle_progress_set(alg_widget widget, float value);
ALG_API float ALG_CALL algui_circle_progress_value(alg_widget widget);
/* 满值（<=0 视为 1，避免除零）。缺省 100（中心文字按百分比显示）。 */
ALG_API void  ALG_CALL algui_circle_progress_set_range(alg_widget widget, float range);
ALG_API float ALG_CALL algui_circle_progress_range(alg_widget widget);
/* 值变化后调用一次。 */
typedef void (ALG_CALL *algui_circle_progress_value_fn)(alg_widget widget, float value,
                                                        void* user);
ALG_API void ALG_CALL algui_circle_progress_on_change(alg_widget widget,
                                                      algui_circle_progress_value_fn fn,
                                                      void* user);

/* 折线图接收 float 数组，最多显示前 256 个数据点。 */
#define ALGUI_STYLE_LINE_COLOR "line-color"   /* 色：折线 */
#define ALGUI_STYLE_LINE_FILL  "line-fill"    /* 色：折线下的填充（a=0 = 不填） */
#define ALGUI_STYLE_LINE_GRID  "line-grid"    /* 色：横向网格（4 条；a=0 = 不画） */
#define ALGUI_STYLE_LINE_WIDTH "line-width"   /* 数：线宽（缺省 2） */

ALG_API alg_widget ALG_CALL algui_line_chart_create(alg_widget parent, const alg_rect* rect);
/* 设置数据并返回实际接受的点数。values 为 NULL 或 n 非正时清空并返回 0。 */
ALG_API int32_t ALG_CALL algui_line_chart_set_values(alg_widget widget, const float* values,
                                                     int32_t n);
ALG_API int32_t ALG_CALL algui_line_chart_count(alg_widget widget);
ALG_API float   ALG_CALL algui_line_chart_at(alg_widget widget, int32_t index);
/* 值域（y 轴上下界；缺省 0..100）。`vmax == vmin` 时按 1 处理（避免除零）。 */
ALG_API void  ALG_CALL algui_line_chart_set_range(alg_widget widget, float vmin, float vmax);
ALG_API float ALG_CALL algui_line_chart_min(alg_widget widget);
ALG_API float ALG_CALL algui_line_chart_max(alg_widget widget);
/* 是否画数据点（缺省 1） */
ALG_API void    ALG_CALL algui_line_chart_set_show_points(alg_widget widget, int32_t show);
ALG_API int32_t ALG_CALL algui_line_chart_show_points(alg_widget widget);
/* 返回第 index 个数据点的窗口坐标。 */
ALG_API int32_t ALG_CALL algui_line_chart_point_xy(alg_widget widget, int32_t index,
                                                   float* out_x, float* out_y);
typedef void (ALG_CALL *algui_line_chart_change_fn)(alg_widget widget, int32_t count, void* user);
ALG_API void ALG_CALL algui_line_chart_on_change(alg_widget widget, algui_line_chart_change_fn fn,
                                                 void* user);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_VISUAL_H */
