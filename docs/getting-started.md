# 从第一个窗口开始

[项目首页](../README.md) · [控件与常用操作](usage.md) · [控件手册](widgets.md) · [C 接口参考](API.md)

第一次用 AlGUI，先运行 [basic_window.c](../examples/basic_window.c)。窗口里有一行文字和一个按钮，单击 **Click me**，文字会变成 **Button clicked**。接着用同一份库写一个小计数器。

![点击按钮后的基本窗口](images/hello.png)

## 运行自带示例

克隆仓库，进入源码根目录。以下命令使用 CMake 3.20 或更高版本和 Ninja。编译库需要支持 C++23 `std::expected` 的工具链，例如 MSVC 19.52 或 GCC 13.3 配套的标准库。应用可继续使用 C 或 C++20。

```sh
git clone https://github.com/AlongsCode/AlGUI.git
cd AlGUI
```

### Windows · Direct2D

安装 Visual Studio 的“使用 C++ 的桌面开发”工作负载，包含 Windows SDK 和 CMake 工具。打开 **Developer PowerShell for VS**，使用 Windows 自带的 Direct2D，无需下载 Skia。

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=d2d -DBUILD_TESTING=OFF
cmake --build build --target algui_basic
.\build\algui_basic.exe
```

想看[控件画廊](gallery.md)，可以构建并运行 `algui_gallery`。想看[动效](examples.md#motion)，可在同一目录继续执行 `cmake --build build --target algui_micro_demo`，然后运行 `.\build\algui_micro_demo.exe`。

### Linux · X11 和 Skia

以下命令适用于 Ubuntu 24.04 x86_64。最后一条命令需要能连接到 X11 桌面。`fonts-noto-cjk` 为界面提供中文字体。

```sh
sudo apt install build-essential cmake ninja-build pkg-config curl \
  libx11-dev libxcb1-dev libxrandr-dev libfontconfig1-dev libfreetype-dev fonts-noto-cjk
bash tools/dev/fetch_skia_linux.sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=skia -DBUILD_TESTING=OFF
cmake --build build --target algui_basic
./build/algui_basic
```

[下载脚本](../tools/dev/fetch_skia_linux.sh) 会校验压缩包的 SHA-256，并把五个静态库放在仓库自带的 Skia 头文件旁。没有桌面时可以运行 `./build/algui_basic --self-test hello.png`。成功时终端输出 `callbacks=1 rendered=1`，当前目录生成点击后的窗口图片。

<a id="win-skia"></a>
### Windows · Skia

在 **x64** 开发环境下，下载 [rust-skia 0.153.3 的 Windows x64 MSVC 预编译包](https://github.com/rust-skia/skia-binaries/releases/download/0.153.3/skia-binaries-b7f043e0b1e2a850e702-x86_64-pc-windows-msvc-jpegd-jpege-pdf-textlayout.tar.gz)。仓库已经带有配套的 m153 头文件。将以下文件从压缩包解出，直接放入 `third_party/skia/lib` 目录，留意不要多套一层目录。

```text
skia.lib              skparagraph.lib        skshaper.lib
skunicode_core.lib    skunicode_icu.lib       icudtl.dat
```

```powershell
cmake -S . -B build-skia -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=skia -DBUILD_TESTING=OFF
cmake --build build-skia --target algui_basic
.\build-skia\algui_basic.exe
```

如果已有一整套 SDK，在配置命令中加入 `-DALGUI_SKIA_ROOT=D:/SDK/skia`。这个目录下面要能找到 `include`、`modules`、`src` 和 `lib`。运行 Windows 版 Skia 程序时，`icudtl.dat` 必须跟可执行文件放在一起。CMake 会为每个独立示例自动复制此文件。

<a id="counter"></a>
## 写一个计数器

在 `along` 的**上一级目录**创建 `main.c` 和 `CMakeLists.txt`。这里把这个目录叫作 `counter`。

```text
counter/
├── along/             克隆下来的 AlGUI 仓库
├── CMakeLists.txt
└── main.c
```

将下面的代码保存为 UTF-8 编码的 `main.c`。每点一次按钮，标签上的计数加一。

```c
#include <algui/algui.h>
#include <stdio.h>

struct Counter {
    alg_widget label;
    unsigned count;
};

static void ALG_CALL increment(alg_widget button, void *user) {
    struct Counter *counter = user;
    char text[64];
    (void)button;
    snprintf(text, sizeof text, "已点击 %u 次", ++counter->count);
    alg_widget_set_text(counter->label, text);
}

int main(void) {
    alg_engine engine = alg_engine_create(NULL);
    if (!engine) {
        fprintf(stderr, "%s\n", alg_last_error(0));
        return 1;
    }

    alg_window_desc desc = {
        sizeof desc, "计数器", 320, 160, ALG_WINDOW_FIXED_SIZE, 0
    };
    alg_window window = alg_window_create(engine, &desc);
    alg_widget root = window ? alg_window_root(window) : 0;
    if (!root) {
        fprintf(stderr, "%s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }
    const alg_color background = {248, 249, 251, 255};
    alg_window_set_background_color(window, background);

    alg_rect caption = {24, 20, 272, 32};
    alg_rect action  = {24, 68, 128, 40};
    struct Counter counter = {0};
    counter.label = alg_label_create(root, &caption, "已点击 0 次");
    alg_widget button = alg_button_create(root, &action, "加一次");
    if (!counter.label || !button) {
        fprintf(stderr, "%s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget_on_click(button, increment, &counter);

    alg_window_show(window);
    int result = alg_run(engine);
    alg_engine_destroy(engine);
    return result;
}
```

`counter` 留在 `main` 的栈上，直到消息循环结束。按钮每次触发回调时，都能从 `user` 取回同一个计数器。`alg_widget_set_text` 会复制字符串，所以回调里临时创建的 `text` 可以放心使用。

### 调整按钮反馈

用鼠标悬停或按下按钮，底色会随状态变化。用手指或触控笔按住时，按钮先显示按下状态。松手确认点击后，文字和颜色在约 110 毫秒内复原。若手势转为滚动或缩放，按下状态会立即取消。

在 JSON 布局的样式表里，只给按钮设置 `background-color`，AlGUI 会从底色计算悬停色和按下色。需要指定颜色时，直接写 `:hover` 和 `:pressed`。例如，下面的按钮按下时文字下移一个逻辑像素，松开后直接复原。

```css
button { background-color: #205ad0; press-offset-y: 1; press-duration: 0; }
button:hover { background-color: #316ce2; }
button:pressed { background-color: #17459e; }
```

若要固定外观，可将三个状态的背景色和文字色分别设为同色，并将 `press-offset-y` 设为 `0`。使用 C 接口时，`alg_widget_set_style_color_all` 仍能固定所有状态的颜色，`alg_widget_set_style_number` 可以随时调整位移和过渡时间。

图标按钮、图片按钮、复选框、单选框、开关和组合框也会预览按下状态。图片按钮优先使用提供的状态图。自定义控件若整个控件只有一个点击目标，可在注册时加入 `ALG_WCF_PRESS_PREVIEW`，绘制时通过 `alg_widget_get_state` 读取状态。列表和表格等有多个目标的控件应按命中的行或单元格绘制反馈。

<a id="integration"></a>
### 将 AlGUI 加入自己的工程

把以下内容保存到 `counter` 目录的 `CMakeLists.txt`。已有工程可以直接复用 `add_subdirectory` 和 `target_link_libraries` 两行，替换路径和目标名称即可。

```cmake
cmake_minimum_required(VERSION 3.20)
project(Counter LANGUAGES C CXX)
add_subdirectory(along)
add_executable(counter main.c)
target_link_libraries(counter PRIVATE AlGUI::algui)
if(MSVC)
  target_compile_options(counter PRIVATE /utf-8)
endif()
if(WIN32 AND ALGUI_BACKEND STREQUAL "skia")
  add_custom_command(TARGET counter POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${ALGUI_SKIA_ROOT}/lib/icudtl.dat" "$<TARGET_FILE_DIR:counter>"
    VERBATIM)
endif()
```

回到 `counter` 目录运行。Windows 选择 `d2d`，Linux 或已经配好 Skia 的 Windows 环境把 `d2d` 换成 `skia`。

```sh
cmake -S . -B out -G Ninja -DCMAKE_BUILD_TYPE=Release -DALGUI_BACKEND=d2d
cmake --build out --target counter
```

Windows 运行 `.\out\counter.exe`，Linux 运行 `./out/counter`。如果使用 Visual Studio 多配置生成器，构建时加上 `--config Release`，程序通常在 `out\Release` 下。

## 常用构建选项

| 配置项 | 默认值 | 何时调整 |
| --- | --- | --- |
| `ALGUI_BACKEND` | `skia` | Windows 想使用系统绘图接口时选 `d2d`。 |
| `ALGUI_BUILD_SHARED` | `OFF` | 要生成 DLL 或 .so 时打开。Windows 部署时还要把 `algui.dll` 放到程序可加载的位置。 |
| `ALGUI_BUILD_DECL` | `ON` | 不使用 JSON 与 CSS 时可以关闭。 |
| `ALGUI_BUILD_DEMO` | 独立构建时开启 | 作为子目录引入时默认关闭。 |
| `BUILD_TESTING` | 独立构建时开启 | 只想编示例时可以关闭。 |

遇到 `AlGUI could not find` 时，先看报错里的文件名。Windows 上如果缺 `skia.lib`，可以按上面的方法补齐 SDK，或另建构建目录选择 `d2d`。如果编译成功但中文显示为方框，请检查系统是否安装了中文字体。

接下来可在[控件与常用操作](usage.md)里给窗口添加输入框、可编辑表格，或用 JSON 描述整个页面。
