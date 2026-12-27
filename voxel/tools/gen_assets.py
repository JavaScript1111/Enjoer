#!/usr/bin/env python3
"""Fresh procedural asset generator for Cubic Battle 4: Voxel.
Draws 100% original pixel-art portraits + synthesizes original SFX/music.
No CB4 assets are read or used."""
import zlib, struct, math, random, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX = os.path.join(ROOT, "assets", "textures")
SFX = os.path.join(ROOT, "assets", "audio", "sfx")
TRK = os.path.join(ROOT, "assets", "audio", "tracks")
os.makedirs(TEX, exist_ok=True); os.makedirs(SFX, exist_ok=True); os.makedirs(TRK, exist_ok=True)

# ---------- minimal PNG writer ----------
def write_png(path, px, w, h):
    def chunk(tag, data):
        c = tag + data
        return struct.pack(">I", len(data)) + c + struct.pack(">I", zlib.crc32(c) & 0xffffffff)
    raw = b""
    for y in range(h):
        raw += b"\x00" + bytes(px[y * w * 4:(y + 1) * w * 4])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f: f.write(out)

# ---------- 16x16 pixel grid portrait painter ----------
W = H = 64
def canvas():
    return [0, 0, 0, 0] * (W * H)  # transparent RGBA

def setp(px, x, y, c):
    if 0 <= x < W and 0 <= y < H:
        i = (y * W + x) * 4
        px[i:i+4] = c

def rect(px, x0, y0, x1, y1, c):
    for y in range(y0, y1):
        for x in range(x0, x1):
            setp(px, x, y, c)

def eye(px, x, y, c, w=2, h=2):
    rect(px, x, y, x + w, y + h, c)

def face_base(px, skin):
    rect(px, 8, 12, 56, 60, skin)          # head block
    rect(px, 4, 20, 8, 32, skin)           # left ear
    rect(px, 56, 20, 60, 32, skin)         # right ear
    # shading
    darker = tuple(max(0, int(v * 0.78)) for v in skin[:3]) + (255,)
    rect(px, 8, 52, 56, 60, darker)        # jaw shade
    rect(px, 8, 12, 56, 14, tuple(min(255, int(v * 1.12)) for v in skin[:3]) + (255,))  # top light

def eyes(px, y, color, spacing=14, cx=32, size=3):
    eye(px, cx - spacing - size, y, color, size, size)
    eye(px, cx + spacing, y, color, size, size)

def mouth(px, y, kind="flat", color=(40, 30, 26, 255)):
    if kind == "grin":
        rect(px, 24, y, 40, y + 2, color)
        rect(px, 22, y - 2, 24, y, color)
        rect(px, 40, y - 2, 42, y, color)
    elif kind == "flat":
        rect(px, 25, y, 39, y + 2, color)
    elif kind == "frown":
        rect(px, 24, y, 40, y + 2, color)
        rect(px, 22, y + 2, 24, y + 4, color)
        rect(px, 40, y + 2, 42, y + 4, color)
    elif kind == "open":
        rect(px, 26, y, 38, y + 4, (30, 18, 18, 255))
        rect(px, 28, y + 2, 36, y + 4, (150, 70, 60, 255))

def build_portrait(kind):
    px = canvas()
    if kind == "azum":
        skin = (238, 188, 140, 255)
        face_base(px, skin)
        rect(px, 8, 4, 56, 18, (226, 130, 15, 255))     # orange beanie
        rect(px, 8, 14, 56, 18, (200, 108, 10, 255))    # beanie band
        rect(px, 8, 4, 56, 6, (255, 165, 60, 255))      # beanie light
        rect(px, 28, 0, 36, 6, (255, 220, 130, 255))    # pompom
        eyes(px, 30, (30, 32, 40, 255), size=3)
        rect(px, 29, 30, 31, 31, (255, 255, 255, 255))
        rect(px, 45, 30, 47, 31, (255, 255, 255, 255))
        mouth(px, 44, "grin")
    elif kind == "astra":
        skin = (240, 205, 170, 255)
        face_base(px, skin)
        rect(px, 6, 2, 58, 16, (59, 167, 226, 255))     # sky hood
        rect(px, 6, 12, 16, 40, (59, 167, 226, 255))    # hood sides
        rect(px, 48, 12, 58, 40, (59, 167, 226, 255))
        rect(px, 6, 2, 58, 6, (110, 210, 255, 255))     # shine
        rect(px, 22, 16, 42, 22, (240, 205, 170, 255))  # forehead fringe gap
        eyes(px, 30, (20, 120, 190, 255), size=3)
        rect(px, 29, 30, 31, 31, (180, 240, 255, 255))
        rect(px, 45, 30, 47, 31, (180, 240, 255, 255))
        mouth(px, 45, "flat")
    elif kind == "santa":
        skin = (235, 190, 150, 255)
        face_base(px, skin)
        rect(px, 8, 0, 56, 14, (210, 59, 59, 255))      # red cap
        rect(px, 4, 12, 60, 18, (245, 245, 245, 255))   # white trim
        rect(px, 52, 0, 60, 8, (245, 245, 245, 255))    # cap droop
        rect(px, 50, -2, 58, 3, (245, 245, 245, 255))   # pompom
        eyes(px, 28, (30, 32, 40, 255), size=3)
        rect(px, 16, 40, 48, 52, (245, 245, 245, 255))  # beard
        rect(px, 22, 52, 42, 58, (230, 230, 230, 255))
        mouth(px, 46, "open")
        rect(px, 8, 52, 56, 60, (245, 245, 245, 255))   # beard bottom
    elif kind == "ordinary":
        skin = (232, 200, 168, 255)
        face_base(px, skin)
        rect(px, 8, 4, 56, 16, (90, 70, 50, 255))       # brown hair
        rect(px, 8, 12, 14, 26, (90, 70, 50, 255))      # side hair
        rect(px, 50, 12, 56, 26, (90, 70, 50, 255))
        rect(px, 8, 4, 56, 6, (120, 95, 65, 255))
        eyes(px, 30, (35, 35, 35, 255), size=3)
        mouth(px, 45, "flat")
        rect(px, 26, 24, 30, 26, (200, 170, 140, 255))  # brow L
        rect(px, 36, 24, 40, 26, (200, 170, 140, 255))  # brow R
    elif kind == "ebuc":
        skin = (240, 210, 175, 255)
        face_base(px, skin)
        # pointy elf ears
        for i in range(6):
            rect(px, 2 - i // 2, 16 + i, 8, 18 + i, skin)
            rect(px, 56 + i // 2, 16 + i, 62, 18 + i, skin)
        rect(px, 8, 2, 56, 14, (59, 210, 122, 255))     # green hood/cap
        rect(px, 8, 10, 56, 14, (40, 170, 95, 255))
        rect(px, 30, -3, 34, 4, (59, 210, 122, 255))    # tip
        eyes(px, 30, (22, 120, 60, 255), size=3)
        mouth(px, 45, "grin")
        rect(px, 22, 52, 42, 56, (59, 210, 122, 255))   # green collar hint
    elif kind == "zombie":
        skin = (107, 168, 59, 255)
        face_base(px, skin)
        dark = tuple(max(0, int(v * 0.72)) for v in skin[:3]) + (255,)
        rect(px, 8, 4, 56, 10, (60, 100, 35, 255))      # hair (patchy)
        rect(px, 14, 4, 20, 12, (60, 100, 35, 255))
        rect(px, 34, 4, 44, 12, (60, 100, 35, 255))
        rect(px, 12, 26, 26, 34, (20, 26, 18, 255))     # left eye socket (sunken)
        rect(px, 40, 26, 54, 34, (20, 26, 18, 255))     # right eye socket
        setp(px, 18, 30, (255, 235, 120, 255))          # left glow pupil
        setp(px, 46, 30, (255, 235, 120, 255))          # right glow pupil
        # stitches
        for sx in (20, 26, 32, 38):
            rect(px, sx, 42, sx + 1, 46, (40, 60, 25, 255))
        rect(px, 18, 44, 44, 45, (40, 60, 25, 255))
        rect(px, 8, 52, 56, 60, dark)                   # jaw shade
    else:
        raise ValueError(kind)
    return px

names = ["azum", "astra", "santa", "ordinary", "ebuc", "zombie"]
for n in names:
    px = build_portrait(n)
    out = os.path.join(TEX, "portrait_%s.png" % n)
    write_png(out, px, W, H)
    print("portrait", out)

# ---------- WAV writer ----------
SR = 22050
def write_wav(path, samples):
    data = b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples)
    hdr = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, SR, SR * 2, 2, 16) + b"data" + struct.pack("<I", len(data))
    with open(path, "wb") as f:
        f.write(hdr + data)

def env(t, a, d, s, r, dur):
    if t < a: return t / max(a, 1e-6)
    t -= a
    if t < d: return 1.0 - (1.0 - s) * (t / max(d, 1e-6))
    if t < dur - r: return s
    t = t - (dur - r)
    return s * max(0.0, 1.0 - t / max(r, 1e-6))

def sine(f, t): return math.sin(2 * math.pi * f * t)
def square(f, t): return 1.0 if math.sin(2 * math.pi * f * t) >= 0 else -1.0
def tri(f, t):
    ph = (f * t) % 1.0
    return 4 * abs(ph - 0.5) - 1.0
noise_state = [123456789]
def noise():
    noise_state[0] ^= (noise_state[0] << 13) & 0xFFFFFFFF; noise_state[0] ^= noise_state[0] >> 17; noise_state[0] ^= (noise_state[0] << 5) & 0xFFFFFFFF; noise_state[0] &= 0xFFFFFFFF
    return (noise_state[0] / 2147483648.0) - 1.0

def render(dur, fn):
    n = int(dur * SR)
    out = []
    for i in range(n):
        out.append(max(-1.0, min(1.0, fn(i / SR))))
    return out

def sfx_click():
    return render(0.09, lambda t: square(2200, t) * env(t, 0.002, 0.03, 0.0, 0.02, 0.09) * 0.5)

def sfx_punch():
    def f(t):
        body = sine(160 * math.exp(-t * 6) + 60, t) * env(t, 0.002, 0.10, 0.0, 0.05, 0.22) * 0.9
        snap = noise() * env(t, 0.001, 0.02, 0.0, 0.02, 0.05) * 0.35
        return body + snap
    return render(0.22, f)

def sfx_dash():
    def f(t):
        sweep = 300 + 900 * (t / 0.25)
        return noise() * env(t, 0.01, 0.12, 0.15, 0.08, 0.25) * 0.5 + sine(sweep, t) * 0.15 * env(t, 0.005, 0.1, 0.1, 0.08, 0.25)
    return render(0.25, f)

def sfx_super():
    notes = [523.25, 659.25, 783.99, 1046.5, 1318.5]
    def f(t):
        seg = min(int(t / 0.09), len(notes) - 1)
        local = t - seg * 0.09
        tone = square(notes[seg], local) + 0.5 * sine(notes[seg] * 2, local)
        return tone * env(local, 0.004, 0.05, 0.4, 0.08, 0.14) * 0.45 * (1.0 - t / 0.75)
    return render(0.75, f)

def sfx_ko():
    def f(t):
        boom = sine(90 * math.exp(-t * 3.2) + 38, t) * env(t, 0.003, 0.35, 0.0, 0.25, 0.9) * 1.0
        crash = noise() * env(t, 0.002, 0.2, 0.05, 0.3, 0.9) * 0.5 * math.exp(-t * 2.2)
        return boom + crash
    return render(0.9, f)

def sfx_hurt():
    def f(t):
        return (square(320 * math.exp(-t * 4), t) * 0.6 + noise() * 0.25) * env(t, 0.002, 0.06, 0.0, 0.04, 0.14) * 0.6
    return render(0.14, f)

def sfx_victory():
    notes = [523.25, 523.25, 523.25, 659.25, 783.99, 1046.5]
    durs  = [0.16, 0.16, 0.16, 0.24, 0.30, 0.55]
    def f(t):
        acc = 0.0; seg = -1; local = t
        for i, d in enumerate(durs):
            if local < d: seg = i; break
            local -= d
        if seg < 0: seg = len(durs) - 1; local = 0.0
        tone = square(notes[seg], local) * 0.55 + sine(notes[seg], local) * 0.4
        return tone * env(local, 0.008, 0.08, 0.6, 0.15, durs[seg]) * 0.5
    return render(sum(durs) + 0.4, f)

def sfx_defeat():
    notes = [392.0, 370.0, 349.0, 311.0]
    durs  = [0.3, 0.3, 0.3, 0.7]
    def f(t):
        acc = t; seg = -1; local = t
        for i, d in enumerate(durs):
            if local < d: seg = i; break
            local -= d
        if seg < 0: seg = len(durs) - 1; local = 0.0
        tone = triangle_wave = tri(notes[seg], local) * 0.6
        return tone * env(local, 0.01, 0.1, 0.55, 0.25, durs[seg]) * 0.55
    return render(sum(durs) + 0.4, f)

def sfx_heal():
    def f(t):
        return sine(660 + 660 * (t / 0.3), t) * env(t, 0.005, 0.1, 0.3, 0.15, 0.3) * 0.4
    return render(0.3, f)

for name, fn in [("click", sfx_click), ("punch", sfx_punch), ("dash", sfx_dash), ("super", sfx_super),
                 ("ko", sfx_ko), ("hurt", sfx_hurt), ("victory", sfx_victory), ("defeat", sfx_defeat),
                 ("heal", sfx_heal)]:
    write_wav(os.path.join(SFX, name + ".wav"), fn())
    print("sfx", name)

# ---------- music loops ----------
def note_seq(bpm, pattern, wave="square", dur_per_step=None):
    """pattern: list of (freq, beats). Returns rendered samples."""
    spb = 60.0 / bpm
    total = sum(b for _, b in pattern) * spb
    def f(t):
        acc = 0.0
        for i, (freq, beats) in enumerate(pattern):
            d = beats * spb
            if t < acc + d:
                local = t - acc
                if freq <= 0: return 0.0
                if wave == "square": tone = square(freq, local) * 0.5
                elif wave == "triangle": tone = tri(freq, local) * 0.7
                else: tone = sine(freq, local) * 0.8
                return tone * env(local, 0.01, 0.09, 0.55, 0.12, d) * 0.5
            acc += d
        return 0.0
    return render(total, f)

A2, C3, D3, E3, F3, G3, A3, B3 = 110.0, 130.81, 146.83, 164.81, 174.61, 196.0, 220.0, 246.94
C4, D4, E4, F4, G4, A4, B4 = 261.63, 293.66, 329.63, 349.23, 392.0, 440.0, 493.88
C5, D5, E5 = 523.25, 587.33, 659.25

# Lobby: chill 16-bit loop, A minor -> F -> C -> G
lobby_pat = [(A3,1),(C4,1),(E4,1),(A4,1),(F3,1),(A3,1),(C4,1),(F4,1),
             (C4,1),(E4,1),(G4,1),(C5,1),(G3,1),(B3,1),(D4,1),(G4,1),
             (A3,1),(C4,1),(E4,1),(A4,1),(F3,1),(A3,1),(C4,1),(F4,1),
             (E4,1),(D4,1),(C4,1),(D4,1),(E4,2),(A3,1),(A3,1)]
lobby = note_seq(96, lobby_pat, "triangle")
write_wav(os.path.join(TRK, "lobby.wav"), lobby)
print("track lobby", len(lobby) / SR, "s")

# Battle: driving loop, A minor phrygian-ish, 132 bpm
battle_pat = [(A2,0.5),(A2,0.5),(E3,0.5),(A2,0.5),(F3,0.5),(E3,0.5),(D3,0.5),(E3,0.5),
              (A2,0.5),(A2,0.5),(E3,0.5),(G3,0.5),(A3,0.5),(G3,0.5),(E3,0.5),(D3,0.5),
              (F2 := 87.31,0.5),(F2,0.5),(C3,0.5),(F2,0.5),(G3,0.5),(F3,0.5),(E3,0.5),(D3,0.5),
              (E3,0.5),(E3,0.5),(G3,0.5),(A3,0.5),(B3,0.5),(A3,0.5),(G3,0.5),(E3,0.5)]
battle = note_seq(132, battle_pat, "square")
write_wav(os.path.join(TRK, "battle.wav"), battle)
print("track battle", len(battle) / SR, "s")

# Boss/super stinger parity with old generate_music? Not needed.
print("done")
