# 控件画廊

[首页](../README.md) · [快速上手](getting-started.md) · [控件手册](widgets.md) · [订单、报表与动效](examples.md)

画廊收录 48 个示例。点击表格里的控件名查看大图，点击函数名阅读该页源码。一个示例可以同时使用几个控件，例如“数字与热键”这一页同时放了数字微调框和快捷键输入框。

```powershell
cmake --build build --target algui_gallery
.\build\algui_gallery.exe
```

上面的命令使用[教程](getting-started.md)中的 Ninja 构建目录。Linux 可运行 `./build/algui_gallery`。独立构建默认开启 `ALGUI_BUILD_DEMO` 与 `ALGUI_BUILD_DECL`，画廊需要这两个选项。

- 在搜索框输入“表格”，可以同时找到数据表格和属性表格。点开其中一个，再用右侧的属性栏换颜色、改字号或调整行高。点击 **重置** 恢复示例初始设置。
- 已知编号时可以直接运行 `.\build\algui_gallery.exe --demo 11`。只想导出图片时，加上 `--shot table.png` 就会在当前目录保存一张 PNG。
- 控件本身的创建方法见[控件手册](widgets.md)。窗口、筛选和搜索的实现见 [gallery_main.cpp](../examples/gallery/gallery_main.cpp)，右侧属性栏见 [gallery_common.h](../examples/gallery/gallery_common.h)。

[输入](#input) · [选择与数据](#data) · [导航和布局](#layout) · [反馈与弹窗](#dialogs) · [图表和办公](#office) · [编辑器与工作区](#workspace)

<a id="input"></a>
## 输入与按钮

![编辑框](images/gallery/06.png)

| 编号 | 截图 | 试一试 | 源码 |
| --- | --- | --- | --- |
| 1 | [按钮与开关](images/gallery/01.png) | 比较悬停、按下、选中三种状态，调整开关的动画时长。 | [demo_buttons](../examples/gallery/gallery_demos_basic.cpp#L23) |
| 2 | [图标与九宫格](images/gallery/02.png) | 比较图标位置和不同宽度下的按钮边角。 | [demo_icon_image_buttons](../examples/gallery/gallery_demos_basic.cpp#L93) |
| 3 | [分体按钮](images/gallery/03.png) | 分别点击按钮主体和右边的箭头。 | [demo_split_button](../examples/gallery/gallery_demos_basic.cpp#L178) |
| 4 | [标签与超链接](images/gallery/04.png) | 把指针移到不同链接上，再点击查看触发的链接。 | [demo_label_hyperlink](../examples/gallery/gallery_demos_basic.cpp#L246) |
| 5 | [单选与复选框](images/gallery/05.png) | 切换互斥选项，试试把勾选框移到文字右边。 | [demo_check_radio](../examples/gallery/gallery_demos_basic.cpp#L288) |
| 6 | [编辑框](images/gallery/06.png) | 拖选文字，再切换输入焦点，比较选区颜色。 | [demo_edit_box](../examples/gallery/gallery_demos_basic.cpp#L335) |
| 7 | [富文本框](images/gallery/07.png) | 选中会议纪要中的一段，加粗后插入新行。 | [demo_rich_text](../examples/gallery/gallery_demos_basic.cpp#L447) |
| 8 | [数字与热键](images/gallery/08.png) | 用箭头微调数字，在热键框按下组合键。 | [demo_number_hotkey](../examples/gallery/gallery_demos_basic.cpp#L501) |
| 9 | [IP 地址与文件路径](images/gallery/09.png) | 逐段输入 IPv4 地址，从浏览按钮打开文件选择器。 | [demo_ip_edit_file](../examples/gallery/gallery_demos_basic.cpp#L553) |

<a id="data"></a>
## 选择与数据

![属性表格](images/gallery/13.png)

| 编号 | 截图 | 试一试 | 源码 |
| --- | --- | --- | --- |
| 10 | [组合框](images/gallery/10.png) | 插入、删除选项，对比允许输入和只读的两种下拉框。 | [demo_combo_box](../examples/gallery/gallery_demos_basic.cpp#L588) |
| 11 | [数据表格](images/gallery/11.png) | 双击编辑项目预算，按 Tab 连续录入，拖动填充柄。 | [demo_list_view](../examples/gallery/gallery_demos_basic.cpp#L745) |
| 12 | [树形列表](images/gallery/12.png) | 展开目录，观察树节点的层次和缩进。 | [demo_tree](../examples/gallery/gallery_demos_basic.cpp#L819) |
| 13 | [属性表格](images/gallery/13.png) | 折叠分组，修改标题、颜色、宽度和可见性。 | [demo_property_grid](../examples/gallery/gallery_demos_basic.cpp#L900) |
| 14 | [菜单与菜单栏](images/gallery/14.png) | 从菜单栏或按钮弹出菜单，观察选项回调。 | [demo_menu_bar](../examples/gallery/gallery_demos_basic.cpp#L949) |
| 15 | [工具栏与状态栏](images/gallery/15.png) | 点击工具按钮，在下方状态栏查看反馈。 | [demo_toolbar_statusbar](../examples/gallery/gallery_demos_basic.cpp#L1003) |

<a id="layout"></a>
## 导航和布局

![卷帘菜单](images/gallery/20.png)

| 编号 | 截图 | 试一试 | 源码 |
| --- | --- | --- | --- |
| 16 | [选项卡](images/gallery/16.png) | 切换页面，在属性栏修改标签的位置。 | [demo_tab](../examples/gallery/gallery_demos_basic.cpp#L1045) |
| 17 | [分组与分段](images/gallery/17.png) | 切换分段选项，观察选中背景的移动。 | [demo_group_segmented](../examples/gallery/gallery_demos_basic.cpp#L1070) |
| 18 | [分隔条](images/gallery/18.png) | 拖动栏与栏之间的手柄，改变各栏宽度。 | [demo_splitter](../examples/gallery/gallery_demos_basic.cpp#L1111) |
| 19 | [手风琴](images/gallery/19.png) | 展开两组内容，试试只允许打开一组时的效果。 | [demo_accordion](../examples/gallery/gallery_demos_basic.cpp#L1155) |
| 20 | [卷帘菜单](images/gallery/20.png) | 展开导航组，切换普通布局和 Outlook 布局。 | [demo_roll_menu](../examples/gallery/gallery_demos_basic.cpp#L1192) |
| 21 | [滚动容器](images/gallery/21.png) | 用滚轮浏览长内容，调整滚动条宽度。 | [demo_scroll_view](../examples/gallery/gallery_demos_basic.cpp#L1304) |
| 22 | [流式布局](images/gallery/22.png) | 改变按钮间距，观察下一行从哪个按钮开始。 | [demo_flex_layout](../examples/gallery/gallery_demos_basic.cpp#L1337) |
| 23 | [网格与锚定](images/gallery/23.png) | 对照网格里的控件与按边角定位的控件。 | [demo_grid_anchor](../examples/gallery/gallery_demos_basic.cpp#L1379) |
| 24 | [线性布局](images/gallery/24.png) | 比较固定高度和占用剩余空间的区域。 | [demo_column_layout](../examples/gallery/gallery_demos_basic.cpp#L1425) |

<a id="dialogs"></a>
## 反馈与弹窗

![进度条与进度环](images/gallery/25.png)

| 编号 | 截图 | 试一试 | 源码 |
| --- | --- | --- | --- |
| 25 | [进度条与进度环](images/gallery/25.png) | 拖动滑块，比较直线和圆环如何表达同一进度。 | [demo_progress](../examples/gallery/gallery_demos_advanced.cpp#L12) |
| 26 | [滑块与加载动画](images/gallery/26.png) | 调整滑块，观察数值与旋转指示器。 | [demo_slider_spinner](../examples/gallery/gallery_demos_advanced.cpp#L69) |
| 27 | [消息框](images/gallery/27.png) | 打开对话框，选择操作后查看返回值。 | [demo_message_dialog](../examples/gallery/gallery_demos_advanced.cpp#L113) |
| 28 | [文件与字体对话框](images/gallery/28.png) | 打开文件选择器，或预览字体、字号和字形。 | [demo_file_font_dialogs](../examples/gallery/gallery_demos_advanced.cpp#L161) |
| 29 | [查找与替换](images/gallery/29.png) | 填写查找内容，切换全字匹配和大小写选项。 | [demo_find_replace](../examples/gallery/gallery_demos_advanced.cpp#L230) |
| 30 | [气泡与通知](images/gallery/30.png) | 对比悬停提示、短时通知和滚动页码。 | [demo_tooltip_toast](../examples/gallery/gallery_demos_advanced.cpp#L264) |

<a id="office"></a>
## 图表与办公

![表格与线型选择器](images/gallery/39.png)

| 编号 | 截图 | 试一试 | 源码 |
| --- | --- | --- | --- |
| 31 | [颜色选择器](images/gallery/31.png) | 从预设色板取色，或在色彩区域内精调。 | [demo_color_picker](../examples/gallery/gallery_demos_advanced.cpp#L298) |
| 32 | [月历与日期框](images/gallery/32.png) | 在月历上选择一天，再展开日期框。 | [demo_calendar_date](../examples/gallery/gallery_demos_advanced.cpp#L343) |
| 33 | [图片轮播](images/gallery/33.png) | 用前后翻页按钮切换图片，查看位置指示点。 | [demo_image_view](../examples/gallery/gallery_demos_advanced.cpp#L372) |
| 34 | [折线图](images/gallery/34.png) | 查看一组数据点连接成的趋势线。 | [demo_line_chart](../examples/gallery/gallery_demos_advanced.cpp#L402) |
| 35 | [饼图与环形图](images/gallery/35.png) | 比较各扇区占比，调整立体厚度。 | [demo_pie_chart](../examples/gallery/gallery_demos_advanced.cpp#L424) |
| 36 | [分组柱形图](images/gallery/36.png) | 查看同一季度的多个系列，比较柱形高度。 | [demo_bar_chart](../examples/gallery/gallery_demos_advanced.cpp#L458) |
| 37 | [斜线表头与复合边框](images/gallery/37.png) | 观察表头分区、合计行和多重边框的交点。 | [demo_slash_table](../examples/gallery/gallery_demos_advanced.cpp#L495) |
| 38 | [标尺](images/gallery/38.png) | 查看水平和垂直刻度、缩进标记和边距。 | [demo_ruler](../examples/gallery/gallery_demos_advanced.cpp#L560) |
| 39 | [表格与线型选择器](images/gallery/39.png) | 选择表格行列数，比较线型、底纹和箭头。 | [demo_pickers](../examples/gallery/gallery_demos_advanced.cpp#L603) |
| 40 | [工作表标签](images/gallery/40.png) | 切换工作表，查看当前页的名称。 | [demo_sheet_tabs](../examples/gallery/gallery_demos_advanced.cpp#L641) |
| 41 | [矢量画布](images/gallery/41.png) | 选中图形，拖动边角缩放，拖动上方手柄旋转。 | [demo_vector_canvas](../examples/gallery/gallery_demos_advanced.cpp#L679) |
| 42 | [艺术字与印章](images/gallery/42.png) | 对照弧形文字、圆形与椭圆形样章。 | [demo_art_seal](../examples/gallery/gallery_demos_advanced.cpp#L729) |

<a id="workspace"></a>
## 编辑器与工作区

![Dock 停靠面板](images/gallery/46.png)

| 编号 | 截图 | 试一试 | 源码 |
| --- | --- | --- | --- |
| 43 | [代码编辑器](images/gallery/43.png) | 折叠条件分支，开关网格线，修改关键字颜色。 | [demo_code_editor](../examples/gallery/gallery_demos_advanced.cpp#L786) |
| 44 | [日志控制台](images/gallery/44.png) | 比较不同级别的日志颜色，追加或清空内容。 | [demo_console](../examples/gallery/gallery_demos_advanced.cpp#L825) |
| 45 | [MDI 多文档](images/gallery/45.png) | 移动两个子窗口，改变前后顺序。 | [demo_mdi](../examples/gallery/gallery_demos_advanced.cpp#L857) |
| 46 | [Dock 停靠面板](images/gallery/46.png) | 拖动分隔线，切换底部面板的标签页。 | [demo_dock](../examples/gallery/gallery_demos_advanced.cpp#L886) |
| 47 | [声明式换肤](images/gallery/47.png) | 在浅色、深色和暖色之间切换，再点击按钮查看命令。 | [demo_declarative](../examples/gallery/gallery_demos_advanced.cpp#L912) |
| 48 | [缓动与原生宿主](images/gallery/48.png) | 切换缓动函数，观察曲线和圆点的运动。 | [demo_easing_window](../examples/gallery/gallery_demos_advanced.cpp#L1034) |
