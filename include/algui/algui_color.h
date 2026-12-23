/* AlGUI 扩展控件 · 颜色转换、色板和取色器 */
#ifndef ALGUI_COLOR_H
#define ALGUI_COLOR_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* HSV 颜色换算。h 为以度表示的色相，按 360 取模。s 和 v 的取值范围为 [0, 1]。 */
ALG_API int32_t ALG_CALL algui_color_hsv_to_rgb(float h, float s, float v, alg_color* out);
ALG_API int32_t ALG_CALL algui_color_rgb_to_hsv(alg_color in, float* h, float* s, float* v);
/* 解析 #RGB、#RRGGBB 或 #AARRGGBB。可省略 #，大小写均可。格式无效时返回 0 且不写入 out。 */
ALG_API int32_t ALG_CALL algui_color_parse(const char* text, alg_color* out);
/* 格式化成 `#AARRGGBB`：返回写入的字符数（不含结尾 0）；`cap` 装不下返回 0 且不写半截。 */
ALG_API int32_t ALG_CALL algui_color_format(alg_color c, char* buf, int32_t cap);

/* 色板网格使用控件局部坐标。cols 为每行色块数，非正值按 8 处理。 */
/* 默认色板有 8 列 6 行，共 48 色。按 HSV 均匀取样。返回实际填入的色块数，最多 cap 个。 */
ALG_API int32_t ALG_CALL algui_color_palette_default(alg_color* out, int32_t cap);
/* 第 `index` 块的矩形（纯网格数学：`col = index % cols`、`row = index / cols`）。 */
ALG_API int32_t ALG_CALL algui_color_palette_cell_rect(float origin_x, float origin_y,
                                                       int32_t cols, float swatch_w,
                                                       float swatch_h, float gap,
                                                       int32_t index, alg_rect* out_rect);
/* 命中：点在网格里是第几块（`-1` = 没落在任何块上；块与块之间的缝不算命中）。 */
ALG_API int32_t ALG_CALL algui_color_palette_hit(float origin_x, float origin_y, int32_t cols,
                                                 float swatch_w, float swatch_h, float gap,
                                                 int32_t count, float x, float y);

/* 色板（algui.color_palette）。色块位置见 algui_color_palette_cell_rect。
   方向键逐格移动，Home 和 End 移到端点。 */
#define ALGUI_CLASS_COLOR_PALETTE "algui.color_palette"
/* 每行色块数。非正值按 8 处理。 */
#define ALGUI_STYLE_COLORPAL_COLS      "colorpal-cols"
/* 数：色块宽 / 高（px），默认 16 / 16 */
#define ALGUI_STYLE_COLORPAL_SWATCH_W  "colorpal-swatch-w"
#define ALGUI_STYLE_COLORPAL_SWATCH_H  "colorpal-swatch-h"
/* 数：色块间距（px），默认 2 */
#define ALGUI_STYLE_COLORPAL_GAP       "colorpal-gap"
/* 数：网格与控件边界的留白（px），默认 4 */
#define ALGUI_STYLE_COLORPAL_PAD       "colorpal-pad"
/* 色：色块描边（默认不画 = alpha 0） */
#define ALGUI_STYLE_COLORPAL_BORDER    "colorpal-border"
/* 色 / 数：选中环颜色 / 环宽（环画在色块外侧，默认主色 / 2px） */
#define ALGUI_STYLE_COLORPAL_RING      "colorpal-ring"
#define ALGUI_STYLE_COLORPAL_RING_W    "colorpal-ring-w"
/* 色：悬停色块的描边颜色（默认次级文字色） */
#define ALGUI_STYLE_COLORPAL_HOVER     "colorpal-hover"
/* 数：HSV 区的高度（px）。0 = 不显示（默认 0：色板可以只是一张网格）。 */
#define ALGUI_STYLE_COLORPAL_HSV_H     "colorpal-hsv-h"
/* 数：亮度条的宽度（px），默认 16（`colorpal-hsv-h > 0` 时才画） */
#define ALGUI_STYLE_COLORPAL_VALUE_W   "colorpal-value-w"

/* HSV 取色区。水平方向的色相从 0° 增至 360°，垂直方向的饱和度从 1 降至 0。
   右侧亮度条控制整个色区的亮度，从上至下由 1 降至 0。 */
/* 区域内的点 → 颜色（`value` = 当前亮度；点会被夹进区域） */
ALG_API int32_t ALG_CALL algui_color_hsv_at_xy(const alg_rect* area, float x, float y, float value,
                                               alg_color* out_color);
/* 颜色 → 十字标中心（`h` 度、`s` ∈ [0,1]；区域外的 h/s 会被夹回去） */
ALG_API int32_t ALG_CALL algui_color_hsv_marker_xy(const alg_rect* area, float h, float s,
                                                   float* out_x, float* out_y);
/* 亮度条：点 → 亮度（上 1 下 0，夹取），以及反向（亮度 → y） */
ALG_API float   ALG_CALL algui_color_value_at_y(const alg_rect* bar, float y);
ALG_API float   ALG_CALL algui_color_value_marker_y(const alg_rect* bar, float value);

/* HSV 区 / 亮度条的矩形（控件局部坐标；`hsv_h = 0` 时 HSV 区高度为 0 = 不显示） */
ALG_API int32_t ALG_CALL algui_color_palette_hsv_rect(alg_widget widget, alg_rect* out_rect);
ALG_API int32_t ALG_CALL algui_color_palette_value_rect(alg_widget widget, alg_rect* out_rect);
/* 当前亮度（默认 1） */
ALG_API float   ALG_CALL algui_color_palette_value(alg_widget widget);
ALG_API int32_t ALG_CALL algui_color_palette_set_value(alg_widget widget, float value);
/* 命中 HSV 区/亮度条：`out_color` 给那一点的颜色（不在区域里返回 0） */
ALG_API int32_t ALG_CALL algui_color_palette_hsv_hit(alg_widget widget, float x, float y,
                                                     alg_color* out_color);

/* 取色器（algui.color_picker）。点击色样打开弹层，可调用 algui_color_picker_palette 访问色板。
   预览颜色变化时触发 on_change。Esc 或 close(1) 恢复原色，Enter 或 close(0) 触发一次 on_commit。 */
#define ALGUI_CLASS_COLOR_PICKER "algui.color_picker"
/* 色：字段描边 / 色样内缩（px） */
#define ALGUI_STYLE_COLORPICK_BORDER   "colorpicker-border"
#define ALGUI_STYLE_COLORPICK_INSET    "colorpicker-inset"
/* 色：无颜色格的棋盘格两色（默认浅灰对） */
#define ALGUI_STYLE_COLORPICK_NONE_A   "colorpicker-none-a"
#define ALGUI_STYLE_COLORPICK_NONE_B   "colorpicker-none-b"

ALG_API alg_widget ALG_CALL algui_color_picker_create(alg_widget parent, const alg_rect* rect);
ALG_API int32_t ALG_CALL algui_color_picker_set_color(alg_widget widget, alg_color color);
ALG_API alg_color ALG_CALL algui_color_picker_color(alg_widget widget);
/* 无颜色（"清除"）：`set_none` 会清掉颜色并让色样画棋盘格；`is_none` 查它 */
ALG_API int32_t ALG_CALL algui_color_picker_set_none(alg_widget widget, int32_t none);
ALG_API int32_t ALG_CALL algui_color_picker_is_none(alg_widget widget);
/* 允许"无颜色"（默认不允许：不允许时 `set_none` 返回 0 且不改） */
ALG_API int32_t ALG_CALL algui_color_picker_set_allow_none(alg_widget widget, int32_t allow);
/* 开合：`open` 记住原色；`close(cancel=1)` 还原原色并不发 `on_commit` */
ALG_API int32_t ALG_CALL algui_color_picker_open(alg_widget widget);
ALG_API int32_t ALG_CALL algui_color_picker_close(alg_widget widget, int32_t cancel);
ALG_API int32_t ALG_CALL algui_color_picker_is_open(alg_widget widget);
/* 返回当前弹层的色板控件，可设置样式、尺寸和预置颜色。弹层关闭时返回 0。 */
ALG_API alg_widget ALG_CALL algui_color_picker_palette(alg_widget widget);
/* 回调：`on_change` = 打开期间每次变色（实时预览）；`on_commit` = 提交一次 */
typedef void (ALG_CALL *algui_color_picker_fn)(alg_widget widget, alg_color color, void* user);
/* 打开期间实时报告颜色；取消预览时也报告恢复的原色。 */
ALG_API void ALG_CALL algui_color_picker_on_change(alg_widget widget, algui_color_picker_fn fn,
                                                   void* user);
ALG_API void ALG_CALL algui_color_picker_on_commit(alg_widget widget, algui_color_picker_fn fn,
                                                   void* user);

/* 建色板（`parent` 里、`rect` 上）。不设色就先用默认 8×6 色板。 */
ALG_API alg_widget ALG_CALL algui_color_palette_create(alg_widget parent, const alg_rect* rect);
/* 一次灌一批颜色（`n <= cap`；数组会被拷贝）。传 `n = 0` 恢复默认色板。 */
ALG_API int32_t ALG_CALL algui_color_palette_set_colors(alg_widget widget, const alg_color* colors,
                                                        int32_t n);
/* 色块个数 */
ALG_API int32_t ALG_CALL algui_color_palette_count(alg_widget widget);
/* 选中第 index 块（越界 = 清空选中，返回 0）；设选中不发回调（程序化设置） */
ALG_API int32_t ALG_CALL algui_color_palette_set_index(alg_widget widget, int32_t index);
ALG_API int32_t ALG_CALL algui_color_palette_index(alg_widget widget);
/* 当前选中的颜色（没选中返回 `{0,0,0,0}`） */
ALG_API alg_color ALG_CALL algui_color_palette_color(alg_widget widget);
/* 按颜色值选中：色板里有这个色就选中它，没有就清空选中并返回 -1 */
ALG_API int32_t ALG_CALL algui_color_palette_set_color(alg_widget widget, alg_color color);
/* 第 index 个色块的控件局部坐标矩形。 */
ALG_API int32_t ALG_CALL algui_color_palette_swatch_rect(alg_widget widget, int32_t index,
                                                         alg_rect* out_rect);
/* 使用控件局部坐标查找色块，未命中时返回 -1。 */
ALG_API int32_t ALG_CALL algui_color_palette_hit_at(alg_widget widget, float x, float y);
/* 选中回调（鼠标点选 / 键盘回车都走它；`user` 原样带回） */
typedef void (ALG_CALL *algui_color_palette_fn)(alg_widget widget, alg_color color, void* user);
ALG_API void ALG_CALL algui_color_palette_on_change(alg_widget widget,
                                                    algui_color_palette_fn fn, void* user);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_COLOR_H */
