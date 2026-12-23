/* AlGUI 扩展控件 · 选项卡、工具栏与状态栏 */
#ifndef ALGUI_NAVIGATION_H
#define ALGUI_NAVIGATION_H

#include <algui/algui_controls.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 页面容器。每页为一棵独立控件树。应用负责维护导航历史与决定是否允许离开。 */
#define ALGUI_CLASS_PAGE_HOST "algui.page_host"
typedef enum algui_page_transition {
    ALGUI_PAGE_NONE = 0, ALGUI_PAGE_SLIDE = 1, ALGUI_PAGE_FADE = 2
} algui_page_transition;

/* 返回隐藏的页面根容器，可直接用作 alg_decl_build 的 parent。失败返回 0。 */
ALG_API alg_widget ALG_CALL algui_page_host_add(alg_widget host);
/* duration_ms 为 0..5000，back 为非零时反向滑动。首次显示无动画。 */
ALG_API int ALG_CALL algui_page_host_show(alg_widget host, alg_widget page, int transition,
                                          int duration_ms, int back);
/* 应用先解除本页事件与绘制回调。退场中的页面在动画结束后销毁。 */
ALG_API void ALG_CALL algui_page_host_remove(alg_widget host, alg_widget page);
/* 桌面返回快捷键和可选的左边缘右滑手势。回调参数为 host 和 user。 */
ALG_API void ALG_CALL algui_page_host_on_back(alg_widget host, int swipe_enabled,
                                              alg_click_fn callback, void* user);
/* 显示动画完成后通知 host 和 user。无动画时同步通知，中断动画不通知。 */
ALG_API void ALG_CALL algui_page_host_on_shown(alg_widget host, alg_click_fn callback, void* user);

/* 选项卡（algui.tab）。algui_tab_add_page 返回纵向布局的页容器，子控件默认铺满宽度。
   页索引从 0 开始。切换时隐藏旧页，保留其子控件及状态。使用 algui_tab_page_rect 查询页区矩形。
   支持方向键、Home、End 和回车键导航。 */
#define ALGUI_CLASS_TAB "algui.tab"

/* 添加页，title_utf8 为 NULL 表示空标题。成功返回页容器，失败返回 0。第一页自动选中。
   页的位置和可见性由选项卡管理。子控件按列排列，x 和 y 由容器计算。需要绝对定位时请嵌套其他容器。 */
ALG_API alg_widget ALG_CALL algui_tab_add_page(alg_widget widget, const char* title_utf8);
/* 页数、当前页索引和指定页容器。无页时索引为 -1，越界查询返回空句柄。 */
ALG_API int32_t ALG_CALL algui_tab_count(alg_widget widget);
ALG_API int32_t ALG_CALL algui_tab_selected(alg_widget widget);
ALG_API alg_widget ALG_CALL algui_tab_page(alg_widget widget, int32_t index);
/* 切到第 index 页。程序化切换不发回调（与"用户点了"分开，和分段控件同一套约定）；
   越界 / 已经是当前页 = 空操作。 */
ALG_API void ALG_CALL algui_tab_set_selected(alg_widget widget, int32_t index);
/* 用户切了页（点标签 / ←→ / Home·End / Enter）。程序化 set_selected 不触发它。 */
typedef void (ALG_CALL *algui_tab_change_fn)(alg_widget widget, int32_t index, void* user);
ALG_API void ALG_CALL algui_tab_on_change(alg_widget widget, algui_tab_change_fn fn, void* user);
/* 标签文字：读/写（越界读返回 ""、越界写忽略）。改文字会让标签变宽 → 布局重排。 */
ALG_API const char* ALG_CALL algui_tab_page_title(alg_widget widget, int32_t index);
ALG_API void ALG_CALL algui_tab_set_page_title(alg_widget widget, int32_t index,
                                                const char* title_utf8);
/* 标签矩形 / 页区矩形，都对外给窗口坐标（与 `algui_tree_node_rect` 一致）。
   页区所有页共用同一块（切页不动几何）；溢出换行时标签矩形的 y 会不一样。 */
ALG_API int32_t ALG_CALL algui_tab_tab_rect(alg_widget widget, int32_t index, alg_rect* out_rect);
ALG_API int32_t ALG_CALL algui_tab_page_rect(alg_widget widget, int32_t index, alg_rect* out_rect);
/* 标签条的实际高度，包含换行增加的行高。布局尚未完成时返回非正值。 */
ALG_API float   ALG_CALL algui_tab_strip_height(alg_widget widget);
/* 选中指示器滑动时长（毫秒，默认 180，非正值禁用动画）及进度（0 至 1）。 */
ALG_API void    ALG_CALL algui_tab_set_anim_ms(alg_widget widget, float ms);
ALG_API float   ALG_CALL algui_tab_anim(alg_widget widget);

/* 删除当前页后优先选中右侧页，无右侧页时选中左侧页。全部删除后 selected 为 -1。删除其他页时保留当前页并调整索引。
   algui_tab_remove_page 保留页控件，algui_tab_close_page 同时销毁页及子控件。
   两种操作均会重置动画，选中值变化时触发 on_change。 */

/* 在第 index 页前插入新页。index 小于 0 或超过页数时追加到末尾。返回新页容器，失败返回 0。插入点及其后的页索引增加 1。 */
ALG_API alg_widget ALG_CALL algui_tab_insert_page(alg_widget widget, int32_t index,
                                                   const char* title_utf8);
/* 摘掉第 index 页的条目（页控件不销毁，仍挂在控件树上）。返回 1 = 成功。 */
ALG_API int32_t ALG_CALL algui_tab_remove_page(alg_widget widget, int32_t index);
/* 移除页并销毁页控件及其所有子控件。成功返回 1。 */
ALG_API int32_t ALG_CALL algui_tab_close_page(alg_widget widget, int32_t index);
/* 第 index 个标签关闭按钮的控件局部坐标矩形。仅当允许关闭且宽度足够时返回 1，否则返回 0。 */
ALG_API int32_t ALG_CALL algui_tab_close_rect(alg_widget widget, int32_t index,
                                              alg_rect* out_rect);
/* 命中测试：这个坐标是不是落在某个标签的关闭叉上（控件局部坐标）。返回标签索引，-1 = 不是。
 * 绘制与命中共用同一处几何（与色板/号码框同一条规矩）。 */
ALG_API int32_t ALG_CALL algui_tab_close_hit(alg_widget widget, float x, float y);

/* 标签条布局、单项状态与命中测试。 */

/* 标签条位置，默认在顶部横排。 */
typedef enum algui_tab_placement {
    ALGUI_TAB_TOP    = 0,  /* 顶部横排（默认） */
    ALGUI_TAB_BOTTOM = 1,  /* 底部横排 */
    ALGUI_TAB_LEFT   = 2,  /* 左侧竖排（现代可读水平文字，对应 VS2026 左侧文档栏） */
    ALGUI_TAB_RIGHT  = 3   /* 右侧竖排 */
} algui_tab_placement;

/* 标签溢出时的排列方式。 */
typedef enum algui_tab_overflow {
    ALGUI_TAB_OVERFLOW_COMPRESS_WRAP     = 0,  /* 默认：先按比例压缩高于下限部分，压不下再换行 */
    ALGUI_TAB_OVERFLOW_SCROLL            = 1,  /* 单行排列，溢出时可用箭头或滚轮滚动。 */
    ALGUI_TAB_OVERFLOW_MULTILINE_JUSTIFY = 2   /* 多行排列，按自然宽度换行后拉齐，选中行置于底部。 */
} algui_tab_overflow;

/* 选择夹视觉风格（默认 0 保持原有滑动胶囊 100% 像素兼容） */
typedef enum algui_tab_variant {
    ALGUI_TAB_VARIANT_PILL         = 0,  /* 默认：滑动圆角平板 */
    ALGUI_TAB_VARIANT_CARD         = 1,  /* 现代文档卡片（VS2026 风格：圆角表头 + 连通页区 + 焦点强调边框） */
    ALGUI_TAB_VARIANT_UNDERLINE    = 2,  /* 扁平下划线（滑动强调指示条） */
    ALGUI_TAB_VARIANT_BUTTONS      = 3,  /* 带独立边框的按钮式标签。 */
    ALGUI_TAB_VARIANT_FLAT_BUTTONS = 4   /* 带分隔线的平面按钮式标签。 */
} algui_tab_variant;

/* 单项状态位。 */
#define ALGUI_TAB_ITEM_DISABLED 0x01u  /* 禁用：灰显，鼠标与键盘自动跳过 */
#define ALGUI_TAB_ITEM_HIDDEN   0x02u  /* 隐藏。该项不占空间，鼠标和键盘导航均跳过该项。 */
#define ALGUI_TAB_ITEM_MODIFIED 0x04u  /* 未保存标记：在关闭槽绘制圆点，悬停切为关闭叉 */

/* 标签命中区域标志。 */
#define ALGUI_TCHT_NOWHERE       0x00u
#define ALGUI_TCHT_ONITEMICON    0x02u
#define ALGUI_TCHT_ONITEMLABEL   0x04u
#define ALGUI_TCHT_ONITEMCLOSE   0x08u
#define ALGUI_TCHT_ONITEM        (ALGUI_TCHT_ONITEMICON | ALGUI_TCHT_ONITEMLABEL | ALGUI_TCHT_ONITEMCLOSE)
#define ALGUI_TCHT_ONSCROLLPREV  0x10u
#define ALGUI_TCHT_ONSCROLLNEXT  0x20u

/* 用户切页前调用，返回非零值可阻止切换。程序调用 set_selected 时不触发。 */
typedef int32_t (ALG_CALL *algui_tab_changing_fn)(alg_widget widget, int32_t from_index,
                                                  int32_t to_index, void* user);
ALG_API void ALG_CALL algui_tab_on_changing(alg_widget widget, algui_tab_changing_fn fn, void* user);

/* 关页前可否决回调（用户点击关闭叉时触发）：返回非 0 = 否决关闭（如未保存拦截）；返回 0 = 放行。
 * 直接调用 `algui_tab_close_page` 属于程序化无条件关闭，不经此拦截。 */
typedef int32_t (ALG_CALL *algui_tab_closing_fn)(alg_widget widget, int32_t index, void* user);
ALG_API void ALG_CALL algui_tab_on_closing(alg_widget widget, algui_tab_closing_fn fn, void* user);

/* 右击标签时调用。x 和 y 为控件局部坐标，index 为命中的标签索引。 */
typedef void (ALG_CALL *algui_tab_context_fn)(alg_widget widget, int32_t index,
                                              float x, float y, void* user);
ALG_API void ALG_CALL algui_tab_on_context(alg_widget widget, algui_tab_context_fn fn, void* user);

/* 调整标签顺序：把 `from_index` 移到 `to_index`（`selected` 跟随原页移动，页控件不重建）。
 * 返回 1 = 成功移动；0 = 越界或下标相同。 */
ALG_API int32_t ALG_CALL algui_tab_move_page(alg_widget widget, int32_t from_index, int32_t to_index);

/* 拖拽重排回调（`tab-reorderable` 开启后，用户拖动标签换位时每次交换触发一次）。 */
typedef void (ALG_CALL *algui_tab_reorder_fn)(alg_widget widget, int32_t from_index,
                                              int32_t to_index, void* user);
ALG_API void ALG_CALL algui_tab_on_reorder(alg_widget widget, algui_tab_reorder_fn fn, void* user);

/* 单项图标（不接管 `alg_image` 生命周期；传 NULL 清除图标） */
ALG_API void       ALG_CALL algui_tab_set_page_icon(alg_widget widget, int32_t index, alg_image image);
ALG_API alg_image ALG_CALL algui_tab_page_icon(alg_widget widget, int32_t index);
/* 单项状态位（ALGUI_TAB_ITEM_* 组合） */
ALG_API void     ALG_CALL algui_tab_set_page_flags(alg_widget widget, int32_t index, uint32_t flags);
ALG_API uint32_t ALG_CALL algui_tab_page_flags(alg_widget widget, int32_t index);
/* 与标签关联的用户数据指针。 */
ALG_API void  ALG_CALL algui_tab_set_page_data(alg_widget widget, int32_t index, void* data);
ALG_API void* ALG_CALL algui_tab_page_data(alg_widget widget, int32_t index);

/* 单行滚动模式下将指定标签滚入可视区。 */
ALG_API void    ALG_CALL algui_tab_scroll_to(alg_widget widget, int32_t index);
/* 当前首个可见标签索引。 */
ALG_API int32_t ALG_CALL algui_tab_first_visible(alg_widget widget);
/* 滚动箭头按钮的窗口坐标矩形。which 为 0 表示上一项，为 1 表示下一项。无箭头时返回 0。 */
ALG_API int32_t ALG_CALL algui_tab_scroll_button_rect(alg_widget widget, int32_t which,
                                                      alg_rect* out_rect);

/* 标签条行数。没有标签时返回 0。 */
ALG_API int32_t ALG_CALL algui_tab_row_count(alg_widget widget);
/* 标签条整体矩形（窗口坐标；四方向均有效，左/右模式可拿到条宽）。返回 1 = 有效。 */
ALG_API int32_t ALG_CALL algui_tab_strip_rect(alg_widget widget, alg_rect* out_rect);
/* 使用控件局部坐标进行命中测试。命中标签返回其索引，命中箭头或空白返回 -1。out_flags 接收区域标志。 */
ALG_API int32_t ALG_CALL algui_tab_hit_test(alg_widget widget, float x, float y,
                                            uint32_t* out_flags);

/* 选项卡样式属性 */
#define ALGUI_STYLE_TAB_HEIGHT      "tab-height"       /* 单行标签高度，默认 30。 */
#define ALGUI_STYLE_TAB_MIN_WIDTH   "tab-min-width"    /* 标签最小宽度，默认 56。 */
#define ALGUI_STYLE_TAB_PAD_X       "tab-pad-x"        /* 数：标签左右内边距，默认 14（决定自然宽） */
#define ALGUI_STYLE_TAB_GAP         "tab-gap"          /* 数：标签间距，默认 2 */
#define ALGUI_STYLE_TAB_TRACK       "tab-track"        /* 色：标签条底色 */
#define ALGUI_STYLE_TAB_PILL        "tab-pill"         /* 色：选中标签的平板（滑动的那块） */
#define ALGUI_STYLE_TAB_HOVER       "tab-hover"        /* 标签悬停底色。选中项忽略悬停状态。 */
#define ALGUI_STYLE_TAB_TEXT        "tab-text"         /* 色：未选中标签文字 */
#define ALGUI_STYLE_TAB_TEXT_ACTIVE "tab-text-active"  /* 色：选中标签文字 */
#define ALGUI_STYLE_TAB_PAGE_BG     "tab-page-bg"      /* 色：页区底色（a=0 = 不画，露出控件自己的底） */
#define ALGUI_STYLE_TAB_LINE        "tab-line"         /* 色：标签条与页区之间的 1px 线（a=0 = 不画） */
/* 数：1 = 当前页的标签右端画一个关闭叉、并可点（缺省 0 = 不画）。 */
#define ALGUI_STYLE_TAB_CLOSEABLE   "tab-closeable"
/* 色：关闭叉的笔画（缺省与标签文字同色系） */
#define ALGUI_STYLE_TAB_CLOSE_COLOR "tab-close-color"
/* 数：关闭叉的命中区边长（缺省 16；含周围的空白，太小不好点） */
#define ALGUI_STYLE_TAB_CLOSE_SIZE  "tab-close-size"
/* 数：关闭叉显示策略（0 仅当前页[默认] / 1 当前页+悬停页[VS2026风格] / 2 全部标签） */
#define ALGUI_STYLE_TAB_CLOSE_MODE  "tab-close-mode"
/* 数：标签条方位（algui_tab_placement：0 顶 / 1 底 / 2 左 / 3 右，缺省 0） */
#define ALGUI_STYLE_TAB_PLACEMENT   "tab-placement"
/* 数：左/右竖排模式下标签条的宽度（缺省 148） */
#define ALGUI_STYLE_TAB_SIDE_WIDTH  "tab-side-width"
/* 数：溢出策略（algui_tab_overflow：0 压缩换行 / 1 单行滚动箭头 / 2 多行落底拉齐，缺省 0） */
#define ALGUI_STYLE_TAB_OVERFLOW    "tab-overflow"
/* 数：视觉风格（algui_tab_variant：0 胶囊 / 1 卡片 / 2 下划线 / 3 按钮 / 4 扁平按钮，缺省 0） */
#define ALGUI_STYLE_TAB_VARIANT     "tab-variant"
/* 固定标签宽度，默认 0。正值表示使用指定宽度并忽略文本测量结果。 */
#define ALGUI_STYLE_TAB_FIXED_WIDTH "tab-fixed-width"
/* 数：单项图标边长（缺省 14） */
#define ALGUI_STYLE_TAB_ICON_SIZE   "tab-icon-size"
/* 色：焦点/选中强调色（卡片焦点边框 / 下划线指示条 / 未保存点；默认 VS2026 Fluent 紫 #9A72FF） */
#define ALGUI_STYLE_TAB_ACCENT      "tab-accent"
/* 色：失焦时的边框强调色（默认随 tab-line / 柔和深灰） */
#define ALGUI_STYLE_TAB_UNFOCUSED_ACCENT "tab-unfocused-accent"
/* 数：文档页区边框线宽（缺省：CARD 风格默认 1.5，其余默认 0；显式设 0 可关闭） */
#define ALGUI_STYLE_TAB_FRAME_BORDER "tab-frame-border"
/* 色：禁用标签的文字色 */
#define ALGUI_STYLE_TAB_DISABLED_TEXT "tab-disabled-text"
/* 数：1 = 允许鼠标拖拽标签重排顺序（缺省 0 = 关闭） */
#define ALGUI_STYLE_TAB_REORDERABLE "tab-reorderable"

/* 工具栏和状态栏。工具栏项通过命令 ID 标识，在同一项按下并释放才触发命令。
   方向键、Home 和 End 移动焦点，回车或空格触发命令。放不下的项收进溢出菜单。 */
#define ALGUI_CLASS_TOOLBAR   "algui.toolbar"
#define ALGUI_CLASS_STATUSBAR "algui.statusbar"

/* 工具栏项的类型（`add_*` 的返回值就是项索引，0 基；越界一律安全空操作） */
#define ALGUI_TOOL_ITEM_BUTTON    0   /* 图标 / 文字 / 图标+文字，可点 */
#define ALGUI_TOOL_ITEM_SEPARATOR 1   /* 竖分隔线（不可点、键盘跳过） */
#define ALGUI_TOOL_ITEM_SPACER    2   /* 空白：`width > 0` 固定宽，`<= 0` = 弹簧（吃剩余） */
/* 工具栏项的标志 */
#define ALGUI_TOOL_ITEM_CHECKABLE     0x1  /* 点一下翻"选中"，回调里用 `item_checked` 读回来 */
#define ALGUI_TOOL_ITEM_CHECKED       0x2
#define ALGUI_TOOL_ITEM_DISABLED      0x4  /* 禁用后不响应点击，键盘导航跳过该项。 */
#define ALGUI_TOOL_ITEM_DROPDOWN      0x8  /* 分体下拉按钮，主区发送命令，右侧箭头打开菜单。 */
#define ALGUI_TOOL_ITEM_WHOLEDROPDOWN 0x10 /* 整体下拉按钮，点击任意位置打开菜单。 */

ALG_API int32_t ALG_CALL algui_toolbar_add_item(alg_widget widget, alg_image icon,
                                                const char* text_utf8, int32_t command);
ALG_API int32_t ALG_CALL algui_toolbar_add_separator(alg_widget widget);
/* `width <= 0` = 弹簧（把剩余宽度按弹簧个数平分，用来把后面的项顶到右边） */
ALG_API int32_t ALG_CALL algui_toolbar_add_spacer(alg_widget widget, float width);
ALG_API void    ALG_CALL algui_toolbar_clear(alg_widget widget);
ALG_API int32_t ALG_CALL algui_toolbar_count(alg_widget widget);
/* 点击工具条时保留编辑器输入焦点和格内选区。Tab 和键盘导航仍可聚焦工具条。 */
ALG_API void    ALG_CALL algui_toolbar_keep_editor_focus(alg_widget toolbar, int32_t keep);
ALG_API int32_t ALG_CALL algui_toolbar_item_kind(alg_widget widget, int32_t index);
ALG_API void    ALG_CALL algui_toolbar_set_item_text(alg_widget widget, int32_t index,
                                                     const char* text_utf8);
ALG_API const char* ALG_CALL algui_toolbar_item_text(alg_widget widget, int32_t index);
/* 工具栏借用图标句柄，图像应在控件生命周期内有效。传入 0 时仅显示文字。 */
ALG_API void    ALG_CALL algui_toolbar_set_item_icon(alg_widget widget, int32_t index,
                                                     alg_image icon);
/* A source region in the item's image, in image pixels. NULL uses the full image. */
ALG_API void ALG_CALL algui_toolbar_set_item_icon_region(alg_widget widget, int32_t index, const alg_rect* region);
/* Display just the icon; the text remains its tooltip and overflow menu label. */
#define ALGUI_STYLE_TOOLBAR_ICON_ONLY "toolbar-icon-only"
ALG_API alg_image ALG_CALL algui_toolbar_item_icon(alg_widget widget, int32_t index);
ALG_API void    ALG_CALL algui_toolbar_set_item_command(alg_widget widget, int32_t index,
                                                        int32_t command);
ALG_API int32_t ALG_CALL algui_toolbar_item_command(alg_widget widget, int32_t index);
ALG_API void    ALG_CALL algui_toolbar_set_item_flags(alg_widget widget, int32_t index,
                                                      int32_t flags);
ALG_API int32_t ALG_CALL algui_toolbar_item_flags(alg_widget widget, int32_t index);
ALG_API int32_t ALG_CALL algui_toolbar_item_checked(alg_widget widget, int32_t index);
/* 通过点击或键盘触发命令。command 为添加项时指定的 ID，未指定时为 0。
   回调中可调用 algui_toolbar_item_checked 读取当前勾选状态。 */
typedef void (ALG_CALL *algui_toolbar_command_fn)(alg_widget widget, int32_t command, void* user);
ALG_API void    ALG_CALL algui_toolbar_on_command(alg_widget widget,
                                                  algui_toolbar_command_fn fn, void* user);
/* 项的矩形（窗口坐标；被收进"更多"菜单的项返回 0 —— 它此刻没有矩形） */
ALG_API int32_t ALG_CALL algui_toolbar_item_rect(alg_widget widget, int32_t index,
                                                 alg_rect* out_rect);
/* 放不下、被收进 `»` 菜单的项数（0 = 全都在条上） */
ALG_API int32_t ALG_CALL algui_toolbar_hidden_count(alg_widget widget);
/* 键盘或鼠标悬停定位的当前项索引，无当前项时返回 -1。 */
ALG_API int32_t ALG_CALL algui_toolbar_hot(alg_widget widget);
/* 点击下拉按钮时调用。非零返回值表示调用方已处理，返回 0 时自动弹出已绑定的菜单。 */
typedef int32_t (ALG_CALL *algui_toolbar_dropdown_fn)(alg_widget widget, int32_t index,
                                                      int32_t command, const alg_rect* anchor_rect,
                                                      void* user);
ALG_API void        ALG_CALL algui_toolbar_on_dropdown(alg_widget widget,
                                                       algui_toolbar_dropdown_fn fn, void* user);
/* 为工具栏下拉项绑定 `algui.menu`（库不拥有菜单句柄；传 NULL 解绑）。 */
ALG_API void        ALG_CALL algui_toolbar_set_item_menu(alg_widget widget, int32_t index,
                                                         alg_widget menu);
ALG_API alg_widget ALG_CALL algui_toolbar_item_menu(alg_widget widget, int32_t index);
/* 下拉箭头命中区矩形（窗口坐标；DROPDOWN = 右侧 14px 箭头条，WHOLEDROPDOWN = 整项矩形，普通项返回 0）。 */
ALG_API int32_t     ALG_CALL algui_toolbar_item_dropdown_rect(alg_widget widget, int32_t index,
                                                              alg_rect* out_rect);

/* 状态栏面板。width 为正值时定宽，否则按内容计算。add_spring 添加的弹性面板平分剩余空间。
   制表符分隔左、中、右三栏，图标显示在首个非空栏。设置 ALGUI_SBT_NOTABPARSING 可关闭分栏。
   单格模式使用独立的 ALGUI_SB_SIMPLEID 面板。面板支持边框、单击、双击、右击及截断时全文提示。窗口最大化时隐藏尺寸握把。 */
#define ALGUI_SB_SIMPLEID        255     /* Simple 模式单格虚拟索引（对应 SB_SIMPLEID） */
#define ALGUI_SB_HITTEST_NOITEM  (-2)    /* 命中未落入任何面板或落入握把（对应 SB_HITTEST_NOITEM） */

/* 状态栏面板绘制与排版标志（对应 SBT_*，可按位组合；0 = 现代默认分隔线） */
#define ALGUI_SBT_NOBORDERS      0x0100u /* 无边框且不画右侧分隔线（SBT_NOBORDERS） */
#define ALGUI_SBT_POPOUT         0x0200u /* 凸起 3D 边框（SBT_POPOUT） */
#define ALGUI_SBT_SUNKEN         0x0400u /* 经典凹陷 3D 边框（BDR_SUNKENOUTER） */
#define ALGUI_SBT_NOTABPARSING   0x0800u /* 禁止 `\t` / `\t\t` 居中与右对齐解析（SBT_NOTABPARSING） */

/* 状态栏面板点击事件类型（对应 NM_CLICK / NM_DBLCLK / NM_RCLICK） */
#define ALGUI_SB_CLICK           0       /* 左键单击（按下与抬起在同一面板） */
#define ALGUI_SB_DBLCLK          1       /* 左键双击 */
#define ALGUI_SB_RCLICK          2       /* 右键点击 */

ALG_API int32_t ALG_CALL algui_status_bar_add_panel(alg_widget widget, const char* text_utf8,
                                                    float width);
ALG_API int32_t ALG_CALL algui_status_bar_add_spring(alg_widget widget, const char* text_utf8);
ALG_API void    ALG_CALL algui_status_bar_clear(alg_widget widget);
ALG_API int32_t ALG_CALL algui_status_bar_panel_count(alg_widget widget);
ALG_API void    ALG_CALL algui_status_bar_set_panel_text(alg_widget widget, int32_t index,
                                                         const char* text_utf8);
ALG_API const char* ALG_CALL algui_status_bar_panel_text(alg_widget widget, int32_t index);
ALG_API void    ALG_CALL algui_status_bar_set_panel_icon(alg_widget widget, int32_t index,
                                                         alg_image icon);
ALG_API void    ALG_CALL algui_status_bar_set_panel_width(alg_widget widget, int32_t index,
                                                          float width);
ALG_API int32_t ALG_CALL algui_status_bar_panel_rect(alg_widget widget, int32_t index,
                                                     alg_rect* out_rect);
ALG_API void    ALG_CALL algui_status_bar_set_panel_flags(alg_widget widget, int32_t index,
                                                          uint32_t flags);
ALG_API uint32_t ALG_CALL algui_status_bar_panel_flags(alg_widget widget, int32_t index);
ALG_API void    ALG_CALL algui_status_bar_set_simple(alg_widget widget, int32_t simple);
ALG_API int32_t ALG_CALL algui_status_bar_is_simple(alg_widget widget);
ALG_API void    ALG_CALL algui_status_bar_set_simple_text(alg_widget widget,
                                                          const char* text_utf8);
ALG_API const char* ALG_CALL algui_status_bar_simple_text(alg_widget widget);
ALG_API int32_t ALG_CALL algui_status_bar_hit_test(alg_widget widget, float local_x,
                                                   float local_y);
typedef void (ALG_CALL *algui_status_bar_click_fn)(alg_widget widget, int32_t panel_index,
                                                   int32_t click_kind, void* user);
ALG_API void    ALG_CALL algui_status_bar_on_click(alg_widget widget,
                                                   algui_status_bar_click_fn fn, void* user);
ALG_API void    ALG_CALL algui_status_bar_set_panel_tooltip(alg_widget widget, int32_t index,
                                                            const char* tip_utf8);
ALG_API const char* ALG_CALL algui_status_bar_panel_tooltip(alg_widget widget, int32_t index);
ALG_API int32_t ALG_CALL algui_status_bar_grip_rect(alg_widget widget, alg_rect* out_rect);
ALG_API void    ALG_CALL algui_status_bar_set_min_height(alg_widget widget, float min_height);

/* 工具栏与状态栏共用的样式属性。 */
#define ALGUI_STYLE_BAR_ITEM_PAD    "bar-item-pad"      /* 数：项左右内边距，默认 10 */
#define ALGUI_STYLE_BAR_ITEM_GAP    "bar-item-gap"      /* 数：图标与文字间距，默认 6 */
#define ALGUI_STYLE_BAR_SEPARATOR   "bar-separator-width" /* 数：分隔线占宽，默认 9 */
#define ALGUI_STYLE_BAR_OVERFLOW    "bar-overflow-width"  /* 数：`»` 按钮宽，默认 18 */
#define ALGUI_STYLE_BAR_BG          "bar-bg"            /* 色：条底（a=0 = 不画） */
#define ALGUI_STYLE_BAR_LINE        "bar-line"          /* 色：条底边 1px 线 / 面板之间的竖线 */
#define ALGUI_STYLE_BAR_HOVER       "bar-hover"         /* 色：工具项悬停底（按下也用它；状态栏可点面板亦共用） */
#define ALGUI_STYLE_BAR_CHECKED     "bar-checked"       /* 色：可勾选项选中时的底 */
#define ALGUI_STYLE_BAR_TEXT        "bar-text"          /* 色：文字（禁用读它的 disabled 槽） */
#define ALGUI_STYLE_BAR_PANEL_BG    "bar-panel-bg"      /* 色：状态栏面板底（a=0 = 不画） */
#define ALGUI_STYLE_STATUSBAR_SIZE_GRIP  "statusbar-size-grip"  /* 数：非 0 开启右下角尺寸握把（最大化自动隐藏），默认 0 */
#define ALGUI_STYLE_STATUSBAR_MIN_HEIGHT "statusbar-min-height" /* 数：状态栏最小高度（对应 SB_SETMINHEIGHT），默认 0 */
#define ALGUI_STYLE_STATUSBAR_AUTO_TIP   "statusbar-auto-tip"   /* 数：非 0 时被截断面板自动提示全文（对应 fNeedToTip），默认 1 */

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_NAVIGATION_H */
