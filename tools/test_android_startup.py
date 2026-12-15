#!/usr/bin/env python3
"""Regression checks for the Android first-frame/startup handoff."""

from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
JAVA = (ROOT / "platform/android/java/com/cb4/GameActivity.java").read_text(encoding="utf-8")
MAIN = (ROOT / "src/platform/android/android_main.c").read_text(encoding="utf-8")
FRAME = (ROOT / "src/engine/graphics/frame_lifecycle.inc").read_text(encoding="utf-8")
PRESENT = (ROOT / "src/engine/graphics/vulkan_present.inc").read_text(encoding="utf-8")
WORKFLOW = (ROOT / ".github/workflows/main.yml").read_text(encoding="utf-8")
SMOKE = (ROOT / "tools/smoke_android_startup.sh").read_text(encoding="utf-8")


def require(text: str, token: str, where: str) -> None:
    if token not in text:
        raise SystemExit(f"{where}: missing startup safeguard {token!r}")


def forbid(text: str, token: str, where: str) -> None:
    if token in text:
        raise SystemExit(f"{where}: obsolete unsafe startup handoff remains: {token!r}")


require(JAVA, "LOADER_ATTACHED", "GameActivity")
require(JAVA, "LOADER_HIDDEN_AFTER_PRESENT", "GameActivity")
require(JAVA, "PixelCopy.request(surface, sample", "GameActivity")
require(JAVA, "startupFrameHasVisiblePixels(sample)", "GameActivity")
require(JAVA, "startupVisibleSamples >= 3", "GameActivity")
require(JAVA, "VISIBLE_FRAME_UNCONFIRMED", "GameActivity")
require(JAVA, "loading.allowContinue", "GameActivity")
require(JAVA, "showSlowStartupMessage", "GameActivity")
require(JAVA, "STARTUP IS TAKING LONGER THAN EXPECTED", "GameActivity")
require(MAIN, "FIRST_GAME_FRAME_PRESENTED", "android_main")
require(MAIN, "GFX_FIRST_FRAME_TIMEOUT_NS", "android_main")
require(MAIN, "ds_graphics_frame_presented()", "android_main")
require(MAIN, "ds_graphics_note_startup_timeout()", "android_main")
forbid(MAIN, "frame_submitted = 1", "android_main")
require(FRAME, "gfx_last_frame_presented = ds_vk_end_frame_backend();", "frame lifecycle")
require(PRESENT, "frame_has_draws && (pr == VK_SUCCESS || pr == VK_SUBOPTIMAL_KHR)", "Vulkan present")
require(PRESENT, "full-size MSAA target allocation", "Vulkan present")
require(PRESENT, "vk_msaa_fallback_active = 1", "Vulkan present")
require(WORKFLOW, "Smoke test APK on Android 15 emulator", "Android CI")
require(WORKFLOW, "bash tools/smoke_android_startup.sh Game.apk", "Android CI")
require(SMOKE, "FIRST_GAME_FRAME_PRESENTED", "Android runtime smoke test")
require(SMOKE, "check_android_screenshot.py", "Android runtime smoke test")

print("Android startup handoff checks passed")
