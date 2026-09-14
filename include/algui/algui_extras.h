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
/* 第二批（对齐 ExDUIR 的 CheckBox / Switch / ProgressBar / SliderBar / GroupBox） */
#define ALGUI_CLASS_CHECK_BOX    "algui.check_box"
#define ALGUI_CLASS_SWITCH       "algui.switch"
#define ALGUI_CLASS_PROGRESS_BAR "algui.progress_bar"
#define ALGUI_CLASS_SLIDER       "algui.slider"
#define ALGUI_CLASS_GROUP_BOX    "algui.group_box"
/* 第三批（v0.9 ③）：滚动与布局 —— 界面一复杂就绕不开的两样 */
#define ALGUI_CLASS_SCROLL_VIEW  "algui.scroll_view"
#define ALGUI_CLASS_COLUMN       "algui.column"
#define ALGUI_CLASS_ROW          "algui.row"
#define ALGUI_CLASS_GRID         "algui.grid"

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

/* ==========================================================================
 *  第二批扩展控件：复选 / 开关 / 进度条 / 滑块 / 分组框
 *
 *  与编辑框同样的规矩：值不私有 —— 勾选状态用内核的 checked，滑块的值用样式属性
 *  `slider-value`，进度条的进度用 `progress`。于是 CSS 能设初值、JSON 能建、内核零改动。
 *
 *  与 ExDUIR 的对应关系（同名控件，行为对齐，实现按本项目的模型重写）：
 *    algui.check_box    ← CheckBox     三态配色 + 勾号（勾号是**矢量**画的，不是贴图）
 *    algui.switch       ← Switch       一个动画量同时驱动轨道色与滑块位置（照抄它的思路）
 *    algui.progress_bar ← ProgressBar  圆角底 + 圆角前景 + 居中百分比；支持竖向
 *    algui.slider       ← SliderBar    MIN/MAX/步进/键盘/拖拽（拖拽靠内核的指针捕获）
 *    algui.group_box    ← GroupBox     圆角边框 + 压在顶边上的标题
 *
 *  这些属性名就是样式属性名，CSS 里照写（注意：块注释里不能再出现注释结束符）：
 *    check_box { check-color: #FFF; indicator-size: 18; check-side: 0; }
 *    switch:checked { background-color: #2E8660; }     -- 开态配色走状态槽
 *    progress_bar { progress: 0.6; progress-color: #3E82D6; }
 *    slider { slider-min: 0; slider-max: 100; slider-value: 40; slider-step: 5; }
 * ========================================================================*/
#define ALGUI_STYLE_CHECK_SIDE       "check-side"        /* 数字：0 = 方框在左（默认），非 0 = 在右 */
#define ALGUI_STYLE_CHECK_COLOR      "check-color"       /* 色：勾号颜色 */
#define ALGUI_STYLE_INDICATOR_SIZE   "indicator-size"    /* 数字：方框边长，<=0 由控件高度算 */
#define ALGUI_STYLE_THUMB_COLOR      "thumb-color"       /* 色：开关/滑块的手柄色 */
#define ALGUI_STYLE_THUMB_SIZE       "thumb-size"        /* 数字：滑块手柄直径，<=0 取控件高度 */
#define ALGUI_STYLE_SWITCH_DURATION  "switch-duration"   /* 数字：开关动画时长(ms)，默认 160 */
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

/* ---- 复选框 ------------------------------------------------------------ */
ALG_API void    ALG_CALL algui_check_box_set_checked(alg_widget* widget, int32_t checked);
ALG_API int32_t ALG_CALL algui_check_box_is_checked(alg_widget* widget);

/* ---- 开关 -------------------------------------------------------------- */
ALG_API void    ALG_CALL algui_switch_set_on(alg_widget* widget, int32_t on);
ALG_API int32_t ALG_CALL algui_switch_is_on(alg_widget* widget);
/* 当前的**视觉**进度（0 = 完全关，1 = 完全开）：与逻辑值不同，动画途中是中间值。
   给"想跟着开关一起动的东西"用（自检也用它断言动画真的在推进） */
ALG_API float   ALG_CALL algui_switch_anim(alg_widget* widget);

/* ---- 进度条（纯展示：不参与命中、不聚焦） -------------------------------- */
ALG_API void  ALG_CALL algui_progress_bar_set_progress(alg_widget* widget, float progress);  /* 0..1 */
ALG_API float ALG_CALL algui_progress_bar_progress(alg_widget* widget);

/* ---- 滑块 -------------------------------------------------------------- */
/* 值变化回调：只在**值真的变了**时调用（拖动过程中会连续调；到端点、重复点同一处不会） */
typedef void (ALG_CALL *algui_slider_change_fn)(alg_widget* widget, float value, void* user);
ALG_API void  ALG_CALL algui_slider_set_value(alg_widget* widget, float value);
ALG_API float ALG_CALL algui_slider_value(alg_widget* widget);
/* 设区间（会把手柄夹回区间内；max <= min 时整个调用被忽略） */
ALG_API void  ALG_CALL algui_slider_set_range(alg_widget* widget, float min_value, float max_value);
ALG_API void  ALG_CALL algui_slider_on_change(alg_widget* widget, algui_slider_change_fn fn,
                                              void* user);

/* ---- 分组框（纯容器：标题就是控件文本，转给它即可） ---------------------- */
/* 它没有自己的 API：alg_widget_set_text 设标题、子控件照常加在它里面（嵌套容器） */

/* ==========================================================================
 *  第三批扩展控件：滚动与布局（v0.9 ③）
 *
 *  为什么是这两样：那个 demo 的界面一复杂，立刻撞上两个问题 ——
 *  ① 内容比视口高（表格、卡片流、链接块），要能滚；② 整页靠手算绝对坐标，
 *  窗口一改尺寸就得从头调（它自己也吐槽"对话框改尺寸要重算所有控件"）。
 *
 *  布局容器**在绘制时结算**（幂等、不依赖尺寸变化通知）：每次绘制都按规则摆一遍孩子，
 *  所以容器自己的尺寸一旦变化（包括"撑满父控件"），下一帧就自动跟上。
 *  `algui_layout_apply` 是给测试与"立刻要正确坐标"的场合用的显式入口。
 * ========================================================================*/
#define ALGUI_STYLE_GAP             "gap"              /* 数：子项间距，默认 8 */
#define ALGUI_STYLE_FILL_PARENT     "fill-parent"      /* 数：非 0 = 自己撑满父控件（四周留 fill-margin） */
#define ALGUI_STYLE_FILL_MARGIN     "fill-margin"      /* 数：撑满时的四周留白，默认 0 */
#define ALGUI_STYLE_SCROLL_STEP     "scroll-step"      /* 数：滚轮一格滚多少像素，默认 48 */
#define ALGUI_STYLE_SCROLLBAR_WIDTH "scrollbar-width"  /* 数：滚动条宽度，默认 4；0 = 不画 */
#define ALGUI_STYLE_SCROLLBAR_COLOR "scrollbar-color"  /* 色：滚动条颜色 */
#define ALGUI_STYLE_GRID_COLUMNS    "grid-columns"     /* 数：网格列数，默认 12 */
#define ALGUI_STYLE_GRID_COL        "grid-col"         /* 数：第几列（0 基），默认 0 */
#define ALGUI_STYLE_GRID_ROW        "grid-row"         /* 数：第几行（0 基），默认 0 */
#define ALGUI_STYLE_GRID_COL_SPAN   "grid-col-span"    /* 数：跨几列，默认 1 */
#define ALGUI_STYLE_GRID_ROW_SPAN   "grid-row-span"    /* 数：跨几行，默认 1 */
#define ALGUI_STYLE_GRID_ROW_HEIGHT "grid-row-height"  /* 数：行高，0 = 由该行最高的孩子决定 */
#define ALGUI_STYLE_GRID_PADDING    "grid-padding"     /* 数：网格内边距，默认 0 */

/* 立刻结算一次布局（绘制时也会自动结算；这个是给"马上要拿正确坐标"的场合） */
ALG_API void ALG_CALL algui_layout_apply(alg_widget* widget);

/* ---- 滚动区（algui.scroll_view）---------------------------------------
   孩子按**窗口坐标**摆放（和别的控件一样，不是父相对坐标）；滚动区负责整体平移、
   裁剪、画细滚动条。滚动区自己被布局挪走时，里面的孩子按差值跟着挪；但**这一轮新加
   进来的孩子不吃这个差值** —— 最顺手的写法是：先让容器把滚动区摆好（布局里结算），
   再按它的实际矩形往里塞内容。
   滚轮：指针下的控件先收，没人认领就上浮到这里；滚到两端还继续滚会返回 0 → 交给父级。 */
ALG_API float ALG_CALL algui_scroll_view_offset(alg_widget* widget);
ALG_API void  ALG_CALL algui_scroll_view_set_offset(alg_widget* widget, float offset);
/* 内容高度（由孩子的最大下边界算出来；可用 content-height 属性覆盖，比如内容还没建全时） */
ALG_API float ALG_CALL algui_scroll_view_content_height(alg_widget* widget);
/* 滚到某个孩子可见（bring-into-view）：返回是否真的滚动了 */
ALG_API int   ALG_CALL algui_scroll_view_scroll_to(alg_widget* widget, alg_widget* child);
/* 内容高度用样式属性覆盖（<=0 表示"按孩子算"） */
#define ALGUI_STYLE_CONTENT_HEIGHT  "content-height"

/* ==========================================================================
 *  第四批扩展控件：列表视图（v0.9 ④）
 *
 *  **整张表就是一个控件，行不是控件** —— 与滚动区那条"孩子是控件"的路子刻意不同：
 *    * 一千行 = 一千个控件，句柄表/命中/绘制遍历都跟着长；而表格命中本来就只是"算第几行"
 *    * 悬停/选中要高亮**整行**：行若由"容器 + label"拼成，鼠标在文字上时命中的是 label，
 *      行自己收不到 hover（引擎的 hover 只给最深的那个控件）
 *  所以这里是 XCGUI 那种"自绘 + 行模型"：列、文本、选中、滚动都在这一个控件里。
 *  代价说清楚：单元格里放不了别的控件（要做的话得有"子控件单元格"模式）。
 * ========================================================================*/
#define ALGUI_CLASS_LIST_VIEW "algui.list_view"
#define ALGUI_STYLE_LIST_ROW_HEIGHT        "list-row-height"         /* 数：行高，默认 36 */
#define ALGUI_STYLE_LIST_HEADER_HEIGHT     "list-header-height"      /* 数：表头高，默认 32；0 = 不画表头 */
#define ALGUI_STYLE_LIST_HEADER_COLOR      "list-header-color"       /* 色：表头底色 */
#define ALGUI_STYLE_LIST_HEADER_TEXT_COLOR "list-header-text-color"  /* 色：列标题文字 */
#define ALGUI_STYLE_LIST_TEXT_COLOR        "list-text-color"         /* 色：单元格默认文字 */
#define ALGUI_STYLE_LIST_STRIPE            "list-stripe"             /* 色：奇数行斑马纹（默认不画） */
#define ALGUI_STYLE_LIST_HOVER_COLOR       "list-hover-color"        /* 色：悬停行底色 */
#define ALGUI_STYLE_LIST_SELECT_COLOR      "list-select-color"       /* 色：选中行底色 */
#define ALGUI_STYLE_LIST_LINE_COLOR        "list-line-color"         /* 色：行分隔线（默认不画） */
#define ALGUI_STYLE_LIST_CELL_PAD          "list-cell-pad"           /* 数：单元格左右内缩，默认 12 */

/* 列宽：> 0 固定像素；<= 0 弹性（所有弹性列平分剩余宽度）。列标题用 set_header 给。 */
ALG_API void ALG_CALL algui_list_view_set_columns(alg_widget* widget, const float* widths,
                                                  const char* const* titles, int32_t count);
/* 整列的水平对齐（alg_halign）；数字列一般用 ALG_ALIGN_RIGHT */
ALG_API void ALG_CALL algui_list_view_set_column_align(alg_widget* widget, int32_t column,
                                                       int32_t align);
/* 追加一行（返回行号，-1 = 失败）。cells 不够的列留空。 */
ALG_API int32_t ALG_CALL algui_list_view_add_row(alg_widget* widget, const char* const* cells,
                                                 int32_t count);
ALG_API void  ALG_CALL algui_list_view_clear_rows(alg_widget* widget);
ALG_API void  ALG_CALL algui_list_view_set_cell_text(alg_widget* widget, int32_t row, int32_t column,
                                                     const char* text_utf8);
/* 单元格文字色（a == 0 恢复默认）。状态列"监控中/等待中"这类就靠它。 */
ALG_API void  ALG_CALL algui_list_view_set_cell_color(alg_widget* widget, int32_t row, int32_t column,
                                                      alg_color color);
ALG_API int32_t ALG_CALL algui_list_view_row_count(alg_widget* widget);
/* 选中行：-1 = 没有选中 */
ALG_API int32_t ALG_CALL algui_list_view_selected(alg_widget* widget);
ALG_API void  ALG_CALL algui_list_view_set_selected(alg_widget* widget, int32_t index);
/* 滚到某一行可见 */
ALG_API void  ALG_CALL algui_list_view_scroll_to_row(alg_widget* widget, int32_t index);
ALG_API float ALG_CALL algui_list_view_scroll(alg_widget* widget);
ALG_API void  ALG_CALL algui_list_view_set_scroll(alg_widget* widget, float offset);
typedef void (ALG_CALL *algui_list_select_fn)(alg_widget* widget, int32_t index, void* user);
ALG_API void  ALG_CALL algui_list_view_on_select(alg_widget* widget, algui_list_select_fn fn,
                                                 void* user);

/* ==========================================================================
 *  第五批扩展控件：动画小组件（v0.9 ④）
 *
 *  四个都是"逐帧推进"的（引擎的 ALG_WE_TICK 就是干这个的），而且**自己画自己**：
 *  没有素材、不依赖系统主题，任意 DPI 都清晰。转圈用的是一圈渐隐的圆点 ——
 *  只需 fill_ellipse 一个图元，不必给画布加弧线路径。
 * ========================================================================*/
#define ALGUI_CLASS_SPINNER   "algui.spinner"
#define ALGUI_CLASS_TOAST     "algui.toast"
#define ALGUI_CLASS_OVERLAY   "algui.overlay"
#define ALGUI_CLASS_SEGMENTED "algui.segmented"

/* ---- 转圈（algui.spinner）：纯展示，不参与命中 ---- */
#define ALGUI_STYLE_SPINNER_COLOR   "spinner-color"    /* 色：点色 */
#define ALGUI_STYLE_SPINNER_SPEED   "spinner-speed"    /* 数：每秒转多少圈，默认 1.1 */
#define ALGUI_STYLE_SPINNER_DOTS    "spinner-dots"     /* 数：一共几个点，默认 8 */
#define ALGUI_STYLE_SPINNER_RUNNING "spinner-running"  /* 数：0 = 停（停下来就不再要帧） */

/* ---- 浮动提示（algui.toast）：文本就是提示内容，到点自己销毁 ---- */
#define ALGUI_STYLE_TOAST_DURATION "toast-duration"    /* 数：停留多少毫秒，默认 2600 */
#define ALGUI_STYLE_TOAST_ANIM     "toast-anim"        /* 数：淡入/淡出多少毫秒，默认 200 */
/* 在 parent 的右下角弹一条提示；已有提示会**往上叠**（返回新控件，失败返回 NULL）。
   kind 用于取默认底色：0=信息(深) 1=成功 2=警告 3=错误（可用样式属性覆盖）。 */
ALG_API alg_widget* ALG_CALL algui_toast_show(alg_widget* parent, const char* text_utf8,
                                              int32_t kind);
/* 立刻开始淡出（比如"点了就收"）；不会再回调第二次 */
ALG_API void ALG_CALL algui_toast_dismiss(alg_widget* widget);
typedef void (ALG_CALL *algui_toast_close_fn)(alg_widget* widget, void* user);
/* 开始消失时回调一次（不是销毁后 —— 那时控件已经没了，句柄也失效了） */
ALG_API void ALG_CALL algui_toast_on_close(alg_widget* widget, algui_toast_close_fn fn, void* user);
/* 当前还活着几条提示（自检用） */
ALG_API int32_t ALG_CALL algui_toast_count(alg_widget* parent);

/* ---- 遮罩（algui.overlay）：铺一层半透明底 + 把孩子摆正中间，并吃掉点击 ---- */
#define ALGUI_STYLE_OVERLAY_MASK "overlay-mask"        /* 色：遮罩色（含 alpha） */

/* ---- 分段控件（algui.segmented）：一排选项 + 一个滑动的"药丸" ---- */
#define ALGUI_STYLE_SEGMENT_PILL        "segment-pill"          /* 色：选中项的底 */
#define ALGUI_STYLE_SEGMENT_TEXT        "segment-text"          /* 色：未选中文字 */
#define ALGUI_STYLE_SEGMENT_TEXT_ACTIVE "segment-text-active"   /* 色：选中文字 */
#define ALGUI_STYLE_SEGMENT_PAD         "segment-pad"           /* 数：内边距，默认 3 */
ALG_API int32_t ALG_CALL algui_segmented_add(alg_widget* widget, const char* text_utf8);
ALG_API int32_t ALG_CALL algui_segmented_selected(alg_widget* widget);
ALG_API void    ALG_CALL algui_segmented_set_selected(alg_widget* widget, int32_t index);
ALG_API int32_t ALG_CALL algui_segmented_count(alg_widget* widget);
typedef void (ALG_CALL *algui_segmented_change_fn)(alg_widget* widget, int32_t index, void* user);
ALG_API void    ALG_CALL algui_segmented_on_change(alg_widget* widget,
                                                   algui_segmented_change_fn fn, void* user);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* ALGUI_EXTRAS_H */
