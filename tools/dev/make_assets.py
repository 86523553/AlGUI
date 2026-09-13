#!/usr/bin/env python3
"""生成 AlGUI 的演示素材（可复现，二进制不入库的替代方案：脚本入库，产物生成）。

产物（默认写到 assets/）：
  icon_gear.png    32x32 图标（带 alpha），用于"图标按钮"
  btn_skin.png     64x64 九宫格皮肤：四角红 / 上下边绿 / 左右边黄 / 中心蓝
                   —— 颜色刻意不同，这样拉伸后能**按像素验证**九宫格是否正确
  btn_states.png   5 态图横排（48x20 一格）：正常/悬停/按下/选中/禁用，颜色各不相同
"""
import struct
import sys
import zlib
from pathlib import Path

WIDTHS = {}


def png_bytes(width, height, pixels):
    """把 RGBA 像素写成 PNG（不依赖 Pillow）。pixels: list[list[(r,g,b,a)]]"""
    raw = bytearray()
    for y in range(height):
        raw.append(0)                       # filter type 0
        for x in range(width):
            r, g, b, a = pixels[y][x]
            raw += bytes((r, g, b, a))

    def chunk(tag, data):
        out = struct.pack(">I", len(data)) + tag + data
        return out + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)   # 8bit RGBA
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
            + chunk(b"IEND", b""))


def make_gear(size=32):
    cx = cy = (size - 1) / 2.0
    px = [[(0, 0, 0, 0) for _ in range(size)] for _ in range(size)]
    for y in range(size):
        for x in range(size):
            dx, dy = x - cx, y - cy
            dist = (dx * dx + dy * dy) ** 0.5
            # 齿轮：外圈按角度切成 8 个齿，中孔留空
            import math
            ang = math.atan2(dy, dx)
            tooth = 0.5 + 0.5 * (1 if int((ang + math.pi) / (math.pi / 4)) % 2 == 0 else 0)
            outer = 12.0 + 4.0 * tooth
            if dist <= outer and dist >= 5.0:
                px[y][x] = (255, 214, 102, 255)      # 金黄色
            elif dist < 5.0:
                px[y][x] = (0, 0, 0, 0)
    return size, size, px


def make_btn_skin(size=64):
    """九宫格皮肤：16px 四角红、边绿/黄、中心蓝，边缘圆角带透明"""
    px = [[(0, 0, 0, 0) for _ in range(size)] for _ in range(size)]
    m = 16
    for y in range(size):
        for x in range(size):
            # 圆角：距四角圆心超过半径就透明
            corner_x = min(x, size - 1 - x)
            corner_y = min(y, size - 1 - y)
            if corner_x < m and corner_y < m:
                dist = ((m - corner_x) ** 2 + (m - corner_y) ** 2) ** 0.5
                if dist > m:
                    continue                              # 圆角外 → 透明
            if x < m and y < m:
                color = (220, 70, 70, 255)                # 左上角：红
            elif x >= size - m and y < m:
                color = (220, 160, 70, 255)               # 右上角：橙
            elif x < m and y >= size - m:
                color = (200, 70, 200, 255)               # 左下角：紫
            elif x >= size - m and y >= size - m:
                color = (70, 190, 200, 255)               # 右下角：青
            elif y < m or y >= size - m:
                color = (80, 200, 90, 255)                # 上下边：绿
            elif x < m or x >= size - m:
                color = (230, 220, 80, 255)               # 左右边：黄
            else:
                color = (60, 110, 200, 255)               # 中心：蓝
            px[y][x] = color
    return size, size, px


def make_states(cell_w=48, cell_h=20, count=5):
    """5 态图：正常/悬停/按下/选中/禁用，各一个纯色块（便于按像素断言状态切换）

    颜色刻意**避开内置按钮调色板**（每个通道差 ≥20）：这样"数某个颜色出现了多少像素"
    就能区分"五态图按钮画上去了"和"内置按钮在那儿" —— 在没法定位窗口坐标的外部校验里
    （X11 侧只有整屏 XWD），这个区分能力是必需的。
    """
    colors = [(40, 120, 196, 255),    # 正常
              (76, 152, 226, 255),    # 悬停
              (24, 78, 132, 255),     # 按下
              (34, 158, 120, 255),    # 选中
              (44, 48, 58, 255)]      # 禁用
    width, height = cell_w * count, cell_h
    px = [[(0, 0, 0, 0) for _ in range(width)] for _ in range(height)]
    for y in range(height):
        for x in range(width):
            px[y][x] = colors[min(x // cell_w, count - 1)]
    return width, height, px


def main():
    out_dir = Path(sys.argv[1] if len(sys.argv) > 1 else "assets")
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, maker in (("icon_gear.png", make_gear),
                        ("btn_skin.png", make_btn_skin),
                        ("btn_states.png", make_states)):
        w, h, px = maker()
        path = out_dir / name
        path.write_bytes(png_bytes(w, h, px))
        print(f"生成 {path}  {w}x{h}")


if __name__ == "__main__":
    main()
