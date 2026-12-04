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
    """Offline first-person startup, movement, turning and framebuffer smoke test."""
    import re
    data = BUILD / "smoke_data"
    shots = BUILD / "smoke"
    for directory in (data, shots):
        shutil.rmtree(directory, ignore_errors=True)
        directory.mkdir(parents=True, exist_ok=True)
    still, before, turned, after = (shots / name for name in ("still.bmp", "before.bmp", "turned.bmp", "after.bmp"))
    command = [str(binary), "--headless", "--size", "640x360", "--assets", str(BUILD / "assets"),
               "--data", str(data), "--frames", "65", "--report", "2", "--dump", f"2:{still}", "--dump", f"3:{before}",
               "--touch", "4:500:160:0:8", "--touch", "5:555:100:2:8",
               "--touch", "6:555:100:1:8", "--dump", f"8:{turned}", "--stick", "9:0:-1", "--stick", "55:0:0", "--report", "57", "--dump", f"60:{after}"]
    log("дымовой прогон: офлайн-коридор, джойстик и поворот камеры")
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    output = (result.stdout or "") + (result.stderr or "")
    if result.returncode:
        print(output[-4000:])
        fail(f"игра завершилась с кодом {result.returncode}")
    reports = [next((line for line in output.splitlines() if line.startswith(f"frame {frame}:")), "")
               for frame in (2, 57)]
    positions = [re.search(r"x=([-\d.]+) y=([-\d.]+)", line) for line in reports]
    if not all("error=0" in line and "login=0" in line for line in reports):
        fail(f"ошибка или неожиданная авторизация: {reports!r}")
    if not all(positions) or float(positions[1].group(2)) <= float(positions[0].group(2)) + 0.5:
        fail(f"джойстик не переместил камеру: {reports!r}")
    if (not before.is_file() or not turned.is_file() or not after.is_file() or before.stat().st_size < 100_000
            or before.read_bytes() == turned.read_bytes() or turned.read_bytes() == after.read_bytes()):
        fail("кадры коридора не сохранились или камера не изменилась")
    if not still.is_file() or still.read_bytes() != before.read_bytes():
        fail("свет меняется без движения")
    level = subprocess.run([str(binary), "--headless", "--size", "320x200", "--assets", str(BUILD / "assets"),
                            "--data", str(data), "--frames", "1120", "--stick", "1:0:-1", "--report", "1110"],
                           cwd=ROOT, capture_output=True, text=True)
    level_line = next((line for line in level.stdout.splitlines() if line.startswith("frame 1110:")), "")
    if level.returncode or "state=1" not in level_line or "error=0" not in level_line:
        fail(f"переход через дверь не выполнен: {level_line!r}")
    secret = subprocess.run([str(binary), "--headless", "--size", "320x200", "--assets", str(BUILD / "assets"),
                             "--data", str(data), "--frames", "1460", "--stick", "1:0:-1",
                             "--stick", "1129:0:0", "--stick", "1130:0:-1", "--report", "1450"],
                            cwd=ROOT, capture_output=True, text=True)
    secret_line = next((line for line in secret.stdout.splitlines() if line.startswith("frame 1450:")), "")
    secret_position = re.search(r"x=([-\d.]+) y=([-\d.]+)", secret_line)
    if secret.returncode or "state=1" not in secret_line or "error=0" not in secret_line or not secret_position or float(secret_position.group(2)) <= 8.5:
        fail(f"скрытый проход недоступен: {secret_line!r}")
    wire_shots = [shots / name for name in ("wire-before.bmp", "wire-taken.bmp", "wire-carry.bmp", "wire-connected.bmp")]
    puzzle = subprocess.run([str(binary), "--headless", "--size", "320x200", "--assets", str(BUILD / "assets"),
                             "--data", str(data), "--frames", "1855", "--stick", "1:0:-1",
                             "--stick", "1129:0:0", "--stick", "1130:0:-1", "--stick", "1700:-1:0",
                             "--stick", "1743:0:0", "--touch", "1746:286:166:0:77", "--touch", "1747:286:166:1:77",
                             "--stick", "1750:1:0", "--stick", "1836:0:0", "--touch", "1840:286:166:0:77",
                             "--touch", "1841:286:166:1:77", "--report", "1745", "--report", "1839",
                             "--dump", f"1745:{wire_shots[0]}", "--dump", f"1749:{wire_shots[1]}",
                             "--dump", f"1839:{wire_shots[2]}", "--dump", f"1843:{wire_shots[3]}"],
                            cwd=ROOT, capture_output=True, text=True)
    left = next((line for line in puzzle.stdout.splitlines() if line.startswith("frame 1745:")), "")
    right = next((line for line in puzzle.stdout.splitlines() if line.startswith("frame 1839:")), "")
    left_pos, right_pos = (re.search(r"x=([-\d.]+) y=([-\d.]+)", line) for line in (left, right))
    if (puzzle.returncode or not left_pos or not right_pos or float(left_pos.group(1)) > -1.5 or
            float(right_pos.group(1)) < 1.5 or float(left_pos.group(2)) < 20 or
            not all(path.is_file() for path in wire_shots) or
            wire_shots[0].read_bytes() == wire_shots[1].read_bytes() or
            wire_shots[2].read_bytes() == wire_shots[3].read_bytes()):
        fail(f"не удалось пройти комнату с проводом: {left!r}, {right!r}")
    log("обе кнопки провода работают")
    log(f"шкаф открывает проход: {secret_line}")
    log(f"коридор и движение работают: {reports[1]}")
    log(f"дверь ведёт в комнату: {level_line}")
    log(f"кадр: {after.relative_to(ROOT)}")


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
