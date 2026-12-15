#!/usr/bin/env python3
"""Reject an Android startup screenshot that is still a black native surface."""

from __future__ import annotations

import argparse
import struct
import zlib
from pathlib import Path

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def read_rgb(path: Path) -> tuple[int, int, list[tuple[int, int, int]]]:
    data = path.read_bytes()
    if not data.startswith(PNG_SIGNATURE):
        raise ValueError("not a PNG screenshot")
    pos = len(PNG_SIGNATURE)
    width = height = bit_depth = color_type = 0
    compressed = bytearray()
    while pos + 12 <= len(data):
        size = struct.unpack_from(">I", data, pos)[0]
        kind = data[pos + 4 : pos + 8]
        payload = data[pos + 8 : pos + 8 + size]
        pos += 12 + size
        if kind == b"IHDR":
            width, height, bit_depth, color_type, compression, filtering, interlace = struct.unpack(">IIBBBBB", payload)
            if compression or filtering or interlace:
                raise ValueError("unsupported interlaced/compressed PNG layout")
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
    channels = {2: 3, 6: 4}.get(color_type)
    if width <= 0 or height <= 0 or bit_depth != 8 or channels is None:
        raise ValueError(f"unsupported PNG format {width}x{height}, depth={bit_depth}, color={color_type}")
    raw = zlib.decompress(bytes(compressed))
    stride = width * channels
    expected = height * (stride + 1)
    if len(raw) != expected:
        raise ValueError(f"unexpected pixel stream length {len(raw)} (wanted {expected})")
    previous = bytearray(stride)
    pixels: list[tuple[int, int, int]] = []
    offset = 0
    for _y in range(height):
        mode = raw[offset]
        offset += 1
        encoded = raw[offset : offset + stride]
        offset += stride
        row = bytearray(stride)
        for x, value in enumerate(encoded):
            left = row[x - channels] if x >= channels else 0
            up = previous[x]
            upper_left = previous[x - channels] if x >= channels else 0
            if mode == 0:
                decoded = value
            elif mode == 1:
                decoded = value + left
            elif mode == 2:
                decoded = value + up
            elif mode == 3:
                decoded = value + ((left + up) // 2)
            elif mode == 4:
                decoded = value + paeth(left, up, upper_left)
            else:
                raise ValueError(f"unsupported PNG row filter {mode}")
            row[x] = decoded & 0xFF
        for x in range(0, stride, channels):
            pixels.append((row[x], row[x + 1], row[x + 2]))
        previous = row
    return width, height, pixels


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("screenshot", type=Path)
    args = parser.parse_args()
    width, height, pixels = read_rgb(args.screenshot)
    # Sampling keeps this cheap even on a high-resolution emulator/phone.
    step = max(1, len(pixels) // 120_000)
    sample = pixels[::step]
    black = sum(max(rgb) < 12 for rgb in sample)
    black_ratio = black / len(sample)
    average = sum(sum(rgb) / 3 for rgb in sample) / len(sample)
    peak = max(max(rgb) for rgb in sample)
    colours = len({(r // 8, g // 8, b // 8) for r, g, b in sample})
    print(
        f"startup screenshot {width}x{height}: black={black_ratio:.1%}, "
        f"average={average:.1f}, peak={peak}, quantized_colours={colours}"
    )
    if black_ratio > 0.90 or average < 8.0 or peak < 35 or colours < 8:
        raise SystemExit("startup screenshot is black or effectively blank")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
