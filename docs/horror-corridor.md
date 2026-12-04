# Enjoer 0.1

Start in the corridor and walk through the door to enter the abandoned room.
Use the left joystick to move and drag on the right to look up, down and around.
On PC, use WASD or the arrow keys and drag with the left mouse button.
Walk toward the cabinet in the room to slide it aside and reveal a hidden
passage. Keep pushing to move it; the cabinet slows down when released.
The doorway between the corridor and room fades in both directions.

In the room beyond the passage, face the left wall button and tap USE to take
the wire. Face the right button and use it to connect the wire. On PC, press E
or click USE. The wire stays connected when you leave and return.

Android draws 3D triangles with Vulkan, depth testing and steady lights.
Smooth analytic shadows avoid the old grid of shadow samples. Fog hides distant
geometry gradually. Far shadows fade out before their calculations stop.

Both renderers cache level geometry and cull triangles outside the view. Triangles
crossing the screen edge are kept and clipped. PC uses simpler software lighting.

The prototype has no enemies, objectives or saved progress yet.

## Tests

- `python3 tools/build_pc.py --linux --check`
- `cc -std=c99 -Wall -Wextra -Werror -pedantic -Isrc tools/test_first_person.c -lm -o /tmp/test-fp && /tmp/test-fp`
- `cc -std=c99 -Wall -Wextra -Werror -pedantic -Isrc tools/test_corridor_3d.c src/game/scene3d/corridor.c -lm -o /tmp/test-3d && /tmp/test-3d`

Regenerate shaders with `python3 tools/shaders/build_shaders.py`; this requires
`glslangValidator`. Test Android rendering on a Vulkan device before release.
