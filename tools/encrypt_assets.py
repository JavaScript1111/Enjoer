#!/usr/bin/env python3
"""Encrypt staged game resources for packaging; keep PNG images readable.

Encryption is XChaCha20-Poly1305 with random per-file nonces and the asset path
as authenticated data. The embedded key is necessarily recoverable from a
client binary, so this is anti-casual-extraction protection, not DRM.
"""

from __future__ import annotations

import os
import secrets
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAGIC = b"C4E1"


def excluded(path: Path) -> bool:
    return path.suffix.lower() == ".png"


def compiler() -> list[str]:
    cc = os.environ.get("CC") or shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
    if cc:
        return [cc]
    zig = shutil.which("zig")
    if zig:
        return [zig, "cc"]
    # The pip-distributed Zig executable is useful on Windows builders without
    # a separate GCC installation.
    try:
        import importlib.util
        if importlib.util.find_spec("ziglang"):
            return [sys.executable, "-m", "ziglang", "cc"]
    except (ImportError, ValueError):
        pass
    raise RuntimeError("для упаковки ресурсов нужен C-компилятор (cc/clang/gcc или zig cc)")


def build_encryptor(directory: Path) -> Path:
    executable = directory / ("asset_encrypt.exe" if os.name == "nt" else "asset_encrypt")
    command = [
        *compiler(), "-std=c99", "-O2", "-I", str(ROOT),
        str(ROOT / "tools" / "asset_encrypt.c"),
        str(ROOT / "third_party" / "monocypher.c"),
        "-o", str(executable),
    ]
    subprocess.run(command, cwd=ROOT, check=True)
    return executable


def encrypt_tree(root: Path) -> int:
    root = root.resolve()
    candidates = [path for path in sorted(root.rglob("*")) if path.is_file() and not excluded(path)]
    if not candidates:
        return 0
    with tempfile.TemporaryDirectory(prefix="cb4-asset-crypt-") as temp:
        helper = build_encryptor(Path(temp))
        # Keep command lines comfortably below Windows' CreateProcess limit.
        batch_size = 32
        for start in range(0, len(candidates), batch_size):
            batch = candidates[start:start + batch_size]
            args = [str(helper)]
            outputs: list[tuple[Path, Path]] = []
            for path in batch:
                relative = path.relative_to(root).as_posix()
                if path.read_bytes()[:4] == MAGIC:
                    raise RuntimeError(f"уже зашифрованный исходный ресурс: {relative}")
                temporary = path.with_name(path.name + ".cb4tmp")
                nonce = secrets.token_hex(24)
                args.extend((str(path), str(temporary), relative, nonce))
                outputs.append((temporary, path))
            subprocess.run(args, cwd=ROOT, check=True)
            for temporary, destination in outputs:
                os.replace(temporary, destination)
    return len(candidates)


def main(argv: list[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    root = Path(args[0] if args else ROOT / "staging" / "assets")
    if not root.is_dir():
        print(f"нет каталога ресурсов: {root}", file=sys.stderr)
        return 2
    try:
        count = encrypt_tree(root)
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"ошибка шифрования ресурсов: {error}", file=sys.stderr)
        return 1
    print(f"Зашифровано ресурсов: {count}; PNG оставлены открытыми")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
