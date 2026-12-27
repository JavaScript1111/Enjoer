#!/usr/bin/env python3
"""Build CubicBattle4Voxel.exe (Windows) with zig - mirrors tools/build_pc.py."""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "voxel" / "CubicBattle4Voxel.exe"
C_SOURCES = (
    "voxel/sw3d.c",
    "voxel/sw3d_assets.c",
    "voxel/voxel.c",
    "voxel/voxel_audio.c",
    "voxel/pc_main.c",
)
INITIAL_INCLUDES = ("-I.", "-Isrc", "-Isrc/third_party", "-Ivoxel")
FLAGS = ("-std=c99", "-DCB_PC", "-O2")

def log(msg: str) -> None:
    print(f"[voxel-pc] {msg}", flush=True)

def which(name: str):
    return shutil.which(name)

def zig_argv():
    zig = which("zig")
    if zig:
        return [zig]
    for python in (os.environ.get("ZIG_PYTHON"), sys.executable):
        if not python:
            continue
        probe = subprocess.run([python, "-m", "ziglang", "version"], capture_output=True, text=True)
        if probe.returncode == 0 and probe.stdout.strip():
            return [python, "-m", "ziglang"]
    return None

def main() -> int:
    driver = zig_argv()
    if not driver:
        print("нужен zig: pip install ziglang", file=sys.stderr)
        return 2
    target = ["-target", "x86_64-windows"]
    objects = []
    OUT.parent.mkdir(parents=True, exist_ok=True)
    build_dir = OUT.parent
    rc_out = build_dir / "voxel.res"
    cmd = [*driver, "rc", "-i", ".", "--", "voxel/CubicBattle4Voxel.rc", str(rc_out)]
    log("  " + " ".join(cmd))
    rc = subprocess.run(cmd, cwd=ROOT)
    if rc.returncode != 0:
        return rc.returncode
    objects.append(str(rc_out))
    for source in C_SOURCES:
        obj = build_dir / ("voxel_" + Path(source).stem + ".o")
        cmd = [*driver, "cc", *target, *FLAGS, *INITIAL_INCLUDES, "-c", source, "-o", str(obj)]
        log("  " + " ".join(cmd))
        result = subprocess.run(cmd, cwd=ROOT)
        if result.returncode != 0:
            return result.returncode
        objects.append(str(obj))
    cmd = [
        *driver, "cc", *target, *objects, "-o", str(OUT),
        "-luser32", "-lgdi32", "-lole32", "-lwinmm", "-lavrt",
        "-lm",
        "-Wl,--subsystem,windows",
    ]
    log("  " + " ".join(cmd))
    result = subprocess.run(cmd, cwd=ROOT)
    if result.returncode != 0:
        return result.returncode
    # One self-contained .exe: append the voxel asset tree, then Authenticode
    # sign it (same flow as CubicBattle4.exe, see tools/build_pc.py).
    assets = ROOT / "voxel" / "assets"
    run_embed = subprocess.run([sys.executable, str(ROOT / "tools" / "embed_assets.py"), str(assets), str(OUT)], cwd=ROOT)
    if run_embed.returncode != 0:
        return run_embed.returncode
    run_sign = subprocess.run([sys.executable, str(ROOT / "tools" / "sign_pc_exe.py"), str(OUT),
                               "--product-name", "Cubic Battle 4: Voxel",
                               "--original-filename", "CubicBattle4Voxel.exe",
                               "--file-version", "1.0.0.1",
                               "--manifest-identity", "CubicTeam.CubicBattle4Voxel"],
                              cwd=ROOT, env={**os.environ})
    if run_sign.returncode != 0:
        return run_sign.returncode
    log(f"готово: {OUT} ({OUT.stat().st_size} байт)")
    return 0

if __name__ == "__main__":
    sys.exit(main())
