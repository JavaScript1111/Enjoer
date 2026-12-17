#!/usr/bin/env python3
"""Stages assets and the Android platform code for APK packaging."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from tools.encrypt_assets import encrypt_tree

ROOT = Path(__file__).resolve().parent
ASSET_GROUPS = (
    ("textures", Path()),
    ("fonts", Path("fonts")),
    # Music and sound effects live in their own folders inside the audio tree.
    ("audio/tracks", Path("sounds/tracks")),
    ("audio/sfx", Path("sounds/sfx")),
    ("hack", Path("hack")),
    # Vulkan shaders ported from Somber and corridor pipeline.
    ("shaders", Path("shaders")),
)


def copy_asset_group(source: Path, destination: Path, prefix: Path) -> list[Path]:
    staged: list[Path] = []
    if not source.is_dir():
        return staged

    for path in sorted(source.rglob("*")):
        relative = path.relative_to(source)
        target_relative = prefix / relative
        target = destination / target_relative
        if path.is_symlink():
            raise ValueError(f"Symlinks in resources are not supported: {relative}")
        if path.is_dir():
            target.mkdir(parents=True, exist_ok=True)
        elif path.name != ".gitkeep":
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
            staged.append(target_relative)
    return staged


def stage_assets(source: Path, destination: Path) -> list[Path]:
    """Builds a clean asset tree in the Android APK layout."""
    source = source.resolve()
    destination = destination.resolve()
    if not source.is_dir():
        raise ValueError(f"Resource directory not found: {source}")
    if source == destination or source in destination.parents or destination in source.parents:
        raise ValueError("Source and destination directories must not overlap")

    shutil.rmtree(destination, ignore_errors=True)
    destination.mkdir(parents=True)
    staged: list[Path] = []
    for directory, prefix in ASSET_GROUPS:
        staged += copy_asset_group(source / directory, destination, prefix)
    if not staged:
        raise ValueError(f"No resources to package in: {source}")
    # Include required notices in the packaged resource tree before encryption,
    # so they follow the same policy as every non-PNG asset.
    notices = destination / "licenses"
    notices.mkdir(parents=True, exist_ok=True)
    for relative in (
        Path("THIRD_PARTY_NOTICES.md"),
        Path("third_party/MONOCYPHER_LICENSE.md"),
        Path("assets/fonts/Roboto-LICENSE.txt"),
        Path("assets/fonts/ComicRelief-OFL.txt"),
        Path("assets/fonts/ComicRelief-FONTLOG.txt"),
    ):
        source_notice = ROOT / relative
        target_notice = notices / source_notice.name
        shutil.copy2(source_notice, target_notice)
        staged.append(Path("licenses") / source_notice.name)
    encrypted = encrypt_tree(destination)
    print(f"Encrypted resources: {encrypted}; PNG images left unencrypted")
    return staged


def build_android_activity(source: Path, apk_root: Path) -> Path | None:
    """Builds the Android system bridge into classes.dex."""
    sources = sorted(source.rglob("*.java")) if source.is_dir() else []
    if not sources:
        return None

    sdk_value = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if not sdk_value:
        print("Android SDK not found; Java bridge compilation skipped")
        return None

    sdk = Path(sdk_value).resolve()
    android_jar = sdk / "platforms" / "android-35" / "android.jar"
    d8 = sdk / "build-tools" / "34.0.0" / "d8"
    javac = shutil.which("javac")
    if not javac:
        raise ValueError("javac not found")
    if not android_jar.is_file():
        raise ValueError(f"Android API 35 not installed: {android_jar}")
    if not d8.is_file():
        raise ValueError(f"Android build-tools 34.0.0 not installed: {d8}")

    apk_root = apk_root.resolve()
    classes_dir = apk_root / ".java-classes"
    dex_dir = apk_root / ".java-dex"
    shutil.rmtree(classes_dir, ignore_errors=True)
    shutil.rmtree(dex_dir, ignore_errors=True)
    classes_dir.mkdir(parents=True)
    dex_dir.mkdir(parents=True)
    try:
        subprocess.run(
            [
                javac,
                "-source",
                "8",
                "-target",
                "8",
                "-bootclasspath",
                str(android_jar),
                "-d",
                str(classes_dir),
                *(str(path) for path in sources),
            ],
            check=True,
        )
        class_files = sorted(classes_dir.rglob("*.class"))
        if not class_files:
            raise ValueError("javac did not create class files")
        subprocess.run(
            [str(d8), "--min-api", "26", "--output", str(dex_dir), *(str(path) for path in class_files)],
            check=True,
        )
        generated = dex_dir / "classes.dex"
        if not generated.is_file():
            raise ValueError("d8 did not create classes.dex")
        destination = apk_root / "classes.dex"
        shutil.copy2(generated, destination)
        return destination
    finally:
        shutil.rmtree(classes_dir, ignore_errors=True)
        shutil.rmtree(dex_dir, ignore_errors=True)


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Prepare game resources for APK packaging.")
    parser.add_argument("source", nargs="?", default="assets")
    parser.add_argument("destination", nargs="?", default="staging/assets")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    try:
        destination = Path(args.destination)
        staged = stage_assets(Path(args.source), destination)
        java_source = ROOT / "platform" / "android" / "java"
        dex = build_android_activity(java_source, destination.parent)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    print(f"Staged resources: {len(staged)}; directory: {args.destination}")
    for path in staged:
        print(f"  {path.as_posix()}")
    if dex:
        print(f"Android bridge built: {dex}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
