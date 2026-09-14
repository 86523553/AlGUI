cmake_minimum_required(VERSION 3.16)   # Ubuntu 20.04 自带 3.16；MSVC 侧用 NMake 生成器
project(AlGUI VERSION 0.1.0 LANGUAGES CXX C)

# 设计契约（见 README「不可谈判的规则」）:
#   * 对外只暴露纯 C ABI（include/algui/algui.h），内核用 C++20
#   * 内核不 include windows.h / d2d1.h / X11 —— 平台相关代码全部关在 src/backend/ 里
option(ALGUI_BUILD_SHARED "把 AlGUI 编成动态库（对外只暴露纯 C ABI）" OFF)
option(ALGUI_BUILD_DEMO   "编译 demo 与自检程序" ON)
# 可选层：声明式 UI（JSON 文档 + CSS 式样式）。
# 关掉它等于"内核 + 内置控件 + 图像层"，既不编 CSS/JSON 解析器，也不链接 vendored krnln。
option(ALGUI_BUILD_DECL   "编译声明式层（JSON 文档 + CSS 式样式，依赖 vendored krnln::json）" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------- 平台无关源
set(ALGUI_CORE_SOURCES
  src/core/text.cpp
  src/core/handles.cpp
  src/core/image.cpp
  src/core/style_values.cpp
  src/core/widget.cpp
  src/core/widget_class.cpp
  src/core/window.cpp
  src/core/engine.cpp
  src/widgets/label.cpp
  src/widgets/button.cpp
  src/abi/algui_abi.cpp
  # 扩展控件：只用公共 C ABI 实现，放在内核之外。
  # 它跟 src/core、src/backend 没有任何编译依赖 —— 只有 include/algui 的两个头。
  extras/algui_extras.cpp
)

# 声明式层（可选）：CSS 式样式表解析 + 层叠求值 + JSON 文档加载。
# 跟扩展控件一样只用公共 ABI 与 core 的纯数据类型，不认识任何具体控件的 setter；
# 因此它整块可以关掉（ALGUI_BUILD_DECL=OFF），关掉后连 krnln::json 都不链接。
set(ALGUI_DECL_SOURCES
  src/decl/diagnostic.cpp
  src/decl/assets.cpp
  src/decl/stylesheet.cpp
  src/decl/apply.cpp
  src/decl/document.cpp
)

if(WIN32)
  set(ALGUI_BACKEND_SOURCES
    src/backend/d2d/d2d_backend.cpp
    src/backend/win32/win32_platform.cpp)
  set(ALGUI_DEMO_FONT "Microsoft YaHei UI")
elseif(UNIX)
  set(ALGUI_BACKEND_SOURCES
    src/backend/x11_cairo/linux_backend.cpp)
  set(ALGUI_DEMO_FONT "Noto Sans CJK SC")
else()
  message(FATAL_ERROR "AlGUI: 还没有为该平台实现后端")
endif()

set(ALGUI_SOURCES ${ALGUI_CORE_SOURCES} ${ALGUI_BACKEND_SOURCES})
if(ALGUI_BUILD_DECL)
  list(APPEND ALGUI_SOURCES ${ALGUI_DECL_SOURCES})
endif()

if(MSVC)
  # /utf-8 是「外层 UTF-8」纪律的一部分：源码与字面量统一按 UTF-8 解释
  add_compile_options(/utf-8 /W4 /permissive- /Zc:__cplusplus /MP)
  # WINVER/_WIN32_WINNT 显式抬到 Win10，才能拿到 DPI_AWARENESS_CONTEXT、
  # D2D1.1 / DXGI1.2 等现代声明（AlGUI 目标平台就是 Win10+）
  add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
                          WINVER=0x0A00 _WIN32_WINNT=0x0A00)
else()
  add_compile_options(-Wall -Wextra)
endif()

# ---------------------------------------------------------------- vendored
# krnln::json（header-only，纯标准库依赖）。用 SYSTEM 引入，第三方头的告警不污染自己的 /W4。
# 只给声明式层用；换实现（自研或别的库）时只动 src/decl/ 的适配层，公共 ABI 不受影响。
add_library(krnln_json INTERFACE)
target_include_directories(krnln_json SYSTEM INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/krnln/include)

# ---------------------------------------------------------------- 目标
if(ALGUI_BUILD_SHARED)
  add_library(algui SHARED ${ALGUI_SOURCES})
  target_compile_definitions(algui PRIVATE ALGUI_BUILD_SHARED)
  target_compile_definitions(algui INTERFACE ALGUI_USE_SHARED)
else()
  add_library(algui STATIC ${ALGUI_SOURCES})
endif()

target_include_directories(algui
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
# 声明式层的 JSON 走 vendored krnln（SYSTEM 引入，第三方头的告警不污染 /W4）
if(ALGUI_BUILD_DECL)
  target_link_libraries(algui PRIVATE krnln_json)
endif()

if(WIN32)
  # 后端所需系统库；换平台时这里换分支即可，公共 ABI 不变
  target_link_libraries(algui PRIVATE d2d1 dwrite d3d11 dxgi windowscodecs ole32 user32 gdi32 comctl32)
elseif(UNIX)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(CAIRO      REQUIRED cairo)
  pkg_check_modules(CAIRO_XLIB REQUIRED cairo-xlib)
  pkg_check_modules(PANGOCAIRO REQUIRED pangocairo)
  pkg_check_modules(X11        REQUIRED x11)

  target_include_directories(algui PRIVATE
    ${CAIRO_INCLUDE_DIRS} ${CAIRO_XLIB_INCLUDE_DIRS}
    ${PANGOCAIRO_INCLUDE_DIRS} ${X11_INCLUDE_DIRS})
  target_link_libraries(algui PRIVATE
    ${CAIRO_LIBRARIES} ${CAIRO_XLIB_LIBRARIES}
    ${PANGOCAIRO_LIBRARIES} ${X11_LIBRARIES})
endif()

if(ALGUI_BUILD_DEMO)
  add_executable(algui_demo demo/main.cpp)
  target_link_libraries(algui_demo PRIVATE algui)
  # demo 要演示声明式层（src/decl），所以需要 src/ 作为私有 include
  if(ALGUI_BUILD_DECL)
    target_include_directories(algui_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(algui_demo PRIVATE ALGUI_DEMO_HAS_DECL=1)
  endif()
  # 各平台默认字体不同：Windows 用雅黑，Linux 用 Noto CJK
  target_compile_definitions(algui_demo PRIVATE ALGUI_DEMO_FONT_UTF8="${ALGUI_DEMO_FONT}")
  # 素材目录的绝对路径也编进去（只给 demo 用）。理由：demo 从哪个 cwd 启动都该能找到 assets/ ——
  # 之前从别的目录启动时素材静默缺失，图像按钮就画了个空白，排查代价远大于这一行。
  target_compile_definitions(algui_demo PRIVATE
    ALGUI_DEMO_ROOT_UTF8="${CMAKE_CURRENT_SOURCE_DIR}/")
endif()

# vendored JSON 的冒烟测试：证明"拷进来的库"真的能用（数值语义/异常语义/键序都断言一遍）
add_executable(algui_json_smoke tests/decl/json_smoke.cpp)
target_link_libraries(algui_json_smoke PRIVATE krnln_json)

# 编辑框 + 字符输入通路的断言测试（字符簇光标 / 控制键 / 最大长度 / 只读 / 掩码 / 闪烁）
# 它只用公共 ABI（algui.h + algui_extras.h）：扩展控件 + 新输入通路一件事就能覆盖
add_executable(algui_edit_box_test tests/extras/edit_box_test.cpp)
target_include_directories(algui_edit_box_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(algui_edit_box_test PRIVATE algui)
if(UNIX)
  # 测试里有一段用 XSendEvent 发真 X11 按键事件（覆盖平台层的字符通路），所以要 X11 头与库
  target_include_directories(algui_edit_box_test PRIVATE ${X11_INCLUDE_DIRS})
  target_link_libraries(algui_edit_box_test PRIVATE ${X11_LIBRARIES})
endif()
if(ALGUI_BUILD_DECL)
  # 带上声明式层的那一段断言：JSON + CSS 能不能直接生成并配置编辑框
  target_compile_definitions(algui_edit_box_test PRIVATE ALGUI_EDIT_TEST_HAS_DECL=1)
endif()

# 第二批扩展控件：复选 / 开关 / 进度条 / 滑块 / 分组框
# （含"指针捕获"这条内核能力的断言：滑块拖出控件矩形还要继续跟手）
add_executable(algui_controls_test tests/extras/controls_test.cpp)
target_include_directories(algui_controls_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(algui_controls_test PRIVATE algui)

# 第三批：滚轮投递（含父链上浮）+ 滚动区 + 行/列/网格布局容器
add_executable(algui_layout_test tests/extras/layout_test.cpp)
target_include_directories(algui_layout_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(algui_layout_test PRIVATE algui)

# 第四批：列表视图（自绘表格：行不是控件 → 命中/悬停/滚动/键盘全在自己的过程里）
add_executable(algui_list_view_test tests/extras/list_view_test.cpp)
target_include_directories(algui_list_view_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(algui_list_view_test PRIVATE algui)

# 第五批：动画小组件（转圈 / 浮动提示 / 遮罩 / 分段控件）
add_executable(algui_feedback_test tests/extras/feedback_test.cpp)
target_include_directories(algui_feedback_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(algui_feedback_test PRIVATE algui)

# 排版分级：字体族/字重/字号/省略号（v0.9 ②）
# 判据是**测量宽度**而不是属性读回 —— 只读回属性的话，后端把 family 丢掉也能过
add_executable(algui_typography_test tests/core/typography_test.cpp)
target_include_directories(algui_typography_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(algui_typography_test PRIVATE algui)

# dashboard 示例：无边框自绘标题栏的"现代后台"窗口（照着 ExDUIR demo_dashboard 的观感复刻）
# 它是 v0.9 那批窗口/排版/滚动/数据控件能力的**验收场**：每加一块能力，这里就多一排断言
add_executable(algui_dashboard demo/dashboard.cpp)
target_link_libraries(algui_dashboard PRIVATE algui)
if(WIN32)
  # 排版分级用的三套字体：正文 / 图标 / 大数字 / 等宽。
  # Linux 上没有 Segoe Fluent Icons 与 Bahnschrift（Windows 专有），所以那边退回系统字体
  # 与文本符号 —— 这也正是"字体分级"该有的降级方式。
  # **正文也必须按平台给**：Linux 上写 "Microsoft YaHei UI" 会被 fontconfig 换成默认字体，
  # 于是"正文"和"大数字"解析到同一套字，排版探针就量不出差异了（Linux 回归当场抓到）。
  target_compile_definitions(algui_dashboard PRIVATE
    ALGUI_DASH_BODY_FONT_UTF8="Microsoft YaHei UI"
    ALGUI_DASH_ICON_FONT_UTF8="Segoe Fluent Icons"
    ALGUI_DASH_DISPLAY_FONT_UTF8="Bahnschrift SemiBold"
    ALGUI_DASH_MONO_FONT_UTF8="Cascadia Mono")
else()
  target_compile_definitions(algui_dashboard PRIVATE
    ALGUI_DASH_BODY_FONT_UTF8="Noto Sans CJK SC"
    ALGUI_DASH_DISPLAY_FONT_UTF8="DejaVu Sans"
    ALGUI_DASH_MONO_FONT_UTF8="DejaVu Sans Mono")
endif()

if(ALGUI_BUILD_DECL)
  # 样式表解析/层叠的断言测试（语义钉死：特异性、伪类槽、变量、以及"不支持的必须报出来"）
  add_executable(algui_decl_test tests/decl/stylesheet_test.cpp)
  target_include_directories(algui_decl_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(algui_decl_test PRIVATE algui)

  # 声明式层端到端：JSON 文档 → 控件树 → 样式套用（含换肤幂等与"看不懂就报出来"）
  add_executable(algui_document_test tests/decl/document_test.cpp)
  target_include_directories(algui_document_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(algui_document_test PRIVATE algui)
endif()

# 编译期断言：公共头必须能被纯 C 编译器接受（规则 1 的自动 enforcement）
add_library(algui_abi_c_check OBJECT tests/abi_c/test_c_header.c)
target_include_directories(algui_abi_c_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
if(MSVC)
  target_compile_options(algui_abi_c_check PRIVATE /W4)
else()
  target_compile_options(algui_abi_c_check PRIVATE -Wall -Wextra)
endif()
