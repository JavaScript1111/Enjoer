# Enjoer 0.1

An offline Android-style application interface written in C. Android draws the
interface with Vulkan; PC uses the software renderer. The current entry screen
replaces the previous game prototype.

Tap a button to see its ripple feedback. Open Settings to enable or disable
press animations, or open About to see the version. Android's Back button
returns to the home screen. The interface uses strictly grayscale colors.
Animation settings last until the app restarts.

## Build

- Android: GitHub Actions builds the APK and AAB. Vulkan 1.0 is required.
- Windows: `pip install ziglang && python3 tools/build_pc.py --windows`.
- Linux test: `python3 tools/build_pc.py --linux --check`.

The Android package `com.enjoer` installs separately from the old app; old
local data is not migrated.

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
