# AlGUI 控件手册

[首页](../README.md) · [快速上手](getting-started.md) · [48 个示例截图和源码](gallery.md) · [常用操作](usage.md) · [C 接口索引](API.md)

| 要实现的界面 | 先看这里 |
| --- | --- |
| 订单明细，按列录入、排序、复制到电子表格 | [数据表格](#orders) |
| 选中一个对象，编辑它的名称、颜色和对齐方式 | [属性表格](#properties) |
| 排课程表，画斜线表头，切换工作表 | [报表与工作表](#sheets) |
| 编辑源码、图文或多行纯文本 | [代码页与文档](#documents) |
| 对比销量、查看趋势或占比 | [图表与绘图](#charts) |
| 搭建设置页，选择文件、日期、颜色和快捷键 | [表单与输入](#forms) |
| 做带工具栏、目录树、停靠面板的工作区 | [导航与窗口](#workspace) |
| 排列控件、拖动分隔条、滚动长页面 | [布局与滚动](#layout) |
| 显示进度、加载动画、提示或确认框 | [进度与反馈](#feedback) |

## 创建控件

C 和 C++ 都可以包含 `#include <algui/algui_extras.h>`。创建引擎后，在 UI 线程调用一次 `algui_extras_register(engine)`，再创建下面的扩展控件。只使用标签、按钮、普通容器、原生宿主、文本框和富文本时，引擎已经注册了所需类型。

- 表中列出类名宏的控件用 `alg_widget_create_ex` 创建，例如 `alg_widget_create_ex(parent, ALGUI_CLASS_EDIT_BOX, &rect)`。带专用创建函数的控件可以直接调用它，例如 `algui_line_chart_create(parent, &rect)`。
- `parent` 可以是 `alg_window_root(window)`，也可以是已有的面板或页面。`alg_rect` 依次填写 `x, y, w, h`。文本参数用 UTF-8。
- `alg_widget` 是按值传递的句柄，创建失败返回 `0`。父控件销毁时会一并销毁子控件。需要单独移除时调用 `alg_widget_destroy`，随后清掉自己保存的句柄。

下文的四个 C 函数都能单独复制到包含上述头文件的源文件里。例如，先定义 `alg_rect area = {16, 16, 520, 240};`，再在窗口创建后调用 `make_orders(alg_window_root(window), &area)`。在同一页放多个示例时，给它们分配不同的区域。

<a id="orders"></a>
## 数据表格

![销售订单表的冻结列、状态标签和矩形选区](images/orders.png)

[运行完整的订单录入示例](examples.md#orders)

`ALGUI_CLASS_LIST_VIEW` 可以直接展示记录，也可以按单元格编辑。做订单录入时，先定好列宽和列名，再指定哪些列用下拉框、日期框、复选框或取色器。正数列宽固定，宽度为零或负数的列平分剩余空间。

### 例一　录入订单并切换状态

```c
static alg_widget make_orders(alg_widget parent, const alg_rect *area) {
    const float widths[] = {96, 0, 112};
    const char *titles[] = {"订单号", "商品", "状态"};
    const char *states[] = {"待发货", "已发货", "已签收"};
    const char *first[]  = {"A-101", "横线笔记本", "待发货"};
    const char *second[] = {"A-102", "蓝色钢笔", "已发货"};

    alg_widget list = alg_widget_create_ex(parent, ALGUI_CLASS_LIST_VIEW, area);
    if (!list) return 0;
    algui_list_view_set_columns(list, widths, titles, 3);
    algui_list_view_set_cell_mode(list, 1);
    algui_list_view_set_column_editor(list, 2, ALG_LIST_EDIT_CHOICE);
    algui_list_view_set_column_choices(list, 2, states, 3);
    algui_list_view_set_tab_enter_edit(list, 1);
    algui_list_view_set_undo_enabled(list, 1);

    if (algui_list_view_add_row(list, first, 3) < 0 ||
        algui_list_view_add_row(list, second, 3) < 0) {
        alg_widget_destroy(list);
        return 0;
    }
    return list;
}
```

双击商品格，或选中后按 **Enter** 修改商品名。按 **Tab** 提交并进入状态列，按 **Esc** 放弃当前格的修改。

列号从 0 开始，所以第 3 列的下标是 2。需要锁定订单号时，用 `algui_list_view_set_column_defs` 定义列，并给第一列的标志加上 `ALG_LIST_COL_READONLY`。`ALG_LIST_EDIT_NONE` 表示按内容推断编辑器，仍允许编辑。

### 接入自己的数据

少量记录用上例的 `algui_list_view_add_row` 即可。已有数据库结果集或内存中的记录数组时，可以用 `algui_list_view_set_model` 绑定 `alg_item_model`。填好模型的 `struct_size` 和 `user`，提供 `row_count`、`cell_text` 两个回调。控件会按需读取可见行，绑定期间要保证 `user` 指向的数据有效。

**排序后，显示行号和模型行号可能不同。** `algui_list_view_on_cell_edit` 收到的是显示行号 `display`。用 `algui_list_view_model_row(list, display)` 取得模型行号 `id`，确认 `id >= 0` 后更新对应的订单，再调用 `algui_list_view_notify(list, id, 1)` 刷新这条记录。回调中的文本只在本次调用期间有效，异步保存前应复制。

| 操作 | 用法 |
| --- | --- |
| 复制一块数据给电子表格 | 用 `algui_list_view_select_cell_range` 选择矩形区域，再调用 `algui_list_view_copy_cells`。只需要制表符分隔的文本时用 `algui_list_view_export_tsv`。 |
| 批量粘贴 | `algui_list_view_paste_tsv` 可直接接收 TSV 文本。外部模型可在 `algui_list_view_on_cells_paste` 一次提交整批修改，跳过值为 `NULL` 的格子。成功返回非零时，不再逐格通知。 |
| 横向滚动时保留订单号 | 调用 `algui_list_view_set_frozen_columns(list, 1)` 固定首列。 |
| 拖动填充序号 | 调用 `algui_list_view_set_fill_handle(list, 1)`，拖动选区右下角的填充柄。 |

<a id="properties"></a>
## 属性表格

![属性表格的分组、布尔值、颜色和枚举](images/gallery/13.png)

设计器的属性面板通常一次只编辑一个对象。`ALGUI_CLASS_PROPERTY_GRID` 每行显示一对属性名和值，编辑方式由这一行的 `kind` 决定。同一个面板里可以同时放文本、整数、布尔值、下拉选项和颜色。

### 例二　给选中的标题设置对齐方式和文字颜色

```c
static alg_widget make_appearance(alg_widget parent, const alg_rect *area) {
    alg_widget grid = algui_prop_grid_create(parent, area);
    if (!grid) return 0;

    algui_prop_row_desc align = {0};
    align.struct_size = sizeof align;
    align.kind = ALGUI_PROP_ENUM;
    align.name_utf8 = "对齐方式";
    align.options_utf8 = "左对齐\n居中\n右对齐";
    align.value_utf8 = "居中";

    algui_prop_row_desc color = {0};
    color.struct_size = sizeof color;
    color.kind = ALGUI_PROP_COLOR;
    color.name_utf8 = "文字颜色";
    color.color_argb = 0x00265F9Eu;

    if (algui_prop_grid_add_row(grid, &align) < 0 ||
        algui_prop_grid_add_row(grid, &color) < 0) {
        alg_widget_destroy(grid);
        return 0;
    }
    return grid;
}
```

枚举选项用换行符分隔。这里的颜色字段按 `0x00RRGGBB` 填写。要跟随默认色可用 `ALGUI_PROP_COLOR_DEFAULT`。用 `algui_prop_grid_on_change` 接收用户的修改，把新值应用到当前选中的标题。切换对象时，`algui_prop_grid_set_value` 可以回填文本，不触发这条回调。

属性多时，用 `ALGUI_PROP_CATEGORY` 分组。选择字体、图片等需要另开对话框的属性，设为 `ALGUI_PROP_ELLIPSIS`，在 `algui_prop_grid_on_action` 里处理省略号按钮。

<a id="sheets"></a>
## 报表与工作表

[查看季报的排版、格式选择和工作表切换](examples.md#office)

| 控件 | 创建入口 | 典型用法 |
| --- | --- | --- |
| 斜线表格 | `algui_slash_table_create` | 用 `algui_slash_table_set_size` 设行列数，`algui_slash_table_set_diagonal_header` 画分栏表头，`algui_slash_table_set_cell_text` 填报表。可分别设置外框和内部网格线。 |
| 工作表标签栏 | `algui_sheet_tabs_create` | 用 `algui_sheet_tabs_add` 添加月份标签。在 `algui_sheet_tabs_on_change` 里切换数据源或内容页。标签栏只负责选择，工作表数据由应用保存。 |
| 单元格提示 | `algui_cell_tip_create` | 文本过长时用 `algui_cell_tip_show_if_overflow` 显示全文。斜线表格可以直接用 `algui_slash_table_set_cell_tip` 关联。 |
| 滚动位置提示 | `algui_scroll_badge_create` | 通过 `algui_scrollbar_set_badge_host` 与滚动条关联，拖动时提示当前位置。 |
| 插入表格选择器 | `algui_matrix_picker_create` | 用 `algui_matrix_picker_set_limits` 限定范围，在 `algui_matrix_picker_on_pick` 中取得用户选中的行列数，再创建表格。 |

如果需求只是把“姓名、电话、地址”三个输入框排成两列，直接用[网格布局](#layout)。表头、记录和单元格编辑都可以省掉。

<a id="documents"></a>
## 代码页与文档

![结构化代码页与配色](images/gallery/43.png)

| 内容 | 控件 | 接入方式 |
| --- | --- | --- |
| 单行、密码、多行纯文本 | `ALGUI_CLASS_EDIT_BOX` | 用 `algui_edit_box_set_multiline` 开启多行，`algui_edit_box_on_change` 接收修改。密码框用 `algui_edit_box_set_password`。 |
| 同一段落混排字体、颜色、图像 | `ALGUI_CLASS_RICH_TEXT` | 从 `algui_rich_text_set_text` 开始。可插入 RTF 片段和图片，保存带格式的内容用 `algui_rich_text_serialize`，读回用 `algui_rich_text_deserialize`。 |
| 易语言声明表和代码行 | `ALGUI_CLASS_CODE_EDITOR` | 可以直接载入 UTF-8 的 `.ecore` 源码。要自行组织行列，用 `algui_code_editor_add_row` 和 `algui_code_editor_set_cell`。 |
| 查找与替换 | `algui_find_replace_create` | 创建时传入动作回调，按用户选择的方向、大小写等条件搜索当前文档。匹配与替换由应用执行。 |
| 日志、命令输入或对话记录 | `ALGUI_CLASS_CONSOLE` | 用 `algui_console_add` 追加消息，`algui_console_add_ex` 可区分消息方向，`algui_console_on_submit` 接收用户输入。 |

### 例三　打开一页源码

```c
static alg_widget make_source(alg_widget parent, const alg_rect *area,
                              int32_t *error_line) {
    const char *source =
        ".版本 2\n\n"
        ".程序集 程序集1\n\n"
        ".子程序 _测试\n"
        ".局部变量 甲, 整数型\n\n"
        "甲 ＝ 1\n"
        "返回 ()\n";

    alg_widget editor = alg_widget_create_ex(parent, ALGUI_CLASS_CODE_EDITOR, area);
    if (!editor) return 0;
    if (!algui_code_editor_load_source(editor, source, error_line)) {
        alg_widget_destroy(editor);
        return 0;
    }
    return editor;
}
```

传入一个 `int32_t` 变量的地址接收错误行号，第一行记为 1。已有文档重新加载失败时，控件会保留原文。要让用户能撤销整页替换，用 `algui_code_editor_replace_source_undoable`。只读预览可用 `algui_code_editor_set_readonly(editor, 1)`，仍可选择、复制和折叠代码。

保存源码前，先让用户按 **Enter** 提交行内编辑。调用 `algui_code_editor_export_source(editor, NULL, 0)` 查询所需字节数，按返回值分配缓冲区后再调用一次。这个长度**包含末尾的零字节**，写文件时去掉最后一个字节。返回 0 表示当前文档不在源码模式下。

<a id="charts"></a>
## 图表与绘图

![多系列图表、占比和矢量流程图](images/analysis.png)

选择图表时，先看读者要比较什么。每分钟的负载用折线图，几个门店的销量用柱状图，订单的状态占比用饼图。

| 控件 | 创建入口 | 传入的数据 |
| --- | --- | --- |
| 折线图 | `algui_line_chart_create` | 一组等间距的数值。`algui_line_chart_set_range` 设纵轴范围，`algui_line_chart_set_show_points` 控制点标记。 |
| 柱状图 | `algui_bar_chart_create` | 用 `algui_bar_chart_set_categories` 给出分类，再用 `algui_bar_chart_add_series` 逐组添加数值。用 `algui_bar_chart_set_stacked` 切换堆叠显示。 |
| 饼图、环形图 | `algui_pie_chart_create` | 用 `algui_pie_chart_add_slice` 逐项添加标签、数值和颜色，`algui_pie_chart_set_donut_ratio` 调整中间留空的比例。 |

### 例四　显示最近八次采样的负载

```c
static alg_widget make_load_chart(alg_widget parent, const alg_rect *area) {
    const float samples[] = {28, 34, 30, 48, 63, 51, 46, 54};
    const int32_t count = (int32_t)(sizeof samples / sizeof samples[0]);
    alg_widget chart = algui_line_chart_create(parent, area);
    if (!chart) return 0;
    algui_line_chart_set_range(chart, 0, 100);
    if (algui_line_chart_set_values(chart, samples, count) != count) {
        alg_widget_destroy(chart);
        return 0;
    }
    return chart;
}
```

`algui_line_chart_set_values` 每次替换整组数据，返回实际接收的点数。当前最多保留传入数组的**前 256 点**。做滚动监视时，由应用维护最近一段数据，把最新的一段传给控件。后台采样完成后，用 `alg_engine_post` 把更新投递到 UI 线程。

### 办公绘图和图片

| 控件 | 创建入口 | 用法 |
| --- | --- | --- |
| 图片查看器 | `algui_image_view_create` | 单图用 `algui_image_view_set`，多图用 `algui_image_view_set_images`，通过 `algui_image_view_set_index` 切换。图片由调用方持有，显示期间要保留图像句柄。 |
| 矢量画布 | `algui_vector_canvas_create` | 用 `algui_vector_canvas_add_shape` 添加矩形、椭圆或箭头连线，用 `algui_vector_canvas_set_snap` 配置吸附。在 `algui_vector_canvas_on_change` 中记录修改。 |
| 标尺 | `algui_ruler_create` | 设置方向、单位和缩放，通过 `algui_ruler_on_marker_change` 同步页边距或段落缩进。 |
| 样式选择器 | `algui_style_picker_create` | 用 `algui_style_picker_set_kind` 选择线型、底纹或箭头，将 `algui_style_picker_on_change` 返回的选项应用到图形。 |
| 艺术字 | `algui_art_text_create` | 用 `algui_art_text_set_text` 和 `algui_art_text_set_effect` 设置文本与效果，`algui_art_text_set_arc_span` 设置圆弧角度，单位为度。 |
| 印章图形 | `algui_seal_stamp_create` | 选择外形、环线和颜色，分别设置上弧、中央和底部文字。 |

<a id="forms"></a>
## 表单与输入

[查看输入控件截图](gallery.md#input) · [日期和颜色选择器](gallery.md#office)

### 文本和操作按钮

| 控件 | 创建入口或类名 | 用法 |
| --- | --- | --- |
| 标签 | `alg_label_create` | 放置字段名或说明，用 `alg_widget_set_text` 更新。长文本可开启 `alg_widget_set_text_wrap`。 |
| 按钮 | `alg_button_create` | 用 `alg_widget_on_click` 绑定保存、提交等操作。 |
| 图标按钮 | `ALGUI_CLASS_ICON_BUTTON` | 用 `algui_icon_button_set_icon` 配图，调整图标大小及其与文字的间距。 |
| 图片按钮 | `ALGUI_CLASS_IMAGE_BUTTON` | 用 `algui_image_button_set_states_in_row` 从一排图片取不同状态，`algui_image_button_set_nine_margins` 指定九宫格边距。 |
| 分体按钮 | `algui_split_button_create` | 主按钮通过 `algui_split_button_on_click` 执行默认操作，箭头通过 `algui_split_button_on_dropdown` 打开其他选项。 |
| 超链接 | `algui_hyperlink_create` | 在 `algui_hyperlink_on_activate` 中打开帮助页、执行跳转或调用应用命令。 |

### 选择和调整数值

| 控件 | 创建入口或类名 | 用法 |
| --- | --- | --- |
| 复选框 | `ALGUI_CLASS_CHECK_BOX` | 可同时选多项。`algui_check_box_set_checked` 设置勾选状态，`algui_check_box_is_checked` 读取。 |
| 单选框 | `ALGUI_CLASS_RADIO` | 同一直接父控件下的单选框默认互斥。跨容器分组时，用 `algui_radio_set_group` 设置相同的非零组号。 |
| 开关 | `ALGUI_CLASS_SWITCH` | 适合即时生效的开关项。`algui_switch_set_on` 设当前值，`algui_switch_set_variant` 切换外观。 |
| 分段选择器 | `ALGUI_CLASS_SEGMENTED` | 用 `algui_segmented_add` 加入“日、周、月”等短选项，在 `algui_segmented_on_change` 里切换视图。 |
| 组合框 | `ALGUI_CLASS_COMBO_BOX` | 用 `algui_combo_box_add_item` 逐项添加或 `algui_combo_box_set_model` 绑定模型，允许手输时开启 `algui_combo_box_set_editable`。 |
| 整数输入框 | `algui_number_box_create` | 用 `algui_number_box_set_range` 和 `algui_number_box_set_step` 限制数量、份数等整数输入。 |
| 滑块 | `ALGUI_CLASS_SLIDER` | 用 `algui_slider_set_range` 设范围，通过 `algui_slider_on_change` 实时预览亮度或缩放比例。 |
| 快捷键输入框 | `algui_hotkey_box_create` | 用 `algui_hotkey_box_set_rules` 限制修饰键组合，在 `algui_hotkey_box_on_change` 里保存。 |
| IPv4 地址框 | `algui_ip_address_create` | 分四段输入，用 `algui_ip_address_set_field_range` 为指定段设置取值范围。 |

### 日期、颜色、字体和文件

| 控件 | 创建入口或类名 | 用法 |
| --- | --- | --- |
| 月历 | `ALGUI_CLASS_CALENDAR` | 直接在页面上展示月份。`algui_calendar_set_date` 设初值，`algui_calendar_on_pick` 接收选择。 |
| 日期框 | `ALGUI_CLASS_DATE_BOX` | 表单中占一行，需要时展开月历。用 `algui_date_box_set_format` 指定格式。 |
| 调色板 | `algui_color_palette_create` | 在页面上直接展示色块，用 `algui_color_palette_set_colors` 换成业务常用色。 |
| 取色器 | `algui_color_picker_create` | 展开调色板。`algui_color_picker_on_change` 用于预览，`algui_color_picker_on_commit` 处理确认。 |
| 字体对话框 | `algui_font_dialog_create` | 选择字体、字形及字号，通过 `algui_font_dialog_result` 获取结果。 |
| 文件对话框 | `algui_file_dialog_create` | 通过 `algui_file_dialog_selected_count` 和 `algui_file_dialog_selected_path` 依次读取所选路径。 |
| 文件路径框 | `algui_edit_file_create` | 在输入框旁放浏览按钮。`algui_edit_file_set_filters` 限制文件类型，`algui_edit_file_on_change` 接收路径变更。 |

<a id="workspace"></a>
## 导航与窗口

[查看导航控件截图](gallery.md#layout) · [多文档和停靠面板](gallery.md#workspace)

| 控件 | 创建入口或类名 | 用法 |
| --- | --- | --- |
| 菜单栏 | `ALGUI_CLASS_MENU_BAR` | 用 `algui_menu_bar_add` 组织“文件、编辑、视图”等顶层菜单。 |
| 弹出菜单 | `ALGUI_CLASS_MENU` | 用 `algui_menu_add_item` 添加命令，通过 `algui_menu_popup` 弹出，在 `algui_menu_on_pick` 里分发命令。 |
| 工具栏 | `ALGUI_CLASS_TOOLBAR` | 用 `algui_toolbar_add_item` 添加常用命令，`algui_toolbar_on_command` 处理点击。 |
| 状态栏 | `ALGUI_CLASS_STATUSBAR` | 用 `algui_status_bar_add_panel` 分区，`algui_status_bar_add_spring` 插入可伸缩的区域。 |
| 树形目录 | `ALGUI_CLASS_TREE` | 小目录用 `algui_tree_insert` 逐项插入，已有层级数据用 `algui_tree_set_model`。在 `algui_tree_on_select` 中更新详情页。 |
| 卷帘菜单 | `algui_roll_menu_create` | 用 `algui_roll_menu_add_group` 和 `algui_roll_menu_add_item` 建立分组导航，在 `algui_roll_menu_on_item_select` 中切换页面。 |
| 选项卡 | `ALGUI_CLASS_TAB` | `algui_tab_add_page` 返回页面容器。把页面内容建在里面。关闭前可用 `algui_tab_on_closing` 处理未保存的修改。 |
| 页面容器 | `ALGUI_CLASS_PAGE_HOST` | `algui_page_host_add` 创建页根，`algui_page_host_show` 显示整页。支持滑动、淡入、焦点恢复和返回手势。 |
| 停靠面板 | `algui_dock_create` | `algui_dock_add` 返回放置内容的容器。可按窗口边缘或已有面板分割，也可合并成一组选项卡。 |
| 多文档工作区 | `algui_mdi_create` | 在同一区域管理多个可移动的文档子窗，用 `algui_mdi_active` 取得当前子窗。 |
| 文档子窗 | `algui_mdi_add_child` | 通过 `algui_mdi_content` 取得实际放内容的容器。`algui_mdi_close` 会销毁该文档的整棵控件树。 |
| 原生窗口宿主 | `alg_native_host_create` | 通过 `alg_native_host_attach` 嵌入已有的原生子窗口，用 `alg_native_host_set_adapter` 接收宿主状态变化。 |

**搭一个设计器工作区。** 先用 `algui_dock_add(dock, "编辑区", 0, ALGUI_DOCK_CENTER)` 建中央区域，保存返回的 `center`。再用 `algui_dock_add(dock, "属性", center, ALGUI_DOCK_RIGHT)` 在右侧建属性面板。每个区域的第一个子控件会填满区域。中央需要并排查看文档时放 MDI，需要一次显示一页时放选项卡。右侧直接放属性表格。

<a id="layout"></a>
## 布局与滚动

| 控件 | 创建入口或类名 | 用法 |
| --- | --- | --- |
| 普通容器 | `alg_container_create` | 当子控件有固定坐标，或应用自己计算位置时使用。用 `alg_widget_set_bounds` 更新位置与尺寸。 |
| 分组框 | `ALGUI_CLASS_GROUP_BOX` | 用带标题的边框把相关的设置项放在一起。 |
| 水平布局 | `ALGUI_CLASS_ROW` | 从左到右排布工具按钮、表单字段等子控件。 |
| 垂直布局 | `ALGUI_CLASS_COLUMN` | 从上到下排列标题、内容和操作区。 |
| 网格布局 | `ALGUI_CLASS_GRID` | 父容器用 `ALGUI_STYLE_GRID_COLUMNS` 指定列数，子控件用 `ALGUI_STYLE_GRID_ROW` 和 `ALGUI_STYLE_GRID_COL` 指定位置。 |
| 锚点布局 | `ALGUI_CLASS_ANCHOR` | 按边距和锚点定位，例如窗口变宽时，让确认按钮贴着右下角。 |
| 分隔条 | `algui_splitter_create` | 用 `algui_splitter_add` 登记面板，用 `algui_splitter_set_sizes` 和 `algui_splitter_set_min` 设初始尺寸与最小尺寸。 |
| 手风琴面板 | `algui_accordion_create` | 先在面板下创建内容控件，再用 `algui_accordion_add_group` 关联分组标题。内容高度设为 0 时，展开后填满剩余空间。 |
| 滚动视图 | `ALGUI_CLASS_SCROLL_VIEW` | 长表单放在这里。校验失败时，用 `algui_scroll_view_scroll_to` 把出错字段移入可视区。 |
| 滚动条 | `ALGUI_CLASS_SCROLLBAR` | 自绘内容可单独设置范围、位置和滚动回调。已有宿主的滚动条可以用 `algui_scrollbar_from_host` 取得。 |

使用行、列、网格或锚点布局时，把控件创建在对应容器下。由文字决定高度的字段可以把 `ALGUI_STYLE_HEIGHT` 设为 `"auto"`。需要立即读取排版后的坐标时，先调用 `algui_layout_apply`。

<a id="feedback"></a>
## 进度与反馈

[查看进度条、加载动画和对话框](gallery.md#dialogs) · [动效示例](examples.md#motion)

| 控件 | 创建入口或类名 | 用法 |
| --- | --- | --- |
| 进度条 | `ALGUI_CLASS_PROGRESS_BAR` | 用 `algui_progress_bar_set_progress` 传入 0 到 1 的比例。完成 65% 时传 `0.65f`。 |
| 环形进度 | `algui_circle_progress_create` | 用 `algui_circle_progress_set_range` 设范围，`algui_circle_progress_set` 更新当前值。 |
| 加载动画 | `ALGUI_CLASS_SPINNER` | 任务耗时未知时显示旋转圆点。等待结束后将 `ALGUI_STYLE_SPINNER_RUNNING` 设为 0，停止请求动画帧。 |
| 短消息 | `algui_toast_show` | 提示“已保存”等结果。到时自行销毁，需要提前结束时用 `algui_toast_dismiss`。 |
| 悬停提示 | `algui_tooltip_attach` | 直接传入已有控件和提示文字，适合只显示图标的按钮。 |
| 遮罩 | `ALGUI_CLASS_OVERLAY` | 覆盖并拦住下层界面的鼠标操作，`ALGUI_STYLE_OVERLAY_MASK` 设置遮罩颜色。 |
| 消息对话框 | `algui_message_dialog_create` | 需要明确答复时，用 `algui_message_dialog_on_result` 处理按钮选择。可带验证复选框、单选项或进度条。 |
| 自定义弹层 | `algui_popup_open` | 把普通控件组合成临时面板，适合筛选条件、参数设置等内容。 |

## 查阅接口

- [基础控件、窗口与事件](../include/algui/algui.h)
- [扩展控件、编辑器和数据模型](../include/algui/algui_extras.h)
- [表格选区、剪贴板、图表与办公绘图](../include/algui/algui_office.h)
- [停靠面板](../include/algui/algui_dock.h) 和 [多文档工作区](../include/algui/algui_mdi.h)
