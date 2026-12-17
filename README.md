# Enjoer 0.1

Enjoer is a standalone, offline Minecraft-like voxel game for Android, written
in C/C++ and rendered with Vulkan. It starts directly in the block world; the
removed Drive prototype is not part of the APK.

## Controls

- Drag the left control to walk.
- Drag on the right side to look around.
- Tap the world to break the block under the crosshair.
- Tap the lower-middle round button to jump.
- Tap the lower-right square button to place a block.
- Back closes the game.

The activity preserves and locks the phone's orientation before the native
Vulkan window is created. It no longer forces a landscape rotation during
startup. Vulkan 1.0 and Android 8 (API 26) or newer are required.

## Build

GitHub Actions performs the real Android build for arm64-v8a, armeabi-v7a and
x86_64, packages and signs the APK, validates it, and publishes it in the
`latest-build` release.

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
