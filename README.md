# Enjoer 0.1

An offline, fixed-view 2D horror prototype in C. A man attacked you; you ran
and hid in a wardrobe. An investigator is nearby. Turn on the light and shout
for help so the investigator can arrest the attacker.

## Controls

- Android: tap the on-screen buttons.
- PC: click the buttons, or press Enter to start and replay, L for light, and
  Space to shout.

The scene uses 2D drawing on Android's Vulkan renderer and the PC renderer.
This short prototype has one story and no saved progress or voiced dialogue.

## Build

- Android: GitHub Actions builds the APK and AAB. Vulkan 1.0 is required.
- Windows: `pip install ziglang && python3 tools/build_pc.py --windows`.
- Linux test: `python3 tools/build_pc.py --linux --check`.

The Android package `com.enjoer` installs separately from the old app; old
local data is not migrated.

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
