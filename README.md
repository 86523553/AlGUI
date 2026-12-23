# AlGUI

用 C 或 C++ 编写 Windows 和 Linux 桌面应用。AlGUI 自带表格、富文本、代码编辑器、图表和停靠面板。Windows 可选 Direct2D 或 Skia，Linux 使用 X11 和 Skia。

[快速上手](docs/getting-started.md) · [Android 与 iOS 示例](docs/mobile.md) · [控件画廊](docs/gallery.md) · [表格、报表与动效](docs/examples.md) · [控件手册](docs/widgets.md) · [应用开发](docs/usage.md) · [C 接口索引](docs/API.md)

![AlGUI 控件画廊，按用途分为六组的 48 个示例](docs/images/gallery.png)

打开画廊，搜“编辑框”或“表格”。左边可以直接输入、拖选，右边能改颜色、字号和边框。想单独看某个控件，可以从[画廊目录](docs/gallery.md)按编号打开，也可以直接看截图和源码。

## 运行画廊

Windows 安装 Visual Studio 的“使用 C++ 的桌面开发”工作负载，在 Developer PowerShell 中运行下面的命令。这条路线使用系统自带的 Direct2D。

```powershell
git clone https://github.com/AlongsCode/AlGUI.git
cd AlGUI
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=d2d -DBUILD_TESTING=OFF
cmake --build build --target algui_gallery
.\build\algui_gallery.exe
```

Linux 和 Windows 的 Skia 配置见[构建与接入](docs/getting-started.md)。如果想从几行 C 代码开始，可以先读 [basic_window.c](examples/basic_window.c)，再跟着教程[写一个计数器](docs/getting-started.md#counter)。

## 动效与交互

`algui_micro_demo` 有 6 组共 180 个交互示例。点一下签名，笔迹会重新写一遍。把鼠标移到琴弦上，再移开，看看它怎么回弹。

![矢量路径动效，包含手写签名、心电波形、卫星轨道和雷达扫描](docs/images/paths.gif)

[查看六组动效和运行方法](docs/examples.md#motion) · [矢量路径源码](examples/micro_demo/set_3.cpp) · [开关与按钮动图](docs/images/buttons.gif)

## 数据表格

销售订单示例用一张表演示连续录入。双击数量，输入新值，按 Tab 进入状态列。选好状态后按 Enter 确认，表格上方的统计也会更新。拖选一片单元格可以复制到电子表格。

![在销售订单中框选、修改状态、撤销和重做](docs/images/orders.gif)

[运行订单表](docs/examples.md#orders) · [下拉编辑大图](docs/images/order-edit.png) · [数据模型与单元格编辑](docs/widgets.md#orders) · [完整源码](examples/data_grid.cpp)

## 办公报表与图表

同一组销售数据，第一页排成季报，第二页用柱形图和饼图对比各区域的营收。可以在报表右侧换边框、试底纹，也可以在分析页拖动审批流程里的节点。

![区域销售季报，左侧为带斜线表头和合计底纹的报表，右侧是边框与底纹选择器](docs/images/report.png)

![区域销售分析，包含分组柱形图、饼图、回款进度环图和审批流程](docs/images/analysis.png)

[查看报表操作动图](docs/examples.md#office) · [报表控件用法](docs/widgets.md#sheets) · [完整源码](examples/office.cpp)

## 编辑器与工作区

代码页把声明区排成表格，把条件分支画成流程线。点击行号旁的箭头可以折叠代码。画廊里还能单独试用[属性表格](docs/images/gallery/13.png)、[多文档窗口](docs/images/gallery/45.png)和[停靠面板](docs/images/gallery/46.png)。

![结构化代码编辑器，含参数表、局部变量、折叠标记和语法着色](docs/images/gallery/43.png)

[创建代码页](docs/widgets.md#documents) · [窗口与停靠](docs/widgets.md#workspace) · [编辑器示例源码](examples/gallery/gallery_demos_advanced.cpp)

## 接入项目

从源码构建需要 CMake 3.20 及支持 C++23 `std::expected` 的编译器和标准库。AlGUI 对外提供 C 接口，C 和 C++20 应用都可以使用。把仓库放在工程的 `along` 子目录，已有 CMake 目标只需链接 `AlGUI::algui`。

```cmake
add_subdirectory(along)
target_link_libraries(my_app PRIVATE AlGUI::algui)
```

| 想做什么 | 从这里开始 |
| --- | --- |
| 创建窗口、放置按钮、处理点击 | [第一个窗口](docs/getting-started.md) |
| 查控件名、创建函数和事件 | [控件手册](docs/widgets.md) · [公共头文件](include/algui) |
| 根据内容排版、加载 SVG、用 JSON 和 CSS 写界面 | [控件与常用操作](docs/usage.md) |
| 从工作线程更新界面，接收文件、操作剪贴板和托盘 | [应用开发](docs/usage.md#tasks) |
| 在手机上体验 180 项动效与色卡示例 | [移动端接入（实验性）](docs/mobile.md) |
| 接入已有事件循环、处理触屏滑动和笔输入 | [宿主与多点输入](docs/hosting.md) |
| 按功能选择头文件、查看自定义控件接口 | [模块索引](docs/modules.md) · [控件类与事件](include/algui/algui.h#L435) |
| 用安装目录构建 C 或 C++ 程序 | [本地安装与消费端](docs/distribution.md) |
| 从旧版升级、选择后端、验证构建 | [构建和兼容性说明](docs/build.md) |

## 开源许可

AlGUI 自有代码采用 [MIT 许可证](LICENSE)，署名为 **Along contributors**。可以用于个人和商业项目。分发代码或包含其重要部分的应用时，请保留版权和许可声明。第三方组件的原始许可和署名见[第三方声明](third_party/NOTICES.md)。
