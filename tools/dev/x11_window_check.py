#!/usr/bin/env python3
"""外部验证：AlGUI 的 X11 窗口是否真的把像素画到了 X 服务器上。

思路：用 xwd 抓 root 窗口的原始像素，然后在像素区里数
AlGUI 演示窗口的背景色 RGBA(32,33,36) 出现的次数。
窗口建在 (0,0) 且 720x400，所以背景色必须在左上角大片出现。

这一步不依赖程序自报成功 —— cairo 的 xlib surface 创建失败是静默的，
只有从 X 服务器侧看像素才能证明窗口路径真的走通了。

用法: x11_window_check.py <root.xwd> [expected_width expected_height]
"""
import struct
import sys


def parse(path: str):
    data = open(path, "rb").read()

    # XWD 头是 25 个 CARD32（100 字节），但 header_size 字段 = 100 + 窗口名长度并对齐，
    # 所以不能写死 100（实测 xwd -root 给出 107）。像素区偏移 = header_size + ncolors*12。
    for endian, tag in (("<", "little"), (">", "big")):
        header = struct.unpack(endian + "25I", data[:100])
        header_size = header[0]
        depth, width, height = header[3], header[4], header[5]
        bpp, bytes_per_line, ncolors = header[11], header[12], header[19]
        ok = (100 <= header_size <= 4096 and 0 < width <= 16384 and 0 < height <= 16384
              and bpp in (8, 16, 24, 32) and ncolors <= 65536)
        if not ok:
            continue
        need = header_size + ncolors * 12
        if len(data) < need + bytes_per_line:
            continue
        return (data, endian, tag, header_size, depth, width, height,
                bpp, bytes_per_line, ncolors)
    raise SystemExit("无法解析 XWD 头（不是有效的 xwd 文件？）")


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    path = sys.argv[1]
    (data, _endian, tag, header_size, depth, width, height,
     bpp, bpl, ncolors) = parse(path)

    pixel_offset = header_size + ncolors * 12
    pixels = data[pixel_offset:]
    print(f"XWD: {width}x{height} depth={depth} bpp={bpp} bytes_per_line={bpl} "
          f"ncolors={ncolors} header_size={header_size} endian={tag} pixel_bytes={len(pixels)}")

    # AlGUI 演示窗口背景 = RGB(32,33,36)，X 上是 BGRX 字节序
    needle = bytes((36, 33, 32))

    hits = pixels.count(needle)
    print(f"背景色命中像素数: {hits}")
    if hits > 10000:
        print("X11_WINDOW_PAINTED_OK")
        return 0
    print("X11_WINDOW_NOT_PAINTED")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
