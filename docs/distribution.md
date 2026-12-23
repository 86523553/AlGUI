# AlGUI 0.2.0 本地安装与交付检查

版本取自 CMake 工程。AlGUI 自有代码采用 MIT 许可证，版权署名为 Along contributors。对外发布前还要核对随包组件来源和许可完整性。

## 用安装目录构建第一个窗口和表格

在有 CMake、Ninja 和 C/C++ 编译器的环境下操作。下例使用 Windows D2D，Linux 需改用 `-DALGUI_BACKEND=skia` 并先准备匹配的 m153 SDK、X11、xcb、fontconfig 和 FreeType 开发包。在无显示器的 Linux 机器上用 `xvfb-run -a` 启动最后一行。

```sh
cmake -S . -B build/sdk -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=d2d -DALGUI_BUILD_DEMO=OFF -DBUILD_TESTING=OFF
cmake --build build/sdk --parallel 4
cmake --install build/sdk --prefix build/package
cmake -S build/package/share/AlGUI/example -B build/client -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=../../..
cmake --build build/client
ctest --test-dir build/client --output-on-failure --no-tests=error
```

示例中的 `../../..` 相对于安装后的 `share/AlGUI/example` 源码目录，指向安装前缀。安装目录允许整体移动，也可以把这个参数替换为带引号的绝对路径。项目用 `find_package(AlGUI CONFIG REQUIRED)` 导入 `AlGUI::algui`。MSVC 请启用 `/utf-8` 读取公共头。静态库的 C 调用端也要启用 C++ 链接器。示例的 `first_window` 支持打开真实窗口和 `--self-test` 两种方式，`first_table` 创建窗口与表格并检查首行几何后退出。安装后的构建不下载文件。GNUInstallDirs 选择 lib64 或多架构目录的系统可改用绝对路径 `CMAKE_PREFIX_PATH` 指向安装前缀。

- `ALGUI_BUILD_SHARED=ON` 生成动态库。Windows 客户端把 `AlGUI_RUNTIME_FILES` 列表中的 DLL 及 Skia 使用的 `icudtl.dat` 放在程序旁边。Linux 需让加载器找到 libalgui.so。
- 静态安装包含 SVG 和所选声明式组件的归档。Skia 静态版还带有五个配套归档。系统图形库、系统字体和编译器运行时由使用方提供。普通 Linux 开发机直接编出的库不承诺 GLIBC 2.28，OpenEasy 分发另用指定 sysroot 并核对符号版本。
- `ALGUI_BUILD_DECL=OFF` 不提供 JSON/CSS 实现或画廊，使用前检查 `AlGUI_DECL`。Windows x86 使用 D2D，Windows x64 可用 D2D 或 Skia，Linux x64 使用 Skia/X11。
- 旧版指针声明迁移到 64 位数值句柄。不要截断成 32 位。按结构说明初始化 `struct_size`，遵守同一库实例的 UI 线程约束。保留 `algui_extras.h` 的聚合入口。内部重构不新增对外控件符号。首次绘制前 D2D 只保存解码后的图像数据，设备资源按需上传。

## 许可文件与素材

安装前缀下的 `share/AlGUI/LICENSE` 是 AlGUI 自有代码的 MIT 许可证。第三方许可索引在 **share/AlGUI/licenses/NOTICES.md**。安装目录保留了每个组件的原文和相对路径，也包含可选组件的声明。仅需导出许可文件时，可在配置后执行下面的命令。

```sh
cmake --install build/sdk --component Licenses --prefix build/package
```

使用自备 Skia SDK 时，请对照实际版本和构建选项补充相关声明。发布应用前，还需核对随应用提供的字体、图标、图片和系统运行库。文档截图、动图与系统字体不随 SDK 安装。
