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
    """Check the plague game: portrait map, disease screen, time controls, animation."""
    data = BUILD / "smoke_data"
    shots = BUILD / "smoke"
    for directory in (data, shots):
        shutil.rmtree(directory, ignore_errors=True)
        directory.mkdir(parents=True, exist_ok=True)
    # Portrait 1080x1920. Game starts running immediately after app_reset().
    frames = {n: shots / f"plague-{n}.bmp" for n in (2, 200, 600, 1200, 2000)}
    command = [str(binary), "--headless", "--size", "1080x1920", "--assets", str(BUILD / "assets"),
               "--data", str(data), "--frames", "2002"]
    for frame, path in frames.items():
        command += ["--report", str(frame), "--dump", f"{frame}:{path}"]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        fail(f"Plague game smoke test failed: {result.stderr[-1000:]}")
    for frame in frames:
        line = next((line for line in result.stdout.splitlines() if line.startswith(f"frame {frame}:")), "")
        if "error=0" not in line or not frames[frame].is_file():
            fail(f"Plague frame failed: {line!r}")
    # Frames must diverge over time (day advances, infection spreads).
    if any(frames[a].read_bytes() == frames[b].read_bytes() for a,b in ((2,200),(200,600),(600,1200),(1200,2000))):
        fail("Plague game animation did not change the frame")
    # Switch to disease screen (bottom-left button: x=120, y=1845).
    disease_cmd = [str(binary), "--headless", "--size", "1080x1920", "--assets", str(BUILD / "assets"),
                   "--data", str(data), "--frames", "120",
                   "--touch", "4:120:1845:0:1", "--touch", "5:120:1845:1:1"]
    disease_shots = {n: shots / f"disease-{n}.bmp" for n in (2, 60, 118)}
    for frame, path in disease_shots.items():
        disease_cmd += ["--dump", f"{frame}:{path}"]
    disease_result = subprocess.run(disease_cmd, cwd=ROOT, capture_output=True, text=True)
    if disease_result.returncode or not all(p.is_file() for p in disease_shots.values()):
        fail("Disease screen frame capture failed")
    if disease_shots[2].read_bytes() == disease_shots[60].read_bytes():
        fail("Disease screen did not change from map")
    # Back to map (bottom-left back button: x=110, y=1830).
    back_cmd = [str(binary), "--headless", "--size", "1080x1920", "--assets", str(BUILD / "assets"),
                "--data", str(data), "--frames", "120",
                "--touch", "4:120:1845:0:1", "--touch", "5:120:1845:1:1",
                "--touch", "20:110:1830:0:1", "--touch", "21:110:1830:1:1"]
    back_shots = {n: shots / f"back-{n}.bmp" for n in (2, 60, 118)}
    for frame, path in back_shots.items():
        back_cmd += ["--dump", f"{frame}:{path}"]
    back_result = subprocess.run(back_cmd, cwd=ROOT, capture_output=True, text=True)
    if back_result.returncode or not all(p.is_file() for p in back_shots.values()):
        fail("Back-to-map frame capture failed")
    if back_shots[60].read_bytes() == back_shots[118].read_bytes():
        fail("Map did not animate after returning from disease screen")
    log("Plague game (map, disease screen, animation): OK")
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
