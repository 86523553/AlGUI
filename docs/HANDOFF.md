# AlGUI 会话交接（HANDOFF）

> 给下一个会话的我自己：这份文档是**上下文压缩替代品**。先读它，再动代码。
> 项目根：`F:\dui\AlGUI`（git 仓库）。工作树在写这份文档时是**干净的**。
> 当前正在做的长期目标：**"做出 ExDUIR demo_dashboard（V55 控制台）那种观感的窗口"**，
> 分四块推进，见 §7.0 —— 第①块（窗体外观）已完成并在两平台验证过。

## 0.5 当前长期目标：照 ExDUIR demo_dashboard 做"那种窗口"（v0.9）

参考物：`F:\ExDUIR-master\demo_dashboard`（别人的 ExDUIR 项目，截图与踩坑记录都在里面）。
用户看过之后说"我全都要"，于是立成四块（每块都要：测试断言 + demo 像素采样 + 两平台验证 + 单独提交）：

| # | 内容 | 状态 |
|---|---|---|
| ① | 无边框圆角窗体（DWM 圆角/阴影）+ 客户区拖拽/边缘缩放 + 自绘标题栏 + 窗口动作（最小化/最大化/置顶/关闭） | ✅ 完成（提交 `3d8d5c8`），两平台验证 |
| ② | 字体分级（`family/weight/italic` + `text-ellipsis`）+ 图标字体当图标 | ✅ 完成（提交 `e7d0436`），两平台验证 |
| ③ | 滚轮事件投给控件 + `scroll_view` 扩展控件 + 最小可用的行列/网格布局容器 | ✅ 完成（提交 `35db767`），两平台验证 |
| ④ | 数据控件：表格 `list_view` + 分段控件 + Toast + Spinner + 载入遮罩（+ 主题/导航跟随收口） | ✅ 完成（提交 `d4bb0c3` / `0ec6478`），两平台验证 |

**四块都完成了**：现在 `algui_dashboard` 就是一个"那种窗口" —— 12 列 Bento 网格、
30 行自绘表格（表头固定、斑马纹、选中、滚轮/键盘）、导航跟随、浅/深两套主题、
刷新遮罩 + 转圈 + 浮动提示，全部由控件搭出来、**没有一处手算坐标表**。

验收场是 `demo/dashboard.cpp`（目标 `algui_dashboard`）：每加一块能力就往里加一排断言。
浅色与深色各渲染一张 PNG（`algui_dashboard.png` / `algui_dashboard_dark.png`），
像素由 `tools/dev/png_probe.py` 断言（7 点 + 6 点，两平台同一套坐标）。

**参考物给我们的三条关键信息**（读过它的 README/源码，省得重新读）：
1. 它的观感差异**主要来自排版分级**（雅黑 12~14 正文 / Bahnschrift 大数字 / Cascadia Mono 路径 /
   Segoe Fluent Icons 当图标）—— 所以切片 ② 不是小事。
2. 它为了窗口圆角 + 半透明阴影，整条画布都用了 premultiplied alpha → **ClearType 用不了**，
   中文小字发虚（它的 README 第 27 条专门记了"换字体 + 最小字号提到 12"）。
   AlGUI 走的是 **DWM 圆角 + 不透明画布**，所以文字是 ClearType 清晰的 —— 这是刻意选的路线。
3. 它没有布局系统，靠一张 `g_lay` 登记表手算坐标（自己也吐槽"对话框改尺寸要重算所有控件"）。
   AlGUI 同样是纯绝对定位，切片 ③ 的布局容器就是为了填这个坑。

---

## 0. 用户是谁、想要什么

* 在 `F:\dui` 里分析了两份现成库：`ExDUIR-master`（Ex_* 那套，Windows DUI）与 `XCGUI`。
* 目标：**吸收两库优点，做一套新的跨平台 GUI 库**（内核 C++20 + 对外纯 C ABI），
  后端先做 Windows，再做 Linux 验证抽象是否成立。
* 明确表达过的取向（都要守住）：

| 用户原话（要点） | 落实方式 |
|---|---|
| "ui 层跨平台后端抽象（目前仅考虑 win 就可以）；画文本对 win32 别忘了外层 UTF-8，调 D2D 时转 UTF-16" | ABI 只收发 UTF-8；UTF-16 只在 `src/backend/` 里按需转换并缓存 |
| "内核可以像 exdui 那种接口方式…都可以作为拓展存在而非修改内核" | 控件类注册表（`alg_widget_class_register` + proc + 每实例私有数据），扩展控件放 `extras/`，零内核依赖 |
| "句柄表像 exduir 那种比指针要好很多" | `Handle = index(24)+tag(8)+generation(32)`，失效/类型错用确定性拒绝 |
| "现代 cpp 也不是完全建议继承或者虚函数吧，rust zig 都去掉了这个特性" | **ABI 边界不出现继承/虚表**：内部类型不继承公共句柄类型，一律 `reinterpret_cast` + 句柄表校验 |
| "ripple 比原版卡而且效果看起来一般"／"ripple 不应该是按钮内置，应该可以作为样式或者 web ui 那种 css 存在" | 效果移出内核；涟漪改成 demo 里的扩展控件；**涟漪的时长/颜色已由 CSS 驱动** |
| "最好能完全兼容原版 exdui 的代码只需简单改下 api 名称…不过也不一定" | 不做源码级兼容（会重新引入索引属性/裸句柄/wParam），改为命名对齐 + README 映射表 |
| 想要 **JSON 声明式 UI + CSS 式样式**，不要二进制资源包 | 已实现（第七章） |
| "直接引用这个 krnln"（易语言生态的 JSON 库） | 已 vendor，并把三处 MSVC-only 问题修好**写回上游** `D:\CODE\krnln` |
| "继续增加控件，例如编辑框，可以 xcgui 那种自己实现也可以参考 exduir" | 已做：见 §3.4（字符输入通路）与 §3.5（编辑框） |

---

## 1. 架构（不可谈判的五条规则）

1. **公共头只允许 C**：`include/algui/algui.h` 里不出现 `windows.h`/`d2d1.h`/`std::`；
   句柄是不透明结构体指针。构建时用 **C 编译器**编 `tests/abi_c/test_c_header.c` 自动 enforcement。
2. **文本外层 UTF-8，边界才转 UTF-16**：`TextStore` 存 UTF-8 + 转换缓存（带 revision）。
   Linux 后端连转换都不需要（Pango 直接吃 UTF-8）。
3. **没有全局单例**：引擎是实例（`alg_engine*`），字体/句柄表/设备/缓存全挂在实例上。
   句柄表是进程级资源注册表（文档里说明了这个区别）。
4. **类型化访问器，不用索引/偏移**：`alg_widget_set_text` 这类真函数，没有 `Ex_ObjSetLong(idx)`、
   没有 `offsetof` 传参。
5. **后端只在 `src/backend/` 里**：`backend.h` 是纯虚接口（Canvas/Surface/Platform/RenderBackend），
   零平台类型；换后端 = 新增一个目录，公共 ABI 一行不改。

分层：

```
include/algui/algui.h          唯一对外头（纯 C）
  ├─ src/abi/algui_abi.cpp     句柄校验 · UTF-8→内核 · 异常兜底（异常绝不穿过 C 边界）
  ├─ src/core/                 Engine(实例) · Window · Widget · TextStore · ImageResource · StyleValues
  │                            Window 还管：字符输入投给焦点控件 · 焦点进/出事件
  ├─ src/widgets/              container / label / button
  ├─ src/decl/                 【可选层】CSS 式样式表 + JSON 文档 + 素材表
  ├─ extras/algui_extras.cpp   【扩展控件】图标按钮 · 状态图片按钮 · 编辑框（只用公共 ABI）
  └─ src/backend/              d2d+win32 | x11_cairo
third_party/krnln/             vendored JSON（与上游逐字节相同，见 §5）
```

`ALGUI_BUILD_DECL=OFF` 可以整块关掉声明式层（已实测：`src/decl/*` 一个都不编、两个声明式测试目标消失、
demo 自检照常通过）。

---

## 2. 当前状态：已完成 + 已验证

**Windows（MSVC 14.51 / VS18 Insiders，NMake 生成器，`build.cmd Release`）** —— 本轮实测

```
algui_json_smoke      exit 0   23 项断言
algui_decl_test       exit 0   44 项断言
algui_document_test   exit 0   21 项断言
algui_edit_box_test   exit 0   55 项断言（含真消息循环 + WM_CHAR 代理对那一段）
algui_controls_test   exit 0   47 项断言（第二批控件 + 指针捕获）
algui_layout_test     exit 0   21 项断言（滚轮上浮 / 滚动区 / 行·列·网格 / fill-parent）
algui_list_view_test  exit 0   21 项断言（自绘表格：命中 / 悬停 / 滚动 / 键盘 / 列几何）
algui_feedback_test   exit 0   27 项断言（转圈 / 浮动提示 / 遮罩模态 / 分段控件）
algui_demo --selftest         exit 0
algui_demo --window-selftest  exit 0   27/27 像素采样通过，脏区重绘 ~0.3 ms/帧
algui_dashboard --selftest / --window-selftest  exit 0   35 条断言 + 屏幕实拍 6 点
                                                （无边框窗体：窗口动作 + 四种 NCHITTEST 回答
                                                 + 客户区撑满整窗 + DWM 圆角 + 网格卡片 + 画布）
```

顺带把 `ALGUI_BUILD_DECL=OFF` 也编了一遍并跑通（`build\nodecl`，两种配置都无警告）：
关掉声明式层时 demo 的第五排与编辑框那一排的配置改走 C++ API，"那个开关真能关"现在是真的。

**Linux（用户服务器，Ubuntu 20.04 / GCC 9）**：由 `tools/dev/linux_build.sh` 一键跑完 —— 本轮实测

```
九个测试全过（json / decl / document / edit_box / controls / typography / layout / list_view / feedback）
dashboard 自检全过（网格几何 + 表格滚动选中 + 导航跟随 + 主题切换 + 遮罩倒计时）
无头自检 → algui_selftest.png；png_probe 16 项像素断言全过
dashboard 两张 PNG（浅/深）→ png_probe 7 + 6 项像素断言全过
Xvfb 真实窗口：背景色 500,185 命中 + 7 个素材色（含滑块与进度条填充）→ X11_WINDOW_PAINTED_OK
Xvfb 下再跑 algui_edit_box_test：真 X11 按键（XSendEvent）→ 字符进焦点控件、Shift/空格/退格/Home 全对
末行 LINUX_BUILD_DONE（exit 0）
```

**提交序列（本轮会话）**

```
（v0.8 这一轮）
24bbfea 第二批扩展控件：复选 / 开关 / 进度条 / 滑块 / 分组框（对齐 ExDUIR 同名控件）
a485f3c 内核：画布补多边形图元 + 按下期间指针捕获 + 公开 ALG_WIDGET_CUSTOM
（v0.7 这一轮）
a337d42 编辑框（extras）+ 55 项断言测试 + demo 第六排 + 验证工具
75f1122 内核：字符输入通路（TEXT_INPUT / FOCUS_IN / FOCUS_OUT）+ 编辑键与注入钩子
（这两个是 v0.7 的代码提交；文档提交就是本文档所在的那一个，哈希会随 amend 变，所以不写）
（v0.6 这一轮）
72166d6 docs/HANDOFF.md：会话交接（现状 / 契约 / 真 bug 日志 / 环境命令 / 下一步）
edea7b5 README：图像样式值 + 素材表 + demo 第五排（JSON+CSS）
ad954bb 样式属性支持图像 + 素材表；demo 出现整排 JSON+CSS 生成的控件
2faec0e 声明式层改为真正的可选层（ALGUI_BUILD_DECL）
bd59af1 README：补第七章（声明式层）+ 验证表 + roadmap
150b84d 声明式层接线：JSON 文档 → 控件树 → 样式（一次算完再写，幂等）
812193c CSS 式样式表：解析器 + 层叠求值（44 项断言）
cc913a1 krnln::json 跨平台修复（对象容器 + type() 改名）
59d350a vendor 补丁：GCC 9 不支持浮点 from_chars
950c829 内核加"命名样式属性"
92d9cbf 图像层 + 首批扩展控件
```

---

## 3. 内核里那些"必须知道"的设计决定

### 3.1 命名样式属性（`src/core/style_values.*`）

控件持有一袋命名值（数/色/串/**图像句柄**，色可带状态维度），绘制时按名字读。
这是声明式层唯一动到内核的地方，也是绕不过去的一步：**两库的共同结构性缺陷是
"想让属性随状态变化，必须改那个控件的绘制代码"**（ExDUIR 用 obj_s 固定字段 + 偏移直写；
XCGUI 是 80 个硬编码 setter）。

三条语义（都写进了 `algui.h` 注释）：

1. **内核不做层叠**：查找顺序固定「状态精确项 > 任意状态项 > fallback」。
   想"所有状态同值"用 `alg_widget_set_style_color_all`（会清掉该属性的状态项）。
   内置按钮的默认主题会预填 6 个状态，所以"只写任意状态"会被状态项盖住 —— 这是确定行为。
2. **值没变就不动 revision、不重绘**：差异判断在内核，调用方不必记着 `InvalidateRect`。
3. `alg_widget_style_has` 是**精确**判断（某状态有没有被显式设过），不做 ANY 回退。
   判据：只设过任意状态时，`has(name, HOVER)` 必须返回 0。

图像值存**句柄不存指针**：图像销毁后取回来是 `nullptr`（句柄表校验），不会野指针。

### 3.2 声明式层（`src/decl/`）

* 选择器：类型 / `.class` / `#id` / `:root` / `:normal :hover :pressed(:active) :checked :disabled :focus`；
  逗号列表；`*` 通配。**不支持**后代/子代组合器、多伪类、`@media`、`!important`、简写展开 —— 且都会报出来。
* 特异性：id 100 / class 10 / 伪类 10 / 类型 1；同分看出现顺序。
* 变量：`--x: v` 任意位置定义，`var(--x[, fallback])`，支持先用后定义；缺失/循环报错。
* **伪类不参与匹配，只决定写进哪个状态槽** —— 控件本来就按状态查调色板，
  所以不需要在状态变化时重跑层叠（这是状态调色板设计的红利）。
* **先算完再写（computed）**：`apply_style` 先把每个属性在「基态 + 6 状态」下的最终值算出来，
  再与现状比差异、只写需要改的；要改时先 `alg_widget_reset_style` 再写（否则旧主题值会残留）。
  **原样重套 = 0 次写入**（幂等），换肤 = `Document::reapply_styles(新表)`，不重建控件。
* 内联 `style` **参与计算**（胜过任何选择器、对所有状态都赢），不是"之后再写一遍"。
* 素材：`"assets": {"gear": "assets/icon_gear.png"}` + CSS `background-image: "@gear"`；
  按路径缓存（两名字指一文件只解一次），缺失**报错并列出已登记名字**。
* 未知属性名 → **警告**（内核接受任意名字，自定义属性就是这么用的；但拼错要能被发现）。

### 3.3 其他

* 绘制：脏区由系统更新区驱动（Win32 `rcPaint` / X11 合并 `Expose`），子树剔除，
  `present_region()` 只传脏区；实测 ~0.3 ms/帧。
* 帧调度：`alg_widget_request_frame(ms)` / `cancel_frame`，Win32 `SetTimer`、X11 `select` 超时，
  语义"一次一帧"，实测 `dt` 用 `steady_clock`。
* 扩展控件用**魔数**校验 user_data（把内置按钮句柄传给图标按钮 setter 会被静默拒绝，不写坏内存）。
* `ALG_WE_INIT` 是必须的：`user_data` 是零初始化原始内存，C++ NSDMI 不会执行。

### 3.4 字符输入通路（v0.7 新加，内核唯一为编辑框加的东西）

一次改动补了三处缺口（原来字符**无处可去**）：

| 位置 | 现在 |
|---|---|
| 公共头 | `ALG_WE_TEXT_INPUT` + `alg_widget_event_info.text_utf8`（**追加在结构体末尾**） |
| core | `Window::handle_text_input()` 把字符投给**焦点控件**（没有焦点就丢弃，不报错） |
| Win32 | `WM_CHAR`（UTF-16 码元）→ 拼代理对 → UTF-8 → 窗口事件；控制字符在这里被过滤 |
| X11 | `XLookupString` 取 keysym（已含 Shift/CapsLock）→ 码点 → UTF-8 |

四条语义（写进了 `algui.h` 的注释，动这块之前先读）：

1. **KeyDown 与 TextInput 分工**：KeyDown 只带归一化按键（导航/删除），TextInput 只带字符（插入）。
   可打印字符**两条都会到**（Win32 = `WM_KEYDOWN`+`WM_CHAR`；X11 = 同一个 `KeyPress`），
   所以编辑类控件要在 KeyDown 里**认领**控制键（返回非 0），否则空格/回车会落到
   "空格激活按钮"那套默认逻辑上。Tab 与 Escape 刻意放行。
2. **事件与按键编号是直接强转的**（`custom_proc_thunk` 里 `static_cast<int32_t>(info.kind)`），
   所以 `ALG_WE_*` / `ALG_KEY_*` 与 core 枚举必须逐值相等 —— 已加一组 `static_assert` 钉在编译期，
   新事件**只能追加在末尾**（`algui_abi.cpp` 顶部那一块）。
3. **`text_utf8` 的生命周期只到回调返回**（后端栈上的缓冲/线程局部 string），控件不许存这个指针。
4. **焦点进/出也补成了控件级事件**（`ALG_WE_FOCUS_IN/FOCUS_OUT`）：窗口级的 `FocusGained/FocusLost`
   说的是"窗口被激活"，文本控件要的是"**我**被聚焦"（启停光标闪烁），而且要覆盖
   鼠标点击 / Tab / `alg_widget_set_focus` 三种来源。`Window::set_focus` 先改 `focused()` 再投事件。

### 3.5 编辑框（`extras/`，内核只有上面那一条通路是新的）

* 值 = 控件自己的 `TextStore`：`alg_widget_get_text` 拿真值，JSON 里的 `text` 天然是初值。
* 光标按**字符簇**走；`cluster_next/cluster_prev` 是**实用子集**（组合音标/变体选择符/ZWJ/肤色/
  旗帜/键帽），不是完整 UAX #29 —— 写在 `extras/algui_extras.cpp`，因为目前只有它需要；
  第二个用户出现时再上移到 core（上移要开 ABI，别为一个控件开）。
* 密码掩码只在绘制时替换显示串，值始终明文（`algui_edit_box_*` 取回的是明文）。
* 光标闪烁用 `request_frame`：**聚焦才要帧**，失焦后 tick 返回 0，帧时钟自然停。
  `caret-blink: 0` = 常亮且不要帧。闪烁期间那一小块会以 60fps 重绘（一次一帧语义下最省的做法）。
* 属性全部是命名样式属性：`placeholder / placeholder-color / caret-color / caret-blink /
  password / readonly / max-length`（宏在 `algui_extras.h`，同时登记进了 `decl/apply.cpp` 的
  已知属性表 —— 否则写对的名字会被报成"不在已知表里"，警告变噪音就没人看了）。

### 3.6 第二批扩展控件（v0.8）与它们落进内核的两个通用能力

对着 ExDUIR 的 `Class_*.cpp` 抄了五个控件（复选/开关/进度条/滑块/分组框），
对应关系与"抄了什么、改了什么"写在 README 第十二章。这里只记**内核那两处**，
因为它们是"以后每个拖拽/形状类控件都要用"的东西：

1. **`alg_canvas_fill_polygon`**（+ 公共 `alg_point`）：勾号/箭头/折线这类形状用矩形拼不出来。
   D2D 走 `ID2D1PathGeometry::FillGeometry`（工厂在 `D2DBackend::factory()` 上），cairo 连点后 `fill`。
   ABI 层逐点转换，**不** reinterpret_cast 赌布局。
2. **指针捕获**（`Window::handle_pointer_move` 开头那段）：按下期间移动持续投给被按下的控件。
   Win32 `SetCapture` 语义，滑块/分割条/颜色选择器这类拖拽控件的命门。
   悬停与光标仍按"指针在哪"维护；指针下的控件 == 被捕获的那个时不重复投递。

另外公共头补了 `ALG_WIDGET_CUSTOM`（`alg_widget_kind_of` 一直返回 3，但常量没公开）。

三条实践（都是这轮被测试抓出来的，值得记住）：
* **别把"控件内局部坐标"和"窗口坐标"混着算** —— 事件给的是局部坐标，
  而按控件矩形算出来的几何是窗口坐标。控件不在 (0,0) 时这类 bug 才现形。
* **动画的"目标值"要直接比逻辑状态，别缓存在绘制里** —— 把目标同步放在 PAINT 里，
  "没绘制过就 tick"时动画根本启动不了；真窗口里恰好总是先绘制，所以很容易蒙混过关。
* **像素采样点要取在"整像素都在形状内部"的位置** —— 取在笔画边缘上，测到的是抗锯齿混色
  （勾号第一次实得 #E6F1EC，不是 #FFFFFF）。

### 3.7 无边框窗体（v0.9 ①，提交 `3d8d5c8`）

配方与三个必须知道的点，都写在 `win32_platform.cpp` 的注释里，这里只列要点：

* 样式 `WS_POPUP | WS_THICKFRAME | MIN/MAXBOX`；`WM_NCCALCSIZE` 返回 0 → 客户区撑满整窗；
  `WM_NCHITTEST` 回答"边缘缩放 / 拖拽带 = HTCAPTION / 其余 HTCLIENT"。
  **拖拽带由 core 给**（`alg_window_set_drag_band`，客户区坐标）—— 哪里能拖是应用说了算。
* 最大化时客户区**直接取显示器工作区**（`MonitorFromWindow` + `rcWork`）：
  WS_THICKFRAME 的窗口最大化时会比工作区大一圈，"减掉边框厚度"那笔账在 125% DPI 下会打架。
* 创建后补一次 `SWP_FRAMECHANGED`：子类化在 `CreateWindowExW` **之后**才挂上，
  不补这一次客户区还带着系统边框（946x606 vs 960x620，自检抓到的）。
  它会在 `create_window` 内部**同步**发 WM_SIZE —— 这就是下面那个 core bug 的触发条件。
* X11 对等：`_MOTIF_WM_HINTS` 去装饰；拖动有 WM 时走 `_NET_WM_MOVERESIZE`、
  没有（Xvfb）时自己 `XMoveWindow`；最小化/最大化/置顶走 EWMH；关闭走 WM_DELETE_WINDOW。

### 3.8 排版分级（v0.9 ②，提交 `e7d0436`）

"那个 demo 的观感差异主要来自排版"——所以这一层必须能被**样式表**表达。做法：

* 四个新样式属性：`font-family` / `font-weight` / `font-italic` / `text-ellipsis`；
  `alg_widget_set_font_size` 也改成写 `font-size` 属性（**样式属性是唯一真源**，
  否则"CSS 改了字号、某个 setter 又把旧值写回去"迟早会发生）
* `Widget::sync_typography()` 把样式属性落进 `TextStyle`，调用点是
  `paint_tree`（每个控件绘制前）与 ABI 的 `alg_canvas_draw_text/measure_text` ——
  两处都要，不然会出现"画的是新字体、量的是旧字体"（自绘控件的几何全靠测量）
* 省略号：DWrite 的 trimming（**layout** 上的属性，不是 format）+ Pango 的 ellipsize
  （必须配宽度才生效）；两边都进了排版缓存键
* 图标字体当图标：`alg_widget_set_font_family(btn, "Segoe Fluent Icons")` + 文本写码位
  （U+E921/E922/E8BB）——不用素材、任意 DPI 清晰、颜色跟着文字色走。
  Linux 没有这套字体，示例退回文本符号（—□✕）：**这就是字体分级该有的降级方式**
* 测试判据用**测量宽度**而不是属性读回（只读回的话，后端把 family 丢掉也能过）。
  测量要画布，而画布只在 paint 回调里才有 —— 于是用一个"只测量、不绘制"的探针控件：
  `tests/core/typography_test.cpp` 与 dashboard 自检里各有一套。

### 3.9 滚动、布局容器与"行不是控件"（v0.9 ③④，提交 `35db767` / `d4bb0c3`）

内核只加了四件**通用**的东西（都没有控件概念），控件全在 `extras/`：

* `ALG_WE_WHEEL`：先给指针下的控件，**返回 0 就沿父链上浮**（嵌套滚动区靠这条）。
  投递用**局部坐标**（与鼠标事件同一套）。**只投给"参与命中"的控件**
  （`hit_test` 而不是 `hit_test_any`）—— 透明的装饰面板/提示挂载区不该把滚轮吃掉
* 控件树查询 `alg_widget_child_count / child_at / parent`：滚动区要平移孩子、布局容器要摆孩子、
  单选组要知道同组有谁。不给的话 extras 只能自建全局表记账，生命周期会很难管
* `alg_widget_set_clip_children`：把孩子裁在自己矩形内，**默认关闭**（label 溢出、阴影是故意的越界）
* `alg_window_inject_wheel`：无头自检滚不了轮

**滚动区**（`algui.scroll_view`）结算的三条规矩（每条都是被逼出来的）：
1. `offset`（期望）与 `applied`（孩子已反映的）**分开记** —— 只用一个字段时，外面写 10000
   越界、夹取后的差值是 -9700，孩子直接被甩到几万像素外
2. 滚动区**自己被布局挪走**时孩子按差值跟着挪（放进网格后窗口改尺寸就会挪）
3. **这一轮新加的孩子不吃"位置差值"**：它们是刚按当前位置摆好的，再推一遍内容高度就会凭空多一段

**布局容器**（`column` / `row` / `grid`）：绘制时结算（幂等、不依赖尺寸变化通知），
`algui_layout_apply` 是显式入口（测试与"自检要先拿到正确坐标"的场合）。
网格用 `grid-columns` + 每个孩子的 `grid-col/row/col-span/row-span`；`fill-parent` 让容器跟父走。
容器还能当底板（设了 `background` 就铺一层圆角底）—— 于是滚动区里的"行"既是布局单元又是视觉单元。

**列表视图**（`algui.list_view`）是这一轮最要紧的判断：**整张表就是一个控件，行不是控件**。
两条理由：① 一千行 = 一千个控件，句柄表/命中/绘制遍历全跟着长；② 悬停/选中必须高亮整行，
而行若由"容器 + label"拼成，鼠标在文字上时命中的是 label，行自己根本收不到 hover。
所以走 XCGUI 那种"自绘 + 行模型"：列宽/文本/选中/滚动都在这一个控件里。
代价说清楚：单元格里放不了别的控件（要的话得另加"子控件单元格"模式）。

**动画小组件**：`spinner`（一圈渐隐圆点，只用 fill_ellipse，停表后不再要帧）、
`toast`（右下角弹出、旧的往上叠、到点自己销毁、点一下提前收）、
`overlay`（半透明遮罩 + 孩子居中 + 吃掉点击/滚轮）、`segmented`（一排选项 + 滑动的药丸）。

**主题**（dashboard 里示范）：不是内核概念 —— 把"角色"写进控件的样式属性（`dash-role`），
切主题时递归整棵树按角色重新上色。**不重建界面**（表格的行与选中都还在）。
注意：建完之后也要刷一遍，否则首次启动会缺那些"只能成套给"的颜色（表格斑马纹/表头色/按钮悬停色）。

---


1. **`alg_widget_state()` 函数名撞 `alg_widget_state` 类型名**
   → C++ 里函数声明遮住类型名，`algui.hpp` 所有形参声明 C2061。已改名 `alg_widget_get_state`。
   **规矩：C ABI 头里类型名与函数名不得重名。**（krnln 的 `const type type()` 是同一类问题，见 §5）
2. **精灵图模式下的"缺图回退"把取格索引也改了**
   → 状态一变成悬停反而画回第 1 格。**窗口像素断言抓到**（期望 #507CC6 实得 #3E66A8）。
   教训：只断言函数返回值查不出这类问题，必须断言像素。
3. **"看起来像渲染 bug"的路径问题**：那次手动从 `/root` 启动 demo（不是脚本里的 `cd $BUILD_DIR`），
   三个素材全部没找到 → X11 窗口里九宫格/五态图全是 0 命中，而图标按钮正常。
   现象最像"cairo 在 xlib 窗口上画不了图像"，真实原因是素材没加载。
   → 现在素材查找顺序：cwd → `../` → `../../` → 编译期编进去的工程根目录；自检里素材缺失直接判失败。
4. **重套样式不幂等**（期望 0 处变化，实得 7 → 4）
   * 7 的根因：基态写 `color_all` 会清掉状态项，逐状态再写回来 → 每一轮都在改。
   * 4 的根因：内联样式做成"样式表之后再写一遍" → 先写表值再写回内联值。
   * 修法：先算完再写 + 内联参与计算。
5. **`has()` 带了 ANY 回退** → 差异比对永远认为"已设置"，变化数 = 属性总数。已改精确语义。
6. **JSON 字符串里写裸换行** → 解析器（正确地）报 `Unescaped control character`；
   JSON 里的 CSS 必须放一行（或用 `\n`）。
7. **涟漪绘制自己 user_data 里的 label，JSON 的 `text` 被静默忽略** —— 看窗口截图才发现的。
   现在优先用控件文本，私有 label 只当缺省。
8. 早期（上一轮会话，勿重犯）：窗口呈现 `RowPitch` vs DIB 紧密排列 → 满屏横向条纹；
   `CreateBitmapFromWicBitmap` 当渲染目标静默不写回；`ID2D1DeviceContext::SetTarget` 返回 void。

### v0.7（编辑框这一轮）

9. **字符簇"后退"方向写反了**：`cluster_prev` 一开始查的是"**前一个**码点是不是附加字符"，
   于是肤色修饰漏掉 —— `👍🏽` 退格只删掉肤色、留下 `👍`（正好是要避免的劈半）。
   正确判据是"**刚退到的这个**码点是不是附加在别人身上"（外加"它前面是不是 ZWJ"）。
   六种序列各一条断言，当场抓到。
10. **`alg_window_inject_key` 的范围校验用了"某个中间枚举值"**（`> ALG_KEY_DOWN` 就拒绝）：
    新加的 Home/End/退格注入进来被当成非法键吃掉。改成用枚举末尾值，
    并顺手把"事件/按键编号必须两边逐值相等"用 `static_assert` 钉死（这类错位最难查）。
11. **同一个行为我在单元测试里写对了、在 demo 里写错了**：demo 里写"左移一格再退格"想删掉右边的
    emoji，实际删的是**左边**那个字符（光标在簇边界上）。值变成 `AlGU😀` 才发现。
    教训：把行为按"用户直觉怎么写"在 demo 里也写一遍，否则很容易自证正确。
12. **JSON 里的 CSS 有裸换行**（第二次踩，见第 6 条）—— 换了个文件又犯一次，所以第 6 条不是废话。
13. `png_probe.py` 在 Windows GBK 控制台打印 `✔` 会抛 `UnicodeEncodeError`，
    于是"全部通过"也变成退出码 1（它是要写进脚本看退出码的）→ 已在 `__main__` 里把 stdout 切 UTF-8。
14. 过程坑：**上一个会话留下的 demo 窗口还开着**时 `build.cmd` 会在链接处
    `LNK1104: 无法打开文件 algui_demo.exe`（exe 被占用）。先 `Stop-Process -Name algui_demo` 再编。
15. `ALGUI_BUILD_DECL=OFF` **其实从来没编过**：demo 无条件 `#include "decl/document.h"`，
    关掉声明式层后 demo 直接 C1083（而且 `alg::decl::Document decl_doc;` 也不在 `#if` 里）。
    README 里"这条开关验证过"的说法是错的。现在 include / 变量 / 声明式那一排的像素采样
    都按开关走，两种配置都编得过、两个 demo 模式都过（顺带发现：`--window-selftest` 里
    声明式那一排的采样在 OFF 配置下本来就会失败）。

### v0.7 Linux 侧（终于跑了一次，抓到两个）

16. **X11 上正常退出会崩在退出上**：`X11Platform::quit()` 发的 `ClientMessage` **没设 `format`**，
    而 ClientMessage 的 format 只能是 8/16/32 —— 0 被判 `BadValue`，Xlib 默认错误处理器
    **直接终止进程**。活了两个版本没被发现，因为窗口一直是被 kill 掉的：**没有人走过退出路径**。
    触发它的是新测试：它发一条 `WM_DELETE_WINDOW` 让真消息循环自然退出，于是 `alg_quit()`
    第一次真的被执行到。修法：删掉那条 `XSendEvent`（它按规范也唤不醒任何东西：
    NoEventMask 的事件只送给创建该窗口的客户端，而 root 是服务器创建的），只 `XSync`。
    排查手法值得记：写了个 30 行的独立探针（`XSendEvent` + 自定义错误处理器不退出）
    把三种写法逐个试出来 —— 比在库里猜快得多。
17. `alg_window_native_handle()` 在 X11 上给的是**后端内部对象指针，不是 XID**（Windows 上确实是
    HWND）。测试里要用真 XID 时踩到了（`X_SendEvent` 报 `BadWindow`，id 是 0x9d14b600 这种指针值），
    最后用 `XQueryTree` 在 root 的子窗口里按尺寸认领自己那个窗口绕过去。要做 X11 互操作
    （IME 候选窗定位、WM 属性）得先把这个口子补成真 XID —— 已经写进 §7.2 与公共头注释。

### v0.9（无边框窗体这一轮，提交 3d8d5c8）

21. **建窗口期间不许建表面**（core，本轮最值钱的 bug）：平台在 `create_window` 里可能
    **同步**回调 resize（Win32 补 SWP_FRAMECHANGED 就会发 WM_SIZE），而那一刻 core 的
    `native_` **还没赋值**（它是 `create_window` 的返回值）→ `ensure_surface` 传 nullptr 进去，
    建出来的是**离屏**表面，之后只会被 resize、永远不 present → **窗口一片空白**。
    修法：`ensure_surface` 在 `native_ == nullptr` 时直接返回（尺寸已经记在 `client_` 里，
    第一次 WM_PAINT 会用正确尺寸建窗口表面）。
    排查路径值得记：先把 dashboard 换回有边框（正常）→ 再拿 algui_demo 加无边框（也是空白）
    → 定位到 frameless 路径 → 去掉 SWP_FRAMECHANGED 就正常 → 回到 core 看 `native_`。
22. **DXGI flip-model 表面的内容，GDI 读不到**：`BitBlt`/`PrintWindow(PW_RENDERFULLCONTENT)`
    抓我们自己的窗口全是黑的（试过两种，都是黑）。要做"屏幕实拍"验证只能从**屏幕 DC** 抓，
    而且得处理"窗口不一定在 (0,0)、不一定在最前"——最终做法是在客户区画一个**定位色块**，
    在整屏抓图里自己找自己（找不到就如实跳过，不假装通过）。
23. 抓屏的三个坑（前两个都真的抓到过东西）：`GetDC(NULL)` **只覆盖主显示器**（多屏要
    `CreateDC("DISPLAY")`）；`ShowWindow` 不给前台权（窗口可能正被别的程序盖着，要
    `SetForegroundWindow` + `SetWindowPos(HWND_TOP)`）；抓之前要 `DwmFlush` 等合成落地。
24. 自绘标题栏的按钮**必须真的接上窗口动作**：第一版只是打印一行日志 —— "看得见、点不动"
    正是那个 dashboard 项目记过的坑（`Ex_ObjHandleEvent` 漏注册）。现在三个按钮分别调
    `alg_window_minimize / toggle_maximize / request_close`。

### v0.9 ②（排版分级这一轮，提交 e7d0436）

25. **字重的断言别拿"半粗是独立字族名"的字体去测**：Bahnschrift 的 SemiBold 是**独立的
    字族名**（`Bahnschrift SemiBold`），请求 `DWRITE_FONT_WEIGHT_BOLD` 会回落成 Regular，
    宽度一点不变 —— 第一版探针就是这么写的，断言失败后才发现测的是**字体的脾气**
    而不是我们的实现。改用一套真有粗体的字族（雅黑）来测字重。
26. **拿字符串字面量宏跟 nullptr 比会触发 C4130**（常量地址的逻辑操作）：
    `#define FOO "x"` 之后 `FOO != nullptr` 是常量表达式。存成
    `constexpr const char* kFoo = FOO;` 再比。
27. **正文默认字体也必须按平台给**：Linux 上写 `"Microsoft YaHei UI"` 会被 fontconfig
    换成默认字体，于是"正文"和"大数字"解析到同一套字，排版探针量不出差异
    （Linux 回归当场抓到：默认 185.0 = display 185.0）。
    → `ALGUI_DASH_BODY_FONT_UTF8` 与其它字体名一起由 CMake 按平台注入。
28. **绝对定位的代价在加宽窗口时立刻现形**：窗口从 960 加宽到 1040 之后，右侧那张卡
    直接超出窗口。这类问题正是切片 ③ 的布局容器要解决的。

### v0.8（第二批控件这一轮：18/19/20 三条）

见提交 24bbfea 与 §3.6。

18. **滑块把局部坐标与窗口坐标混着比**：点击换算用事件给的**控件内**坐标，轨道几何却是
    **窗口**坐标 —— 控件放在 (0,0) 时看不出问题，测试把它挪到 (10,300) 立刻错。
19. **开关的动画目标同步放在 PAINT 里**：于是"没绘制过就 tick"时动画启动不了
    （真窗口总是先绘制再收帧，所以很容易蒙混过去）；改成 TICK 直接比逻辑值。
20. 两条**自检脚本自己的坑**（不是库的问题，但同样费时间）：
    * 用"一直按着某控件"去断言它的按下态颜色时，**别的注入一旦抬起鼠标就把它放开了**；
      而鼠标按下又会把焦点给被按的控件 —— 所以"按下态 + 另一个控件有焦点"必须先按下、
      再程序化聚焦，顺序反了后面那条断言就是假的（光标采样连续失败两次才发现）。
    * 像素采样点取在形状**边缘**上会测到抗锯齿混色（勾号实得 #E6F1EC 而不是 #FFFFFF）——
      取点要落在整像素都在形状内部的位置。

### v0.9 ③④（滚动/布局/表格/动画这一轮，提交 35db767 / d4bb0c3 / 0ec6478）

29. **在自己的事件回调里销毁控件 → 直接崩**（toast 到点自毁的第一版）。
    根因：`tick_tree` 正在遍历 `children_`，删孩子把迭代器弄坏了。
    ExDUIR 靠 posted message 绕开这件事，这里把同一思路做进内核：
    `Widget::request_destroy()` + `Window::sweep_destroyed()`，投递期间只打标记，
    一轮事件/一帧走完再统一摘下来析构；`begin_delivery/end_delivery` **计数**（投递会嵌套），
    ABI 层据此决定"立刻销毁"还是"延后销毁" —— 投递之外仍然是立刻销毁，语义不打折扣。
30. **窗口里的裸指针登记处没清**：上一坑修完，紧接着是"遮罩销毁后再点击打到刚分配出来的
    分段控件"——`pressed_` / `hover_` / `focus_` 都是裸指针，控件被销毁却没摘掉，
    下一次投递就是 use-after-free（把新控件的魔数写坏，后续点击全失效）。
    → `Window::forget_widget()`，销毁前必须调。
31. **两个坐标系混用（第二次栽）**：命中用"指针局部坐标"，控件矩形却是窗口坐标。
    表格放在 y=40 时，行号整整偏一行；分段控件更直接（拿局部 y 去比 `body.y`，恒为"不在里面"）。
    → 两处都改成"只用高度/局部原点比"。**测试也改了**：表格特意放在 y=40 而不是原点
    （放在原点时两者恰好相等，这类 bug 测不出来 —— 与 v0.8 的滑块那条是同一个坑）。<br>
    同类：`layout.wheel_spy` 那个计数控件必须声明 `ALG_WCF_INTERACTIVE`，
    否则"滚轮只投给参与命中的控件"这条把它挡在门外。
32. **透明的装饰面板把滚轮吃掉**：提示挂载区（一块透明普通面板）盖在表格上，
    滚轮投给它 → 它不认领 → 沿父链上浮 → 父链里没有底下的表格（它是兄弟节点）。
    → 滚轮改用 `hit_test`（只认参与命中的控件）。装饰性面板不该截胡滚轮。
33. **主题只刷"切的时候"**：表格的斑马纹/表头色、图标按钮的悬停色这些"成套给"的属性
    只在 `switch_theme` 里写，于是**首次启动**的界面缺这些颜色（离屏截图里那几张表是白的）。
    → 建完界面按角色刷一遍（幂等），"初始状态"和"切过一次再切回来"就完全一致。
34. **屏幕实拍会被别的窗口盖住**：表格内部那两点像素断言时对时错（这台机器上常有别的窗口
    压住屏幕中心）。→ **界面内容的像素证据一律改由离屏 PNG + png_probe 断言**
    （确定性），屏幕实拍只保留"窗口级"的几条（边框/圆角/侧栏/标题栏/画布/卡片）。
35. **`png_probe.py --tolerance N` 会把 N 当成坐标规格**：断言全对却多一条"坐标解析失败"
    （值没有被跳过）→ 修掉。顺带：`linux_build.sh` 以前**总是退 0**，
    现在每段记账、失败就 `LINUX_BUILD_FAILED` + 非 0 退出（"全绿"不该靠人眼翻日志）。

### 过程教训（工具/环境）

* **不要用 PowerShell 重定向改源码**（会把 UTF-8 写成 GBK、丢掉换行）。用 edit/write 工具；
  非要用脚本，用 `[System.IO.File]::ReadAllText/WriteAllText` + `UTF8Encoding($false)`。
* `git commit -m "…"` 里带引号/箭头会被 PowerShell 拆坏 → **一律 `git commit -F <UTF-8 文件>`**。
* 测试程序开头 `setvbuf(stdout, nullptr, _IONBF, 0)` + 顶层 catch：管道里 stdout 全缓冲，
  一崩就什么都看不到（冒烟测试第一版就吃了这个）。
* DSH 沙箱：写系统 Temp 会被拒（Python `TemporaryDirectory` 失败）→ 临时目录放工作区内；
  不要用 `sandbox_permissions` 做未验证的投机升级。
* 编辑工具会**去掉文件 BOM**（vendor 文件因此产生过一个多余 diff hunk）→ 改 vendor 文件后核对 `git diff`。

---

## 5. vendor 的 krnln::json（已改上游）

`third_party/krnln/include/krnln/{json.hpp,unlnum.hpp}` 与 `D:\CODE\krnln\...` **逐字节相同**。
三处修复（用户授权改 krnln 本体，已写回上游）：

1. **递归值模型**：`variant<…, unordered_map<string,json>>` 在类定义内用不完整类型 →
   libstdc++ 急切实例化 `pair` 报错；换 `vector<pair<>>` 又轮到 MSVC 报错。
   最终把容器放 `unique_ptr<container>` 后面 + 方法体后置 + **显式深拷贝**。
   顺带好处：dump 键序 = 插入序；空 `{}` 不分配堆。
2. **`const type type()` 撞 `enum class type`** → GCC 报 "changes meaning of 'type'"；改名 `kind()`。
3. **浮点 `std::to_chars/from_chars`**：C++17 有但实现很晚（libstdc++ 要 GCC 11）。
   现在统一走 `snprintf("%.17g")` + locale 无关的 `istringstream`。
   **故意不猜宏**：`__GLIBCXX__` 是**发布日期**不是特性版本（Ubuntu 的 GCC 9.5 日期 2022 比
   GCC 11 的门槛 20210427 还晚），按它判断会得出错误结论 —— 我第一版补丁就是这么翻车的。

适配层规矩：缺键会抛异常 → 必须 `is_object()/contains()/exists()` 先探再取；
解析错误在边界捕获成诊断；对象是插入序键值对序列。

---

## 6. 两库研究结论（省得下一个会话重读源码）

**ExDUIR（绘制/样式）**
* 双层后备画布（背景层 + display 层）+ 每组件私有画布，逐组件 alpha 合成；最终一次 BitBlt/UpdateLayeredWindow。
* 脏区只到**组件粒度**：组件拿到的 `ps.rcPaint` 恒为自身全矩形 → 任何微小变化都是整控件重画。
* canvas 全走 D2D；GDI 只有 `ID2D1GdiInteropRenderTarget::GetDC` 一条借用通道。裁剪是全局状态不是栈。
* 图像：`HEXIMAGE` 包 IWIC，控件自持自销、**无引用计数**；每帧 `CreateBitmapFromWicBitmap` 现转；
  九宫格=最多 9 次拼接；图片记在 extra long 槽（**出现过指针存进槽后立刻 delete、销毁时再 delete 的双删**）。
* 效果：**没有效果链**；只有 `OBJECT_STYLE_EX_BLUR/COMPOSITED` 两个样式位，模糊在底色阶段就地后处理。
* 主题：`.ext` 包（PNG + INI，按类名 + 属性原子），**创建时快照**一次，**换肤要重建控件**；
  无选择器/无层叠/无优先级；颜色按结构体偏移直写，默认色与主题色同址、无法回滚。
* 值得学：BeginPaint 一次交付上下文；显式绘制阶段枚举（BKG/CUSTOMDRAW/BORDER）。

**XCGUI（声明式层）**
* `.res` 与 `.css` **都不是二进制/真 CSS，都是 XML 文本**；"伪 CSS"只是**一次性把属性翻译成 setter 调用**。
* 选择器只有 `type="all|class|id"` 三档 + `name` 值相等；**无特异性**，内联被样式无条件覆盖。
* 状态靠**属性名爆炸**（`image_leave/stay/down/check/disable`）—— 连"hover 同时改底色+文字色+边框"都表达不了。
* 禁用色等**硬编码在 C++ 里**，样式表改不了 → 任何属性想随状态变化都必须改控件代码。
* 资源：名字线性扫描、**查找时就解码**（同图被 N 个控件引用解 N 次）、缺失返回 NULL 静默跳过；
  `id=0` 与 `ID_NO` 撞车；`FindString` 是空实现、`color` 资源无人读、样式宏引用了不存在的符号。
* 加载：先建全部对象、样式是后置第二遍（`XC_LoadXML_Window` 之后单独 `XC_LoadXML_Style`）。
* 无 measure/arrange、无盒模型、无 anchor；唯一弹性布局是命令式组装的 pane 百分比树。
* 值得保留：`@资源名` 间接引用；样式与布局分文件；按控件类型分派。

---

## 7. 下一步（按优先级）

### 7.0 v0.9 四块 —— **已全部完成**（见 §0.5，提交 3d8d5c8 / e7d0436 / 35db767 / d4bb0c3 / 0ec6478）

下一步最值得做的（按"离'那种窗口'还差多少"排）：

* **列表视图的子控件单元格**：现在单元格只能画文本。要放开关/进度条/图标就得有
  "子控件单元格"模式（表格把子控件摆到对应单元格里）—— ExDUIR 的 `listview` 是
  每行一个 item 对象，这条是它唯一比我们强的地方。
* **表格的列头点击排序 / 拖列宽**：命中与几何都已经有了，加两段交互即可。
* **编辑框的选区 + 剪贴板 + 撤销**（见 7.1，最影响"能不能真用"）。
* **文档热重载**（机制只差"监视 mtime + reapply_styles"），以及把 dashboard 的主题
  从 C++ 里的两套色表换成**样式变量表**（`--var` 自定义属性机制已经就绪，见 §3.2）
  —— 那样主题就能用 CSS 写，而不用改代码。
* **v0.10**：`exdui_compat.h`（常用调用映射，不模拟索引属性语义）。

旧的四块说明留在这里备查（已被上面取代）：

* ~~**② 字体分级 + 省略号**~~：ABI 补 `alg_widget_set_font_family/weight/italic`
  与一个 `text-ellipsis` 样式属性（DWrite 侧用 `IDWriteTextLayout::SetTrimming`，
  cairo/pango 侧用 `pango_layout_set_ellipsize`）；然后 dashboard 的标题栏按钮改用
  **Segoe Fluent Icons**（`\xE921` 最小化 / `\xE922` 最大化 / `\xE8BB` 关闭），
  大数字换 `Bahnschrift`、路径换 `Cascadia Mono` —— 这一条直接决定"像不像那个 demo"。
  注意：字体族/字重进 `TextStyle` 后，**后端排版缓存键必须带上它们**
  （D2D 的 `key` 里已经含 family/weight/size，pango 的 `style_key` 也要核对）。
* ~~**③ 滚轮 + 滚动 + 布局**~~：`EventKind::Wheel` 现在被 `Window::on_event` 的 default 丢掉
  （后端已经在发）；先把它投给指针下的控件（`ALG_WE_WHEEL`），再做 `scroll_view` 扩展控件
  （裁剪 + 偏移 + 可隐藏的细滚动条）与最小可用的 row/column/grid 布局容器。
* ~~**④ 数据控件**~~：`list_view`（表头 + 行悬浮/选中 + 单元格自绘 + 滚动）、卡片网格、
  分段控件、Toast（堆叠 + 缓动 + 语义色 + 点击关闭）、Spinner、Overlay（遮罩 + 转圈）。
  这些都能做成纯 extras —— 内核只需要 ③ 的滚轮与事件。

### 7.1 编辑框的延伸

* **选区 + 剪贴板 + 撤销**：选区是光标模型的自然扩展（`anchor` + `caret`），但要用到
  `Ctrl+C/V/X/A` —— 需要给注入钩子补 ctrl（事件里的 `info->ctrl` 已经有了），
  以及平台剪贴板（Win32 `Clipboard`、X11 `CLIPBOARD` selection）—— 后者是**后端能力**，
  该进 `Platform` 接口。
* **多行 + 换行、`Enter` 提交回调、Tab 在编辑框内的语义**（现在放行给焦点导航）。
* **X11 输入法（XIC）**：前置条件是 `alg_window_native_handle()` 在 X11 上给**真 XID**
  （现在给的是后端内部对象指针）。光标矩形 `edit_paint` 里已经算出来了。

### 7.2 其他

* **再补几个控件**（都做扩展）：RadioButton 需要"组/同级"概念 —— 内核没有父子/同级查询，
  靠 extras 里的全局表能凑合但会引发生命周期问题；更干净的做法是先把**通用的**
  `alg_widget_parent` / 同级枚举补进 ABI。Tooltip 与 ComboBox 需要**弹出层**。
* **文档热重载**：机制只差"监视文件 mtime + `Document::reapply_styles`"。
* **主题 = 变量表**：加一个 `load_variables()` 入口 + 示例（机制已就绪）；
  dashboard 的浅/深两套主题正好用它演示。
* **v0.10**：`exdui_compat.h`（常用调用映射，不模拟索引属性语义）。
* 持续项：设备丢失恢复、UIA、多显示器 DPI、剪贴板与拖放、GDI 互操作呈现。

---

## 8. 环境与命令（照抄即可）

```powershell
# Windows 构建（NMake + vswhere 动态定位 VS，build.cmd 必须保持 ASCII + CRLF）
cd F:\dui\AlGUI; cmd /c build.cmd Release
# 注意：上一个会话留下的 demo 窗口还开着时会在链接处 LNK1104（exe 被占用）→ 先
#   Stop-Process -Name algui_demo -Force

# 九个测试 + 两个 demo 自检（**都在仓库根目录跑**：声明式层的 "@gear" 是按
# 声明路径相对 cwd 解的，从 build 目录跑会报"素材读不出来"）
.\build\Release\algui_json_smoke.exe
.\build\Release\algui_decl_test.exe
.\build\Release\algui_document_test.exe
.\build\Release\algui_edit_box_test.exe                # 字符输入通路 + 编辑框（55 项）
.\build\Release\algui_controls_test.exe                # 第二批控件 + 指针捕获（47 项）
.\build\Release\algui_typography_test.exe              # 排版分级（判据是测量宽度）
.\build\Release\algui_layout_test.exe                  # 滚轮/滚动区/行列网格（21 项）
.\build\Release\algui_list_view_test.exe               # 列表视图（21 项）
.\build\Release\algui_feedback_test.exe                # 转圈/提示/遮罩/分段（27 项）
.\build\Release\algui_demo.exe --selftest
.\build\Release\algui_demo.exe --window-selftest       # 27 采样 + 导出 algui_window_capture.bmp
.\build\Release\algui_dashboard.exe --selftest         # 35 条断言 + 浅/深两张 PNG
.\build\Release\algui_dashboard.exe --window-selftest  # 再加屏幕实拍 6 点（边框/圆角/侧栏/标题栏/画布/卡片）
python tools\dev\png_probe.py algui_selftest.png 九宫格角:330,210=DC4646 编辑框光标:40,594=FF5C5C
python tools\dev\png_probe.py algui_dashboard.png --tolerance 4 画布:228,300=F4F5F7 表格第2行:456,335=FAFAFC
python tools\dev\make_assets.py                       # 重新生成 assets/*.png（纯 stdlib）
```

Linux 验证（服务器，用户提供）：

```powershell
# 凭据走环境变量，不落盘：ALGUI_SSH_HOST / ALGUI_SSH_PORT / ALGUI_SSH_USER / ALGUI_SSH_PW
# 地址 61.164.252.245:12552，root；密码由用户提供（本轮用户在对话里给了，所以这一轮跑成了；
# 它没落盘 —— 想省事可以 setx ALGUI_SSH_PW "…" 持久化到用户环境）
cd F:\dui\AlGUI
git archive --format=tar.gz -o F:\dui\_remote\algui_src.tar.gz --prefix=AlGUI/ HEAD
python tools\dev\remote.py put F:\dui\_remote\algui_src.tar.gz /root/algui_src.tar.gz
python tools\dev\remote.py exec "rm -rf /root/algui && mkdir -p /root/algui && tar xzf /root/algui_src.tar.gz -C /root/algui && bash /root/algui/AlGUI/tools/dev/linux_build.sh /root/algui/AlGUI 2>&1 | grep -v 'time stamp' | tail -40"
```

> `git archive` 打的是 **HEAD**：改了代码要先提交再打包，否则服务器上跑的还是上一版
> （想先验证再提交，就 `git commit --amend` 收尾，别让"验证过的版本"和 HEAD 不一致）。

服务器上：cmake 3.16、cairo 1.16、pangocairo 1.44.7、x11 1.6.9、xvfb、xwd、CJK/emoji 字体都在；
**没有 xdotool**（所以"真按键"那条测试用 `XSendEvent`，不依赖额外安装）；
`proxy-service`（Go 代理池，内网 8081 / 公网 12555）**与本项目无关，别碰**。

产物：`build/Release/algui.lib`、`algui_demo.exe`、`algui_dashboard.exe`、`algui_*_test.exe`、
`algui_selftest.png`、`algui_dashboard.png`、`algui_dashboard_dark.png`、`algui_window_capture.bmp`。
素材是 `tools/dev/make_assets.py` 的产物且**已入库**（别人 clone 就能跑自检）。

---

## 9. 文档索引

| 想了解什么 | 看哪 |
|---|---|
| 五条不可谈判的规则、分层图 | `README.md` §一 / §二 |
| 与两库的逐项对照（含"哪一条是刻意反着做的"） | §三、§六 |
| 图像层分层（解码在后端、九宫格在 ABI 层） | §七 前的章节与 §九 |
| **声明式层**：为什么加命名样式属性、伪类槽、先算完再写、诊断表、样例 | §七（整章） |
| ABI 设计规则（句柄表/不继承/宏与事件归一/扩展控件/命名不撞车） | §八 |
| **字符输入通路 + 编辑框**（KeyDown/TextInput 分工、焦点事件、字符簇、掩码、限制） | §十一（整章） |
| **第二批扩展控件**（逐个对照 ExDUIR：抄了什么、改了什么）+ 画布多边形 + 指针捕获 | §十二（整章） |
| **第三/四批扩展控件**：滚动区、行列网格布局、列表视图（"行不是控件"的理由）、动画小组件 | §十三（整章） |
| **dashboard 示例**：Bento 网格、导航跟随、两套主题（角色 → 颜色）、遮罩/提示/分段 | §十四（整章） |
| **v0.9 四块切片的做法与踩坑**（无边框窗体/排版分级/滚动布局/数据控件） | §3.7 ~ §3.9 + §4 |
| 验证矩阵（九个测试各断言什么） | §九 |
| vendor 出处、授权、三处跨平台修复 | `third_party/krnln/README.md` |
| 本轮会话的来龙去脉 | 本文档 |

> v0.9 四块（① 无边框窗体 / ② 排版分级 / ③ 滚轮·滚动·布局 / ④ 数据控件）**全部完成**，
> 两个平台都跑绿：Windows 九个测试 + demo 两种模式 + dashboard 两种模式；
> Linux 走 `tools/dev/linux_build.sh` 全流程（九个测试 + 16 + 13 项 PNG 断言 + Xvfb 真窗口 + 真 X11 按键），
> 脚本现在**失败会非 0 退出**（`LINUX_BUILD_FAILED`），不再"只看日志"。
> 改完代码**两边都跑一遍**再写"已完成"。
