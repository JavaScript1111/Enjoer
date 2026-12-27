#!/usr/bin/env python3
"""Every nearly grey colour in the game has to be a perfect grey.

A colour whose three channels are only a couple of steps apart already reads
as a neutral grey on screen. Leaving a small tint in such a colour makes the
palette look accidental, so the rule is simple: either the channels are
exactly equal (a real grey) or they differ enough to be a deliberate hue.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Only the game and the engine paint the screen. The platform shims carry
# foreign constants (JNI versions and the like) that are not colours.
SCAN_DIRS = ("game", "engine")
SUFFIXES = (".inc", ".c", ".h", ".cpp")
# Channels this close already read as the very same grey.
SPREAD = 16

RGB = re.compile(r"RGB\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", re.IGNORECASE)
HEX = re.compile(r"0x([0-9A-Fa-f]{8})\b")


def colors_in(line: str):
    """Yield (label, (r, g, b)) for every colour literal on one line."""
    for match in RGB.finditer(line):
        r, g, b = (int(match.group(k)) for k in (1, 2, 3))
        yield match.group(0), (r, g, b)
    for match in HEX.finditer(line):
        value = int(match.group(1), 16)
        yield match.group(0), ((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF)


def main() -> int:
    bad: list[str] = []
    checked = 0
    for folder in SCAN_DIRS:
        base = ROOT / "src" / folder
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if path.suffix not in SUFFIXES or not path.is_file():
                continue
            for number, line in enumerate(path.read_text(errors="ignore").splitlines(), 1):
                for label, (r, g, b) in colors_in(line):
                    checked += 1
                    low, high = min(r, g, b), max(r, g, b)
                    if high - low > SPREAD:
                        continue  # a deliberate hue
                    if high != low:
                        rel = path.relative_to(ROOT)
                        bad.append(f"{rel}:{number}: {label} is a grey, but not a perfect one")
    if bad:
        print("Nearly grey colours that are not perfectly grey:")
        for line in bad:
            print("  " + line)
        return 1
    print(f"monochrome: {checked} colour literals, every grey has equal channels")
    return 0


if __name__ == "__main__":
    sys.exit(main())
