#!/usr/bin/env python3
"""外部验证：AlGUI 的 X11 窗口是否真的把像素画到了 X 服务器上。

思路：用 xwd 抓 root 窗口的原始像素，然后在像素区里数两类颜色：
  1. 窗口背景色 RGB(32,33,36) —— 证明窗口路径通了（cairo 的 xlib surface 创建失败是静默的，
     只有从 X 服务器侧看像素才能证明）
  2. **素材色**（九宫格皮肤的角/边/中心、图标按钮的金色齿轮）—— 证明图像层不只画在离屏画布上，
     也真的落到了 X11 窗口里

这一步不依赖程序自报成功，也不依赖程序自己导出的 PNG。

用法: x11_window_check.py <root.xwd> [expected_width expected_height]
"""
import struct
import sys

# 数出来的素材色必须达到的最小像素数。阈值按"最小可辨认面积"取，不按实测值取：
#   角 ≈ 16x16 的圆角块，去掉圆角外的透明部分约 200px    → 40
#   边 = 16 宽 × 12 高的中带 ≈ 192px                     → 40
#   中心 = 148 × 12 = 1776px，扣掉文字覆盖后仍有数百      → 200
#   按钮底色 ≈ 180 × 44 扣掉图标与文字                    → 2000
#   五态图两个按钮 ≈ 2 × (180x44 - 文字) ≈ 12000px        → 4000（留足"其中一个是悬停态"的余量）
#
# 注：这里断言的是**正常态格**的颜色，不是悬停格 —— 真实窗口路径没有注入鼠标，
# 指针停在哪由 X 服务器决定，所以悬停态不能作为断言条件。
ASSET_CHECKS = [
    ("九宫格角(红)", (0xDC, 0x46, 0x46), 40),
    ("九宫格边(黄)", (0xE6, 0xDC, 0x50), 40),
    ("九宫格心(蓝)", (0x3C, 0x6E, 0xC8), 200),
    ("五态图正常格", (0x28, 0x78, 0xC4), 4000),
    ("图标按钮底色", (0x60, 0x52, 0x9C), 2000),
    # 编辑框（密码框那个实例的底色，demo 里刻意选了一个**其它地方都不用的**颜色）：
    # 证明扩展控件也真的画进了 X11 窗口，而不只是画在离屏画布上。
    ("密码框底色(编辑框)", (0x6E, 0x4A, 0x2E), 2000),
    # 第二批控件：滑块"已走过的一段" + 进度条填充（同一个色，都是 progress-color）
    ("滑块/进度填充", (0x3E, 0x82, 0xD6), 3000),
]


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

    # 素材色同样按 BGR 三字节（X 的 24bpp ZPixmap 顺序）搜 —— 用字节计数就与位置无关，
    # 窗口被摆到哪里都不影响结论
    asset_failed = 0
    for name, (r, g, b), minimum in ASSET_CHECKS:
        found = pixels.count(bytes((b, g, r)))
        ok = found >= minimum
        if not ok:
            asset_failed += 1
        print(f"素材色 {name:<14} #{r:02X}{g:02X}{b:02X} 命中 {found:>7}（需 ≥{minimum}）"
              f"  {'OK' if ok else '不符 ✘'}")

    if hits > 10000 and asset_failed == 0:
        print("X11_WINDOW_PAINTED_OK")
        return 0
    if hits <= 10000:
        print("X11_WINDOW_NOT_PAINTED")
    if asset_failed:
        print(f"X11_WINDOW_ASSET_MISSING({asset_failed})")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
