# Авторские права — «Cube Arena»

Copyright (C) 2026 **Дима Густенёв (Dimasi4ek229)**. Все права защищены.
All rights reserved.

## Что принадлежит правообладателю

- весь исходный код этой папки (`src/`, скрипты сборки), включая
  3D-рендер, Vulkan-бэкенд, симуляцию ботов, интерфейс и HUD;
- название «Cube Arena», раскладка арены, палитра цветов и тексты интерфейса;
- растровый шрифт 5×7 (`src/font5x7.h`) — глифы нарисованы вручную в коде
  (ядро сейчас использует контурный ComicRelief, см. ниже).

## Что НЕ используется (чтобы не нарушать чужие права)

- никакого стороннего игрового кода: ядро на чистом C99 написано с нуля;
- никаких сторонних картинок, текстур, моделей, музыки и сэмплов;
- никаких чужих персонажей, названий карт/игр и товарных знаков;
- звука в оконной сборке нет: ни аудио файлов, ни бипов;
- Win32 — системная библиотека операционной системы игрока,
  в репозиторий она не поставляется.

## Условия

Копирование, использование, изменение и распространение кода и материалов
без предварительного письменного разрешения правообладателя запрещены —
на тех же условиях, что и остальной проект (см. [LICENSE](../LICENSE)).

---

## Copyright notice — Cube Arena

Copyright (C) 2026 **Dmitry Gustenev (Dimasi4ek229)**. All rights reserved.

All source code, the game name, the arena layout, the colour palette, the
hand-drawn 5x7 bitmap font and the renderers in this folder are
original works of the copyright holder, written from scratch. No third-party
code, images, music, samples, characters or trademarks are used; there is
no audio playback and no audio assets. Copying, use, modification and
distribution without prior written permission are prohibited
(see [LICENSE](../LICENSE)).

Дополнение (Vulkan-этап): заголовки Vulkan в src/vk/ — The Khronos
Group Inc., Apache-2.0 OR MIT (копии лицензий — в самом Vulkan-Headers
и на сайте Khronos). SPIR-V модули в src/arena_shaders.h собраны из
локальных шейдеров проекта (shaders/). Шрифт ComicRelief —
OFL 1.1 (см. уведомление в src/font_outlines.h).
