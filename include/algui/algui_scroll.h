/* AlGUI 扩展控件 · 滚动条与滚动容器 */
#ifndef ALGUI_SCROLL_H
#define ALGUI_SCROLL_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_SCROLL_VIEW  "algui.scroll_view"

#define ALGUI_STYLE_SCROLL_STEP     "scroll-step"      /* 数：滚轮一格滚多少像素，默认 48 */
#define ALGUI_STYLE_SCROLLBAR_WIDTH "scrollbar-width"  /* 数：滚动条宽度，默认 4；0 = 不画 */
#define ALGUI_STYLE_SCROLLBAR_COLOR "scrollbar-color"  /* 色：滚动条颜色 */
/* 滚动条显示策略，取值为 ALGUI_SCROLLBAR_*。 */
#define ALGUI_STYLE_SCROLLBAR_MODE  "scrollbar-mode"
#define ALGUI_SCROLLBAR_AUTO   0   /* 悬停/滚动时出现，静止约 800ms 后淡出（默认之外的推荐档） */
#define ALGUI_SCROLLBAR_ALWAYS 1   /* 内容超出视口时始终显示，默认值。 */
#define ALGUI_SCROLLBAR_NEVER  2   /* 不画、也不参与命中（= 要隐藏就用它） */

/* 查询滚动条当前动画状态。vertical 非零表示竖向滚动条。调用前须填写 out->struct_size。
   列表视图与滚动区均可查询。 */
typedef struct alg_scrollbar_state {
    uint32_t struct_size;
    float    thickness;   /* 当前粗细（含悬停放大后的动画值） */
    float    alpha;       /* 0..1：AUTO 模式淡出的结果；其它模式恒为 1 */
    int32_t  visible;     /* 0 表示当前不可见，包括禁止显示、内容未溢出和已淡出。 */
    int32_t  arrows;      /* 非 0 = 两端有箭头按钮（条够粗时才出现） */
    alg_rect track;       /* 轨道（窗口坐标，与 column_rect / row_rect 同一套） */
    alg_rect thumb;       /* 滑块（窗口坐标） */
} alg_scrollbar_state;
ALG_API int ALG_CALL algui_scrollbar_state(alg_widget widget, int vertical,
                                           alg_scrollbar_state* out);

/* 滚动条（独立控件或宿主内的滚动条句柄） */
#define ALGUI_CLASS_SCROLLBAR "algui.scrollbar"
#define ALGUI_SCROLLBAR_TRACK 0
#define ALGUI_SCROLLBAR_THUMB 1
#define ALGUI_SCROLLBAR_DECREMENT 2
#define ALGUI_SCROLLBAR_INCREMENT 3
#define ALGUI_SCROLLBAR_BACKGROUND 4
/* 各部件支持 ALG_STATE_*，图片按部件矩形拉伸。箭头图片替换默认箭头。 */
#define ALGUI_STYLE_SCROLLBAR_TRACK_IMAGE "scrollbar-track-image"
#define ALGUI_STYLE_SCROLLBAR_THUMB_IMAGE "scrollbar-thumb-image"
#define ALGUI_STYLE_SCROLLBAR_DECREMENT_IMAGE "scrollbar-decrement-image"
#define ALGUI_STYLE_SCROLLBAR_INCREMENT_IMAGE "scrollbar-increment-image"
/* 整条底色、底图使用 ALG_STYLE_BACKGROUND / ALG_STYLE_BACKGROUND_IMAGE。 */
#define ALGUI_STYLE_SCROLLBAR_TRACK_COLOR "scrollbar-track-color"
#define ALGUI_STYLE_SCROLLBAR_THUMB_COLOR "scrollbar-thumb-color"
#define ALGUI_STYLE_SCROLLBAR_ARROW_COLOR "scrollbar-arrow-color"
#define ALGUI_STYLE_SCROLLBAR_ARROW_BACKGROUND "scrollbar-arrow-background"
#define ALGUI_STYLE_SCROLLBAR_RADIUS "scrollbar-radius"

/* 返回宿主管理的借用句柄。支持 ScrollView、ListView、Tree、EditBox 和 Console
   及 CodeEditor 各自绘制的轴。允许设置样式和绘制回调，位置与布局仍由宿主管理。
   在构建或输入回调中获取。句柄由宿主管理，调用方不可销毁或移动它。 */
ALG_API alg_widget ALG_CALL algui_scrollbar_from_host(alg_widget host, int vertical);
/* 以下设置独立滚动条。默认竖向，位置范围 [0, maximum]，page 是可视内容长度。 */
ALG_API void ALG_CALL algui_scrollbar_set_vertical(alg_widget bar, int vertical);
ALG_API void ALG_CALL algui_scrollbar_set_range(alg_widget bar, float maximum, float page,
                                                float step);
ALG_API void ALG_CALL algui_scrollbar_set_value(alg_widget bar, float value);
ALG_API float ALG_CALL algui_scrollbar_value(alg_widget bar);
typedef void (ALG_CALL *algui_scrollbar_change_fn)(alg_widget bar, float value, void* user);
ALG_API void ALG_CALL algui_scrollbar_on_change(alg_widget bar, algui_scrollbar_change_fn fn,
                                                void* user);
/* bounds 是 Canvas 坐标，state 是 ALG_STATE_*。返回非零替换该部件的绘制。
   rect 在回调期有效。fn=NULL 恢复默认绘制。回调只用于绘制。 */
typedef int32_t (ALG_CALL *algui_scrollbar_draw_fn)(alg_widget bar, alg_canvas* canvas,
    int32_t part, const alg_rect* bounds, int32_t state, float opacity, void* user);
ALG_API void ALG_CALL algui_scrollbar_on_draw(alg_widget bar, algui_scrollbar_draw_fn fn,
                                              void* user);

/* 滚动区（algui.scroll_view）按窗口坐标摆放子控件，负责平移、裁剪和绘制滚动条。
   布局移动滚动区时，已有子控件跟随移动。请按滚动区实际矩形设置新增子控件的位置。
   指针下的子控件优先处理滚轮事件。滚动区已到边界且继续向外滚动时返回 0，交由父控件处理。 */
ALG_API float ALG_CALL algui_scroll_view_offset(alg_widget widget);
ALG_API void  ALG_CALL algui_scroll_view_set_offset(alg_widget widget, float offset);
/* 内容高度默认取所有子控件的最大下边界，可用 content-height 覆盖。 */
ALG_API float ALG_CALL algui_scroll_view_content_height(alg_widget widget);
/* 将指定子控件滚入可视区。发生滚动时返回非零值。 */
ALG_API int   ALG_CALL algui_scroll_view_scroll_to(alg_widget widget, alg_widget child);
/* 内容高度用样式属性覆盖（<=0 表示"按孩子算"） */
#define ALGUI_STYLE_CONTENT_HEIGHT  "content-height"

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_SCROLL_H */
