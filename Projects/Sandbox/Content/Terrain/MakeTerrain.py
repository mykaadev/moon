# Writes the test bench's terrain images: Heights.png (16-bit gray, 257 pixels a side) and
# Tint.png (8-bit color, 128 pixels a side). Run: python3 MakeTerrain.py
import math
import struct
import zlib


def write_png(path, width, height, color_type, bit_depth, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + row for row in rows)
    header = struct.pack(">IIBBBBB", width, height, bit_depth, color_type, 0, 0, 0)
    with open(path, "wb") as file:
        file.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def height(u, v):
    # Rolling hills with a ridge across the back and a valley through the middle
    hills = math.sin(u * 9.0) * math.cos(v * 7.0) * 0.25 + math.sin(u * 23.0 + v * 17.0) * 0.08
    ridge = max(0.0, 1.0 - abs(u - 0.2) * 5.0) * 0.45
    valley = -max(0.0, 1.0 - abs(v - 0.5) * 6.0) * 0.2
    return min(max(0.45 + hills + ridge + valley, 0.0), 1.0)


def main():
    side = 257
    rows = []
    for y in range(side):
        row = b""
        for x in range(side):
            row += struct.pack(">H", int(height(y / (side - 1), x / (side - 1)) * 65535))
        rows.append(row)
    write_png("Heights.png", side, side, 0, 16, rows)

    side = 128
    rows = []
    for y in range(side):
        row = b""
        for x in range(side):
            h = height(y / (side - 1), x / (side - 1))
            grass = (0.30 + 0.10 * math.sin(x * 0.3) * math.cos(y * 0.2), 0.42, 0.18)
            rock = (0.45, 0.42, 0.38)
            t = min(max((h - 0.55) * 4.0, 0.0), 1.0)
            row += bytes(int(255 * (g * (1 - t) + r * t)) for g, r in zip(grass, rock))
        rows.append(row)
    write_png("Tint.png", side, side, 2, 8, rows)


main()
