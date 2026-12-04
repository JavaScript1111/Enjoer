# Enjoer 0.1

An offline first-person horror prototype in C. Walk down the corridor and
enter the door to reach an abandoned room. Push the cabinet to reveal a
hidden passage and find a room with two wall buttons.

## Controls

- Android: move with the left joystick; drag on the right to look around.
- PC: use WASD or arrow keys; drag with the left mouse button to look around.
- Walk toward the cabinet to push it along its rails.
- Tap USE (or press E on PC) near the left wall button to take a wire, then
  use the right button to connect it.

Android uses Vulkan 3D rendering, smooth pillar shadows and distant fog.
Off-screen triangles are culled; distant shadow work fades with the fog.
PC uses a simpler software renderer. This early build has no enemies,
objectives or saved progress.

## Build

- Android: GitHub Actions builds the APK and AAB. Vulkan 1.0 is required.
- Windows: `pip install ziglang && python3 tools/build_pc.py --windows`.
- Linux test: `python3 tools/build_pc.py --linux --check`.

The Android package `com.enjoer` installs separately from the old app; old
local data is not migrated.

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
