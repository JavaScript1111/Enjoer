# Enjoer 0.1

The current game is a fixed-view 2D horror scene. The player hides in a
wardrobe after an attack. An investigator and the attacker are outside.

Turn on the light, then shout for help. The investigator moves toward the
attacker and arrests him. Shouting in the dark gives a hint instead. After the
ending, start the story again with the replay button.

Android uses touch controls. On PC, click the buttons or use Enter, L and
Space. The game has no voiced dialogue or saved progress.

## Tests

- `python3 tools/build_pc.py --linux --check`
- `cc -std=c99 -Wall -Wextra -Werror -pedantic -Isrc tools/test_hideout.c -lm -o /tmp/test-hideout && /tmp/test-hideout`

The older corridor renderer remains in the repository but is not the active
game scene. Test the Android build on a device before release.
