# 🧊 Cube Arena — демо на Си + Vulkan

![Cube Arena](docs/screenshot.png)

Оригинальная 3D-игра на чистом **C99**: арена с кубами-ботами, волнами,
ударами красной перчаткой, аптечками и миникартой.

Оконная сборка — **только Vulkan**: нативное окно
отдаётся прямо в `vkCreateWin32SurfaceKHR`, дальше swapchain и пайплайны
на встроенных локальных SPIR-V шейдерах (`src/arena_shaders.h`). Никакого SDL и никаких
программных fallback-ов: если драйвер Vulkan не найден, игра честно
показывает ошибку и выходит. Пайплайны рендера написаны под это демо (вершины pos/uv/color +
push-constant с размером экрана).

Игра написана **с нуля и без следов чужих игр**: свой код, своё название,
своя раскладка арены, своя палитра. Шрифт — ComicRelief (OFL 1.1, запечён
в контуры `src/font_outlines.h` инструментом `tools/bake_font.py`).
Звука нет: ни аудио файлов, ни бипов. Сторонних картинок, музыки и моделей нет.

## Как играть

Вы — боец с красной перчаткой на арене 40×40. Волны куб-ботов атакуют вас:
подходите вплотную и бейте (удар отбрасывает бота). Каждая волна сильнее:
больше ботов, больше HP, выше скорость и урон. Зелёный ящик — аптечка (+30 HP),
золотой — ботинки (+скорость на 6 секунд). После смерти — `R` заново.

| Действие | Клавиша |
|---|---|
| Движение | `W A S D` |
| Обзор | мышь (клик по окну) или стрелки |
| Удар | `Space` или левая кнопка мыши |
| Бег | `Shift` |
| Пауза | `P` или `Esc` |
| Помощь | `H` |
| Заново | `R` |

## Сборка

Ядро одно (`src/arena.c`, без libc: своя математика, без malloc). Сборка
Vulkan SDK не требует: заголовки Vulkan лежат в `src/vk/` (Khronos,
Apache-2.0 OR MIT), а entry point-ы грузятся динамически из
`vulkan-1.dll` в рантайме — нужен только установленный драйвер Vulkan.

```bash
# Windows .exe с Vulkan (нужен zig: pip install ziglang)
./build_win_vk.sh         # -> CubeArenaVK.exe
# или то же самое через make:
make win_vk

# Headless без окна: снимок кадра в PPM + статистика в stdout
make                      # -> ./CubeArenaHeadless
./CubeArenaHeadless shot.ppm 11
make shot                 # то же в docs/screenshot.ppm
```

## Структура

```
src/arena.h        интерфейс ядра (ввод битами, GPU-доступ)
src/arena.c        симуляция + программный рендер (headless) + HUD + шрифт
src/font_outlines.h контуры ComicRelief (OFL) для растеризатора ядра
src/font5x7.h      старый шрифт 5x7 (больше не используется ядром)
src/arena_shaders.h   SPIR-V локальных шейдеров из shaders/ (quad/solid/image)
shaders/             локальные GLSL шейдеров (quad.vert, solid.frag, image.frag)
src/vk_render.c/.h Vulkan-рендер: загрузка, swapchain, пайплайны, HUD-текстура
src/vk/            заголовки Vulkan от Khronos (Apache-2.0 OR MIT)
src/platform_win_vk.c  Win32-окно + чистый Vulkan (без fallback-ов)
src/headless_main.c запуск без окна, снимок PPM (для тестов/CI)
tools/bake_font.py запекание шрифта в контуры (TTF подаётся локально)
build_win_vk.sh / Makefile
docs/screenshot.png снимок из headless-режима
```

## Авторские права

Copyright (C) 2026 Дима Густенёв (Dimasi4ek229). Все права защищены.
Код, название, оформление и шрифт — оригинальные работы автора;
сторонние ассеты не используются. Условия: [COPYRIGHT.md](COPYRIGHT.md)
и общий [LICENSE](../LICENSE) проекта.
