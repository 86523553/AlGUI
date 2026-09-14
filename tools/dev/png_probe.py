#!/usr/bin/env python3
"""从自检 PNG 里采样像素，用颜色断言控件状态（不靠肉眼判断截图）。

用法:
    python3 tools/dev/png_probe.py <png> <name:x,y> [<name:x,y>=RRGGBB ...] [--tolerance N]

  只给 name:x,y       → 打印该点颜色（人工看）
  写成 name:x,y=RRGGBB → **断言**该点等于这个颜色（容差内），不符就计入失败
  带任何断言时：全部通过退出码 0，有失败退出码 1（可直接用在脚本/CI 里）

例:
    python3 tools/dev/png_probe.py algui_selftest.png \\
        nineCorner:330,210=DC4646 nineEdge:332,226=E6DC50 nineCenter:350,226=3C6EC8

依赖：只用标准库（自己解 PNG）。刻意不依赖 Pillow —— 目标机上不一定有它，
而"验证工具装不上"不应该成为验证做不了的理由。支持 8bit 的灰度/RGB/RGBA
（含 alpha 灰度），非隔行，过滤器 0-4；这正是自家 WIC/cairo 编码器写出来的东西。
"""
import struct
import sys
import zlib

DEFAULT_TOLERANCE = 16


def decode_png(path):
    """返回 (width, height, pixels)，pixels[y][x] = (r, g, b)"""
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("不是 PNG 文件")

    pos = 8
    width = height = depth = color_type = None
    idat = bytearray()
    palette = None
    while pos + 8 <= len(data):
        (length,) = struct.unpack_from(">I", data, pos)
        tag = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if tag == b"IHDR":
            width, height, depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8:
                raise ValueError(f"只支持 8bit（这是 {depth}bit）")
            if comp != 0 or filt != 0:
                raise ValueError("不支持的压缩/过滤方法")
            if interlace != 0:
                raise ValueError("不支持隔行 PNG")
        elif tag == b"PLTE":
            palette = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif tag == b"IDAT":
            idat += body
        elif tag == b"IEND":
            break

    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(color_type)
    if channels is None:
        raise ValueError(f"不支持的颜色类型 {color_type}")

    raw = zlib.decompress(bytes(idat))
    stride = width * channels
    rows = []
    prev = bytearray(stride)
    offset = 0
    for _ in range(height):
        filter_type = raw[offset]
        offset += 1
        line = bytearray(raw[offset:offset + stride])
        offset += stride
        # PNG 的 4 种过滤器（逐字节还原）
        for i in range(stride):
            a = line[i - channels] if i >= channels else 0
            b = prev[i]
            c = prev[i - channels] if i >= channels else 0
            x = line[i]
            if filter_type == 1:
                x = (x + a) & 0xFF
            elif filter_type == 2:
                x = (x + b) & 0xFF
            elif filter_type == 3:
                x = (x + ((a + b) >> 1)) & 0xFF
            elif filter_type == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                x = (x + pred) & 0xFF
            elif filter_type != 0:
                raise ValueError(f"未知过滤器 {filter_type}")
            line[i] = x
        rows.append(line)
        prev = line

    pixels = []
    for line in rows:
        row = []
        for x in range(width):
            base = x * channels
            if color_type == 2:
                row.append((line[base], line[base + 1], line[base + 2]))
            elif color_type == 6:
                row.append((line[base], line[base + 1], line[base + 2]))
            elif color_type == 0:
                row.append((line[base], line[base], line[base]))
            elif color_type == 4:
                row.append((line[base], line[base], line[base]))
            else:                                   # 调色板
                index = line[base]
                row.append(palette[index] if palette else (index, index, index))
        pixels.append(row)
    return width, height, pixels


def parse_hex(text):
    if len(text) != 6:
        raise ValueError(f"颜色要写成 RRGGBB，收到 {text!r}")
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))


def main(argv):
    # `--tolerance N` 的**值也要跳过**：以前只过滤了以 -- 开头的参数，于是 N 会被当成
    # 一个坐标规格去解析（"4 坐标解析失败"），断言明明都对却多出一条失败。
    args = []
    tolerance = DEFAULT_TOLERANCE
    skip_next = False
    for i, a in enumerate(argv):
        if skip_next:
            skip_next = False
            continue
        if a == "--tolerance":
            if i + 1 < len(argv):
                tolerance = int(argv[i + 1])
                skip_next = True
            continue
        if a.startswith("--"):
            continue
        args.append(a)
    if len(args) < 2:
        print(__doc__)
        return 2

    path, specs = args[1], args[2:]
    try:
        width, height, pixels = decode_png(path)
    except Exception as exc:                        # noqa: BLE001 - 工具脚本，报错要直白
        print(f"读取失败: {path}: {exc}")
        return 1

    print(f"image: {path} {width}x{height}（容差 {tolerance}）")
    failures = 0
    for spec in specs:
        body, _, expect_hex = spec.partition("=")
        name, _, coords = body.partition(":")
        x_str, _, y_str = coords.partition(",")
        try:
            x, y = int(x_str), int(y_str)
        except ValueError:
            print(f"{name:<28} 坐标解析失败: {coords!r}")
            failures += 1
            continue
        if not (0 <= x < width and 0 <= y < height):
            print(f"{name:<28} ({x},{y}) 超界")
            failures += 1
            continue

        got = pixels[y][x]
        got_hex = "#%02X%02X%02X" % got
        if not expect_hex:
            print(f"{name:<28} ({x:>3},{y:>3}) = {got_hex}")
            continue

        want = parse_hex(expect_hex)
        deltas = [abs(got[i] - want[i]) for i in range(3)]
        ok = max(deltas) <= tolerance
        if not ok:
            failures += 1
        print(f"{name:<28} ({x:>3},{y:>3}) 期望 #{expect_hex} 实得 {got_hex}  "
              f"{'OK' if ok else '不符 ✘'}")

    if failures:
        print(f"PNG 断言失败 {failures} 项")
        return 1
    print("PNG 断言全部通过 ✔")
    return 0


if __name__ == "__main__":
    # Windows 控制台默认是 GBK，打印 ✔/✘ 会抛 UnicodeEncodeError —— 那会让"全部通过"
    # 也变成退出码 1（本工具是要写进脚本里看退出码的）。显式把 stdout 切到 UTF-8。
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass
    raise SystemExit(main(sys.argv))
