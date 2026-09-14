# AlGUI

跨平台后端抽象的 Windows 桌面 UI 库。内核 C++20，**对外只暴露纯 C ABI**。

吸收 `ExDUIR` 的分层与扩展点设计、`XCGUI` 的声明式与自包含取向，同时把它们已知的结构性缺陷在架构层面挡掉（见「设计与两库的对照」）。

当前版本 **v0.6**：引擎初始化 / 窗口 / 消息泵 / 控件树 / 标签 / 按钮 / **图像层（WIC·cairo 解码 + 九宫格）** /
**扩展控件（图标按钮 · 状态图片按钮）** / **声明式层（JSON 结构 + CSS 式样式 + 命名样式属性）** / 无头离屏渲染。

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

`extras/` 放**扩展控件**（图标按钮、状态图片按钮、编辑框、复选/开关/进度条/滑块/分组框）。
它跟 `src/core`、`src/backend`、`src/widgets`
**没有任何编译依赖**，只 include 公共头两枚（`algui.h` + `algui_extras.h`）：

```
        ┌──────────────────────────────────────────────┐
        │  extras/algui_extras.cpp                     │  ← 只用公共 C ABI，
        │  图标按钮 · 状态图片按钮 · 编辑框             │     内核一行不改（只用到
        │  复选 · 开关 · 进度条 · 滑块 · 分组框         │     v0.7/v0.8 新加的通路与图元）
        │  （九宫格 · 五态图 · 字符簇光标 · 掩码）      │
        └───────────────────────┬──────────────────────┘
                                │ alg_widget_class_register / alg_canvas_* / alg_image_*
        ┌───────────────────────▼──────────────────────┐
        │  include/algui/algui.h（+ algui_extras.h）    │
        └──────────────────────────────────────────────┘
```

**这就是"可扩展"的可执行证明**：如果哪天 `extras/` 里需要 `#include "core/…"`，
说明扩展点缺了东西，应该补 ABI，而不是把内核头文件暴露出去。

---

## 三、与两库的对照

| 维度 | 吸收自 | AlGUI 的做法 |
|---|---|---|
| 分层（容器 / 绘图原语 / 资源 / 布局 / 动效 / 对象核心 / 控件） | ExDUIR | 同结构，见上 |
| 注册表式扩展（类 / 布局 / 效果） | ExDUIR | 方向一致，v0.1 先用继承实现，v0.2 换成注册表 + 工厂 |
| 类型化句柄 + 引用计数 | ExDUIR | 引擎实例内的控件注册表做句柄校验（v0.1） |
| 子类化接管窗口消息 | ExDUIR | `SetWindowSubclass` + `WindowCallbacks` |
| 声明式 UI（XML 布局 / 样式 / 资源包 / 设计器） | **XCGUI** | 已落地在第七章：JSON 结构 + CSS 式样式（选择器/特异性/变量/伪类），**不用二进制资源包**；作为可选层，不侵入内核 |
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

### 可选的声明式层

```cmd
:: 不要 JSON/CSS 那一层时：既不编解析器，也不链接 vendored krnln
cmake -S . -B build\nodecl -DALGUI_BUILD_DECL=OFF -DCMAKE_BUILD_TYPE=Release
```

这一条是**验证过**的：关掉后 `src/decl/*` 一个都不编、两个声明式测试目标消失、
`algui_demo --selftest` 与 `--window-selftest` 都照常通过
（内核 + 内置控件 + 图像层 + 扩展控件自成一套可用的库）。
"可选层"如果只写在文档里而从没关掉编过一遍，那就不算可选。

> v0.7 才发现：这条开关其实**从来没真正生效过** —— demo 无条件 `#include "decl/document.h"`，
> 关掉声明式层后 demo 直接编不过（声明那些变量的代码也没在 `#if` 里）。是"顺手编一遍 OFF 配置"
> 才暴露的。现在 include 与变量都按开关走，两种配置都编得过、自检都过。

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

`linux_build.sh` 做五件事：

1. CMake + make 构建（含 C 编译器的 ABI 头断言，与 Windows 侧同样的规则 1）
2. **六个测试全跑**（与 Windows 侧同一份代码、同一组断言；GCC 9 是第二道门槛）
3. **无头自检**：`DISPLAY` 未设置也能离屏渲染出 PNG —— Linux 平台层的窗口是**延迟 realize** 的
4. **离屏 PNG 像素断言**：同一组期望值在 Windows 侧也跑一遍（见第九章），
   其中包含图像层的九宫格角/边/心、五态图正常格与悬停格，以及编辑框的光标/聚焦边框/底色
5. **X11 真实窗口路径**：Xvfb 里跑窗口模式，从 X 服务器侧用 `xwd` 抓 root 窗口原始像素，
   数背景色（实测 **425,484** 个命中）**以及各素材色**（含编辑框密码框的底色）的像素数
   → `X11_WINDOW_PAINTED_OK`。这一步刻意不依赖程序自报成功：
   **cairo 的 xlib surface 创建失败是静默的**，只有从 X 服务器一侧看像素才能证明窗口路径真的通了。
   同一个 Xvfb 会话里再跑一遍 `algui_edit_box_test`：这一次有 DISPLAY，
   会多跑"**真 X11 按键事件**（`XSendEvent`）→ 平台层 → 焦点控件"那一段

### 两个后端的差异（都在后端内部，上层不可见）

| 项 | Windows (D2D) | Linux (Cairo/Pango) |
|---|---|---|
| 文本边界 | UTF-16（转换 + 缓存） | **直接吃 UTF-8，零转换** |
| 彩色 emoji | ✅ COLR/CPAL（`ENABLE_COLOR_FONT`） | ❌ cairo 1.16 无彩色字体支持，渲染为单色轮廓 |
| 窗口 | HWND + DXGI 交换链 | Xlib Window + cairo-xlib，延迟 realize |
| 双缓冲 | 交换链 | image surface 后备缓冲，present 时一次贴图 |
| 字体 | DirectWrite + 自动回退 | Pango + fontconfig 回退 |
| 图像解码 | WIC（PNG/JPEG/BMP/GIF，`flags=0xF`） | cairo-image（**仅 PNG**，`flags=0x4`） |
| 图像缩放 | `ID2D1Bitmap::DrawBitmap`（GPU，采样模式可选） | `cairo_scale` + `cairo_paint`（CPU 双线性） |

> 图像解码的能力差异**同样是运行期数据**（`ALG_CAP_PNG` / `ALG_CAP_JPEG`），
> 而不是 `#ifdef`：调用方能自己决定"要不要用 JPEG 素材"，代码照样能跨平台编译。

> 内核只存 UTF-8 这个决定在这里拿到了红利：Windows 后端要在边界转 UTF-16，
> 而 Linux 后端**连转换都不需要**，直接用 `TextStore::utf8()`。

### 跨平台测试暴露的真 bug（已修）

Linux 首次出图时，**按钮上显示的是标签的文字**。原因：Linux 后端的排版缓存键用了
`(TextStore::revision, style, width)`，而 `revision` 是每个 `TextStore` **各自从 1 开始计数**的，
不同控件之间并不唯一 → 缓存撞号，按钮复用了标签的 `PangoLayout`。
修复：缓存键加入内容哈希（与 D2D 后端一致）。

教训：**"版本号"只在单个对象内有意义，不能当全局身份用。**

第二个（v0.7 抓到的）：**在 X11 上退出程序会崩在退出上**。`X11Platform::quit()` 往 root
发了一条 `ClientMessage` 想"捅醒"消息循环，但**没设 `format`** —— ClientMessage 的 format
只能是 8/16/32，0 会被 X 服务器判 `BadValue`，而 Xlib 的默认错误处理器**直接终止进程**。
这个 bug 活了两个版本没被发现，因为窗口一直是**被 kill 掉**的：没人走过正常退出。
触发它的是新加的编辑框测试 —— 它发了一条 `WM_DELETE_WINDOW` 让真消息循环自然退出，
于是"退出"这条路径第一次被真的执行到。

教训：**没有测试跑的代码路径等于没有代码**（尤其是"退出/清理"这种平时看不见的路径）。
顺带把那条根本唤不醒任何人的 `XSendEvent` 也删了（NoEventMask 的事件按规范只送给创建该窗口的
客户端，而 root 是服务器创建的）。

---

## 六、按钮能力（对照 ExDUIR / XCGUI）

按钮是"控件能力"的样板。逐项对照两家实现后的落地情况：

| 能力 | ExDUIR | XCGUI | AlGUI |
|---|---|---|---|
| 三态背景色（normal/hover/pressed） | `BUTTONEX_PROP_CRBKGNORMAL/HOVER/DOWNORCHECKED` | 五态图片 | ✅ `alg_button_theme.bg[6]` 显式调色板 |
| 禁用态配色 | ✅ | ✅ 专用图 | ✅ `bg[ALG_STATE_DISABLED]` |
| 选中态 | `BUTTON_STYLE_CHECKBUTTON` | `XBtn_SetCheck` | ✅ `alg_button_set_checkable/checked` |
| 背景线性渐变（横向/纵向） | `CRBKGBEGIN` / `CRBKGEND` | 靠图片 | ✅ `bg_gradient_begin/end` + `gradient_axis` |
| 圆角 / 边框线宽 | `PROP_RADIUS` / `PROP_STROKEWIDTH` | 靠图片 | ✅ `radius` / `border_width` |
| 三态边框色 | ✅ | `XEle_SetBorderColor` | ✅ `border[6]`（渐变边框待做） |
| 文本按状态换色 | `COLOR_EX_TEXT_NORMAL/HOVER/FOCUS` | ✅ | ✅ `text[6]` |
| 按下内容偏移 | `BUTTONEX_LONG_RECT` | `XBtn_SetOffset` | ✅ `press_offset_x/y` |
| 文本内边距 | `BUTTON_STYLE_TEXTOFFSET` | `SetOffset` | ✅ `text_padding_x` |
| 焦点态 | `STATE_FOCUS` + `FOCUSABLE\|TABSTOP` | `SetFocus/KillFocus` 事件 | ✅ 焦点环 + focus-visible 语义 |
| 键盘激活 | ✅ | `Btn_OnEventKeyDown` | ✅ 空格/回车 → `activate()` |
| Tab 导航 | ✅ `TABSTOP` | ⚠️ | ✅ Tab / Shift+Tab |
| 鼠标手型 | `SetCursor(IDC_HAND)` | `XBtn_EnableCursorHand` | ✅ `ALG_CURSOR_HAND` |
| 状态图片 / 九宫格拉伸 | ✅ `drawimagefromgrid` | ✅ `bStretch` | ✅ `extras/` 状态图片按钮（`alg_canvas_draw_image_nine`，可选九宫格边距） |
| 图标 + 图标位置 | ✅ `ICONPOSITION` | `SetIcon/SetIconAlign` | ✅ `extras/` 图标按钮（左 / 右 / 上，图标尺寸与间距可调） |
| 五态图（一张横排图按状态取格） | ⚠️ | ✅ | ✅ `algui_image_button_set_states_in_row(w, 5)` |
| 多帧动画按钮 | ⚠️ 靠 GIF 背景 | ✅ `AddAnimationFrame` | ⏳ 图像层已就绪，差帧索引 + 帧调度（v0.4 后续） |
| Tooltip | ✅ | ✅ | ⏳ |
| 主题包 / 声明式样式 | 二进制主题包 | XML + 伪 CSS + `.res` | ⏳ 计划 **JSON + CSS 式文本**（不用二进制） |

与两家最关键的不同：配色**不来自主题包 atom、也不来自五态图片，而是显式状态调色板** ——
所以不依赖任何图片素材就能表达同样的状态反馈。

### 状态裁决：一处裁决，控件不各写各的

```
禁用 > 按下 > 选中(未悬停) > 悬停 > 焦点 > 正常     // Widget::visual_state()
```

`focus_visible` 是独立开关：**键盘导航来的焦点才画焦点环**，鼠标点击不留环（与平台惯例一致）。

---

## 七、声明式层：JSON 结构 + CSS 式样式

目标：**外观与结构写在文本里**，换肤不用重编译、不用重建控件。
分三层落地，每层都只用公共 ABI 与自有数据类型：

```
  JSON 文档 (src/decl/document.cpp)     结构：type / id / class / rect / children
        │                               内联：style
        ▼
  CSS 式样式表 (src/decl/stylesheet.cpp)  选择器 + 特异性 + 变量 + 伪类
        │
        ▼
  命名样式属性 (src/core/style_values.*)  控件持有的"名字 → 纯值"
        │
        ▼
  控件绘制（Button / 扩展控件）            按名字读，不认识样式层
```

### 为什么内核要加一个"命名样式属性"

这是整个声明式层唯一动到内核的地方，也是绕不过去的一步。先看两库做不到什么：

* **ExDUIR**：配色/几何是 `obj_s` 的固定字段，主题是 `.ext` 包 + INI，**创建时快照**一次，
  没有选择器也没有层叠，换肤要重建控件。
* **XCGUI**：每个属性硬编码进 setter（约 80 个函数），状态编码进属性名
  （`image_leave/stay/down/check/disable`），禁用色直接写死在 C++ 里，样式表改不了。

两者共同的结构性后果是：**想让某个属性随状态变化，必须改那个控件的绘制代码**。
所以内核里放一样东西就够：控件持有一袋命名值（数/色/串，色可带状态维度），绘制时按名字读。
样式层因此不需要认识任何控件的 setter；第三方扩展控件也天然能被样式化
（`extras/` 的图标按钮就把颜色/圆角改成了读样式属性，它自己的 setter 变成一行薄封装）。

```
[AlGUI] 样式属性: 读回 radius=16.0, 任意态底色=#4B3A6E, 悬停回退=#4B3A6E,
                 选中态=#C08A2E, 自定义属性 ripple-duration=380, 缺属性缺省值=缺省值
                 重复写同值 revision 未变 ✔(37→37), 改值后 已变 ✔(37→38) → 全部符合 ✔
```

三条语义是踩出来的，都写进了公共头注释：

1. **内核不做层叠**：查找顺序固定为「状态精确项 > 任意状态项 > fallback」。
   "哪条规则赢"是声明式层的职责。想让某属性所有状态同值就用
   `alg_widget_set_style_color_all`（会清掉该属性的状态项）——
   内置按钮的默认主题会预填 6 个状态，所以"只写任意状态"会被状态项盖住，这是确定行为不是 bug。
2. **值没变就不动版本号、不重绘**：差异判断在内核做，调用方不必记着 `InvalidateRect`
   （ExDUIR 把这件事留给调用方，忘了就画面不同步）。
3. **写值相同不算变化**、`alg_widget_style_has` **精确**判断某状态有没有被显式设过
   （带回退的话差异比对永远认为"已设置"，自检里表现为"变化数 = 属性总数"）。

### 伪类不参与匹配，只决定写进哪个状态槽

控件本来就按状态查调色板，所以 `button:hover { background-color: … }` 只要把值写进
hover 那一格就够了 —— **不需要在状态变化时重跑层叠**。这是状态调色板设计的红利，
也是 XCGUI 用 `image_leave/stay/down/check/disable` 命名爆炸想达到却达不到的效果
（它连"hover 同时改底色 + 文字色 + 边框"都表达不了）。

### 先算完再写（computed style），不是边算边写

这一条是两个子 agent 报告里最一致的建议，也是自检抓得最狠的一处：

* 第一版顺序是"基态写一遍、各状态再写一遍"，而基态的 *set_color_all* 会清掉状态项
  → **反复套同一份样式也在不停改动**，换肤时还会短暂丢掉 hover 值。
* 第二版把内联样式做成"样式表之后再写一遍" → 每次重套都先写样式表值再写回内联值，
  白白产生一轮变化（期望 0 处变化，实得 4 处）。
* 现在：先算出每个属性在「基态 + 6 个状态」下的**最终值**（内联声明直接参与计算，
  按 CSS 语义它胜过任何选择器且对所有状态都赢），再与现状比差异、只写需要改的属性。

结果：**原样重套一遍 = 0 次写入**，换肤 = 只有真的变了才重绘；换肤实现就是
`Document::reapply_styles(新样式表)`，不重建控件。

### 不支持的东西必须报出来

两库的教训里最贵的一条是静默失败（XCGUI 的颜色长度不对、资源名拼错、属性名写错
全都悄悄不生效）。所以样式表与文档层的规矩是：

| 情况 | 处理 |
|---|---|
| 不认识的伪类 / `@media` / 后代组合器 | 报错，并说明支持哪些（不是静默忽略整条规则） |
| 颜色长度不合法 | 报错（XCGUI 是 `strlen!=7` 就丢） |
| 变量未定义且无 fallback | 报错 |
| 中间漏 `;` | 报错**并指向漏分号**（而不是说"颜色字符非法"） |
| 最后一条声明不带 `;` | 合法 CSS，不报 |
| `!important` | 警告（本实现按特异性 + 顺序层叠） |
| 属性名不在已知表里 | 警告（内核接受任意名字，但拼错要能被发现） |
| 未注册的控件类型名 | 报错（不是静默少建一个控件） |

### 样例

```json
{
  "styles": [
    ":root { --accent: #4B3A6E; --radius: 12px; }",
    "button { background-color: var(--accent); border-radius: var(--radius); }",
    "button:hover { background-color: #8899AA; }",
    "#ok { border-radius: 20px; }"
  ],
  "window": { "children": [
    { "type": "button", "id": "ok", "class": "primary", "text": "确定",
      "rect": [10, 10, 120, 40],
      "style": { "border-color": "#E6C87A", "border-width": 2 } }
  ]}
}
```

`type` 里写内置控件名（button / label / container），写其它名字就走
`alg_widget_create_ex` —— 已注册的扩展控件类同样能被文档实例化。

**这一版还没有做的**（明确列出来，免得当成"应该有"）：自动布局、`@import`、
简写展开（`margin` 四值）、多伪类组合、文档热重载。

### 图像也是样式值，素材按名字引用

```css
#declIcon { background-color: #1E4A6E; background-image: "@gear"; }
```

* 图像值在样式表里**存句柄、不存指针**：图像销毁后取回来是 `nullptr`（句柄表校验），
  不会变成野指针 —— ExDUIR 把素材指针塞进组件的 extra 槽，还因此出过一次双重 delete。
* 素材表（`src/decl/assets.*`）：名字 → 路径 → 图像，**按路径缓存**（两个名字指同一文件
  只解码一次），缺失引用**报错并列出已登记的名字**。
  这是从 XCGUI 学来的唯一一条（`@资源名` 的间接引用），但换掉了它的实现 ——
  它是在查找函数里顺手解码（N 个控件解 N 次），且缺失时返回 NULL 静默跳过。
* 图像属性参与差异比对时比的是**解析后的句柄**，所以重套样式仍然幂等。
* 扩展控件因此可被样式化：图标按钮与状态图片按钮都会优先读 `background-image`。

### demo 第五排：整排由 JSON + CSS 生成

`demo/main.cpp` 里的 `decl_json`：JSON 写结构（`type/id/class/rect/children` + `assets`），
CSS 写外观。三个控件分别是内置按钮（类选择器给底色）、涟漪（`#id` 规则给底色 + 时长 +
涟漪颜色）、图标按钮（CSS 底色 + `background-image` 引用素材），**代码里一次颜色都没设**。
窗口采样从 13 项加到 16 项，新增的三点全部通过。

集成时抓到的两个真问题（都不是"编译过了就算完"）：

1. JSON 字符串里写了**裸换行** → 解析器（正确地）报 `Unescaped control character`，
   CSS 那段必须放在一行里；
2. 涟漪绘制的是自己 `user_data` 里的 label，**JSON 里的 `text` 被静默忽略** ——
   这一点是看窗口截图才发现的。现在优先用控件文本，私有 label 只当缺省。

还有一个已知限制：扩展控件的类名带点（`algui.icon_button`），
而 CSS 类型选择器写不出带点的名字（`algui.icon_button` 会被解析成"类型 algui + 类 icon_button"），
所以扩展控件请用 `#id` 或 `.class` 命中 —— demo 里就是这么写的。

---

这一节的每一条都是"先踩了坑才写下来的"。

## 八、ABI 设计规则（都有踩坑记录作背书）

### 1. 句柄是"索引 + 世代 + 类型标签"，不是地址

对照 ExDUIR 的 `HandleTable` + `_handle_validate`。裸指针当句柄有三个问题：

| 问题 | 裸指针 | 句柄表 |
|---|---|---|
| 销毁后再用 | 内存可能被复用 → **旧句柄悄悄指向新对象**（ABA） | 世代号自增 → 旧句柄永久失效 |
| 类型混用 | C 侧强转即可骗过编译器 | 类型标签校验 → 确定性拒绝 |
| 信息泄漏 | 暴露真实地址 | 只暴露编号 |

实现见 `src/core/handles.h`：低 24 位索引、8 位类型标签、高 32 位世代。
自检里专门验证三种情况都返回 -1 且不崩：

```
[AlGUI] 句柄表: 销毁后 kind=-1, 槽位复用后旧句柄 kind=-1, 窗口句柄当控件用 kind=-1 → 全部被拒绝 ✔
```

### 2. 内部类型**不继承**公共句柄类型

早期实现让 `class Widget : public alg_widget`、`class Canvas : public alg_canvas`，
想着"ABI 层用 static_cast 上行转换更安全"。**结果是崩溃**：

`Canvas` 的空基类 `alg_canvas` 并不在偏移 0（vfptr 在前，空基被排到 +8），
一处图省事的 `reinterpret_cast<alg_canvas*>` 跳过了偏移调整，回到 ABI 侧再 `static_cast`
就指回了对象起始处的 **Surface 子对象**，于是拿到 Surface 的虚表（正好 8 项），
`draw_text` 落到表外空槽 → **跳到地址 0**。

现在：内部类型一律是普通 C++ 类（不继承句柄类型），句柄就是对象地址，两侧一律 `reinterpret_cast`。
**继承与虚函数留作库内部实现便利，绝不进入 ABI 契约** —— 这也正是 Rust/Zig 把动态派发
做成"显式函数指针表"的原因：编译器生成的虚表布局不能当跨模块/跨语言的接口。

### 3. 宏 / 配置 / 事件都归一到平台无关层

| 项 | 做法 |
|---|---|
| 事件消息 | `Event{kind, 负载}` 单一入口 `on_event()`；平台后端只写"原生消息 → Event"的翻译表，**core 不认识 WM_\*/XEvent** |
| 事件/键编号 | 控件级事件（`ALG_WE_*`）与归一化按键（`ALG_KEY_*`）是**直接强转**过 C 边界的，所以两边的枚举必须逐值相等 —— 用一组 `static_assert` 钉在编译期，新事件**只能追加在末尾**（中间插一个会把后面所有编号顶掉） |
| 平台差异 | 编译期只保留 ABI 必需的导出宏/调用约定；其余（GPU、彩色 emoji、帧调度、DPI）变成**运行期可查询的 `Capabilities`**（`alg_engine_backend_info`） |
| 时钟 | `request_frame(ms)` / `cancel_frame()`：Win32 用 `SetTimer`，X11 用 `select` 超时，语义统一为"一次一帧" |

### 4. 扩展控件：一个 proc + 每实例私有数据

对照 ExDUIR 的 `Ex_ObjRegister`（类名 + `cbObjextra` + `ClsPROC`），但事件负载是
**带类型的结构体**，不是把参数塞进 `wParam/lParam` 再取高低位：

```c
alg_widget_class cls = { .class_name_utf8 = "ripple_button",
                         .user_data_size  = sizeof(MyState),   /* cbObjextra */
                         .flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE,
                         .proc  = &my_proc };
alg_widget_class_register(engine, &cls);
alg_widget* w = alg_widget_create_ex(root, "ripple_button", &rect);
MyState* st = alg_widget_user_data(w);
```

`proc` 收全部事件（`PAINT` / `POINTER_*` / `KEY_DOWN` / `TEXT_INPUT` / `FOCUS_IN` / `FOCUS_OUT` /
`TICK` / `ACTIVATE` / `INIT` / `DESTROY`），绘制走公共 `alg_canvas_*`（填充·圆角·渐变·椭圆·裁剪栈·文本）。

**`INIT` 事件是必须的**：`user_data` 是**零初始化的原始内存**，C++ 的默认成员初始化器
**不会执行**（这是第二个真 bug：演示的涟漪按钮把 `duration_ms` 当 380 用，
实际是 0，`progress += dt/0` 直接变成 inf，动画当场结束）。
初始化逻辑请写在 `INIT` 里 —— 它对应 ExDUIR 的 `WM_CREATE`、易语言的 `#事件_创建`。

配套的一条实践：`proc` 只可能被自己那个类调用，所以 `proc` 里直接用
`alg_widget_user_data(self)`；但**公开的 setter 必须校验**（调用方可能传错句柄）。
`extras/` 的做法是每个状态块开头放一个魔数，setter 校验不通过就静默忽略：

```c
void* state_of(alg_widget* w, uint32_t magic) {
    void* data = alg_widget_user_data(w);
    if (data == nullptr) return nullptr;                        /* 内置控件：没有私有数据 */
    return *static_cast<uint32_t*>(data) == magic ? data : nullptr;   /* 不是这个类 */
}
```

代价 4 字节，换来"把内置按钮句柄传给图标按钮 setter"这种误用不写坏内存（自检里就有这一项）。

### 5. C ABI 头里"类型名"和"函数名"不得重名（踩过）

图像层加了一个查询函数，顺手命名为 `alg_widget_state()` —— 而同一个头文件里
`alg_widget_state` **已经是状态枚举的类型名**。后果：

* C++ 里函数声明会把同名的类型名**遮住**，`algui.hpp` 里凡是写 `alg_widget_state state`
  的形参全部报 `C2061: 语法错误: 标识符`（类型不见了）；
* C 里更直接：typedef 与函数名在同一标识符命名空间，属于冲突。

已改名为 `alg_widget_get_state()`（与 `alg_widget_get_bounds` / `alg_widget_get_text` 一致）。

**规矩**：公共头里新增标识符前，先搜一遍是否已被类型名占用。C 的类型名不是独立命名空间，
不像 C++ 的 struct tag 那样能"重名共存"。

---

## 九、验证

> 新接手的人（或新会话的 AI）：先读 **`docs/HANDOFF.md`** —— 那里有本轮会话的完整来龙去脉、
> 真 bug 日志、两库研究结论、下一步计划与环境命令。README 讲的是"设计与为什么"，
> HANDOFF 讲的是"现在在哪、接着怎么走"。

### 九个测试程序 + 两个 demo 模式

| 命令 | 断言 | 覆盖什么 |
|---|---|---|
| `algui_json_smoke` | 23 项 | vendored krnln::json 能不能用：数值语义（超长整数走 unlnum、高精度小数不丢）、异常语义、键序 = 插入序 |
| `algui_decl_test` | 44 项 | 样式表：选择器、特异性、同分顺序、伪类槽、变量（先用后定义 / fallback / 缺失报错）、颜色与单位、以及"不支持的必须报出来" |
| `algui_document_test` | 21 项 | 声明式层端到端：JSON → 控件树 → 样式；内联优先级、换肤幂等、看不懂就报错 |
| `algui_edit_box_test` | 55 项 | **字符输入通路 + 编辑框**：字符只进焦点控件、焦点事件、字符簇光标（组合音标/ZWJ/肤色/旗帜/emoji）、退格删除、Home/End、最大长度按簇截断、只读、密码掩码不破坏真值、闪烁相位、JSON+CSS 直接配好编辑框；Windows 上再跑一次**真消息循环 + `WM_CHAR`（含代理对）**，Linux（有 DISPLAY 时）跑一次**真 X11 按键事件**（`XSendEvent`：字符/Shift/空格/退格/Home） |
| `algui_controls_test` | 47 项 | **第二批扩展控件**：值的来源（样式属性）、区间夹取、端点与步进、动画推进到**精确停在终点**、**指针捕获**（拖出控件矩形仍跟手）、回调只在值真变时来、纯展示控件（flags=0）不抢焦点、跨类句柄误用被拒、分组框嵌套命中 |
| `algui_typography_test` | 6 项 | **排版分级**：四个排版属性落在样式属性上、CSS 能写、换字族/字重后**测量宽度真的变了**（判据是测量，不是属性读回） |
| `algui_layout_test` | 21 项 | **滚轮 + 滚动区 + 行列网格**：滚轮先给指针下的控件（局部坐标）、不认领就**沿父链上浮**、越界夹取、到头把滚轮交出去、bring-into-view、列 y=10/40/70 且宽度被接管、网格跨列/第二行、fill-parent、以及"后加的孩子不被位置差值多推一次" |
| `algui_list_view_test` | 21 项 | **列表视图**：点行选中（命中算行号）、点表头不选、回调只给用户操作、滚轮=行高、越界夹住、没得滚时上浮给父级、↑/↓ 选行并自动滚进可视区、clear 复位、跨类误用被拒 |
| `algui_feedback_test` | 27 项 | **动画小组件**：转圈喂帧画面真的变/停表后不再变、提示叠放与到点自毁与提前收、遮罩把孩子摆中间并**吃掉点击/滚轮**、分段控件点选与键盘环选 |
| `algui_demo --selftest` | 退出码 | 完整链路：ABI → 控件树 → 命中测试 → 状态裁决 → 调色板 → 图片解码/九宫格 → 文本排版 → 字符输入 → 绘制 → 回读 → PNG |
| `algui_demo --window-selftest` | 27 采样 | **窗口路径**：自己开窗、抓客户区像素、逐点比对（含编辑框光标/聚焦边框/底色、勾号多边形、开关滑块位置、滑块与进度条填充、分组框边框） |
| `algui_dashboard --selftest` | 35 项 | **验收场**：网格几何（三张卡铺满 12 列）、表格滚动/选中/状态行联动、导航跟随、分段控件、两套主题（色变深 + 状态不丢 + 可切回）、遮罩模态与倒计时 |
| `algui_dashboard --window-selftest` | +6 采样 | 屏幕实拍量"窗口级"的事实：客户区撑满整窗、DWM 圆角、侧栏/标题栏/画布/卡片色（界面内部内容的像素证据走离屏 PNG + `png_probe`，不受别的窗口遮挡影响） |

这九个测试在 Linux 侧也跑（`tools/dev/linux_build.sh`）：
**同一份 vendor 代码、同一份解析器、同一份字符簇实现必须在 MSVC 与 GCC 下都过**。
这条规矩第一次生效就抓出了 `json.hpp` 只能在 MSVC 下编译
（详见 `third_party/krnln/README.md`）—— 不是推测出来的问题，是真编不过。
脚本每段记账，任何一段失败都会以 `LINUX_BUILD_FAILED` + 非 0 退出。

### demo 自检

```cmd
build\Release\algui_demo.exe --selftest
```

它做四件事并输出 `algui_selftest.png`：

1. 建引擎 → 建窗口 → 建控件树（内置按钮 + 自定义控件 + 扩展控件 + 编辑框 + 素材加载）
2. 注入鼠标（悬停/按下）、按键（空格激活、Tab/Shift+Tab 导航）、**字符输入**（中文/emoji 进编辑框、退格删掉整个字符簇）；把鼠标移到"状态图片按钮"上验证取格切换
3. 把控件树离屏渲染成位图
4. 编码成 PNG，退出码 0 表示成功（素材缺失会显式失败，不会静默跳过）

这条路径覆盖了全部关键链路：**ABI → 控件树 → 命中测试 → 状态裁决 → 主题调色板 → 渐变/圆角/边框 → 图片解码/九宫格 → UTF-8 文本 → 字符输入 → DWrite/Pango 排版 → D2D/Cairo 绘制 → 回读 → PNG**。

### 窗口路径也必须自测：`--window-selftest`

```cmd
build\Release\algui_demo.exe --window-selftest
```

它**自己开窗 → 自己抓窗口客户区像素 → 自己关窗**，并做两件事：

1. 在 27 个已知位置采样，与主题期望值比对（容差 16）
2. 把抓到的窗口画面导出成 `algui_window_capture.bmp` 供人眼复核

```
[AlGUI]   采样 内置按下背景 (440,100) 期望 #2C4C80 实得 #2C4C80  OK
[AlGUI]   采样 内置选中背景 (706,100) 期望 #2E8660 实得 #2E8660  OK
[AlGUI]   采样 窗口背景     (880,460) 期望 #202124 实得 #202124  OK
[AlGUI]   采样 自定义控件底色 (780,182) 期望 #383E4A 实得 #383E4A  OK
[AlGUI]   采样 九宫格·左上角(红,不缩放) (330,210) 期望 #DC4646 实得 #DC4646  OK
[AlGUI]   采样 九宫格·左边(黄,单向) (332,226) 期望 #E6DC50 实得 #E6DC50  OK
[AlGUI]   采样 九宫格·中心(蓝,双向) (350,226) 期望 #3C6EC8 实得 #3C6EC8  OK
[AlGUI]   采样 五态图·正常格 (540,226) 期望 #2878C4 实得 #2878C4  OK
[AlGUI]   采样 五态图·悬停格 (740,226) 期望 #4C98E2 实得 #4C98E2  OK
[AlGUI]   采样 图标按钮底色(setter 设的) ( 40,226) 期望 #60529C 实得 #60529C  OK
[AlGUI]   采样 图标按钮(上排,大圆角) (236,214) 期望 #464A56 实得 #464A56  OK
[AlGUI]   采样 编辑框·光标(CSS caret-color) ( 40,594) 期望 #FF5C5C 实得 #FF5C5C  OK
[AlGUI]   采样 编辑框·聚焦边框(CSS :focus) ( 28,594) 期望 #FFB020 实得 #FFB020  OK
[AlGUI]   采样 密码框底色(setter 设的) (490,594) 期望 #6E4A2E 实得 #6E4A2E  OK
[AlGUI]   采样 复选·勾号(画布多边形图元) (204,680) 期望 #FFFFFF 实得 #FFFFFF  OK
[AlGUI]   采样 复选·选中填充(:checked 给的色) (202,675) 期望 #2E8660 实得 #2E8660  OK
[AlGUI]   采样 开关·开态轨道 (334,682) 期望 #2E8660 实得 #2E8660  OK
[AlGUI]   采样 开关·滑块(动画停最右端) (374,682) 期望 #F5F6FA 实得 #F5F6FA  OK
[AlGUI]   采样 滑块·已走过的一段 (450,682) 期望 #3E82D6 实得 #3E82D6  OK
[AlGUI]   采样 进度条·已完成(滑块回调驱动) (700,682) 期望 #3E82D6 实得 #3E82D6  OK
[AlGUI]   采样 进度条·轨道 (820,682) 期望 #3A3E4A 实得 #3A3E4A  OK
[AlGUI]   采样 分组框·边框 ( 28,700) 期望 #4A4F5C 实得 #4A4F5C  OK
```

九宫格的三个采样点分工明确：**角必须 1:1 不被拉扁（红）、边只单向拉伸（黄）、中心双向拉伸（蓝）**。
换成"整体拉伸"的实现，第一个点就会先挂 —— 这类错误肉眼几乎看不出来。

**为什么必须单独测这条路径**：离屏渲染走得通，不代表画面能正确落到窗口上 ——
这个"呈现"步骤曾经只测了离屏，结果窗口里全是横向条纹（详见下一条）。

### 第四个真 bug：呈现时的扫描行间距

D3D11 暂存纹理的 `RowPitch` 会按 256 字节对齐（900×4 = 3600，实际可能是 4096），
而 `SetDIBitsToDevice` 假定 DIB 的扫描行**紧密排列**。直接把 `mapped.pData` 传进去，
每一行都会错位一点点，累积起来就是整屏横向条纹。

修复：先按行打包成连续缓冲，再交给 GDI。教训是**"渲染正确"和"呈现正确"是两件事**，
必须分别验证。

### 图像层：解码在后端，拼装在 ABI 层

"图标按钮 / 状态图片 / 主题素材"的共同前置是图像层。分层方式：

| 职责 | 归属 | 理由 |
|---|---|---|
| 解码（PNG/JPEG/BMP/GIF → 像素） | 后端（WIC / cairo-image） | 只有后端知道自家图形栈有什么解码器 |
| 贴图（含 `src` 子矩形、透明度、缩放） | 后端 `Canvas::draw_image_rect` | 缩放与采样是后端的事（D2D 是 `DrawBitmap`，cairo 是 `scale+paint`） |
| **九宫格** | **ABI 层**（`alg_canvas_draw_image_nine`） | 拼 9 次 `draw_image_rect` 而已，**不该让每个后端各写一遍** |
| 资源生命周期 | `src/core/image.cpp`，**归引擎所有** | 与句柄表同一个生命周期模型；引擎销毁即释放，不需要引用计数 |

`alg_canvas_draw_image_nine` 的 `src` 参数可为 `NULL`（用整张图），也可以指向**精灵图里的某一格** ——
所以"五态图 + 九宫格"这种组合（XCGUI 的 `bStretch` 常用在五态图上）不需要额外 API。

素材是 **`tools/dev/make_assets.py` 生成的**（纯 stdlib，不依赖 Pillow），而生成的 PNG 也入库：
别人拿到仓库直接能跑自检，不必先装 Python。素材颜色刻意做成"四角红/橙/紫/青、上下边绿、左右边黄、中心蓝"，
就是为了让九宫格能被**逐像素断言**，而不是靠眼睛看"好像没拉变形"。

### 第五个真 bug：精灵图模式下的"缺图回退"把取格索引也改掉了

状态图片按钮要同时支持两种素材组织方式，第一版把它们的回退逻辑写在了一起：

```c
alg_image* image = state->images[index];
if (image == nullptr) { image = state->images[ALG_STATE_NORMAL]; index = ALG_STATE_NORMAL; }
```

在**每个状态一张图**的模式里这是对的；但在**一张横排五态图**的模式里，用户只会往"正常态槽"里放整条图，
于是 `index` 被一起改回 0 —— 状态变成悬停时**反而画回了第 1 格**。

抓它的正是窗口像素断言：`悬停格 (740,226) 期望 #507CC6 实得 #3E66A8 不符 ✘`。
（值得强调：`alg_widget_get_state()` 返回的是 1，"状态裁决"是对的，"取格"是错的 ——
**只断言函数返回值是查不出这类问题的，必须断言像素**。）

修复：两种模式分开处理 —— 精灵图模式只改"取第几格"、绝不换图；每态一图模式才做缺图回退。

### 帧路径：脏区重绘 + 只传送脏区

第一版每帧都做"整窗重绘 + 整窗回读（1.7MB×2）+ 全屏位块传送"，动画明显发卡。现在改成：

- **由系统更新区驱动**：Windows 用 `BeginPaint` 的 `rcPaint`、X11 用合并后的 `Expose` 矩形，
  系统本身就负责合并重叠脏区，core 只重绘这一小块
- **只传送脏区**：`Surface::present_region()`；涟漪按钮 180×44 约 32KB/帧，
  对比整窗 1.7MB/帧（约 53 倍）
- **脏区剔除**：`Widget::paint_tree(canvas, clip)` 直接跳过与脏区不相交的子树
- **实测帧间隔**：用 `steady_clock` 测真实间隔而不是请求值 —— Windows 定时器粒度约 15.6ms，
  用请求值会让动画忽快忽慢

实测（`--window-selftest` 输出）：**脏区重绘 0.33 ms/帧**，约占 60fps 预算的 5%。

### 效果不焊在控件里

内置 `Button` **不含任何动效**（涟漪/缩放/发光）。第一版把涟漪写在 `Button::paint` 里，
这是错的：效果属于"样式/扩展层"，内置控件只负责"状态 + 几何 + 文本"。
现在涟漪是 demo 里的一个**扩展控件**（纯 C ABI 实现），并且用径向渐变做软边 ——
硬边圆盘看起来廉价。

### 两种 API 风格（`include/algui/algui.hpp`）

C++ 链式封装是纯 header，只依赖公共 C ABI，可以不用：

```cpp
algui::Ui ui(root);
ui.button({28, 148, 180, 44}, "渐变背景")
    .theme(algui::ButtonTheme().radius(10.0f)
                               .gradient({70,132,214,255}, {36,62,120,255}))
    .on_click(on_ok);
```

用 CRTP 保证链式不丢类型（`.theme(...)` 之后还能接 `.on_click(...)`）。
它与 C ABI 混用同一批句柄，不引入虚表、不影响 ABI 契约。

扩展控件也有自己的链式封装（`include/algui/algui_extras.hpp`，同样 header-only）：

```cpp
algui::Extras extras(engine);            // 构造函数里就 algui_extras_register
algui::Ui ui(root);

algui::image_button(ui, {324, 204, 180, 44}, "九宫格皮肤")
    .image(ALG_STATE_NORMAL, skin)
    .nine_margins(16.0f);
```

注意这里是**自由函数 `algui::image_button(ui, …)`**，而不是 `Ui::image_button()` ——
`extras` 是可选的，如果为了扩展控件去改 `algui.hpp` 里的 `Ui`，那所有不用扩展的人都要跟着重编译。
**"内核不为扩展而复编译"这条思路，在 C++ 封装层同样适用。**

### 与 ExDUIR 的 API 兼容性（有意不做"完全兼容"）

ExDUIR 的接口建立在三样东西上：**索引式属性** `Ex_ObjSetLong(hObj, idx, val)`、
**裸指针句柄** `HEXOBJ`、**把参数塞进 `wParam/lParam`** 的回调。这三样正是本项目
第七章刻意去掉的（类型不安全、无法校验失效句柄、编译器布局泄漏到 ABI）。

所以策略是：
1. **命名与习惯对齐**：`alg_widget_*` 对应 `Ex_Obj*`，语义一一可查（下面这张表就是给移植用的）
2. **必要时提供兼容层**：`exdui_compat.h` 把最常用的二三十个 ExDUIR 调用映射到我们的 ABI，
   让移植接近"改函数名"；但**不模拟 `Ex_ObjSetLong` 的索引语义**
3. 完整的映射表在移植时再逐项补

| ExDUIR | AlGUI |
|---|---|
| `Ex_Init` / `Ex_UnInit` | `alg_engine_create` / `alg_engine_destroy` |
| `Ex_WndCreate` / `Ex_DUIBindWindowEx` | `alg_window_create` |
| `Ex_DUIShowWindow` | `alg_window_show` |
| `Ex_WndMsgLoop` | `alg_run` |
| `Ex_ObjCreateEx` | `alg_widget_create_ex`（自定义类）/ `alg_button_create` 等 |
| `Ex_ObjRegister` | `alg_widget_class_register` |
| `Ex_ObjSetLong`（索引） | 类型化 setter：`alg_widget_set_text` / `alg_button_set_theme` … |
| `Ex_ObjSetPos` | `alg_widget_set_bounds` |
| `Ex_ObjHandleEvent` | `alg_widget_on_click` |
| `Ex_ObjBeginPaint` / `Ex_EndPaint` | `ALG_WE_PAINT` 事件里的 `alg_canvas_*` |
| `Ex_ObjScrollSetInfo` | `alg_widget_request_frame`（动画）/ 将来的布局层 |
| `Ex_SetLastError` / `Ex_GetLastError` | `alg_last_error` |
| `_canvas_*` / `_brush_*` | `alg_canvas_*` |
| `Easing_*` | `alg_easing_*` |

> 组件类名（`BUTTONEX_PROP_*` 那类）也不需要模拟：我们的等价物是
> `alg_button_theme`（显式状态调色板），比索引属性更好查、编译器能校验。

### 不靠肉眼判断截图：`tools/dev/png_probe.py`

截图里的状态差异很容易看错，所以验证走**像素断言**。`png_probe.py` 有两种用法：

```bash
# 只打印（人工看）
python tools/dev/png_probe.py algui_selftest.png hover:224,100 disabled:42,156
# 断言（容差 16，有任何不符退出码 1，可直接写进脚本）
python tools/dev/png_probe.py algui_selftest.png 九宫格角:330,210=DC4646 五态悬停:740,226=4C98E2
```

`png_probe.py` **自己解 PNG，不依赖 Pillow** —— 目标机上不一定装了它，
而"验证工具装不上"不该成为验证做不了的理由。

实测结果（Windows 与 Linux 两个后端，同一份 core、同一份素材）：

| 采样点 | Windows (D2D) | Linux (Cairo) | 期望 |
|---|---|---|---|
| 悬停背景 | `#507CC6` | `#507CC6` | (80,124,198) ✅ |
| 按下背景 | `#2C4C80` | `#2C4C80` | (44,76,128) ✅ |
| 选中背景 | `#2E8660` | `#2E8660` | (46,134,96) ✅ |
| 禁用背景 | `#404248` | `#404248` | (64,66,72) ✅ |
| 渐变中段 | `#4076C4` | `#3F76C4` | 渐变插值 ✅ |
| 焦点环 | `#72829D` | `#7390C0` | 文本色 α150 叠加 ✅ |
| **九宫格·角** | `#DC4646` | `#DC4646` | 素材角色，1:1 不缩放 ✅ |
| **九宫格·边** | `#E6DC50` | `#E6DC50` | 素材边色，单向拉伸 ✅ |
| **九宫格·心** | `#3C6EC8` | `#3C6EC8` | 素材心色，双向拉伸 ✅ |
| **五态图·正常格** | `#2878C4` | `#2878C4` | 素材第 1 格 ✅ |
| **五态图·悬停格** | `#4C98E2` | `#4C98E2` | 素材第 2 格（状态裁决联动） ✅ |
| **图标按钮底色** | `#60529C` | `#60529C` | setter 设的值 ✅ |

**同一份 core + 同一份主题/素材，两个完全不同的渲染栈（D2D+WIC vs Cairo），颜色一致到 1/255**
—— 这就是后端抽象是否真的成立的硬指标。图像层尤其有说服力：两边是**两套完全独立的解码与缩放实现**
（WIC → `DrawBitmap` / cairo → `scale+clip+paint`），却给出逐像素一致的结果。

### X11 窗口路径也断言素材色（不只数背景色）

Xvfb 里跑真实窗口、从 X 服务器侧抓整屏 XWD，然后数**素材色出现的像素数**：

```
背景色命中像素数: 357092
素材色 九宫格角(红)   #DC4646 命中     183（需 ≥40）  OK
素材色 九宫格边(黄)   #E6DC50 命中     384（需 ≥40）  OK
素材色 九宫格心(蓝)   #3C6EC8 命中    1278（需 ≥200） OK
素材色 五态图正常格   #2878C4 命中   12737（需 ≥4000）OK
素材色 图标按钮底色   #60529C 命中    7051（需 ≥2000）OK
X11_WINDOW_PAINTED_OK
```

这里刻意用**与坐标无关的颜色计数**：没有窗口管理器时窗口位置不稳，而计数与位置无关。
代价是阈值只能按"最小可辨认面积"定，且颜色必须**不与内置调色板撞车** ——
五态图素材的配色就是为此专门选的（相对内置调色板每通道至少差 20）。
断言的是**正常态格**而不是悬停格：真实窗口路径没有注入鼠标，悬停与否由 X 服务器决定，
拿它当断言条件会误报（上一轮就这么误报过一次）。

### 一次"看起来像渲染 bug"的路径问题

X11 窗口校验第一次跑，九宫格与五态图的素材色**全是 0 命中**，而图标按钮的底色正常
（73,35 px）—— 单看这个现象，最自然的结论是"cairo 在 xlib 窗口上画不了图像"。
真实原因：那次我是手动从 `/root` 启动 demo 的（不是脚本里的 `cd $BUILD_DIR`），
三个素材全部没找到，图像按钮自然是空白；图标按钮不依赖素材，所以照样画。

于是 demo 的素材查找顺序改成 **cwd → `../` → `../../` → 编译期编进去的工程根目录**，
并在自检里把"素材缺失"显式判为失败。教训不是"要写绝对路径"，而是：

> **报告出来的现象和真实原因之间隔着"运行环境"这一层。**
> 在给现象下结论之前，先把"输入是否真的到位"排除掉 —— 否则会在渲染器里白找半天。

### v0.1 踩到并修掉的两个真坑

1. **不能用 `CreateBitmapFromWicBitmap` 得到的位图当渲染目标**：`EndDraw` 返回 `S_OK`，但写入不会回落到 WIC 位图，读回来全 0（导出的是空白图）。
   现在离屏改用 **D3D11 纹理 + DXGI 表面**当目标（与窗口交换链同路径），再 staging 纹理回读 + `IWICBitmapLock` 按行拷贝进 WIC 位图。
2. **`ID2D1DeviceContext::SetTarget` 返回 `void`**（D2D1.1），不能拿它当 HRESULT 用；目标可用性改为在建位图时记录 `target_ok_`，并且 `EndDraw` 的 HRESULT 参与 `save_png` 的成功判定 —— 失败的帧不再被静默导出。

### 跨平台还有一类坑：平台头文件的宏污染

X11 的 `X.h` 里 `#define None 0L`，于是 C++ 的 `Key::None` 在 Linux 侧被宏替换成 `Key::0L` → 语法错误。
所以 core 的枚举值刻意叫 `Key::Unknown`，后端里也大写 `::Window` / `::Cursor` 这类 XID 类型名。

**只有真去编另一个平台才会暴露这类问题** —— 这也是坚持跑双平台回归的实际收益。

---

## 十、文本策略细节

* ABI：`const char*`（NUL 结尾），内核 `TextStore` 存 UTF-8 + `revision`。
* 边界：`TextStore::utf16()` 首次调用做转换并缓存；`revision` 变化即失效。
  DWrite 的 layout 缓存键里带 `revision`，所以 `set_text` 之后自然失效，不需要手动打脏标记。
* 严格性：非法 UTF-8 序列 → U+FFFD，**不截断后续内容**；拒绝过长编码、代理区码点、>U+10FFFF。
* 编码统一：Win32 输入（`WM_CHAR`/IME）本身是 UTF-16，进内核前转成 UTF-8，保证内核只有一种编码。
  一条 `WM_CHAR` 是一个 **UTF-16 码元**，所以 BMP 之外的字符会连续来两条（高低代理）——
  后端把它们拼回一个码点再转 UTF-8，绝不把半个代理对交给内核。
* 字符簇：文本排版全部交给 DirectWrite（命中测试用 `HitTestTextPosition` 的 `isTrailingHit`/`isInside` 语义），
  **不做** XCGUI 那种「一个 `wchar_t` 一个 item」的模型 —— 那是 emoji 被劈成两半的根因。
  编辑光标也一样按字符簇走（组合音标 / 变体选择符 / ZWJ 连字 / 肤色修饰 / 区域指示符 / 键帽），
  实现在扩展层（`extras/algui_extras.cpp`），见第十一章。

---

## 十一、字符输入通路与编辑框

v0.6 之前这套库能画按钮、能画图、能被 CSS 换肤，但**键盘敲进去的字符没有地方可去**：
窗口级事件里有 `EventKind::TextInput` 的位置，控件级没有，两个后端也都没实现。
编辑框是第一个"需要字符"的控件，所以先补通路、再写控件。

### 三个缺口（都在一条链路上）

| 位置 | v0.6 的现状 | v0.7 |
|---|---|---|
| `include/algui/algui.h` | 没有 `ALG_WE_TEXT_INPUT`，控件收不到字符 | 新增事件 + `alg_widget_event_info.text_utf8`（**追加在结构体末尾**） |
| `src/backend/win32/` | 没有 `WM_CHAR` 分支 | `WM_CHAR`（UTF-16 码元）→ 拼代理对 → UTF-8 → 窗口事件 → 焦点控件 |
| `src/backend/x11_cairo/` | 没有字符输入（`XLookupKeysym` 只映射功能键） | `XLookupString` 取 keysym（已含 Shift/CapsLock）→ 码点 → UTF-8 |
| `src/core/` | `EventKind::TextInput` 投给**窗口**，窗口只 `break` 掉 | `Window::handle_text_input()` → 焦点控件 |

### KeyDown 与 TextInput 的分工（这是两个库都没分清的那条线）

```
KeyDown    : 只带归一化按键（方向/退格/Delete/Home/End/Tab/回车/空格…）→ 导航与删除
TextInput  : 只带字符                                                → 插入
```

可打印字符**两条都会到**（Win32 是 `WM_KEYDOWN` + `WM_CHAR`，X11 是同一个 `KeyPress` 既映射键又产出字符），
所以约定是：编辑类控件在 `KEY_DOWN` 里**认领**控制键（返回非 0 = 已处理）并在 `TEXT_INPUT` 里插入。

* 空格/回车必须被编辑框认领，否则会落到窗口的默认逻辑上（那是给按钮准备的"空格激活"）；
* Tab **刻意放行**（返回 0）→ 焦点导航照常工作；
* Escape 也放行 → 焦点被清空，用户有路退出编辑；
* Win32 侧控制字符（`\b`、`\r`、`\t`、`\x1b`）在 `WM_CHAR` 分支被过滤掉，绝不进文本。

### 焦点进出也补了控件级事件

窗口级早就有 `FocusGained/FocusLost`，但那说的是"窗口被激活了"。文本控件要的是"**我**被聚焦了"
（光标该开始闪、该停止闪），而且必须覆盖所有聚焦来源：鼠标点击、Tab、`alg_widget_set_focus`。
所以加了 `ALG_WE_FOCUS_IN` / `ALG_WE_FOCUS_OUT`（对应 ExDUIR 的 `WM_SETFOCUS/KILLFOCUS` 投给对象过程、
XCGUI 的 `XE_FOCUS/XE_KILLFOCUS`），投递前先把 `focused()` 改好 —— 控件在事件里查到的必定是新状态。

### 编辑框（`extras/`，依然只用公共 ABI）

```c
alg_widget* box = alg_widget_create_ex(root, "algui.edit_box", &rect);
algui_edit_box_set_placeholder(box, "点这里输入…");
algui_edit_box_set_max_length(box, 16);
algui_edit_box_focus(box);            /* 光标开始闪 */
/* 值就是控件文本：JSON 里的 "text" 天然是初值，不需要另一套 get/set_value */
```

| 设计点 | 做法 | 对照两库 |
|---|---|---|
| 光标单位 | **字符簇**（组合音标 / 变体选择符 / ZWJ 连字 / 肤色修饰 / 旗帜 / 键帽） | XCGUI 的 edit 以 `wchar_t` 为单位，emoji 会被劈半 |
| 值的存放 | 控件自己的 `TextStore`，`alg_widget_get_text` 拿真值 | XCGUI 是 `SetText/GetText` 两套并存，还分宽窄字符版 |
| 密码掩码 | **只在绘制时**替换显示串，值始终是明文 | 很多自绘控件把掩码写回值，取回密码时拿到一串圆点 |
| 字符簇实现 | 在扩展层（`extras/`）自己实现，不往内核加 ABI | —— 需要它的只有编辑框；第二个用户出现时才上移 |
| 闪烁光标 | 用内核的帧调度 `request_frame`，**不聚焦时一帧都不要** | 控件自己开定时器（内核的帧调度本来就在那儿，不必再造一个） |
| 外观/行为 | 全部走**命名样式属性**：`background-color`/`color`/`border-*`/`padding-*` 之外，还有 `placeholder`/`placeholder-color`/`caret-color`/`caret-blink`/`password`/`readonly`/`max-length` | 每一种属性都要给样式层加映射代码（XCGUI 是 80 个硬编码 setter） |

因为属性就是名字，编辑框**不需要声明式层加任何一行**：

```css
#declEdit { background-color: #262A33; padding-x: 12px; caret-color: #FF5C5C;
            max-length: 16; placeholder: "点这里输入…"; }
#declEdit:focus { border-color: #FFB020; }
```

```json
{ "type": "algui.edit_box", "id": "declEdit", "text": "", "rect": [28, 574, 280, 40] }
```

### 这一章踩到的真 bug（都留着记录）

1. **字符簇后退写反了方向**：`cluster_prev` 一开始判断"前一个码点是不是附加字符"，
   于是肤色修饰漏了 —— `👍🏽` 退格只删掉肤色、留下 `👍`，正好是要避免的劈半。
   正确判据是"刚退到的**这个**码点是不是附加在别人身上"。测试里六种序列各一条断言，当场抓到。
2. **`alg_window_inject_key` 的范围校验写的是"最后一个已知键"**（`> ALG_KEY_DOWN` 就拒绝），
   新加的 Home/End/退格注入进来会被当成非法值吃掉 —— 改成用枚举末尾值，并在 ABI 层加了一组
   `static_assert` 把"事件/按键编号必须两边逐值相等"钉在编译期。
3. **JSON 里的 CSS 不能有裸换行**（第二次踩）：解析器（正确地）报 `Unescaped control character`。
4. **"左移一格再退格"不会删掉右边那个字符**：光标在簇边界上，退格删的是**左边**那个簇。
   我第一版 demo 就是这么写的，值变成 `AlGU😀` 才反应过来 —— 单元测试里是"末尾直接退格"，
   断言写对了，demo 写错了。**同一个行为要有一处按用户直觉写出来，否则很容易自证正确。**

### 明确的限制（写下来，不假装支持）

* **X11 没有输入法**：没有 XIC/`XOpenIM`，所以中文/日文等需要 IME 的输入拿不到候选窗与 preedit
  （键位到字符的映射是有的：ASCII + X11 Unicode 键区，含拉丁扩展与直接键入的 CJK）。
  Windows 侧靠 `WM_CHAR`，输入法文本是系统给的，已经能用。
* 编辑框是**单行**的：没有选区、剪贴板、撤销、多行换行；`Enter` 不换行。
* 光标闪烁期间会以 60fps 的帧时钟重绘自己那一小块（"一次一帧"语义下这是最省的做法）；
  不想付这个代价就写 `caret-blink: 0` —— 常亮，且一帧都不要。

---

## 十二、第二批扩展控件（逐个对照 ExDUIR）

对着 ExDUIR 的 `Class_*.cpp` 逐个读源码，挑出五个"自绘 + proc"模型能直接照搬的控件。
**外观与行为参数全部走命名样式属性**，所以 CSS 能配、JSON 能建，`extras/` 之外只有两个
通用能力落到了内核（见下面第二节）。

| AlGUI | ExDUIR | 抄了什么 | 没抄什么（按本项目的模型改） |
|---|---|---|---|
| `algui.check_box` | `Class_CheckBox_ex.cpp` | 三态配色（normal/hover/checked）、hover 状态机、手型光标、点击翻转 | 勾号不用贴图：用新加的**画布多边形**现画（任意 DPI 清晰）；方框位置默认在左（ExDUIR 在右），`check-side` 可切 |
| `algui.switch` | `Class_Switch_ex.cpp` | **一个 0..1 的动画量同时驱动轨道色渐变与滑块位移**（它用 `nProgress` 0..100） | 时钟改用内核帧调度（`request_frame`，不聚焦不要帧），不是自己 SetTimer 推进度 |
| `algui.progress_bar` | `Class_ProgressBar_ex.cpp` | 圆角底 + 圆角前景 + 居中百分比；竖向 | `POS/RANGE` 换成样式属性 `progress`（0..1）——CSS 里写 `progress: 0.6` 就行 |
| `algui.slider` | `Class_SliderBar_ex.cpp` | MIN/MAX/POS/方向；**按下即跳到点击位置** | 值放样式属性（`slider-value`）；补键盘（←/→/↑/↓/Home/End，它只有滚轮）与值变化回调 |
| `algui.group_box` | `Class_GroupBox_ex.cpp` | 圆角边框 + 标题压在顶边上 | 标题就是控件文本（不需要额外 API）；子控件照常嵌套 |

### 落到内核的两个通用能力（都不是"为某个控件开后门"）

1. **画布补一个填充多边形** `alg_canvas_fill_polygon`（ExDUIR 的 canvas 有
   `drawline/fillpolygon/drawpath` 一整套）。勾号、箭头、下划线、折线这类**形状**用矩形
   拼不出来 —— 硬拼出来的是"阶梯"，不是斜线。D2D 走 `ID2D1PathGeometry::FillGeometry`，
   cairo 连点成路径后 `fill`；ABI 层逐点转换，不赌两个 struct 布局一样。
2. **按下期间指针捕获**（Win32 `SetCapture` 语义）：被按下的控件在按住期间持续收到
   `PointerMove`，即使指针已经拖出它的矩形。这是拖拽控件的命门 —— 没有它，滑块拖出轨道
   就断线。悬停与光标仍然按"指针在哪"维护，两者互不干扰。

### 这一批抓到的两个真 bug（都是测试抓的）

1. **滑块把"控件内局部坐标"和"窗口坐标"混着比**：事件给的是局部坐标，轨道几何算的是窗口
   坐标 —— 控件不在 `(0,0)` 时点击位置全错。测试把滑块放到 `(10,300)` 当场露馅。
   这类 bug 在"控件永远放在 0,0"的例子里永远看不到。
2. **开关的动画目标同步放在 `PAINT` 里** → "没绘制过就 tick"时动画启动不了。
   真窗口里恰好总是先绘制再收帧，所以很容易蒙混过关；无头测试直接抓到。
   现在 `TICK` 直接比逻辑值，不依赖绘制发生过。

还有两条"像素断言自己的坑"，值得记：
* 勾号那个采样点第一次取在笔画**边缘**上，实得 `#E6F1EC`（半覆盖的抗锯齿混色）——
  取点要落在"整像素都在形状内部"的位置，否则测的是抗锯齿而不是颜色。
* 让指针"一直按着某控件"来断言按下态颜色时，**别的注入一旦抬起鼠标就把它放开了**；
  而且鼠标按下会把焦点给被按的控件 —— 所以"按下态 + 另一个控件有焦点"这种组合，
  要**先按下、再程序化聚焦**，顺序反了后面那条断言就假了。

---

## 十三、第三、四批扩展控件：滚动、布局、表格与动画

这两批是照着 ExDUIR `demo_dashboard`（那个"V55 控制台"）"要用得上"的能力倒推出来的：
内容比视口高要能滚、界面复杂起来不能靠手算坐标表、数据要能列成表、加载/提示要有反馈。

### 13.1 内核只加了四件通用的事（都没有控件概念）

| 内核新增 | 为什么必须在内核里 |
|---|---|
| `ALG_WE_WHEEL` 滚轮事件（**返回 0 就沿父链上浮**） | 嵌套滚动区（卡片里再放一个可滚动的列表）靠这条才不会"滚外面那层"。投递用局部坐标，与鼠标事件同一套 |
| `alg_widget_child_count / child_at / parent` 控件树查询 | 滚动区要平移孩子、布局容器要摆孩子、单选组要知道同组有谁。不给的话 extras 只能自建全局表记账，控件销毁/引擎销毁都得手动同步 |
| `alg_widget_set_clip_children` | 把孩子裁在自己矩形内。**默认关闭** —— label 溢出、阴影这类"故意的越界"很常见，所以是 opt-in |
| `alg_window_inject_wheel` + `Widget::request_destroy` | 前者是无头自检的钩子；后者见 13.4（"在事件回调里销毁控件"） |

滚轮**只投给"参与命中"的控件**（`hit_test` 而不是 `hit_test_any`）：一块透明的装饰面板
盖在上面时不该把滚轮吃掉 —— 它自己不会滚，而它的父链里也没有底下的表格。

### 13.2 布局容器（`algui.column` / `row` / `grid`）：绘制时结算

* **幂等、不依赖尺寸变化通知**：每次绘制都按规则摆一遍孩子，所以容器自己的矩形一变
  （包括"撑满父控件"），下一帧摆出来的就是新的 —— 手算坐标表就是这样消失的
* 列：横向铺满、孩子保高度；行：纵向铺满、孩子保宽度；网格：`grid-columns` +
  每个孩子的 `grid-col/row/col-span/row-span`，行高可由该行最高的孩子决定
* `fill-parent` / `fill-margin`：自己撑满父矩形（窗口改尺寸下一帧自动跟上）
* `algui_layout_apply` 是显式入口：测试、以及"自检要在绘制之前拿到正确坐标"的场合要用
* 容器也能当底板（设了 `background` 就铺一层圆角底）—— 于是滚动区里的"行"既是布局单元
  又是视觉单元（斑马纹、选中底色），不用再往行里套一个面板控件

### 13.3 列表视图（`algui.list_view`）：**整张表就是一个控件，行不是控件**

这是这两批里最要紧的判断，两条理由：

1. **一千行 = 一千个控件**：句柄表、命中测试、绘制遍历全跟着长；而表格的命中本来就只是
   "算一下第几行"，不需要每个行对象参与命中
2. **悬停/选中必须高亮整行**：行若由"行容器 + 若干 label"拼成，鼠标在文字上时命中的是
   label（引擎的 hover 只给最深的那个控件），行自己根本收不到 hover

所以走 XCGUI 那种"自绘 + 行模型"：列宽/文本/选中/滚动都在这一个控件里，绘制时按列宽画字。
**代价说清楚**：单元格里放不了别的控件（要的话得另加"子控件单元格"模式）。

| 能力 | 做法 |
|---|---|
| 列宽 | `> 0` 固定像素，`<= 0` 弹性平分剩余；表头**最后画**（所以行滚上去不会盖住表头） |
| 选中 | 点行即选（命中是"算行号"）；回调只给用户操作，程序化 `set_selected` 不发 |
| 键盘 | ↑/↓ 选行并自动滚进可视区；滚轮按 `scroll-step`，到头返回 0 交给父级 |
| 行数据 | 控件私有状态（`vector<string>`）→ `user_data` 里 placement new，`ALG_WE_DESTROY` 里析构 |
| 单元格色 | `algui_list_view_set_cell_color`（状态列"监控中/等待中"那种） |

### 13.4 动画小组件：转圈 / 提示 / 遮罩 / 分段

* `algui.spinner`：一圈渐隐圆点（只用 `fill_ellipse`，不必给画布加弧线图元）；
  `spinner-running=0` 之后**不再要帧** —— 停下来的控件不该让引擎一直重绘
* `algui.toast`：右下角弹出、**旧的往上叠**、到点自己销毁、点一下提前收、关闭回调只发一次。
  叠放直接用控件树查询 + 魔数校验，不需要"提示管理器"
* `algui.overlay`：半透明遮罩 + 把孩子摆正中间（兼任居中容器）+ **吃掉点击/滚轮**（模态的本意）
* `algui.segmented`：一排选项 + 滑动的药丸；点/左右键选，程序化切换不发回调

**"在事件回调里销毁控件"逼出来的内核能力**：toast 到点自毁的第一版直接崩 ——
`tick_tree` 正在遍历 `children_`，删孩子把迭代器弄坏了（ExDUIR 靠 posted message 绕开）。
AlGUI 把同一思路做进内核：`Widget::request_destroy()` 只打标记，
`Window::sweep_destroyed()` 在一轮事件/一帧走完之后统一析构；
`begin_delivery/end_delivery` **计数**（投递会嵌套），ABI 层据此决定"立刻销毁"还是"延后销毁"——
**投递之外仍然是立刻销毁**，语义不打折扣。销毁前还要 `forget_widget()` 把窗口里的裸指针
（悬停/按下/焦点）摘掉，否则下一次投递就是 use-after-free。

### 13.5 这两批抓到的真 bug（都是测试抓的）

1. **两个坐标系混用（第二次栽）**：命中用"指针局部坐标"，控件矩形却是窗口坐标。
   表格放在 y=40 时行号整整偏一行；分段控件更直接（拿局部 y 去比 `body.y`，恒为"不在里面"）。
   → 两处都改成只用高度/局部原点比。**测试也改了**：表格特意放在 y=40 而不是原点
   （放在原点时两者恰好相等，这类 bug 测不出来 —— 与 §十二 的滑块那条是同一个坑）。
2. **滚动区把"新加的孩子"又推了一遍**：孩子是刚按当前位置摆好的，位置差值再作用一次，
   内容高度就凭空多一段（dashboard 里内容 476 变 732、首行下移 256）。
   → 结算时按下标区分新旧孩子，新孩子只吃滚动量、不吃位置差值。
3. **透明的装饰面板把滚轮吃掉**（见 13.1）；**主题只刷"切的时候"**，于是首次启动的界面
   缺表格斑马纹/表头色/按钮悬停色 → 建完界面按角色刷一遍（幂等）。
4. **屏幕实拍会被别的窗口盖住**：界面内容的像素断言时对时错 → **界面内容的像素证据一律
   改由离屏 PNG + `png_probe` 断言**（确定性），屏幕实拍只保留"窗口级"的几条
   （边框/圆角/侧栏/标题栏/画布/卡片）。

---

## 十四、`demo/dashboard.cpp`：照着 `demo_dashboard` 做出来的那个窗口

`algui_dashboard` 是 v0.9 四块切片的**验收场**（每加一块能力就往里加一排断言），
也回答了"AlGUI 现在能不能做出那种窗口"这个问题：

* **无边框窗体**：自绘标题栏 + 拖拽带 + 边缘缩放 + 窗口动作（最小化/最大化/置顶/关闭/主题），
  DWM 圆角（Win11）、不透明画布 → ClearType 清晰（与 ExDUIR 的 premultiplied-alpha 路线
  刻意不同：那条路会让中文小字发虚）
* **12 列 Bento 网格**：主卡(5) / 今日新作品(3) / 已下载(4) 一行铺满；作品列表(9) / 作者链接(3)
  第二行铺满；行高由卡片自己声明，**窗口多高列表就多高** —— 全程没有一处手算坐标
* **表格**：30 行、表头固定、斑马纹、选中、滚轮 + 键盘（行不是控件，见 13.3）
* **导航跟随**：点哪一项，选中胶囊/左侧竖条/文字色/标题/状态行都跟着走。
  导航项本体是**透明按钮**（label 不参与命中，按钮才有 hover 与点击），
  于是既能点、又有悬停反馈，选中胶囊仍是底下那块面板
* **两套主题**：标题栏那个 ◐ 按钮在两套配色间切。实现是"角色 → 颜色"的树遍历 ——
  角色写在控件的样式属性里（`dash-role`），切主题时递归整棵树重新上色，**不重建界面**
  （表格的行与选中都还在）
* **刷新数据** = 遮罩 + 转圈（模态：吃掉下面的点击/滚轮），1.2 秒后自动收掉并弹成功提示；
  **导出** = 弹一条提示；提示挂在**内容区**的透明面板上（挂 root 上会压住状态栏按钮）

自检（`--selftest` / `--window-selftest`）跑 35 条断言：网格几何、表格滚动/选中/状态行联动、
导航跟随、分段控件、主题切换（色变深 + 状态不丢 + 可切回）、遮罩模态与倒计时。
浅色/深色各渲染一张 PNG，像素由 `png_probe` 断言（7 + 6 点，两个平台同一套坐标）。

---

## 十五、Roadmap

| 版本 | 内容 |
|---|---|
| ~~v0.4~~ ✅ | **图像层**：图片解码（WIC / cairo-image）+ UTF-8 路径 + 工程内资产寻址 + 九宫格拉伸 |
| ~~v0.4~~ ✅ | **首批扩展控件**：图标按钮（左/右/上）、状态图片按钮（每态一图 / 五态横排 + 九宫格） |
| ~~v0.5~~ ✅ | **声明式层地基**：内核命名样式属性（值变才重绘）+ CSS 式样式表（选择器/特异性/变量/伪类）+ JSON 文档加载 + 换肤重算（幂等） |
| ~~v0.5~~ ✅ | **素材引用**（`background-image: "@gear"`，样式值支持图像句柄）、**demo 第五排整排来自 JSON+CSS**（含被样式驱动时长/颜色的涟漪） |
| ~~v0.7~~ ✅ | **字符输入通路 + 编辑框**：控件级 `TEXT_INPUT` / `FOCUS_IN` / `FOCUS_OUT` 事件、Win32 `WM_CHAR`（代理对拼接）、X11 keysym→码点、扩展控件编辑框（字符簇光标 / 掩码 / 占位 / 只读 / 最大长度 / 闪烁光标 / 全部可被 CSS 配置） |
| ~~v0.8~~ ✅ | **第二批扩展控件**：复选 / 开关 / 进度条 / 滑块 / 分组框（对齐 ExDUIR 同名控件）+ 画布多边形图元 + 指针捕获 |
| ~~v0.9~~ ✅ | **四块切片全完成**：① 无边框圆角窗体+窗口动作 ② 排版分级+省略号 ③ 滚轮+滚动区+行列网格布局 ④ 表格+分段+Toast+Spinner+遮罩；**验收场 dashboard 示例**（浅/深主题、Bento 网格、导航跟随） |
| v0.9 | 表格的**子控件单元格**（单元格里放开关/进度条/图标）、列头点击排序、拖列宽 |
| v0.9 | 编辑框的选区 + 剪贴板 + 撤销；X11 侧 XIC 输入法（候选窗定位需要光标矩形，编辑框已经算出来了） |
| v0.9 | 文档热重载（改 JSON/CSS 立刻生效）；把 dashboard 的两套配色换成**样式变量表**（`--var` 机制已就绪，差一个入口与示例） |
| v0.9 | 再补几个控件：RadioButton（父子/同级查询已经补上了）、Tooltip 与 ComboBox（需要弹出层） |
| v0.10 | ExDUIR 兼容层 `exdui_compat.h`（常用调用映射；不模拟索引式属性语义） |
| 持续 | 设备丢失恢复、UIA 无障碍、多显示器 DPI、剪贴板与拖放、GDI 互操作呈现（省掉 GPU→CPU 回读，ExDUIR 的做法） |
