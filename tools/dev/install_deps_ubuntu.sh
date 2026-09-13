#!/usr/bin/env bash
# AlGUI 在 Ubuntu/Debian 上构建 Linux 后端（X11 + Cairo + Pango）所需依赖
# 只做 apt install，不 upgrade、不重启服务
set -e
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
apt-get install -y --no-install-recommends \
  cmake pkg-config \
  libcairo2-dev libpango1.0-dev libfreetype6-dev libfontconfig1-dev \
  libx11-dev xvfb x11-utils

# 可选：CJK / emoji 字体（失败不阻断）
apt-get install -y --no-install-recommends fonts-wqy-zenhei || true
apt-get install -y --no-install-recommends fonts-noto-cjk || true
apt-get install -y --no-install-recommends fonts-noto-color-emoji || true

echo "cairo      $(pkg-config --modversion cairo)"
echo "pangocairo $(pkg-config --modversion pangocairo)"
echo "x11        $(pkg-config --modversion x11)"
echo "CJK 字体: $(fc-list 2>/dev/null | grep -ci -e cjk -e wqy -e zenhei || echo 0)"
echo "emoji 字体: $(fc-list 2>/dev/null | grep -ci emoji || echo 0)"
