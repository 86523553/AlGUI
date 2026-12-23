/* AlGUI 扩展控件 · 按钮、开关、进度条、滑块、分组框和链接 */
#ifndef ALGUI_BUTTONS_H
#define ALGUI_BUTTONS_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALGUI_CLASS_ICON_BUTTON  "algui.icon_button"
#define ALGUI_CLASS_IMAGE_BUTTON "algui.image_button"

#define ALGUI_CLASS_CHECK_BOX    "algui.check_box"
#define ALGUI_CLASS_SWITCH       "algui.switch"
#define ALGUI_CLASS_PROGRESS_BAR "algui.progress_bar"
#define ALGUI_CLASS_SLIDER       "algui.slider"
#define ALGUI_CLASS_GROUP_BOX    "algui.group_box"

/* 图标按钮 */
typedef enum algui_icon_align {
    ALGUI_ICON_LEFT = 0,
    ALGUI_ICON_RIGHT = 1,
    ALGUI_ICON_TOP = 2
} algui_icon_align;

ALG_API void ALG_CALL algui_icon_button_set_icon(alg_widget widget, alg_image icon);
ALG_API void ALG_CALL algui_icon_button_set_icon_align(alg_widget widget, int32_t align);
ALG_API void ALG_CALL algui_icon_button_set_icon_size(alg_widget widget, float side);
ALG_API void ALG_CALL algui_icon_button_set_gap(alg_widget widget, float gap);
ALG_API void ALG_CALL algui_icon_button_set_radius(alg_widget widget, float radius);
ALG_API void ALG_CALL algui_icon_button_set_padding(alg_widget widget, float padding_x);
/* 按状态设底色（state 见 alg_widget_state） */
ALG_API void ALG_CALL algui_icon_button_set_bg(alg_widget widget, int32_t state, alg_color color);
ALG_API void ALG_CALL algui_icon_button_set_fg(alg_widget widget, int32_t state, alg_color color);
/* 通过点击或空格键激活的次数。 */
ALG_API int32_t ALG_CALL algui_icon_button_activations(alg_widget widget);

/* 状态图片按钮。可使用横排的多帧图片，也可以为每个状态分别设置图片。
   支持拉伸、平铺和九宫格。自动模式下设置了九宫格边距时按九宫格绘制，否则拉伸。 */
/* 取图方式，默认为自动。 */
typedef enum algui_image_mode {
    ALGUI_IMAGE_AUTO    = 0, /* 自动：设了九宫边距走九宫，否则拉伸（零初始化的默认值） */
    ALGUI_IMAGE_STRETCH = 1, /* 直接拉伸铺满（最简单；圆角会被拉变形） */
    ALGUI_IMAGE_NINE    = 2, /* 九宫格：四角不拉伸、四边单向、中心双向 */
    ALGUI_IMAGE_TILE    = 3  /* 平铺：按源图原始尺寸重复（纹理/条纹按钮） */
} algui_image_mode;

/* 每态一张图（states_in_row == 1 时按状态选图） */
ALG_API void ALG_CALL algui_image_button_set_image(alg_widget widget, int32_t state, alg_image image);
/* 一张横排精灵图里有几格（默认 1）；设成 5 就按状态取对应格 */
ALG_API void ALG_CALL algui_image_button_set_states_in_row(alg_widget widget, int32_t count);
/* 取图方式；不调用则按"设了九宫边距就是九宫，否则拉伸"自动判定 */
ALG_API void ALG_CALL algui_image_button_set_mode(alg_widget widget, int32_t mode);
/* 九宫格边距；全 0 则视为未设置 */
ALG_API void ALG_CALL algui_image_button_set_nine_margins(alg_widget widget, float left, float top,
                                                          float right, float bottom);
ALG_API void ALG_CALL algui_image_button_set_text_color(alg_widget widget, alg_color normal,
                                                        alg_color disabled);
ALG_API int32_t ALG_CALL algui_image_button_activations(alg_widget widget);
/* 只读状态查询 */
/* 某状态实际取第几格（0 基）。精灵图模式下 = 状态索引；每态一图模式下 = 恒为 0 */
ALG_API int32_t ALG_CALL algui_image_button_cell_for_state(alg_widget widget, int32_t state);
/* 返回指定状态实际使用的图像。依次查找样式 background-image、set_image 指定的状态图和常态图。 */
ALG_API alg_image ALG_CALL algui_image_button_image_for_state(alg_widget widget, int32_t state);
/* 当前生效的取图方式（未显式设置时返回自动判定结果） */
ALG_API int32_t ALG_CALL algui_image_button_mode(alg_widget widget);

/* 复选框、开关、进度条、滑块和分组框。
   勾选状态保存在 checked 中，进度和滑块值分别使用 progress 和 slider-value 属性。
   CSS 示例
   check_box { check-color: #FFF; indicator-size: 18; check-side: 0; }
   switch:checked { background-color: #2E8660; }
   progress_bar { progress: 0.6; progress-color: #3E82D6; }
   slider { slider-min: 0; slider-max: 100; slider-value: 40; slider-step: 5; } */
#define ALGUI_STYLE_CHECK_SIDE       "check-side"        /* 数字：0 = 方框在左（默认），非 0 = 在右 */
#define ALGUI_STYLE_CHECK_COLOR      "check-color"       /* 色：勾号颜色 */
#define ALGUI_STYLE_INDICATOR_SIZE   "indicator-size"    /* 数字：方框边长，<=0 由控件高度算 */
#define ALGUI_STYLE_THUMB_COLOR      "thumb-color"       /* 色：开关/滑块的手柄色 */
#define ALGUI_STYLE_THUMB_SIZE       "thumb-size"        /* 数字：滑块手柄直径，<=0 取控件高度 */
#define ALGUI_STYLE_SWITCH_DURATION  "switch-duration"   /* 数字：开关动画时长(ms)，默认 160 */
#define ALGUI_STYLE_SWITCH_VARIANT   "switch-variant"    /* 数字：0 = 默认胶囊，1 = 日夜切换（太阳↔月牙） */
#define ALGUI_STYLE_PROGRESS         "progress"          /* 数字：0..1 */
#define ALGUI_STYLE_PROGRESS_COLOR   "progress-color"    /* 色：已完成部分（进度条/滑块共用） */
#define ALGUI_STYLE_PROGRESS_TEXT    "progress-text"     /* 数字：非 0 显示百分比（默认显示） */
#define ALGUI_STYLE_SLIDER_MIN       "slider-min"
#define ALGUI_STYLE_SLIDER_MAX       "slider-max"
#define ALGUI_STYLE_SLIDER_VALUE     "slider-value"
#define ALGUI_STYLE_SLIDER_STEP      "slider-step"       /* 数字：键盘每次调整量 */
#define ALGUI_STYLE_TRACK_THICKNESS  "track-thickness"   /* 数字：轨道粗细，默认 6 */
#define ALGUI_STYLE_ORIENTATION      "orientation"       /* 数字：0 = 横向（默认），非 0 = 竖向 */
#define ALGUI_STYLE_FOCUS_RING       "focus-ring"        /* 数字：非 0 画焦点环（滑块/默认画） */

/* 复选框 */
ALG_API void    ALG_CALL algui_check_box_set_checked(alg_widget widget, int32_t checked);
ALG_API int32_t ALG_CALL algui_check_box_is_checked(alg_widget widget);

/* 单选钮（algui.radio）默认按直接父容器分组。调用 algui_radio_set_group 指定相同的非零组号可跨容器分组。
   同组只能选中一项。再次点击已选项不会取消选中，程序可将 checked 设为 0 清除选择。
   方向键在组内移动焦点并选中目标。Tab 依次访问各个可聚焦的单选钮。 */
#define ALGUI_CLASS_RADIO "algui.radio"
/* 读写选中状态。设为 1 时取消同组其他项的选择，设为 0 时允许整组无选中项。 */
ALG_API int32_t ALG_CALL algui_radio_checked(alg_widget widget);
ALG_API void    ALG_CALL algui_radio_set_checked(alg_widget widget, int32_t checked);
/* 组号默认 0，按直接父容器分组。非零组号相同的单选钮互斥，可跨父容器。 */
ALG_API void    ALG_CALL algui_radio_set_group(alg_widget widget, int32_t group);
ALG_API int32_t ALG_CALL algui_radio_group(alg_widget widget);
/* 鼠标、空格、回车或方向键改变选中状态时触发。
   点击已选中的按钮仍触发 click，不触发选中变化。调用 algui_radio_set_checked 不触发此回调。 */
typedef void (ALG_CALL *algui_radio_change_fn)(alg_widget widget, int32_t checked, void* user);
ALG_API void    ALG_CALL algui_radio_on_change(alg_widget widget, algui_radio_change_fn fn,
                                               void* user);
/* 单选钮复用复选框那三个"指示器"属性（不新增样式名，它们本来就是同一件事）：
   `indicator-size`（直径）、`check-side`（1 = 圆点画右边）、`check-color`（选中时的圆点色），
   圈线用 `border-color` / `border-width`，禁用与悬停自动走状态槽。 */

/* 开关 */
typedef enum algui_switch_variant {
    ALGUI_SWITCH_DEFAULT   = 0,  /* 标准扁平胶囊开关 */
    ALGUI_SWITCH_DAY_NIGHT = 1   /* 日夜主题切换开关（off=白天太阳光芒, on=夜晚日食新月+星点） */
} algui_switch_variant;

ALG_API void    ALG_CALL algui_switch_set_on(alg_widget widget, int32_t on);
ALG_API int32_t ALG_CALL algui_switch_is_on(alg_widget widget);
/* 开关动画的当前进度，0 表示完全关闭，1 表示完全开启。 */
ALG_API float   ALG_CALL algui_switch_anim(alg_widget widget);
/* 设置/查询开关视觉形态（ALGUI_SWITCH_DEFAULT / ALGUI_SWITCH_DAY_NIGHT）。 */
ALG_API void    ALG_CALL algui_switch_set_variant(alg_widget widget, int32_t variant);
ALG_API int32_t ALG_CALL algui_switch_variant_of(alg_widget widget);
/* 立即同步开关逻辑态与视觉进度（不播放过渡动画，用于初始化同步）。 */
ALG_API void    ALG_CALL algui_switch_snap_on(alg_widget widget, int32_t on);

/* 进度条（纯展示：不参与命中、不聚焦） */
ALG_API void  ALG_CALL algui_progress_bar_set_progress(alg_widget widget, float progress);  /* 0..1 */
ALG_API float ALG_CALL algui_progress_bar_progress(alg_widget widget);

/* 滑块 */
/* 值变化时调用。拖动过程中可连续触发，值保持不变时不触发。 */
typedef void (ALG_CALL *algui_slider_change_fn)(alg_widget widget, float value, void* user);
ALG_API void  ALG_CALL algui_slider_set_value(alg_widget widget, float value);
ALG_API float ALG_CALL algui_slider_value(alg_widget widget);
/* 设区间（会把手柄夹回区间内；max <= min 时整个调用被忽略） */
ALG_API void  ALG_CALL algui_slider_set_range(alg_widget widget, float min_value, float max_value);
ALG_API void  ALG_CALL algui_slider_on_change(alg_widget widget, algui_slider_change_fn fn,
                                              void* user);

/* 分组框 */
/* 用 alg_widget_set_text 设置标题，子控件直接添加到分组框内。 */

/* 超链接标签（algui.hyperlink）支持在单行文本中插入多个 <a href="URL">显示文本</a>。
   各链接分别管理焦点、可用状态和访问状态。悬停在链接文字上时显示手形光标。
   Tab 切换链接，Enter 激活。hyperlink-auto-visited 控制是否自动标为已访问。
   文本过长时显示省略号，不自动换行。 */
#define ALGUI_CLASS_HYPERLINK    "algui.hyperlink"

/* 色：链接的常态文字色（默认 #2E6ED0） */
#define ALGUI_STYLE_HYPERLINK_COLOR        "hyperlink-color"
/* 色：悬停在这个链接上时的文字色（默认 #5A9BEA） */
#define ALGUI_STYLE_HYPERLINK_HOVER_COLOR  "hyperlink-hover-color"
/* 色：访问过之后的文字色（默认 #7A5AC8） */
#define ALGUI_STYLE_HYPERLINK_VISITED_COLOR "hyperlink-visited-color"
/* 下划线，1 为显示（默认），0 为隐藏。 */
#define ALGUI_STYLE_HYPERLINK_UNDERLINE    "hyperlink-underline"
/* 非零时激活后自动标记为已访问（默认）。0 表示仅由调用方设置。 */
#define ALGUI_STYLE_HYPERLINK_AUTO_VISITED "hyperlink-auto-visited"

/* 建一个超链接标签。`markup_utf8` 可为 NULL（之后用 `set_text` 给）。
 * 非链接的普通文字照样显示（用公共的 `color` 属性上色），只有 `<a ...>` 区段是可点的链接。 */
ALG_API alg_widget ALG_CALL algui_hyperlink_create(alg_widget parent, const alg_rect* rect,
                                                    const char* markup_utf8);
/* 改文本（重新解析标记）。返回 1/0。 */
ALG_API int32_t ALG_CALL algui_hyperlink_set_text(alg_widget widget, const char* markup_utf8);
/* 取原始标记文本（不是剥掉标记后的纯文本；越界/NULL 返回 NULL） */
ALG_API const char* ALG_CALL algui_hyperlink_text(alg_widget widget);
/* 链接区段数量。 */
ALG_API int32_t ALG_CALL algui_hyperlink_link_count(alg_widget widget);
/* 第 index 个链接的 URL / 显示文本（越界返回 NULL） */
ALG_API const char* ALG_CALL algui_hyperlink_link_url(alg_widget widget, int32_t index);
ALG_API const char* ALG_CALL algui_hyperlink_link_text(alg_widget widget, int32_t index);
/* 第 index 个链接的控件局部坐标矩形。越界返回 0。 */
ALG_API int32_t ALG_CALL algui_hyperlink_link_rect(alg_widget widget, int32_t index,
                                                   alg_rect* out_rect);
/* 按控件局部坐标查询链接下标，未命中返回 -1。 */
ALG_API int32_t ALG_CALL algui_hyperlink_hit(alg_widget widget, float x, float y);
/* 访问过态：逐链接读/写；`set_visited_all` 一次全设（返回受影响的链接数） */
ALG_API int32_t ALG_CALL algui_hyperlink_is_visited(alg_widget widget, int32_t index);
ALG_API int32_t ALG_CALL algui_hyperlink_set_visited(alg_widget widget, int32_t index,
                                                     int32_t visited);
ALG_API int32_t ALG_CALL algui_hyperlink_set_visited_all(alg_widget widget, int32_t visited);
/* 当前悬停的链接索引。未悬停在链接上时返回 -1。 */
ALG_API int32_t ALG_CALL algui_hyperlink_hover_link(alg_widget widget);
/* 当前获得键盘焦点的链接下标，无焦点时为 -1。Tab 遍历各链接后移至下一个控件。 */
ALG_API int32_t ALG_CALL algui_hyperlink_focus_link(alg_widget widget);

/* 单击或聚焦后按回车时调用。url 为 UTF-8 地址，在下次更改文本前有效。 */
typedef void (ALG_CALL *algui_hyperlink_fn)(alg_widget widget, int32_t index, const char* url,
                                            void* user);
ALG_API void ALG_CALL algui_hyperlink_on_activate(alg_widget widget, algui_hyperlink_fn fn,
                                                  void* user);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_BUTTONS_H */
