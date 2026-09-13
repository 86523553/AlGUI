#!/usr/bin/env python3
"""从自检 PNG 里采样像素，用颜色断言控件状态（不靠肉眼判断截图）。

用法:
    python tools/dev/png_probe.py <png> <name:x,y> [<name:x,y> ...]

例:
    python tools/dev/png_probe.py algui_selftest.png normal:112,114 hover:294,114 pressed:476,114

输出每个采样点的 RGBA 十六进制。退出码恒为 0（断言逻辑交给调用方/脚本比对）。
"""
import sys

from PIL import Image


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 2

    path = sys.argv[1]
    with Image.open(path) as image:
        rgba = image.convert("RGBA")
        width, height = rgba.size
        print(f"image: {path} {width}x{height} mode={image.mode}")
        for spec in sys.argv[2:]:
            name, _, coords = spec.partition(":")
            x_str, _, y_str = coords.partition(",")
            x, y = int(x_str), int(y_str)
            if not (0 <= x < width and 0 <= y < height):
                print(f"{name:<10} ({x},{y}) 超界")
                continue
            r, g, b, a = rgba.getpixel((x, y))
            print(f"{name:<10} ({x:>3},{y:>3}) = #{r:02X}{g:02X}{b:02X}  a={a}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
