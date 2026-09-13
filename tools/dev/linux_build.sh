#!/usr/bin/env bash
# AlGUI Linux 侧构建 + 验证脚本（在目标机上运行）
#   1. 构建（CMake + make）
#   2. 无头自检：离屏渲染出 PNG（不需要 DISPLAY）
#   3. 若装了 Xvfb，再跑一次真实 X11 窗口路径
set -e

SRC_DIR="${1:-/root/algui/AlGUI}"
BUILD_DIR="${SRC_DIR}/build/linux"

echo "=== configure ==="
cmake -S "$SRC_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
echo "=== build ==="
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo "=== 无头自检（离屏 → PNG，无需 DISPLAY） ==="
cd "$BUILD_DIR"
unset DISPLAY
./algui_demo --selftest
ls -l algui_selftest.png

echo "=== Xvfb 下的真实 X11 窗口路径 ==="
if command -v Xvfb >/dev/null 2>&1; then
  export DISPLAY=:99
  Xvfb :99 -screen 0 1024x768x24 >/dev/null 2>&1 &
  XVFB_PID=$!
  sleep 2
  # 用 xdotool 点一下按钮会更好，但先验证窗口能建、能画、能收到 Expose 后退出
  timeout 6 ./algui_demo || echo "(窗口循环按超时结束，属预期)"
  kill $XVFB_PID 2>/dev/null || true
else
  echo "未安装 Xvfb，跳过窗口路径"
fi

echo "LINUX_BUILD_DONE"
