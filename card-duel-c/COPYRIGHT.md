# Copyright Notice

## Card Duel (Карточная Дуэль) - C99 + Vulkan edition

Copyright (C) 2026 Дима Густенёв (Dimasi4ek229). Все права защищены.

### What is protected

- Original gameplay code (`src/duel.c`, `src/platform_win_vk.c`,
  `src/headless_main.c`).
- Original card set: names, costs, effects and descriptions of all
  14 card types, the 24-card deck balance, the dragon AI heuristics.
- Original art and presentation drawn by code: card icons, avatars,
  panels, animations, journal texts and screen layout.

### Third-party components

- Vulkan headers in `src/vk/` - Khronos Group, Apache-2.0 OR MIT
  (see header comments in the files).
- Shaders in `src/duel_shaders.h` - embedded SPIR-V generated from
  the project-local GLSL sources in `shaders/`. No audio files,
  sound effects or playback code are included in this project.
- Font outlines in `src/font_outlines.h` - ComicRelief by Natalia
  Raices, SIL Open Font License 1.1 (OFL notice is embedded in the
  font header).

### Terms

No part of this project may be copied, modified, redistributed, sold,
or used in derivative works without the written permission of the
copyright holder, except as permitted by the root LICENSE of the
repository. See ../LICENSE for the full text.
