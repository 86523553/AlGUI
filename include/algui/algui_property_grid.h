/* AlGUI 扩展控件 · 属性表 */
#ifndef ALGUI_PROPERTY_GRID_H
#define ALGUI_PROPERTY_GRID_H

#include <algui/algui_items.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 属性框（algui.property_grid）。名称列宽按最长属性名加 4 像素计算，最大为控件宽度的一半。
   默认行高 17 像素，字号 12 像素。颜色行显示 30 像素色块和名称，支持 7 列 32 色调色板。
   枚举和逻辑值使用下拉列表，双击逻辑值可切换真、假。文本和整数共用行内编辑框。 */
#define ALGUI_CLASS_PROPERTY_GRID "algui.property_grid"

/* 属性框的 prop-* 样式可由 CSS 或内联样式覆盖。 */
#define ALGUI_STYLE_PROP_BG             "prop-bg"             /* 色：名称列底色（默认 #D0DEE3） */
#define ALGUI_STYLE_PROP_CELL_BG        "prop-cell-bg"        /* 色：值列与底空白底色（默认 #FFFFFF） */
#define ALGUI_STYLE_PROP_LINE_COLOR     "prop-line-color"     /* 色：网格线与色块描边（默认 #9EA2B4） */
#define ALGUI_STYLE_PROP_TEXT_COLOR     "prop-text-color"     /* 色：名称文字色（默认 #000080） */
#define ALGUI_STYLE_PROP_VALUE_COLOR    "prop-value-color"    /* 色：值文字色（默认 #000000） */
#define ALGUI_STYLE_PROP_SEL_BG         "prop-sel-bg"         /* 色：选中行名称格底色（默认 #0060C0） */
#define ALGUI_STYLE_PROP_SEL_TEXT       "prop-sel-text"       /* 色：选中行名称文字色（默认 #FFFFFF） */
#define ALGUI_STYLE_PROP_DISABLED_COLOR "prop-disabled-color" /* 色：禁用/不可用属性文字色（默认 #606060） */
#define ALGUI_STYLE_PROP_ROW_HEIGHT     "prop-row-height"     /* 数：行高/步距 px（默认 17） */
#define ALGUI_STYLE_PROP_NAME_WIDTH     "prop-name-width"     /* 数：名称列宽 px（0 = 自动按最宽名+4 夹半宽） */
#define ALGUI_STYLE_PROP_BORDER_STYLE   "prop-border-style"   /* 数：0 经典 3D 凹陷边 / 1 现代 1px 平边 */
#define ALGUI_STYLE_PROP_SCROLL_BG      "prop-scroll-bg"      /* 色：右侧滚动条轨道底色（默认 #F0F0F0） */
#define ALGUI_STYLE_PROP_SCROLL_THUMB   "prop-scroll-thumb"   /* 色：右侧滚动条滑块色（默认 #787878） */
#define ALGUI_STYLE_PROP_BTN_BG         "prop-btn-bg"         /* 色：选中行右侧下拉/省略按钮底色（默认 #C0C0C0） */
#define ALGUI_STYLE_PROP_BTN_FG         "prop-btn-fg"         /* 色：按钮内箭头/三点笔画色（默认 #000000） */
#define ALGUI_STYLE_PROP_GUTTER_BG      "prop-gutter-bg"      /* 色：左侧折叠槽底色（仅含分组时绘制；默认随 prop-bg） */
#define ALGUI_STYLE_PROP_CATEGORY_BG    "prop-category-bg"    /* 色：分组标题行底色（默认随 prop-gutter-bg） */
#define ALGUI_STYLE_PROP_CATEGORY_FG    "prop-category-fg"    /* 色：分组标题文字色（默认随 prop-text-color） */
#define ALGUI_STYLE_PROP_POPUP_BG       "prop-popup-bg"       /* 色：现代下拉/颜色弹层底色（border-style=1 生效） */
#define ALGUI_STYLE_PROP_POPUP_BORDER   "prop-popup-border"   /* 色：现代弹层边框色（border-style=1 生效） */
#define ALGUI_STYLE_PROP_ACCENT         "prop-accent"         /* 色：现代弹层焦点/悬停强调环（默认 #9C72FF） */

/* 属性行值类型 */
typedef enum algui_prop_kind {
    ALGUI_PROP_TEXT          = 0, /* 文本：行内 edit_box 编辑 */
    ALGUI_PROP_INT           = 1, /* 整数：行内 edit_box 编辑 */
    ALGUI_PROP_BOOL          = 2, /* 逻辑（真/假）：下拉选择 + 双击值格翻转 */
    ALGUI_PROP_ENUM          = 3, /* 枚举：options_utf8 以 '\n' 分隔，下拉列表选择 */
    ALGUI_PROP_COLOR         = 4, /* 颜色：色块 + 中文色名 + 经典/现代 32 色调色板弹层 */
    ALGUI_PROP_ELLIPSIS      = 5, /* 对话框型（如字体/图片/数据）：仅右侧 ... 按钮触发 on_action */
    ALGUI_PROP_TEXT_ELLIPSIS = 6, /* 文本 + 右侧 ... 按钮（如长文本/文件） */
    ALGUI_PROP_CATEGORY      = 7  /* 可折叠分组标题行（如 VS 2026 外观/行为/杂项，带 [-]/[+]） */
} algui_prop_kind;

/* 属性行标志位 */
#define ALGUI_PROP_FLAG_READ_ONLY           0x01u /* 只读：不可编辑，不弹列表/输入 */
#define ALGUI_PROP_FLAG_DISABLED_SUB        0x02u /* 禁用/不可用态：未选中时名称文字用 prop-disabled-color */
#define ALGUI_PROP_FLAG_GROUP_LINE          0x04u /* 分组双线（在行底再绘一条 1px 紧邻线） */
#define ALGUI_PROP_FLAG_COLOR_TRANSPARENT   0x08u /* 颜色缺省项文案用「透明色」（否则「默认底色」） */
#define ALGUI_PROP_FLAG_COLOR_ALLOW_DEFAULT 0x10u /* 颜色弹层顶部显示默认/透明项 */
#define ALGUI_PROP_FLAG_COLLAPSED           0x20u /* ALGUI_PROP_CATEGORY 行当前已折叠 */

/* 颜色特殊 sentinel 值（与 0x00RRGGBB 普通颜色区分） */
#define ALGUI_PROP_COLOR_DEFAULT ((uint32_t)0xFF000000u)
#define ALGUI_PROP_COLOR_UNSET   ((uint32_t)0xFFFFFFFFu)

/* 新增属性行描述（零值安全；struct_size 必须填 sizeof(algui_prop_row_desc)） */
typedef struct algui_prop_row_desc {
    uint32_t    struct_size;      /* = sizeof(algui_prop_row_desc) */
    const char* name_utf8;        /* 左侧属性名 */
    const char* value_utf8;       /* 右侧初始值文本（COLOR 型可留空，按 color_argb 自动格式化） */
    const char* options_utf8;     /* ENUM 型候选项（'\n' 分隔）；可为 NULL */
    const char* description_utf8; /* 选中时的说明文本（供状态栏展示）；可为 NULL */
    int32_t     kind;             /* algui_prop_kind */
    uint32_t    flags;            /* ALGUI_PROP_FLAG_* 按位或 */
    uint32_t    color_argb;       /* COLOR 型颜色：0x00RRGGBB 或 ALGUI_PROP_COLOR_DEFAULT / UNSET */
    int32_t     indent;           /* 子属性缩进层级。顶层为 0，每级增加两个半角空格。 */
    void*       user_data;        /* 调用方透传指针 */
} algui_prop_row_desc;

/* 回调：选中行变化 / 属性值被用户修改 / 点击 ... 按钮或色板「其它颜色...」 / 右键菜单 */
typedef void (ALG_CALL *algui_prop_grid_select_fn)(alg_widget grid, int32_t row, void* user);
typedef void (ALG_CALL *algui_prop_grid_change_fn)(alg_widget grid, int32_t row,
                                                   const char* value_utf8, uint32_t color_argb,
                                                   void* user);
typedef void (ALG_CALL *algui_prop_grid_action_fn)(alg_widget grid, int32_t row, void* user);
typedef int32_t (ALG_CALL *algui_prop_grid_context_menu_fn)(alg_widget grid, int32_t row,
                                                            float x, float y, void* user);

/* 创建属性框控件（可聚焦、支持鼠标与方向键/PageUp/PageDown/Home/End/Enter/F2）。 */
ALG_API alg_widget ALG_CALL algui_prop_grid_create(alg_widget parent, const alg_rect* bounds);
/* 清空全部属性行（同时关闭行内编辑框与弹层）。 */
ALG_API void ALG_CALL algui_prop_grid_clear(alg_widget grid);
/* 追加一行属性，返回新行下标（>= 0）；失败返回 -1。 */
ALG_API int32_t ALG_CALL algui_prop_grid_add_row(alg_widget grid, const algui_prop_row_desc* desc);
/* 当前属性行数。 */
ALG_API int32_t ALG_CALL algui_prop_grid_row_count(alg_widget grid);
/* 程序化读写某行的显示文本值（不触发 on_change）。 */
ALG_API void ALG_CALL algui_prop_grid_set_value(alg_widget grid, int32_t row,
                                                const char* value_utf8);
ALG_API int32_t ALG_CALL algui_prop_grid_get_value(alg_widget grid, int32_t row,
                                                   char* buf, int32_t cap);
/* 程序化读写 COLOR 行的颜色值（0x00RRGGBB / ALGUI_PROP_COLOR_DEFAULT / UNSET），并同步显示名。 */
ALG_API void ALG_CALL algui_prop_grid_set_color(alg_widget grid, int32_t row, uint32_t color_argb);
ALG_API uint32_t ALG_CALL algui_prop_grid_get_color(alg_widget grid, int32_t row);
/* 读写某行标志位（ALGUI_PROP_FLAG_*）。 */
ALG_API void ALG_CALL algui_prop_grid_set_flags(alg_widget grid, int32_t row, uint32_t flags);
ALG_API uint32_t ALG_CALL algui_prop_grid_get_flags(alg_widget grid, int32_t row);
/* 选中行（-1 = 取消选中；有效行自动滚入可视区并触发 on_select）。 */
ALG_API void ALG_CALL algui_prop_grid_set_selected(alg_widget grid, int32_t row);
ALG_API int32_t ALG_CALL algui_prop_grid_selected(alg_widget grid);
/* 按行号读写竖向滚动位置（0 = 首行在顶）。 */
ALG_API void ALG_CALL algui_prop_grid_set_scroll_row(alg_widget grid, int32_t first_row);
ALG_API int32_t ALG_CALL algui_prop_grid_scroll_row(alg_widget grid);
/* 空列表占位文案（默认「无对应的窗口」）。 */
ALG_API void ALG_CALL algui_prop_grid_set_empty_text(alg_widget grid, const char* text_utf8);
/* 查询某行的名称、描述文本与透传 user_data。 */
ALG_API const char* ALG_CALL algui_prop_grid_row_name(alg_widget grid, int32_t row);
ALG_API const char* ALG_CALL algui_prop_grid_row_description(alg_widget grid, int32_t row);
ALG_API void* ALG_CALL algui_prop_grid_row_user_data(alg_widget grid, int32_t row);
/* 展开或折叠某个 ALGUI_PROP_CATEGORY 分组行（collapsed: 1 = 折叠，0 = 展开）。 */
ALG_API void ALG_CALL algui_prop_grid_set_category_collapsed(alg_widget grid, int32_t row,
                                                             int32_t collapsed);
ALG_API int32_t ALG_CALL algui_prop_grid_category_collapsed(alg_widget grid, int32_t row);
/* 几何查询（窗口坐标，与绘制/命中共用同一公式，便于像素验证与定位）。 */
ALG_API int32_t ALG_CALL algui_prop_grid_row_rect(alg_widget grid, int32_t row, alg_rect* out_rect);
ALG_API int32_t ALG_CALL algui_prop_grid_button_rect(alg_widget grid, int32_t row,
                                                     alg_rect* out_rect);
ALG_API float ALG_CALL algui_prop_grid_name_column_width(alg_widget grid);
/* 程序化打开/提交/取消行内编辑框，或弹出下拉/颜色选择器。 */
ALG_API int32_t ALG_CALL algui_prop_grid_begin_edit(alg_widget grid, int32_t row);
ALG_API void ALG_CALL algui_prop_grid_commit_edit(alg_widget grid);
ALG_API void ALG_CALL algui_prop_grid_cancel_edit(alg_widget grid);
ALG_API int32_t ALG_CALL algui_prop_grid_editing_row(alg_widget grid);
ALG_API alg_widget ALG_CALL algui_prop_grid_edit_box(alg_widget grid);
ALG_API int32_t ALG_CALL algui_prop_grid_open_popup(alg_widget grid, int32_t row);
/* 把 0x00RRGGBB 或特殊 sentinel 映射为经典 32 色中文名（黑色/白色/青蓝/默认底色/透明色/其它颜色）。 */
ALG_API const char* ALG_CALL algui_prop_grid_color_name(uint32_t color_argb,
                                                        int32_t transparent_default);
/* 事件回调注册。 */
ALG_API void ALG_CALL algui_prop_grid_on_select(alg_widget grid, algui_prop_grid_select_fn fn,
                                                void* user);
ALG_API void ALG_CALL algui_prop_grid_on_change(alg_widget grid, algui_prop_grid_change_fn fn,
                                                void* user);
ALG_API void ALG_CALL algui_prop_grid_on_action(alg_widget grid, algui_prop_grid_action_fn fn,
                                                void* user);
ALG_API void ALG_CALL algui_prop_grid_on_context_menu(alg_widget grid,
                                                      algui_prop_grid_context_menu_fn fn,
                                                      void* user);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_PROPERTY_GRID_H */
