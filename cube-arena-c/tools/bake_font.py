#!/usr/bin/env python3
# Bakes glyph outlines from the project's ComicRelief TTF into a C header
# (src/font_outlines.h) for the software renderer: curves are flattened
# to polylines and coordinates quantized to 0..255 per glyph bounding box.
#
# Font: Comic Relief Regular by The Comic Relief Project Authors,
# licensed under the SIL Open Font License 1.1.
# Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229) for this script.
#
# Usage:  pip install fonttools &&
#         python3 tools/bake_font.py /path/to/ComicRelief-Regular.ttf
# (or set COMIC_RELIEF_TTF). The TTF is supplied locally by the user;
# this project does not read files from outside its own folder.
import os
import sys

try:
    from fontTools.ttLib import TTFont
    from fontTools.pens.recordingPen import DecomposingRecordingPen
except ImportError:
    print("fontTools missing: pip install fonttools", file=sys.stderr)
    sys.exit(1)

HERE = os.path.dirname(os.path.abspath(__file__))
TTF = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("COMIC_RELIEF_TTF", "")
if not TTF:
    print("usage: bake_font.py /path/to/ComicRelief-Regular.ttf (or set COMIC_RELIEF_TTF)", file=sys.stderr)
    sys.exit(2)
OUT = os.path.normpath(os.path.join(HERE, "..", "src/font_outlines.h"))

EXTRA = "«»—–…•·°±×"
CHARSET = [chr(i) for i in range(32, 127)]
CHARSET += list("АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдежзийклмнопрстуфхцчшщъыьэюяЁё")
CHARSET += list(EXTRA)

SUBDIV = 10  # segments per quadratic curve


def quad(p0, p1, p2, out):
    for i in range(1, SUBDIV + 1):
        t = i / SUBDIV
        mt = 1.0 - t
        x = mt * mt * p0[0] + 2 * mt * t * p1[0] + t * t * p2[0]
        y = mt * mt * p0[1] + 2 * mt * t * p1[1] + t * t * p2[1]
        out.append((x, y))


def flatten(ops):
    """RecordingPen ops -> (points, contour_start_indexes, bbox)."""
    pts = []
    starts = []
    bbox = [1e18, 1e18, -1e18, -1e18]

    def track(p):
        bbox[0] = min(bbox[0], p[0]); bbox[1] = min(bbox[1], p[1])
        bbox[2] = max(bbox[2], p[0]); bbox[3] = max(bbox[3], p[1])

    cur = None
    for op, args in ops:
        if op == "moveTo":
            p = args[0]
            track(p)
            starts.append(len(pts))
            pts.append(p)
            cur = p
        elif op == "lineTo":
            p = args[0]
            track(p)
            pts.append(p)
            cur = p
        elif op == "qCurveTo":
            for p in args:
                track(p)
            end = args[-1]
            ctrls = args[:-1]
            start = cur
            prev = None
            for cp in ctrls:
                if prev is not None:
                    mid = ((prev[0] + cp[0]) * 0.5, (prev[1] + cp[1]) * 0.5)
                    quad(start, prev, mid, pts)
                    start = mid
                prev = cp
            if prev is not None:
                quad(start, prev, end, pts)
            else:
                pts.append(end)
            cur = end
        elif op == "curveTo":
            for p in args:
                track(p)
            # Cubic (not expected in glyf) — flatten crudely with de Casteljau.
            p0, p1, p2, p3 = cur, args[0], args[1], args[2]
            for i in range(1, SUBDIV + 1):
                t = i / SUBDIV
                mt = 1.0 - t
                x = mt**3 * p0[0] + 3 * mt * mt * t * p1[0] + 3 * mt * t * t * p2[0] + t**3 * p3[0]
                y = mt**3 * p0[1] + 3 * mt * mt * t * p1[1] + 3 * mt * t * t * p2[1] + t**3 * p3[1]
                pts.append((x, y))
            cur = p3
        elif op == "closePath":
            pass
        else:
            print("  unhandled op:", op, file=sys.stderr)
    starts.append(len(pts))
    if bbox[0] > bbox[2]:
        bbox = [0, 0, 0, 0]
    return pts, starts, [int(round(v)) for v in bbox]


def fmt_bytes(vals):
    lines = []
    line = ""
    for v in vals:
        s = "%d," % v
        if len(line) + len(s) > 100:
            lines.append(line)
            line = ""
        line += s
    if line:
        lines.append(line)
    return "\n".join("    " + ln for ln in lines)


def main():
    if not os.path.exists(TTF):
        print("font not found: %s" % TTF, file=sys.stderr)
        sys.exit(2)
    font = TTFont(TTF)
    upm = font["head"].unitsPerEm
    hhea = font["hhea"]
    cmap = font.getBestCmap()
    glyph_set = font.getGlyphSet()

    glyphs = []
    missing = []
    for ch in CHARSET:
        cp = ord(ch)
        if cp not in cmap:
            missing.append(ch)
            continue
        name = cmap[cp]
        glyph = glyph_set[name]
        pen = DecomposingRecordingPen(glyph_set)
        glyph.draw(pen)
        pts, starts, bbox = flatten(pen.value)
        minx, miny, maxx, maxy = bbox
        bw = max(1, maxx - minx)
        bh = max(1, maxy - miny)
        qpts = []
        for (x, y) in pts:
            qx = int(round((x - minx) * 255.0 / bw))
            qy = int(round((y - miny) * 255.0 / bh))
            qpts.append(max(0, min(255, qx)))
            qpts.append(max(0, min(255, qy)))
        glyphs.append({
            "cp": cp, "advance": int(round(glyph.width)),
            "minx": minx, "miny": miny, "maxx": maxx, "maxy": maxy,
            "pts": qpts, "starts": starts, "npts": len(pts),
        })
    if missing:
        print("missing glyphs skipped:", "".join(missing), file=sys.stderr)

    out = []
    out.append("/*")
    out.append(" * Embedded ComicRelief glyph outlines (OFL 1.1) for the Cube Arena renderer.")
    out.append(" * Generated by tools/bake_font.py from a locally supplied")
    out.append(" * ComicRelief-Regular.ttf (Comic Relief Regular,")
    out.append(" * Copyright 2013 The Comic Relief Project Authors, licensed")
    out.append(" * under the SIL Open Font License 1.1: the font may be embedded")
    out.append(" * and redistributed under OFL terms with this notice. Curves are")
    out.append(" * flattened to polylines and quantized to 0..255 per glyph bbox;")
    out.append(" * advances and bearings are kept in font units. Do not edit by")
    out.append(" * hand - regenerate with tools/bake_font.py.")
    out.append(" * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229) for the")
    out.append(" * Cube Arena code that consumes this data.")
    out.append(" */")
    out.append("#ifndef CUBE_ARENA_FONT_OUTLINES_H")
    out.append("#define CUBE_ARENA_FONT_OUTLINES_H")
    out.append("")
    out.append("#include <stdint.h>")
    out.append("")
    out.append("typedef struct {")
    out.append("    uint32_t cp;")
    out.append("    int16_t advance;                    /* font units */")
    out.append("    int16_t minx, miny, maxx, maxy;     /* bbox, font units */")
    out.append("    const uint8_t *pts;                 /* quantized x,y pairs 0..255 */")
    out.append("    const uint16_t *starts;             /* contour starts + total */")
    out.append("    uint16_t npts;")
    out.append("} CAFontGlyph;")
    out.append("")
    out.append("#define CA_FONT_UPM %d" % upm)
    out.append("#define CA_FONT_ASCENT %d" % hhea.ascent)
    out.append("#define CA_FONT_DESCENT %d" % hhea.descent)
    out.append("")
    for gi, g in enumerate(glyphs):
        if g["pts"]:
            out.append("static const uint8_t ca_font_pts_%d[] = {" % gi)
            out.append(fmt_bytes(g["pts"]))
            out.append("};")
        if len(g["starts"]) > 1:
            out.append("static const uint16_t ca_font_starts_%d[] = {" % gi)
            out.append(fmt_bytes(g["starts"]) + "};")
    out.append("static const CAFontGlyph CA_FONT_GLYPHS[] = {")
    for gi, g in enumerate(glyphs):
        pts_ref = "ca_font_pts_%d" % gi if g["pts"] else "0"
        starts_ref = "ca_font_starts_%d" % gi if len(g["starts"]) > 1 else "0"
        out.append("    { %d, %d, %d, %d, %d, %d, %s, %s, %d }," % (
            g["cp"], g["advance"], g["minx"], g["miny"], g["maxx"], g["maxy"],
            pts_ref, starts_ref, g["npts"]))
    out.append("};")
    out.append("")
    out.append("#define CA_FONT_GLYPH_COUNT ((int)(sizeof(CA_FONT_GLYPHS) / sizeof(CA_FONT_GLYPHS[0])))")
    out.append("")
    out.append("#endif /* CUBE_ARENA_FONT_OUTLINES_H */")
    out.append("")

    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    total_pts = sum(g["npts"] for g in glyphs)
    print("wrote %s: %d glyphs, %d points, upm=%d" % (OUT, len(glyphs), total_pts, upm))


if __name__ == "__main__":
    main()
