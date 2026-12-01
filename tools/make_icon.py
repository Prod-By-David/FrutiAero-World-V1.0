#!/usr/bin/env python3
"""Generates the project icon: a glossy Frutiger Aero orb, drawn pixel by pixel (pure Python, no dependencies).

Usage: python tools/make_icon.py [--out docs/icon.png] [--size 256]
"""
import argparse
import math
import struct
import zlib


def smoothstep(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3.0 - 2.0 * t)


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def shade(u, v):
    """Colour (r, g, b, a) of the orb at normalised coordinates u, v in [-1, 1]."""
    r = math.hypot(u, v)
    aa = 1.0 - smoothstep(0.965, 1.0, r)               # anti-aliased silhouette
    if aa <= 0.0:
        return (0, 0, 0, 0)
    nz = math.sqrt(max(0.0, 1.0 - r * r))
    # Body: sky blue at the top -> aqua -> lime at the bottom, like the Windows Vista / Wii era orbs.
    t = (v + 1.0) * 0.5
    body = mix((0.18, 0.62, 1.00), (0.10, 0.85, 0.80), smoothstep(0.1, 0.7, t))
    body = mix(body, (0.55, 0.95, 0.30), smoothstep(0.65, 1.0, t))
    # Fresnel rim (lighter, more reflective at the edge) and inner glow from below.
    rim = pow(r, 3.0)
    col = mix(body, (0.85, 1.0, 1.0), rim * 0.55)
    glow = smoothstep(0.1, 1.0, v) * nz
    col = mix(col, (0.80, 1.0, 0.60), glow * 0.35)
    # Big glossy highlight on the upper half.
    hx, hy = u / 0.78, (v + 0.52) / 0.40
    hl = (1.0 - smoothstep(0.55, 1.0, math.hypot(hx, hy))) * smoothstep(-0.2, -0.8, v)
    col = mix(col, (1.0, 1.0, 1.0), hl * 0.85)
    # Small specular dot.
    sx, sy = (u + 0.38) / 0.10, (v - 0.40) / 0.07
    sp = 1.0 - smoothstep(0.5, 1.0, math.hypot(sx, sy))
    col = mix(col, (1.0, 1.0, 1.0), sp * 0.7)
    return (col[0], col[1], col[2], aa)


def write_png(path, size):
    rows = []
    for y in range(size):
        row = bytearray([0])  # filter type 0
        for x in range(size):
            u = (x + 0.5) / size * 2.0 - 1.0
            v = (y + 0.5) / size * 2.0 - 1.0
            r, g, b, a = shade(u, v)
            row += bytes(int(max(0.0, min(1.0, c)) * 255 + 0.5) for c in (r, g, b, a))
        rows.append(bytes(row))
    raw = b"".join(rows)

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))  # 8-bit RGBA
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--out", default="docs/icon.png")
    ap.add_argument("--size", type=int, default=256)
    args = ap.parse_args()
    write_png(args.out, args.size)
    print(f"wrote {args.out} ({args.size}x{args.size})")
