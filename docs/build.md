# 构建、部署与兼容性

[首页](../README.md) · [安装依赖和第一个工程](getting-started.md) · [应用开发](usage.md) · [C 接口索引](API.md)

## 选择后端

| 运行环境 | CMake 选项 | 准备工作 |
| --- | --- | --- |
| Windows，使用系统绘图接口 | `-DALGUI_BACKEND=d2d` | 安装 Windows SDK。Direct2D 用于绘图，DirectWrite 用于文字。 |
| Windows x64，使用 Skia | `-DALGUI_BACKEND=skia` | 按[Windows Skia 配置](getting-started.md#win-skia)准备库和 ICU 数据。 |
| Linux x86_64 | `-DALGUI_BACKEND=skia` | 安装 X11、字体相关开发包和 Skia。桌面需要可用的 X11 显示服务。 |
| Android 9+，ARM64 或 x86_64 | NDK 工具链，自动启用 ALGUI_HOSTED | [下载对应架构的 Skia 并生成 APK](../examples/mobile/android/README.md)。 |
| iOS 16+，ARM64 | Xcode 工程，自动启用 ALGUI_HOSTED | [分别准备真机和模拟器静态库](../examples/mobile/ios/README.md)。 |

移动端接入处于实验阶段，适用范围见[宿主视图说明](mobile.md)。桌面程序可以继续使用原来的构建命令。

后端在配置工程时选定。建议为不同后端、架构和生成器分别使用构建目录。默认后端是 Skia，预编译库需要与仓库内的 m153 头文件配套。

在 Windows 上，Skia 应用需要把 `icudtl.dat` 放在可执行文件旁。示例会自动复制它。自己的应用可沿用[计数器的 CMake 配置](getting-started.md#integration)。启用 `ALGUI_BUILD_SHARED` 时还要部署动态库。应用和库的目标架构必须相同。

## 从 0.1 迁移到 0.2

`alg_engine`、`alg_window`、`alg_widget`、`alg_image` 是按值传递的 64 位不透明句柄。库按类型、表项和世代号查找对象，`0` 表示无效。把旧代码中的 `alg_widget*` 等变量声明改为对应的值类型，并用同一版头文件重新编译所有调用方。Win32 程序也要保留完整的 64 位值。

回调中需要带回一个控件时，可以直接用 `alg_widget_to_user` 和 `alg_widget_from_user`。令牌仅供 UI 线程原样透传，不能解引用或保存到磁盘。控件销毁后再取回返回 0，后续控件不会继承旧令牌。32 位进程中，单份库累计发出 2³²−1 个不同令牌后拒绝继续发放，调用者应检查空返回值。以下代码把按钮点击转成一次标签更新。

```c
static void ALG_CALL mark_saved(alg_widget button, void *user) {
    (void)button;
    alg_widget label = alg_widget_from_user(user);
    if (label) alg_widget_set_text(label, "已保存");
}

static void connect_save(alg_widget button, alg_widget label) {
    alg_widget_on_click(button, mark_saved, alg_widget_to_user(label));
}
```

如果回调需要携带多个字段，请传入一个实际的应用状态结构体地址，保证它在回调仍能触发时有效。后台线程投递和资源释放见[常用操作](usage.md#tasks)。

## 图片、字体与桌面环境

- 字符串使用 UTF-8。中文显示成方框时先检查字体。Linux 示例首选 Noto Sans CJK SC，Windows 示例使用 Microsoft YaHei UI。
- SVG 由 [PlutoSVG](../third_party/plutosvg) 和 [PlutoVG](../third_party/plutovg) 解析和光栅化，源码及各自许可随仓库提供。`alg_image_load_svg` 可以直接指定输出像素尺寸。输入上限为 16 MiB，输出单边不超过 16384 像素，总数不超过 16777216 像素。
- Direct2D 为每张存活图像保留一份预乘 BGRA 像素，用于设备重建后的重新上传。估算这部分内存时，按像素宽度 × 高度 × 4 字节计算。
- X11 上接收拖入文件使用 XDND。托盘要求面板支持 XEmbed，桌面主题和休眠通知还取决于系统门户与 logind。Windows 可借助 WIC 在 PNG 与位图间转换，Linux 请明确提供需要的剪贴板格式。

## 可选桌面服务

默认启用系统托盘、多屏、系统主题和桌面事件。构建时传入 `-DALGUI_DESKTOP_SERVICES=OFF` 可省去这些实现，保留同一组 C 接口。运行时查询和集成方法见[宿主事件循环与多点输入](hosting.md)。

## 验证构建

启用 `BUILD_TESTING` 时，独立工程会编译各模块头，并注册一个窗口示例。它在隐藏窗口中创建按钮、处理点击和绘制图像。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=d2d -DBUILD_TESTING=ON
cmake --build build --target algui_basic algui_abi_c_check
ctest --test-dir build --output-on-failure --no-tests=error
```

在 Linux 上选择 `-DALGUI_BACKEND=skia`。没有桌面会话时，使用 `xvfb-run -a ctest --test-dir build --output-on-failure --no-tests=error`。应用集成时可通过 `ALGUI_BUILD_DEMO=OFF` 关闭示例。
