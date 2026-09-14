#!/usr/bin/env bash
# AlGUI Linux 侧构建 + 验证脚本（在目标机上运行）
#   1. 构建（CMake + make）
#   2. 无头自检：离屏渲染出 PNG（不需要 DISPLAY）
#   3. 若装了 Xvfb，再跑一次真实 X11 窗口路径
set -uo pipefail

SRC_DIR="${1:-/root/algui/AlGUI}"
BUILD_DIR="${SRC_DIR}/build/linux"

# 每一段都记账：任何一段失败，最后统一报出来并以非 0 退出。
# 以前脚本自己总是退 0（只看构建那一步）—— 那样"全绿"要靠人眼翻日志，等于没有把门。
FAILED=0
run() { "$@" || { echo "!! 失败: $*"; FAILED=1; }; }

echo "=== configure ==="
cmake -S "$SRC_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
echo "=== build ==="
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo "=== vendored krnln::json 冒烟测试 ==="
# 同一份 vendor 代码必须在两个编译器（MSVC / GCC）下都过 —— 这是"拷来的库"的基本门槛。
# 第一轮 Linux 回归就是靠它抓出 json.hpp 只能在 MSVC 下编译（浮点 from_chars / 不完整类型）
run "$BUILD_DIR/algui_json_smoke"

echo "=== 样式表解析与层叠断言 ==="
run "$BUILD_DIR/algui_decl_test"

echo "=== 声明式层端到端（JSON → 控件树 → 样式） ==="
run "$BUILD_DIR/algui_document_test"

echo "=== 编辑框 + 字符输入通路断言（字符簇光标 / 控制键 / 只读 / 掩码 / 闪烁 / JSON+CSS） ==="
run "$BUILD_DIR/algui_edit_box_test"

echo "=== 第二批扩展控件断言（复选 / 开关 / 进度条 / 滑块 / 分组框 + 指针捕获） ==="
run "$BUILD_DIR/algui_controls_test"

echo "=== 排版分级断言（字族/字重/字号/省略号；判据是测量宽度） ==="
run "$BUILD_DIR/algui_typography_test"

echo "=== 滚轮/滚动区/布局容器断言（含滚轮沿父链上浮、网格列宽、fill-parent） ==="
run "$BUILD_DIR/algui_layout_test"

echo "=== 列表视图断言（自绘表格：命中/悬停/滚动/键盘 + 列几何） ==="
run "$BUILD_DIR/algui_list_view_test"

echo "=== 动画小组件断言（转圈 / 浮动提示 / 遮罩 / 分段控件） ==="
run "$BUILD_DIR/algui_feedback_test"

echo "=== dashboard 示例自检（无边框窗体 + 自绘标题栏，离屏渲染） ==="
( cd "$BUILD_DIR" && run "$BUILD_DIR/algui_dashboard" --selftest )

echo "=== 无头自检（离屏 → PNG，无需 DISPLAY） ==="
# 从**源码根目录**跑：素材查找顺序里有编译期注入的工程根，但声明式层的 "@gear"
# 是按声明路径（assets/...）相对 cwd 解的 —— 从 build 目录跑会报"素材读不出来"。
# Windows 侧的文档命令也是在仓库根目录跑的，两边保持一致。
cd "$SRC_DIR"
unset DISPLAY
run "$BUILD_DIR/algui_demo" --selftest
ls -l algui_selftest.png

echo "=== 离屏 PNG 像素断言（含图像层：九宫格 / 五态图 / 图标按钮；含编辑框：光标 / 聚焦边框 / 底色） ==="
# 关键：Linux 用 cairo 解码 PNG、Windows 用 WIC，两边是**完全不同的解码与贴图实现**，
# 而期望值是同一份素材色 —— 这里通过就等于图像层真的跨平台了。
run python3 "${SRC_DIR}/tools/dev/png_probe.py" algui_selftest.png \
  "内置按下:440,100=2C4C80" \
  "内置选中:706,100=2E8660" \
  "九宫格角:330,210=DC4646" \
  "九宫格边:332,226=E6DC50" \
  "九宫格心:350,226=3C6EC8" \
  "五态正常:540,226=2878C4" \
  "五态悬停:740,226=4C98E2" \
  "图标按钮:40,226=60529C" \
  "编辑框光标:40,594=FF5C5C" \
  "编辑框焦点边框:28,594=FFB020" \
  "密码框底色:490,594=6E4A2E" \
  "复选勾号:204,680=FFFFFF" \
  "复选选中填充:202,675=2E8660" \
  "开关滑块:374,682=F5F6FA" \
  "滑块已走过:450,682=3E82D6" \
  "进度条填充:700,682=3E82D6"

echo "=== dashboard 的像素断言（网格卡片 / 表格斑马纹 / 选中行 / 两套主题） ==="
# 采样点都避开文字：网格主卡右上角内侧、表格第 2 列末尾的留白、内容区左侧留白。
# 浅色与深色各一份 PNG（自检在切主题时各渲染一张）—— "主题能用"这件事要有像素证据。
# 路径写 $BUILD_DIR：dashboard 自检是在 cd 回源码根目录**之前**跑的，PNG 落在构建目录里。
run python3 "${SRC_DIR}/tools/dev/png_probe.py" "${BUILD_DIR}/algui_dashboard.png" --tolerance 4 \
  "画布:228,300=F4F5F7" \
  "主卡:533,80=FFFFFF" \
  "表格表头:456,271=F8F9FB" \
  "表格第1行:456,301=FFFFFF" \
  "表格第2行:456,335=FAFAFC" \
  "表格选中行:456,403=EEEEFC" \
  "侧栏:110,300=FFFFFF"
run python3 "${SRC_DIR}/tools/dev/png_probe.py" "${BUILD_DIR}/algui_dashboard_dark.png" --tolerance 4 \
  "深色画布:228,300=181A20" \
  "深色主卡:533,80=272B34" \
  "深色表头:456,271=23262F" \
  "深色第1行:456,301=272B34" \
  "深色第2行:456,335=2C303A" \
  "深色侧栏:110,300=1F222A"

echo "=== Xvfb 下的真实 X11 窗口路径 ==="
if command -v Xvfb >/dev/null 2>&1 && command -v xwd >/dev/null 2>&1; then
  pkill -x Xvfb 2>/dev/null || true
  sleep 1
  export DISPLAY=:99
  # 屏幕要装得下窗口：demo 现在是 900x790（第二批控件又加了一排）
  Xvfb :99 -screen 0 1280x1000x24 >/dev/null 2>&1 &
  XVFB_PID=$!
  sleep 2
  # 后台跑窗口模式（不带 --selftest → 进入消息循环）
  # 注意：后台进程不能用 run 包（记账在子 shell 里，父 shell 拿不到退出码）
  "$BUILD_DIR/algui_demo" >/tmp/algui_window.log 2>&1 &
  APP_PID=$!
  sleep 2
  # 从 X 服务器侧抓 root 窗口原始像素，验证窗口真的被画上了
  xwd -root -silent -out /tmp/algui_root.xwd
  run python3 "${SRC_DIR}/tools/dev/x11_window_check.py" /tmp/algui_root.xwd
  kill $APP_PID 2>/dev/null || true
  wait $APP_PID 2>/dev/null || true

  # 编辑框测试再跑一遍：这一次有 DISPLAY，会多跑"真 X11 按键事件 → 焦点控件"那一段
  # （没有 DISPLAY 时它打印"跳过"，不当失败）。
  # 放在 xwd 抓图**之后**：它会把自己的窗口映射到屏幕上，会盖住 demo 的窗口、影响像素计数。
  echo "=== Xvfb 下的真 X11 按键路径 ==="
  run "$BUILD_DIR/algui_edit_box_test"

  kill $XVFB_PID 2>/dev/null || true
  wait $APP_PID 2>/dev/null || true
else
  echo "未安装 Xvfb/xwd，跳过窗口路径"
fi

if [ "$FAILED" != 0 ]; then
  echo "LINUX_BUILD_FAILED（上面有失败项）"
  exit 1
fi
echo "LINUX_BUILD_DONE"
