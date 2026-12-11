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
    """Check the plague game: lobby animation, world map, symptom screen, mode switch."""
    data = BUILD / "smoke_data"
    shots = BUILD / "smoke"
    for directory in (data, shots):
        shutil.rmtree(directory, ignore_errors=True)
        directory.mkdir(parents=True, exist_ok=True)
    # Landscape 1280x720. Start game on frame 4 via campaign button (x=640, y=365).
    frames = {n: shots / f"plague-{n}.bmp" for n in (2, 40, 100, 180, 260)}
    command = [str(binary), "--headless", "--size", "1280x720", "--assets", str(BUILD / "assets"),
               "--data", str(data), "--frames", "262",
               "--touch", "4:640:365:0:1", "--touch", "5:640:365:1:1"]
    for frame, path in frames.items():
        command += ["--report", str(frame), "--dump", f"{frame}:{path}"]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode:
        fail(f"Plague game smoke test failed: {result.stderr[-1000:]}")
    for frame in frames:
        line = next((line for line in result.stdout.splitlines() if line.startswith(f"frame {frame}:")), "")
        if "error=0" not in line or not frames[frame].is_file():
            fail(f"Plague frame failed: {line!r}")
    # Lobby (frame 2) differs from in-game (frame 40), and in-game frames diverge over time.
    if frames[2].read_bytes() == frames[40].read_bytes():
        fail("Game did not start after lobby tap")
    if any(frames[a].read_bytes() == frames[b].read_bytes() for a,b in ((40,100),(100,180),(180,260))):
        fail("Plague game animation did not change the frame")
    # Lobby -> world via campaign button.
    world_cmd = [str(binary), "--headless", "--size", "1280x720", "--assets", str(BUILD / "assets"),
                 "--data", str(data), "--frames", "60",
                 "--touch", "4:640:365:0:1", "--touch", "5:640:365:1:1"]
    world_shots = {n: shots / f"world-{n}.bmp" for n in (2, 25, 58)}
    for frame, path in world_shots.items():
        world_cmd += ["--dump", f"{frame}:{path}"]
    world_result = subprocess.run(world_cmd, cwd=ROOT, capture_output=True, text=True)
    if world_result.returncode or not all(p.is_file() for p in world_shots.values()):
        fail("World map frame capture failed")
    if world_shots[2].read_bytes() == world_shots[25].read_bytes():
        fail("World map did not animate")
    # World -> symptoms via side button (x=1170, y=374 approx).
    sym_cmd = [str(binary), "--headless", "--size", "1280x720", "--assets", str(BUILD / "assets"),
               "--data", str(data), "--frames", "60",
               "--touch", "4:640:365:0:1", "--touch", "5:640:365:1:1",
               "--touch", "15:1170:374:0:1", "--touch", "16:1170:374:1:1"]
    sym_shots = {n: shots / f"symptom-{n}.bmp" for n in (2, 25, 58)}
    for frame, path in sym_shots.items():
        sym_cmd += ["--dump", f"{frame}:{path}"]
    sym_result = subprocess.run(sym_cmd, cwd=ROOT, capture_output=True, text=True)
    if sym_result.returncode or not all(p.is_file() for p in sym_shots.values()):
        fail("Symptoms frame capture failed")
    if sym_shots[2].read_bytes() == sym_shots[25].read_bytes():
        fail("Symptoms screen did not change from world")
    log("Plague game (lobby, world map, symptoms, animation): OK")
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
