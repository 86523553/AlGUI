# AlGUI

跨平台后端抽象的 Windows 桌面 UI 库。内核 C++20，**对外只暴露纯 C ABI**。

吸收 `ExDUIR` 的分层与扩展点设计、`XCGUI` 的声明式与自包含取向，同时把它们已知的结构性缺陷在架构层面挡掉（见「设计与两库的对照」）。

当前版本 **v0.1**：引擎初始化 / 窗口 / 消息泵 / 控件树 / 标签 / 按钮 / 无头离屏渲染。

---

## 一、不可谈判的规则

这五条是架构红线，后续所有代码都必须服从：

1. **公共头只允许 C**
   `include/algui/algui.h` 里不出现 `windows.h` / `d2d1.h` / `IUnknown` / `std::` 任何东西；
   句柄是不透明结构体指针（不是 `size_t`、不是 `void*`）。
   → 修掉 ExDUIR「公共头泄漏 D2D 导致 C 编译器连 `#include` 都过不了」的问题。

2. **文本：外层 UTF-8，边界才转 UTF-16**
   ABI 只收/只发 UTF-8；内核只存 UTF-8（`TextStore`）；UTF-16 仅在调用 Win32/DWrite 时按需生成并缓存。
   解码器是自己写的（`src/core/text.cpp`），严格校验 + 非法序列替换 U+FFFD、绝不截断；
   **代理对在这一层就拼好**，上层永远拿到合法 UTF-16。

3. **没有全局单例**
   引擎是实例（`alg_engine*`），默认字体、句柄注册表、设备、缓存全部挂在实例上。
   → 修掉 ExDUIR「`Ex_Init()` + `g_Li/g_Ri` 全局表 → 一个进程只能一套引擎」的问题。

4. **类型化访问器，不用索引/偏移**
   控件属性走 `set_text` / `set_bg` / `set_font_size` 这类真函数，内部是结构体成员访问；
   没有 `OBJECT_LONG_*` 负数索引、没有 `offsetof` 当参数传、没有 `size_t` 装指针。
   → 编译器能查到字段名与类型，重构不再静默错位。

5. **后端只在 `src/backend/` 里**
   `backend.h` 是纯虚接口，零平台类型；`core/` 不认识 HWND、D2D、DWrite。
   换后端 = 新写一个实现 `Platform` + `RenderBackend` 的目录，公共 ABI 一行不改。
   → 修掉 XCGUI「`dc.h` 把 `HDC`/`HGDIOBJ` 摆进公共 API、所以后端焊死在 GDI」的问题。

---

## 二、分层

```
        ┌──────────────────────────────────────────────┐
        │  include/algui/algui.h   ← 唯一对外头：纯 C、UTF-8、不透明句柄
        └───────────────────────┬──────────────────────┘
                                │ extern "C"
        ┌───────────────────────▼──────────────────────┐
        │  src/abi/     句柄校验 · 字符串转换 · 异常兜底   │
        └───────────────────────┬──────────────────────┘
        ┌───────────────────────▼──────────────────────┐
        │  src/core/    Engine（实例）· Window · Widget  │   ← 零平台依赖
        │               TextStore（UTF-8→UTF-16 缓存）   │
        └───────────────────────┬──────────────────────┘
        ┌───────────────────────▼──────────────────────┐
        │  src/backend/backend.h  纯虚：Canvas/Surface/  │   ← 架构接缝
        │                         Platform/RenderBackend │
        └───────┬───────────────────────────┬──────────┘
                │                           │
     src/backend/d2d/            src/backend/win32/
     D3D11 + DXGI + D2D1.1       窗口类 · 子类化消息泵
     DirectWrite · WIC           鼠标 · DPI · COM/OLE
                │
        （将来）src/backend/skia_x11/  ← 只需实现同一组接口
```

`src/widgets/` 放具体控件（container / label / button），每个控件一个文件，对应 ExDUIR 的 `Class_*.cpp` 习惯。

---

## 三、与两库的对照

| 维度 | 吸收自 | AlGUI 的做法 |
|---|---|---|
| 分层（容器 / 绘图原语 / 资源 / 布局 / 动效 / 对象核心 / 控件） | ExDUIR | 同结构，见上 |
| 注册表式扩展（类 / 布局 / 效果） | ExDUIR | 方向一致，v0.1 先用继承实现，v0.2 换成注册表 + 工厂 |
| 类型化句柄 + 引用计数 | ExDUIR | 引擎实例内的控件注册表做句柄校验（v0.1） |
| 子类化接管窗口消息 | ExDUIR | `SetWindowSubclass` + `WindowCallbacks` |
| 声明式 UI（XML 布局 / 样式 / 资源包 / 设计器） | **XCGUI** | 规划在 v0.3（`tools/`），作为可选的加载层，不侵入内核 |
| 横切关注点收敛（光标 / IME / 透明） | XCGUI | 归 core 的 `Window` 统一处理，控件只画自己 |
| 自包含、零外部依赖 | XCGUI | v0.1 只依赖系统 SDK（D2D/DWrite/WIC/COM） |
| 公共头泄漏后端类型 | ❌ ExDUIR | 规则 1 挡掉 |
| 全局单例引擎 | ❌ ExDUIR | 规则 3 挡掉 |
| 索引式 set/get + `offsetof` 传参 | ❌ ExDUIR | 规则 4 挡掉 |
| `HDC`/GDI 焊进公共 API | ❌ XCGUI | 规则 5 挡掉 |
| 元素类型封闭（枚举，不能注册新类型） | ❌ XCGUI | v0.2 引入控件类注册表 |
| release 下句柄校验被宏清空 | ❌ XCGUI | 校验在引擎注册表里，与构建配置无关 |
| 源码 GBK 编码 | ❌ XCGUI | 全 UTF-8，且 `/utf-8` 编译开关强制 |

---

## 四、构建

环境要求：Visual Studio 2022/2026（含 C++ 工具集）、Windows SDK 10、CMake ≥ 3.20。

```cmd
build.cmd Release      :: 默认 Release；等价于 Debug
```

`build.cmd` 用 `vswhere -prerelease` 动态定位 Visual Studio（**不写死安装路径**），进入 `vcvars64` 后配置并构建：

* 生成器用 **NMake Makefiles**。原因：本机 CMake 3.29 的生成器列表只到 `Visual Studio 17 2022`，认不出 VS 18；
  用 NMake 生成器可以完全绕开这个限制，也不额外依赖 Ninja。
* 产物：`build/<Config>/algui.lib`、`build/<Config>/algui_demo.exe`。
* 构建同时会用 **C 编译器**编译 `tests/abi_c/test_c_header.c` —— 公共头一旦被塞进平台/C++ 类型就编译失败，
  规则 1 是自动 enforcement 而不是靠自觉。

> 踩坑记录：`build.cmd` 必须是 **ASCII-only + CRLF**。cmd.exe 按 OEM 代码页读批处理文件，
> 中文注释会变乱码、LF-only 换行会被拆行执行（第一次构建就是这么挂的）。

---

## 五、Linux 后端（X11 + Cairo + Pango）

存在的意义不是"支持 Linux"，而是**验证后端抽象是否真的成立**：
除 `src/backend/x11_cairo/` 之外，`core/`、`widgets/`、`abi/`、公共头 `algui.h` **一行都没有改**。

依赖与验证：

```bash
bash tools/dev/install_deps_ubuntu.sh        # apt 安装 cairo/pango/X11/字体/Xvfb
bash tools/dev/linux_build.sh /path/to/AlGUI # 构建 + 全流程验证
```

`linux_build.sh` 做三件事：

1. CMake + make 构建（含 C 编译器的 ABI 头断言，与 Windows 侧同样的规则 1）
2. **无头自检**：`DISPLAY` 未设置也能离屏渲染出 PNG —— Linux 平台层的窗口是**延迟 realize** 的
3. **X11 窗口像素校验**：Xvfb 里跑窗口模式，然后从 X 服务器侧用 `xwd` 抓 root 窗口原始像素，
   统计背景色出现次数（实测 **259,089** 个命中）→ `X11_WINDOW_PAINTED_OK`。
   这一步刻意不依赖程序自报成功：**cairo 的 xlib surface 创建失败是静默的**，
   只有从 X 服务器一侧看像素才能证明窗口路径真的通了

### 两个后端的差异（都在后端内部，上层不可见）

| 项 | Windows (D2D) | Linux (Cairo/Pango) |
|---|---|---|
| 文本边界 | UTF-16（转换 + 缓存） | **直接吃 UTF-8，零转换** |
| 彩色 emoji | ✅ COLR/CPAL（`ENABLE_COLOR_FONT`） | ❌ cairo 1.16 无彩色字体支持，渲染为单色轮廓 |
| 窗口 | HWND + DXGI 交换链 | Xlib Window + cairo-xlib，延迟 realize |
| 双缓冲 | 交换链 | image surface 后备缓冲，present 时一次贴图 |
| 字体 | DirectWrite + 自动回退 | Pango + fontconfig 回退 |

> 内核只存 UTF-8 这个决定在这里拿到了红利：Windows 后端要在边界转 UTF-16，
> 而 Linux 后端**连转换都不需要**，直接用 `TextStore::utf8()`。

### 跨平台测试暴露的真 bug（已修）

Linux 首次出图时，**按钮上显示的是标签的文字**。原因：Linux 后端的排版缓存键用了
`(TextStore::revision, style, width)`，而 `revision` 是每个 `TextStore` **各自从 1 开始计数**的，
不同控件之间并不唯一 → 缓存撞号，按钮复用了标签的 `PangoLayout`。
修复：缓存键加入内容哈希（与 D2D 后端一致）。

教训：**"版本号"只在单个对象内有意义，不能当全局身份用。**

---

## 六、验证（Windows 无头自检）

```cmd
build\Release\algui_demo.exe --selftest
```

它做四件事并输出 `algui_selftest.png`：

1. 建引擎 → 建窗口 → 建控件树
2. 注入鼠标事件（move/down/up 命中按钮）触发点击回调
3. 把控件树离屏渲染到 720×400 位图
4. 编码成 PNG，退出码 0 表示成功

这条路径覆盖了 v0.1 的全部关键链路：**ABI → 控件树 → 命中测试 → 事件回调 → UTF-8 文本 → DWrite 排版 → D2D1.1 绘制 → GPU 回读 → PNG**。

已验证结果：中文与 **彩色 emoji 混排正常**（D2D1.1 的 `D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT` + DirectWrite 自动字体回退），按钮点击后状态标签通过 `alg_widget_set_text` 更新。

### v0.1 踩到并修掉的两个真坑

1. **不能用 `CreateBitmapFromWicBitmap` 得到的位图当渲染目标**：`EndDraw` 返回 `S_OK`，但写入不会回落到 WIC 位图，读回来全 0（导出的是空白图）。
   现在离屏改用 **D3D11 纹理 + DXGI 表面**当目标（与窗口交换链同路径），再 staging 纹理回读 + `IWICBitmapLock` 按行拷贝进 WIC 位图。
2. **`ID2D1DeviceContext::SetTarget` 返回 `void`**（D2D1.1），不能拿它当 HRESULT 用；目标可用性改为在建位图时记录 `target_ok_`，并且 `EndDraw` 的 HRESULT 参与 `save_png` 的成功判定 —— 失败的帧不再被静默导出。

---

## 七、文本策略细节

* ABI：`const char*`（NUL 结尾），内核 `TextStore` 存 UTF-8 + `revision`。
* 边界：`TextStore::utf16()` 首次调用做转换并缓存；`revision` 变化即失效。
  DWrite 的 layout 缓存键里带 `revision`，所以 `set_text` 之后自然失效，不需要手动打脏标记。
* 严格性：非法 UTF-8 序列 → U+FFFD，**不截断后续内容**；拒绝过长编码、代理区码点、>U+10FFFF。
* 编码统一：Win32 输入（`WM_CHAR`/IME）本身是 UTF-16，进内核前转成 UTF-8，保证内核只有一种编码。
* 字符簇：文本排版全部交给 DirectWrite（命中测试用 `HitTestTextPosition` 的 `isTrailingHit`/`isInside` 语义），
  **不做** XCGUI 那种「一个 `wchar_t` 一个 item」的模型 —— 那是 emoji 被劈成两半的根因。

---

## 八、Roadmap

| 版本 | 内容 |
|---|---|
| v0.2 | DPI 缩放与逻辑坐标系、布局系统（绝对/线性/流式/表格 + 可注册布局）、主题与资源包、控件类注册表、编辑框（自绘文本 + 光标/选区，复用 DWrite 布局） |
| v0.3 | 声明式层：XML 布局 + 样式 + 资源包加载器（对应 XCGUI 的优势，但不侵入内核） |
| v0.4 | 第二个渲染后端原型（Skia）+ 第二个平台后端（X11），用来验证抽象是否真的成立 |
| 持续 | 设备丢失恢复、无障碍（UIA）、多窗口/多显示器 DPI、IME 候选窗定位、剪贴板与拖放 |
