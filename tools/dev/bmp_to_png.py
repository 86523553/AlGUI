#!/usr/bin/env python3
"""BMP → PNG（只用标准库）。

为什么需要它：demo 的窗口路径会把抓到的画面落成 **BMP**（不引任何编码库），
而 `png_probe.py` 只吃 PNG；人眼复核时 PNG 也比 BMP 好打开。
顺带解决"抓图里那个像素到底是什么颜色"的排查——先用它转出来，再拿去 png_probe 采样。

用法:
    python tools/dev/bmp_to_png.py <in.bmp> [out.png] [--probe x,y ...]

支持 24/32 位、自下而上或自上而下的未压缩 BMP（BitmapFromWindow 与屏幕抓图都是这种）。
"""
import struct
import sys
import zlib


def read_bmp(path):
    data = open(path, "rb").read()
    if data[:2] != b"BM":
        raise ValueError("不是 BMP 文件")
    (data_offset,) = struct.unpack_from("<I", data, 10)
    (header_size,) = struct.unpack_from("<I", data, 14)
    width, height = struct.unpack_from("<ii", data, 18)
    (bpp,) = struct.unpack_from("<H", data, 28)
    (compression,) = struct.unpack_from("<I", data, 30)
    if compression != 0:
        raise ValueError(f"只支持未压缩 BMP（compression={compression}）")
    if bpp not in (24, 32):
        raise ValueError(f"只支持 24/32 位（bpp={bpp}）")
    top_down = height < 0
    height = abs(height)
    stride = ((width * bpp + 31) // 32) * 4
    rows = []
    for y in range(height):
        start = data_offset + y * stride
        row = data[start:start + stride]
        rows.append(row)
    if not top_down:
        rows.reverse()          # BMP 默认自下而上
    pixels = []
    step = bpp // 8
    for row in rows:
        line = []
        for x in range(width):
            b, g, r = row[x * step], row[x * step + 1], row[x * step + 2]
            line.append((r, g, b))
        pixels.append(line)
    return width, height, pixels


def write_png(path, width, height, pixels):
    raw = bytearray()
    for line in pixels:
        raw.append(0)                       # filter = none
        for r, g, b in line:
            raw += bytes((r, g, b))

    def chunk(tag, body):
        out = struct.pack(">I", len(body)) + tag + body
        return out + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    with open(path, "wb") as handle:
        handle.write(b"\x89PNG\r\n\x1a\n")
        handle.write(chunk(b"IHDR", ihdr))
        handle.write(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
        handle.write(chunk(b"IEND", b""))


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    src = argv[1]
    dst = None
    probes = []
    rest = argv[2:]
    i = 0
    while i < len(rest):
        if rest[i] == "--probe":
            i += 1
            while i < len(rest) and not rest[i].startswith("--"):
                probes.append(rest[i])
                i += 1
            continue
        dst = rest[i]
        i += 1
    if dst is None:
        dst = src.rsplit(".", 1)[0] + ".png"

    width, height, pixels = read_bmp(src)
    write_png(dst, width, height, pixels)
    print(f"{src} -> {dst}  {width}x{height}")
    for spec in probes:
        x_str, _, y_str = spec.partition(",")
        x, y = int(x_str), int(y_str)
        if 0 <= x < width and 0 <= y < height:
            r, g, b = pixels[y][x]
            print(f"  probe ({x:>4},{y:>4}) = #{r:02X}{g:02X}{b:02X}")
        else:
            print(f"  probe ({x},{y}) 超界")
    return 0


if __name__ == "__main__":
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass
    raise SystemExit(main(sys.argv))
