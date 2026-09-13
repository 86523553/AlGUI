#!/usr/bin/env bash
# AlGUI Linux 侧构建 + 验证脚本（在目标机上运行）
#   1. 构建（CMake + make）
#   2. 无头自检：离屏渲染出 PNG（不需要 DISPLAY）
#   3. 若装了 Xvfb，再跑一次真实 X11 窗口路径
set -euo pipefail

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
if command -v Xvfb >/dev/null 2>&1 && command -v xwd >/dev/null 2>&1; then
  pkill -x Xvfb 2>/dev/null || true
  sleep 1
  export DISPLAY=:99
  Xvfb :99 -screen 0 1024x768x24 >/dev/null 2>&1 &
  XVFB_PID=$!
  sleep 2
  # 后台跑窗口模式（不带 --selftest → 进入消息循环）
  "$BUILD_DIR/algui_demo" >/tmp/algui_window.log 2>&1 &
  APP_PID=$!
  sleep 2
  # 从 X 服务器侧抓 root 窗口原始像素，验证窗口真的被画上了
  xwd -root -silent -out /tmp/algui_root.xwd
  python3 "${SRC_DIR}/tools/dev/x11_window_check.py" /tmp/algui_root.xwd
  kill $APP_PID 2>/dev/null || true
  kill $XVFB_PID 2>/dev/null || true
  wait $APP_PID 2>/dev/null || true
else
  echo "未安装 Xvfb/xwd，跳过窗口路径"
fi

echo "LINUX_BUILD_DONE"
