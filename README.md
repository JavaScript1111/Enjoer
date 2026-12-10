# Enjoer 0.1


The **Права** tab opens Android's application, special access, and device
administrator settings. Choose each app and approve permissions in Android.
Enjoer cannot grant permissions or administrator status to other apps itself.
Settings availability depends on the device.

An offline Material-style demo implemented in C. Android draws the interface
with Vulkan; PC uses a software renderer. It follows the supplied Material You
example with light and dark themes, ripple feedback, scrolling, chips, buttons,
switches, progress, contacts, undo, dialogs, a text field and an event log.
Switches, theme changes, dialogs and button feedback animate. Icons are replaced
with text controls.

Tap and drag to scroll. Tap the theme icon to switch themes; tap a text field
to open the keyboard. Navigation and notification/autosave switches are demo
controls only. State is kept in memory and resets on restart. The interface
uses Roboto and keeps neutral surfaces strictly grayscale.

## Build

- Android: GitHub Actions builds the APK. Vulkan 1.0 is required.
- Linux test: `python3 tools/build_pc.py --linux --check`.

The Android package `com.enjoer` installs separately from the old app; old
local data is not migrated.

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
