#!/usr/bin/env python3
"""Build script for Windows .exe and Linux headless harness targets."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build" / "pc"
C_SOURCES = (
    "src/game/game.c",
    "src/game/scene3d/corridor.c",
    "src/engine/runtime.c",
    "src/platform/pc/pc_main.c",
)
CPP_SOURCES = ("src/game/cpp/ui_fx.cpp",)
INCLUDES = ("-I.", "-Isrc", "-Isrc/platform/pc/shim")
COMMON_FLAGS = ("-std=c99", "-DCB_PC", "-O2")


def log(message: str) -> None:
    print(f"[pc] {message}", flush=True)


def fail(message: str) -> "SystemExit":
    print(f"[pc] ОШИБКА: {message}", file=sys.stderr, flush=True)
    raise SystemExit(2)


def which(*names: str) -> str | None:
    for name in names:
        found = shutil.which(name)
        if found:
            return found
    return None


def zig_argv() -> list[str] | None:
    """Returns the zig driver command, or None when zig is not installed.

    Two ways in: a plain `zig` on PATH, or the pip package `ziglang`, whose
    binary runs as `python -m ziglang` (it can also be installed into any
    virtualenv - ZIG env var points at that interpreter)."""
    zig = which("zig")
    if zig:
        return [zig]
    interpreters = []
    if os.environ.get("ZIG_PYTHON"):
        interpreters.append(os.environ["ZIG_PYTHON"])
    interpreters.append(sys.executable)
    for python in interpreters:
        probe = subprocess.run(
            [python, "-m", "ziglang", "version"],
            capture_output=True,
            text=True,
        )
        if probe.returncode == 0 and probe.stdout.strip():
            return [python, "-m", "ziglang"]
    for candidate in (Path(sys.executable).parent, Path.home() / ".local" / "bin"):
        exe = candidate / ("zig.exe" if os.name == "nt" else "zig")
        if exe.is_file():
            return [str(exe)]
    return None


def run(cmd: list[str], what: str) -> None:
    log(what)
    shown = " ".join(str(part) for part in cmd)
    log(f"  {shown}")
    result = subprocess.run(cmd, cwd=ROOT)
    if result.returncode != 0:
        fail(f"команда не выполнена: {shown}")


def stage_assets(destination: Path) -> Path:
    log(f"ресурсы -> {destination.relative_to(ROOT)}")
    shutil.rmtree(destination, ignore_errors=True)
    run([sys.executable, "stage_assets.py", "assets", str(destination)], "stage_assets.py")


def compile_linux(extra: list[str]) -> Path:
    cc = which("cc", "gcc", "clang")
    cxx = which("c++", "g++", "clang++")
    if not cc or not cxx:
        fail("нужен gcc/g++ (или clang); поставь build-essential")
    BUILD.mkdir(parents=True, exist_ok=True)
    objects: list[Path] = []
    for source in C_SOURCES:
        obj = BUILD / (Path(source).stem + ".o")
        run([cc, *COMMON_FLAGS, *extra, "-g", *INCLUDES, "-c", source, "-o", str(obj)], f"компилирую {source}")
        objects.append(obj)
    for source in CPP_SOURCES:
        obj = BUILD / (Path(source).stem + ".o")
        run([cxx, "-std=c++17", "-O2", "-g", *INCLUDES, "-c", source, "-o", str(obj)], f"компилирую {source}")
        objects.append(obj)
    binary = BUILD / "cb4_headless"
    run([cxx, "-O2", "-g", *[str(obj) for obj in objects], "-o", str(binary), "-lm", "-lpthread"], "линкую")
    return binary


def compile_windows(extra: list[str]) -> tuple[Path, list[str]]:
    driver = zig_argv()
    if not driver:
        fail(
            "нужен zig: `pip install ziglang` (или положи zig в PATH). "
            "Zig несёт собственные заголовки Win32, MSVC и Windows SDK не требуются"
        )
    BUILD.mkdir(parents=True, exist_ok=True)
    target = ["-target", "x86_64-windows"]
    objects: list[Path] = []
    for source in C_SOURCES:
        obj = BUILD / ("win_" + Path(source).stem + ".o")
        run(
            [*driver, "cc", *target, *COMMON_FLAGS, *extra, *INCLUDES, "-c", source, "-o", str(obj)],
            f"компилирую {source} для Windows",
        )
        objects.append(obj)
    for source in CPP_SOURCES:
        obj = BUILD / ("win_" + Path(source).stem + ".o")
        run([*driver, "c++", *target, "-std=c++17", "-O2", *INCLUDES, "-c", source, "-o", str(obj)], f"компилирую {source} для Windows")
        objects.append(obj)
    binary = BUILD / "Enjoer.exe"
    link = [
        *driver,
        "c++",
        *target,
        *[str(obj) for obj in objects],
        "-o",
        str(binary),
        "-lwinhttp",
        "-lwinmm",
        "-luser32",
        "-lgdi32",
        "-lcomdlg32",
        # GUI subsystem: windowed game, no console window. Logs still go to
        # cb4.log next to the exe.
        "-Wl,--subsystem,windows",
    ]
    run(link, "линкую")
    return binary, driver


def smoke(binary: Path) -> None:
    """Check the Material interface, ripple, theme and dialog."""
    data = BUILD / "smoke_data"
    shots = BUILD / "smoke"
    for directory in (data, shots):
        shutil.rmtree(directory, ignore_errors=True)
        directory.mkdir(parents=True, exist_ok=True)
    frames = {n: shots / f"material-{n}.bmp" for n in (2, 5, 12, 19, 28, 38)}
    command = [str(binary), "--headless", "--size", "360x800", "--assets", str(BUILD / "assets"),
               "--data", str(data), "--frames", "40", "--touch", "4:280:32:0:1",
               "--touch", "7:280:32:1:1", "--touch", "15:280:32:0:2", "--touch", "16:280:32:1:2",
               "--touch", "23:280:440:0:3", "--touch", "24:280:440:1:3",
               "--touch", "32:190:485:0:4", "--touch", "33:190:485:1:4"]
    for frame, path in frames.items():
        command += ["--report", str(frame), "--dump", f"{frame}:{path}"]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        fail(f"Material UI smoke test failed: {result.stderr[-1000:]}")
    for frame in frames:
        line = next((line for line in result.stdout.splitlines() if line.startswith(f"frame {frame}:")), "")
        if "error=0" not in line or not frames[frame].is_file():
            fail(f"Material UI frame failed: {line!r}")
    if any(frames[a].read_bytes() == frames[b].read_bytes() for a,b in ((2,5),(2,12),(19,28),(28,38))):
        fail("Ripple, theme or dialog did not change the frame")
    switches = {n: shots / f"switch-{n}.bmp" for n in (2, 8, 11, 20)}
    switch_cmd = [str(binary), "--headless", "--size", "360x800", "--assets", str(BUILD / "assets"),
                  "--data", str(data), "--frames", "23", "--touch", "4:300:560:0:8", "--touch", "6:300:560:1:8"]
    for frame, path in switches.items():
        switch_cmd += ["--dump", f"{frame}:{path}"]
    switch_result = subprocess.run(switch_cmd, cwd=ROOT, capture_output=True, text=True)
    if (switch_result.returncode or not all(p.is_file() for p in switches.values()) or
            switches[8].read_bytes() == switches[11].read_bytes() or
            switches[11].read_bytes() == switches[20].read_bytes()):
        fail("Switch animation did not produce intermediate frames")
    wave = {n: shots / f"wave-{n}.bmp" for n in (2, 7, 100)}
    wave_cmd = [str(binary), "--headless", "--size", "360x800", "--assets", str(BUILD / "assets"),
                "--data", str(data), "--frames", "102", "--touch", "4:172:440:0:9", "--touch", "5:172:440:1:9"]
    for frame, path in wave.items():
        wave_cmd += ["--dump", f"{frame}:{path}"]
    wave_result = subprocess.run(wave_cmd, cwd=ROOT, capture_output=True, text=True)
    if wave_result.returncode or not all(p.is_file() for p in wave.values()):
        fail("Ripple frame capture failed")
    import struct
    def bmp_pixel(blob: bytes, x: int, y: int) -> bytes:
        offset = struct.unpack_from("<I", blob, 10)[0]
        width, height = struct.unpack_from("<ii", blob, 18)
        bits = struct.unpack_from("<H", blob, 28)[0]
        if bits != 24 or width != 360 or abs(height) != 800:
            fail("Unexpected ripple bitmap format")
        stride = (width * 3 + 3) & ~3
        row = y if height < 0 else height - 1 - y
        at = offset + row * stride + x * 3
        return blob[at:at+3]
    before, released, faded = (wave[n].read_bytes() for n in (2, 7, 100))
    inside = [(x,y) for y in range(421,459) for x in range(123,217)]
    outside = [(x,y) for y in range(412,468) for x in range(115,225)
               if not (122 <= x < 218 and 420 <= y < 460)]
    if not any(bmp_pixel(before,x,y) != bmp_pixel(released,x,y) for x,y in inside):
        fail("Ripple disappeared immediately after release")
    if any(bmp_pixel(before,x,y) != bmp_pixel(released,x,y) for x,y in outside):
        fail("Ripple escaped the button")
    if any(bmp_pixel(before,x,y) != bmp_pixel(faded,x,y) for x,y in inside):
        fail("Ripple failed to fade out")
    log("Material UI ripple release, clipping, animated switch, themes and dialog: OK")
    log(f"frame: {frames[2].relative_to(ROOT)}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Сборка ПК-версии Enjoer")
    parser.add_argument("--windows", action="store_true", help="собрать x86_64 .exe (zig)")
    parser.add_argument("--linux", action="store_true", help="собрать Linux-харнесс (gcc)")
    parser.add_argument("--check", action="store_true", help="после сборки прогнать дымовой тест")
    parser.add_argument("--no-assets", action="store_true", help="не готовить папку ресурсов заново")
    parser.add_argument(
        "--embed-assets",
        action="store_true",
        help="встроить ресурсы в Linux-бинарник (Windows делает это всегда)",
    )
    parser.add_argument(
        "--firebase",
        metavar="URL",
        help="адрес базы для этой сборки (по умолчанию боевой; харнессу - http://127.0.0.1:18765)",
    )
    parser.add_argument("--data-path", help="папка сохранений по умолчанию (например, данные из fake_firebase.py)")
    args = parser.parse_args()

    build_windows = args.windows or (not args.linux and os.name == "nt")
    build_linux = args.linux or (not args.windows and not build_windows)
    if not build_windows and not build_linux:
        build_linux = True

    extra: list[str] = []
    if args.firebase:
                # The harness checks the real network path: the fake database in
                # test/fake_firebase.py over plain http on localhost.
        extra.append(f'-DNET_FIREBASE_URL="{args.firebase}"')
        log(f"база для сборки: {args.firebase}")
    if args.data_path:
        extra.append(f'-DPC_DATA_PATH="{args.data_path}"')

    assets = BUILD / "assets"
    if args.no_assets and assets.is_dir():
        log("ресурсы не трогаю (--no-assets)")
    else:
        stage_assets(assets)

    if build_windows:
        binary, _driver = compile_windows(extra)
        # One self-contained .exe: the whole asset tree is appended to the image,
        # so the game has textures, font and music without an assets folder.
        run([sys.executable, "tools/embed_assets.py", str(assets), str(binary)], "встраиваю ресурсы в .exe")
        log(f"готово: {binary.relative_to(ROOT)} ({binary.stat().st_size} байт)")
    else:
        binary = compile_linux(extra)
        if args.embed_assets:
            run([sys.executable, "tools/embed_assets.py", str(assets), str(binary)],
                "встраиваю ресурсы в бинарник")
        log(f"готово: {binary.relative_to(ROOT)}")

    if args.check:
        smoke(binary)
    log("рядом с бинарником должна лежать папка ресурсов (assets/) - её готовит этот же скрипт")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
