#!/usr/bin/env python3
"""End-to-end checks for non-PNG encryption and authenticated decrypt."""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools.encrypt_assets import encrypt_tree  # noqa: E402


def main() -> int:
    cc = os.environ.get("CC") or shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
    if not cc:
        print("C compiler required to verify packaged asset crypto", file=sys.stderr)
        return 2
    with tempfile.TemporaryDirectory(prefix="cb4-asset-test-") as temp_name:
        root = Path(temp_name)
        payload = root / "sounds" / "test.wav"
        payload.parent.mkdir(parents=True)
        original = b"RIFF" + bytes(range(256)) * 5
        payload.write_bytes(original)
        plain_png = root / "textures" / "plain.png"
        plain_png.parent.mkdir()
        plain_png.write_bytes(b"\x89PNG\r\n\x1a\npublic image")
        key_file = root / "keys" / "asset.key"
        key_file.parent.mkdir()
        key_material = b"key material must be encrypted too"
        key_file.write_bytes(key_material)
        count = encrypt_tree(root)
        encrypted = payload.read_bytes()
        encrypted_key = key_file.read_bytes()
        assert count == 2, count
        assert encrypted.startswith(b"C4E1") and len(encrypted) == len(original) + 44
        assert encrypted_key.startswith(b"C4E1") and len(encrypted_key) == len(key_material) + 44
        assert plain_png.read_bytes().startswith(b"\x89PNG")

        checker = root / ("decrypt_check.exe" if os.name == "nt" else "decrypt_check")
        subprocess.run(
            [cc, "-std=c99", "-O2", "-I", str(ROOT), "-I", str(ROOT / "src"),
             str(ROOT / "tools" / "test_asset_decrypt.c"),
             str(ROOT / "third_party" / "monocypher.c"), "-o", str(checker)],
            cwd=ROOT,
            check=True,
        )
        # The encryptor replaced the original, so write its expected bytes to a
        # temporary file and validate normal decrypt, path binding and tamper detection.
        expected = root / "expected.bin"
        expected.write_bytes(original)
        subprocess.run([str(checker), str(payload), "sounds/test.wav", str(expected)], cwd=ROOT, check=True)
        expected_key = root / "expected-key.bin"
        expected_key.write_bytes(key_material)
        subprocess.run([str(checker), str(key_file), "keys/asset.key", str(expected_key)], cwd=ROOT, check=True)
        print("Asset encryption: PNG-only exception, key encryption, round-trip, path binding and tamper check OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
