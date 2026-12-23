# 销售订单、办公报表、文本编辑与动效

[首页](../README.md) · [快速上手](getting-started.md) · [48 个控件示例](gallery.md) · [控件手册](widgets.md)

按[上手教程](getting-started.md)配置好 `build` 目录后，在仓库根目录编译。四个程序相互独立，可以只构建感兴趣的目标。

```sh
cmake --build build --target algui_data_grid algui_office_demo algui_edit_demo algui_micro_demo
```

下面的启动命令适用于 Windows 和 Ninja。Linux 将 `.\build\程序名.exe` 换成 `./build/程序名`。示例数据保存在内存里，重新打开即可恢复初始状态。

<a id="orders"></a>
## 销售订单

```powershell
.\build\algui_data_grid.exe
```

![订单表中框选单价和数量，切换一笔订单的状态，再撤销和重做](images/orders.gif)

1. 在“单价”和“数量”两列拖出选区，按 **Ctrl+C**，粘贴到电子表格。拖动选区右下角的小方块可以继续填充。
2. 找到订单 **SO-260905**，点击这一行，再点右上角的 **修改状态**。选“生产中”，按 **Enter**。顶部的“待复核”从 3 笔变为 2 笔。
3. 点 **撤销** 和 **重做**，观察状态标签和笔数。点“单价”表头排序，再编辑一笔订单，核对订单编号。
4. 拖宽产品名称列，横向滚动。左边的订单编号和客户名称会留在原处。

[查看选区大图](images/orders.png) · [查看下拉编辑大图](images/order-edit.png) · [销售订单源码](../examples/data_grid.cpp)

### 接上自己的订单数据

这个例子用了外部数据模型。读代码时，顺着一次编辑的先后顺序看就容易理解。

| 位置 | 负责的事 |
| --- | --- |
| `Orders`、`row_count`、`cell_text` | 保存订单，按行列提供控件当前需要的文字。 |
| `compare` | 单价、数量按数字排序，其他列按文本排序。 |
| `draw_status` | 只给状态列画彩色标签，复制和排序仍用原来的状态文字。 |
| `commit` | 用 `algui_list_view_model_row` 把显示行号换成数据行号，写回订单，再通知表格刷新。 |
| `commit_block` | 粘贴或填充一整块区域时，先按当前顺序写完所有单元格，最后再通知表格重新排序。 |

如果只需要录入几行数据，直接用[控件手册中的简版订单表](widgets.md#orders)就够了。给表格加下拉列和保存回调的 C 示例见[常用操作](usage.md#table)。

<a id="office"></a>
## 区域销售季报

```powershell
.\build\algui_office_demo.exe
```

![切换季报外框与底纹、恢复格式、切到销售分析，再切换图表透视效果](images/office.gif)

**区域销售季报** 这一页演示报表排版。右侧选择线型，左边整张表的外边框随之变化。再选一种底纹，只有合计行会改变。点击 **恢复默认格式** 即可还原。

**销售分析** 这一页把相同的季度数据放到分组柱形图和饼图里。右上角可以切换平面图和立体图。下方的审批流程用矢量画布绘制，选中“财务复核”后，可以拖动节点或用手柄调整大小。

[季报大图](images/report.png) · [分析页大图](images/analysis.png) · [两页完整源码](../examples/office.cpp)

要在自己的窗口里复用其中一部分，可以先打开单项演示，对照[报表与工作表接口](widgets.md#sheets)。

| 单项演示 | 画廊编号 | 主要用途 |
| --- | --- | --- |
| [斜线表头](images/gallery/37.png) | 37 | 一格内排多个标题，分别设置表头线、内框和外框。 |
| [标尺](images/gallery/38.png) | 38 | 指定单位、原点、页边距和缩进标记。 |
| [样式选择器](images/gallery/39.png) | 39 | 通过选择回调把线型和底纹应用到表格。 |
| [工作表标签](images/gallery/40.png) | 40 | 切换标签时改变两个页面容器的可见性。 |
| [矢量画布](images/gallery/41.png) | 41 | 添加图形、选中节点、拖动与缩放。 |
| [艺术字与印章](images/gallery/42.png) | 42 | 排列弧形文字，绘制圆形和椭圆形样章。 |

<a id="edit"></a>
## 文本编辑

```powershell
.\build\algui_edit_demo.exe
```

在第一行拖选文字，按住 Shift 单击可扩展选区，右键打开编辑菜单。第二行在失去焦点后仍显示选区。只读框允许选择和复制，密码框用圆点遮住输入。

在多行框中用上下方向键穿过较短的行，再移回长行，观察光标回到先前的列。最后一个输入框用 Tab 对齐各列。

[查看效果](images/edit.png) · [文本编辑源码](../examples/edit_demo.cpp)

<a id="motion"></a>
## 动效与交互

在手机上体验同一套 180 项动效，可打开[移动端画廊与手势说明](mobile.md#动效画廊)。在 Windows 上运行下面的命令打开第一组。

```powershell
.\build\algui_micro_demo.exe --set 1
```

![日夜开关、弹性点赞、完成勾选、下载与收藏的点击过程](images/buttons.gif)

点右上角的日夜开关可以给整个窗口换色。卡片下方有操作提示，部分效果会跟随鼠标移动。使用滚轮往下翻，每组有 30 项。省略 `--set` 会打开全部 180 项。

| 启动参数 | 预览 | 可以试试 | 源码 |
| --- | --- | --- | --- |
| `--set 1` | [开关按钮](images/buttons.gif) | 点击爱心、下载和收藏，再点一次日夜开关。 | [set_1.cpp](../examples/micro_demo/set_1.cpp) |
| `--set 2` | [导航标签](images/motion2.png) | 切换标签，观察指示线的移动。 | [set_2.cpp](../examples/micro_demo/set_2.cpp) |
| `--set 3` | [矢量路径](images/paths.gif) | 重新书写签名，拨动琴弦，改变心电波形的频率。 | [set_3.cpp](../examples/micro_demo/set_3.cpp) |
| `--set 4` | [滤镜融合](images/motion4.png) | 移动或点击卡片，观察投影、模糊和液滴的边缘。 | [set_4.cpp](../examples/micro_demo/set_4.cpp) |
| `--set 5` | [3D 透视](images/motion5.png) | 翻转卡片，移动鼠标改变倾角。 | [set_5.cpp](../examples/micro_demo/set_5.cpp) |
| `--set 6` | [输入反馈](images/motion6.png) | 对比输入、确认和出错时的反馈。 | [set_6.cpp](../examples/micro_demo/set_6.cpp) |

![浅色主题下的路径生长、流光、示波正弦、轨道和雷达](images/paths.gif)

这些卡片是绘制与交互示例。要复用某一种效果，先在对应的 `set_*.cpp` 文件里搜卡片标题，找到绘制函数和点击、悬停回调。窗口如何分发鼠标与计时事件，见[示例主程序](../examples/micro_interactions_demo.cpp)。内置控件的创建函数见[控件手册](widgets.md)。

## 保存图片和动图

加上 `--shot` 可以把窗口内容直接写到 PNG。下面几条命令分别保存下拉菜单、销售分析页和两排动效卡片。

```powershell
.\build\algui_data_grid.exe --edit --shot order-edit.png
.\build\algui_office_demo.exe --page 2 --shot analysis.png
.\build\algui_micro_demo.exe --set 5 --light --rows 2 --click-visible 8 --shot motion.png
```

连续导出用 `--frames`，目录需要提前建好。程序每秒绘制 25 帧，4 秒共 100 张，文件名从 `000.png` 到 `099.png`。请使用空目录，以免覆盖同名文件。安装 FFmpeg 后可将这组图片编码为循环 GIF。

```powershell
New-Item -ItemType Directory frames
.\build\algui_micro_demo.exe --set 3 --light --rows 2 --frames frames
ffmpeg -framerate 25 -i frames/%03d.png -filter_complex "[0:v]split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle" -loop 0 paths.gif
```

要录制开关效果，把 `--set 3 --light` 换成 `--set 1 --click-visible 10`，程序会依次点击前两排卡片。
