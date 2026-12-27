#!/usr/bin/env python3
"""Generate the Cubic Battle 4: Voxel launcher icon (fresh art)."""
import zlib, struct, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "android-res", "mipmap-{d}", "ic_launcher.png")

def write_png(path, px, w, h):
    def chunk(tag, data):
        c = tag + data
        return struct.pack(">I", len(data)) + c + struct.pack(">I", zlib.crc32(c) & 0xffffffff)
    raw = b""
    for y in range(h):
        raw += b"\x00" + bytes(px[y * w * 4:(y + 1) * w * 4])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

# 16x16 pixel-art voxel grass cube on dark backdrop
G = {
    '.': (13, 27, 18, 255),      # backdrop (near-black green)
    'd': (24, 44, 30, 255),      # backdrop vignette
    'T': (106, 190, 48, 255),    # top face grass
    't': (88, 166, 40, 255),     # top face shade
    'S': (122, 84, 45, 255),     # side grass band
    's': (96, 62, 32, 255),      # side dirt
    'D': (70, 44, 22, 255),      # side dirt dark
    'L': (40, 120, 54, 255),     # left face
    'l': (30, 95, 42, 255),      # left face dark
    'H': (255, 214, 90, 255),    # highlights
}
grid = [
    "................",
    "................",
    ".....TTTTTT.....",
    "...TTttttttTT...",
    "..TttttttttttT..",
    ".TTSSSSSSSSSSTT.",
    ".LsSSSSSSSSSSlR.",
    ".LSSSSSSSSSSSR..",
    ".LsSSSSSSSSSSlR.",
    ".LsSsSSSSsSSsLR.",
    ".LsSsSsSSsSsLR..",
    ".LsSsSsSSsSsLR..",
    ".LSsSsSsSsSLR...",
    ".LDDDDDDDDDDR...",
    "..RRRRRRRRRR....",
    "................",
]
# simpler symmetric cube: use two explicit faces
grid = [
    "................",
    "................",
    ".....TTTTT......",
    "...TTTtttttT....",
    "..TttttTTtttT...",
    ".TSSSSSSSSSSST..",
    ".LsSSSSSSSlR....",
    ".LsSSSSSSlR.....",
    ".LsSSSSSlR......",
    ".LsSSSlR........",
    ".LsSlR..........",
    ".LsR............",
    ".LR.............",
    "................",
    "................",
    "................",
]
# final: clean isometric-ish cube drawn explicitly
W = H = 16
px = [0] * (W * H * 4)
def put(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        i = (y * W + x) * 4
        px[i:i+4] = c

BG = (13, 27, 18, 255)
BGD = (20, 38, 26, 255)
for y in range(H):
    for x in range(W):
        put(x, y, BGD if (x + y) % 7 == 0 else BG)

# cube geometry: top diamond + left/right faces
# top face (rhombus) rows y=3..6
top_rows = [(6, 7, 9, 'T'), (5, 5, 10, 'T'), (4, 3, 12, 't'), (3, 8, 7, 'H')]
# manual pixel rows for cube
rows = {
    3: [(7, 'H')],
    4: [(6, 'T'), (7, 'T'), (8, 'T'), (9, 'T')],
    5: [(5, 'T'), (10, 'T')] + [(x, 'T') for x in range(6, 10)],
    6: [(4, 't'), (11, 't')] + [(x, 't') for x in range(5, 11)],
    7: [(3, 'S'), (4, 'S'), (5, 'S'), (6, 'S'), (7, 'S'), (8, 'S'), (9, 'S'), (10, 'S'), (11, 'S'), (12, 'S')],
    8: [(3, 'L'), (4, 'L'), (5, 'L'), (6, 'L'), (7, 'L'), (12, 'R') if False else (12, 'l')],
}
# Draw explicitly: left face polygon x 3..7, right face x 8..12, rows 7..12
for y in range(7, 13):
    for x in range(3, 8):
        put(x, y, G['L' if (x + y) % 5 else 'l'])
    for x in range(8, 13):
        put(x, y, G['S' if y < 9 else ('s' if (x * 7 + y) % 4 else 'D')])
# grass band on both faces
for x in range(3, 13):
    put(x, 7, G['S'])
    put(x, 8, G['s'] if x % 3 else G['S'])
# top rhombus
put(7, 2, G['H']); put(8, 2, G['H'])
for x in range(6, 10): put(x, 3, G['T'])
for x in range(5, 11): put(x, 4, G['t'])
for x in range(4, 12): put(x, 5, G['T'])
for x in range(3, 13): put(x, 6, G['t'])

dens = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
for name, size in dens.items():
    scale = size // W
    out = [0] * (size * size * 4)
    for y in range(size):
        for x in range(size):
            si = ((y // scale) * W + (x // scale)) * 4
            di = (y * size + x) * 4
            out[di:di+4] = px[si:si+4]
    path = OUT.format(d=name)
    write_png(path, out, size, size)
    print(path)
