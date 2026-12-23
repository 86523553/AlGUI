#!/usr/bin/env bash
# 下载与仓库的 m153 头文件配套的 Linux x86_64 CPU 光栅 SDK。
set -euo pipefail

if [ "$(uname -s)-$(uname -m)" != Linux-x86_64 ]; then
  echo "此预编译包要求 Linux x86_64。" >&2
  exit 1
fi

root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
archive="skia-binaries-b7f043e0b1e2a850e702-x86_64-unknown-linux-gnu-jpegd-jpege-pdf-textlayout.tar.gz"
url="https://github.com/rust-skia/skia-binaries/releases/download/0.153.3/$archive"
curl --fail --location --retry 3 --output "$tmp/$archive" "$url"
printf '%s  %s\n' 'a23d6b205b630690e5f3c86ceaa5e3b6a1a3cb487bab18b8f27af0d2e3eef870' "$tmp/$archive" |
  sha256sum --check

tar -xzf "$tmp/$archive" -C "$tmp"
mkdir -p "$root/third_party/skia/lib"
install -m 644 "$tmp/skia-binaries"/libsk{ia,paragraph,shaper,unicode_core,unicode_icu}.a \
  "$root/third_party/skia/lib/"
