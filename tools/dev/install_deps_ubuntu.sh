#!/usr/bin/env bash
# AlGUI 在 Ubuntu/Debian 上构建 Linux 后端（X11 + Skia）所需依赖
# 只做 apt install，不 upgrade、不重启服务
set -e
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
fontconfig_dev=libfontconfig-dev
if ! apt-cache show "$fontconfig_dev" >/dev/null 2>&1; then
  fontconfig_dev=libfontconfig1-dev
fi
apt-get install -y --no-install-recommends \
  build-essential cmake pkg-config curl ca-certificates python3 \
  libfreetype6-dev "$fontconfig_dev" libx11-dev xvfb x11-apps x11-utils

# 可选：CJK / emoji 字体（失败不阻断）
apt-get install -y --no-install-recommends fonts-wqy-zenhei || true
apt-get install -y --no-install-recommends fonts-noto-cjk || true
apt-get install -y --no-install-recommends fonts-noto-color-emoji || true

echo "freetype2  $(pkg-config --modversion freetype2)"
echo "fontconfig $(pkg-config --modversion fontconfig)"
echo "x11        $(pkg-config --modversion x11)"
echo "CJK 字体: $(fc-list 2>/dev/null | grep -ci -e cjk -e wqy -e zenhei || echo 0)"
echo "emoji 字体: $(fc-list 2>/dev/null | grep -ci emoji || echo 0)"
