#!/usr/bin/env python3
"""Decode a DTT-Trainer panel crop (raw RGB565, row major, little endian) to a PNG.

    dtt-crop.py <rawfile> <w> <h> <out.png> [scale]

Also prints the colour census of the raw crop, which is the objective half of the evidence:
the top colours and their pixel counts say what was drawn without anyone having to describe it.
"""

import sys
import zlib
import struct
from collections import Counter


def write_png(path, w, h, rows):
    raw = b"".join(b"\x00" + r for r in rows)

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw, 9))
           + chunk(b"IEND", b""))
    open(path, "wb").write(png)


def main():
    raw_path, w, h, out = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    scale = int(sys.argv[5]) if len(sys.argv) > 5 else 3
    raw = open(raw_path, "rb").read()
    need = w * h * 2
    if len(raw) < need:
        print(f"SHORT crop: {len(raw)} of {need} bytes")
        raw = raw + b"\x00" * (need - len(raw))

    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            i = (y * w + x) * 2
            v = raw[i] | (raw[i + 1] << 8)
            row += bytes((((v >> 11) & 31) * 255 // 31,
                          ((v >> 5) & 63) * 255 // 63,
                          (v & 31) * 255 // 31)) * scale
        for _ in range(scale):
            rows.append(bytes(row))
    write_png(out, w * scale, h * scale, rows)

    census = Counter()
    for i in range(0, need, 2):
        census[raw[i] | (raw[i + 1] << 8)] += 1
    print(f"{out}: {w}x{h} -> {w * scale}x{h * scale}, {len(raw)} bytes")
    print("colours:", ", ".join(f"{hex(k)}={v}" for k, v in census.most_common(8)))


if __name__ == "__main__":
    main()
