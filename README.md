## RU

Полная версия Cubic Battle 4 для Android. Игра написана на C, и немного на Java.

- Минимум: Android 8
- Цель: Android 15
- Требуется: Vulkan 1.0

## Карточная игра (без кубиков)

В папке [card-game/](card-game/) лежит отдельная браузерная игра **«Карточная
Дуэль»** — карточная дуэль против ИИ с анимациями и без кубиков: только колода,
мана и карты. Всё оригинальное: код, названия карт, оформление и звуки
(синтезируются кодом, без сэмплов), сторонних картинок и музыки нет.

* **Запуск:** открой `card-game/index.html` в браузере или подними локальный
  сервер, например `python3 -m http.server 8080 --directory card-game`.
* **Правила и авторские права:** [card-game/README.md](card-game/README.md) и
  [card-game/COPYRIGHT.md](card-game/COPYRIGHT.md).

Copyright (C) 2026 Дима Густенёв (Dimasi4ek229). Все права защищены — на тех же
условиях, что и остальной проект (см. [LICENSE](LICENSE)).

## C-демо «Cube Arena» (без следов оригинала)

В папке [cube-arena-c/](cube-arena-c/) — отдельное демо на чистом **C99**:
3D-арена с кубами-ботами и волнами, написанная с нуля. Оконная сборка —
только Vulkan: нативное Win32-окно напрямую в `vkCreateWin32SurfaceKHR`,
шейдеры встроены SPIR-V-массивами (без SDL, без программных fallback-ов).
Никакого стороннего кода, картинок и музыки: шрифт ComicRelief запечён
в контуры. Звука в оконной сборке нет — ни аудио файлов, ни бипов.

* **Запуск:** `CubeArenaVK.exe` из `./build_win_vk.sh` (нужен zig
  и установленный драйвер Vulkan).
* **Правила, сборка и права:** [cube-arena-c/README.md](cube-arena-c/README.md)
  и [cube-arena-c/COPYRIGHT.md](cube-arena-c/COPYRIGHT.md).

**C99 + Vulkan «Карточная Дуэль»** (нативный порт туда же, в папку [card-duel-c/](card-duel-c/)):
та же карточная игра без кубиков, но на чистом C99 + Vulkan — Win32-окно →
`vkCreateWin32SurfaceKHR`, шейдеры проекта в SPIR-V, шрифт ComicRelief.
Запуск: `./build_win_vk.sh` → `CardDuelVK.exe` (нужен zig и драйвер Vulkan);
headless-автопроигрывание партии — `CardDuelHeadless`.
Подробности: [card-duel-c/README.md](card-duel-c/README.md) и
[card-duel-c/COPYRIGHT.md](card-duel-c/COPYRIGHT.md).

В папке [mini-craft-c/](mini-craft-c/) — ещё одно демо на чистом **C99 + Vulkan**:
«Мини-Крафт», простой 3D-воксель от первого лица в духе первых версий
классических воксельных игр — холмы и деревья, ломать/ставить блоки,
хотбар из шести блоков. Оконная сборка — только Vulkan без fallback-ов
(`MiniCraftVK.exe` из `./build_win_vk.sh`, нужен zig и драйвер Vulkan).

* **Правила, сборка и права:** [mini-craft-c/README.md](mini-craft-c/README.md)
  и [mini-craft-c/COPYRIGHT.md](mini-craft-c/COPYRIGHT.md).

Copyright (C) 2026 Дима Густенёв (Dimasi4ek229). Все права защищены — на тех же
условиях, что и остальной проект (см. [LICENSE](LICENSE)).

## ПК-версия (Windows .exe)

Та же игра, что в APK, но для компьютера: окно, мышь и клавиатура.

* **Скачать:** артефакт `Cubic-Battle-4-PC-Windows` из GitHub Actions -
  `CubicBattle4.exe` плюс папка `assets/` рядом. Установка не нужна.
* **Собрать:** `pip install ziglang && python3 tools/build_pc.py --windows`
  (Zig собирает exe и на Linux, MSVC не нужен).
* **Управление:** `WASD`/стрелки - движение, `ЛКМ` - удар, `E` - быстрый рывок
  (удерживать), `Q` - суперудар, мышь - меню и чат, `Esc` - назад, `F12` -
  скриншот.

Логика игры общая с Android (`src/game`, `src/engine`); ПК-слой - окно,
программный растеризатор вместо Vulkan, WinHTTP вместо JNI и перевод
клавиатуры в касания. Подробности: [docs/pc-version.md](docs/pc-version.md).

## Музыка

Вся музыка оригинальная и лежит в одном месте, `assets/audio/tracks/`:

* `lobby.wav` - обычная тема лобби, **70 секунд**;
* `winter_lobby.wav` - новогодняя тема лобби, **70 секунд**;
* `Eclipse Of Two.wav` - тема боя Азума против Астры, **55 секунд**; автор -
  **Дмитрий Густенёв**;
* `disco_01_roller_rink_sunset.wav` - диско-ивент (событие 1) в бою, **30
  секунд**, бесшовная петля.

Короткие звуки ударов, способностей и кнопок лежат отдельно, в
`assets/audio/sfx/`. При сборке `stage_assets.py` раскладывает это как
`sounds/tracks/` и `sounds/sfx/` - так музыку и эффекты читает игра и на
Android, и на ПК.

```
python3 tools/generate_music.py          # три темы, из нот
python3 tools/generate_disco_loops.py    # диско-луп для ивента, из нот же
```

Никаких сэмплов, сторонних библиотек или чужих мелодий: всё считается кодом.

**Права:** музыка и звуки принадлежат правообладателю проекта,
`Дима Густенёв (Dimasi4ek229)`, на тех же условиях, что и код (см.
[LICENSE](LICENSE)); исключение - `Eclipse Of Two.wav`, автор и
правообладатель которого **Дмитрий Густенёв**. Уведомление об авторских правах
встроено в каждый WAV-файл - чанк RIFF `LIST/INFO` (`tools/audio_rights.py`),
его проверяет `tools/test_resources.py`. Подробности: [docs/music.md](docs/music.md) и
[docs/disco-loops.md](docs/disco-loops.md).

## Диско-луп (1 трек на 30 секунд)

Диско-ивент играет один **оригинальный** луп: `disco_01_roller_rink_sunset.wav`,
30 секунд, A minor, 120 BPM. Темп подобран так, что 30 секунд укладываются в
целое число тактов, стык всегда попадает на первую долю, а хвосты нот
заворачиваются в начало файла, поэтому петля идёт без щелчка и провала.

* **Пересобрать:** `python3 tools/generate_disco_loops.py`
  (`--list` покажет темпы и число тактов).
* **Проверить:** `python3 tools/test_disco_loops.py` - формат, длительность,
  целые такты, отсутствие щелчка на стыке, уровень.
* **Посмотреть:** `python3 tools/disco_preview.py` рисует осциллограмму лупа в
  `docs/disco-preview.png`.

Список с тональностями и BPM, а также устройство синтеза:
[docs/disco-loops.md](docs/disco-loops.md).

## Установка APK

APK лежит в релизе `latest-build`: `CubicBattle4.apk`, рядом файл
`CubicBattle4.apk.sha256`. Если телефон пишет «Пакет повреждён», значит файл
докачался не полностью: скачай заново и сверь контрольную сумму на компьютере

    python3 tools/check_apk.py CubicBattle4.apk

Скрипт проверяет целостность архива, обязательные файлы, подписи v1 и v2 и
печатает sha256. Строка из `.sha256` в релизе должна совпадать. Через кабель
ошибку установки видно точнее: `adb install -r CubicBattle4.apk`.

## Текстурпаки

В левом верхнем углу лобби есть кнопка **Паки**. Текстурпак - это `.zip` или
папка в `<данные игры>/packs/<имя>/`, где лежат файлы с теми же именами, что в
`assets`: `textures/`, `sounds/tracks/`, `sounds/sfx/`, `fonts/`. Включённый
пак подменяет любую картинку, звук и шрифт игры без пересборки: выбор хранится в
`packs/active.txt` и применяется сразу, картинки перечитываются на месте.
Импорт идёт через файловый менеджер телефона (SAF); на ПК - через встроенный
проводник. Паки делает сам игрок, поэтому распространять в них материалы игры
нельзя (см. [LICENSE](LICENSE)).

## Веб-панель админа

Кроме APK в репозитории есть [index.html](index.html): современная страница
очистки Firebase. Владелец базы входит по игровому нику и паролю, сканирует
снимок и точечно удаляет мусор, включая поля старых версий, спам и битые слоты.
На странице нет управления ивентами, банами, флагами, баннерами, комнатами,
профилями, резервными копиями или восстановлением. Сборка не нужна: открой
файл в браузере.

Потренироваться без боевой базы можно так:

```
python3 test/fake_firebase.py 8080
```

затем открой <http://localhost:8080/>, нажми «Тестовый режим» и войди как
`Dimasi4ek229` с паролем `admin`. Подробности, список починенных поломок и
проверки - в [docs/admin-panel.md](docs/admin-panel.md).

Страница также находит **поля старых версий** — например,
`gifts/emerald_hue` и `gifts/rose`, которые игра уже не использует. Фильтр
«Устаревшие поля» добавляет их в список точечного удаления, не затрагивая
живой прогресс.

## Правовая информация

Возрастная категория 12+. Пользовательское соглашение, политика обработки
персональных данных и согласие на обработку лежат в [docs/legal](docs/legal);
там же список того, что владелец должен сделать вне кода (уведомление
Роскомнадзора, локализация данных и т. д.). Правовые тексты также встроены в
игру: экран «Правовая информация» с лицензией, правами и согласием на
обработку данных. Сторонние компоненты и их лицензии перечислены в
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Лицензия

Copyright (C) 2026 Дима Густенёв

Все права защищены. Код и материалы проекта нельзя копировать, использовать,
изменять или распространять без письменного разрешения правообладателя.
Полные условия - в файле [LICENSE](LICENSE).

SPDX-License-Identifier: LicenseRef-Proprietary

## EN

Full version of Cubic Battle 4 for Android. The game is written in C, with a bit of Java.

- Minimum: Android 8
- Target: Android 15
- Requires: Vulkan 1.0

## PC version (Windows .exe)

The same game as in the APK, on a desktop: a window, the mouse and the keyboard.

* **Download:** the `Cubic-Battle-4-PC-Windows` artifact from GitHub Actions -
  `CubicBattle4.exe` with the `assets/` folder next to it. No installer.
* **Build:** `pip install ziglang && python3 tools/build_pc.py --windows`
  (Zig cross-builds the exe on Linux too; MSVC is not needed).
* **Controls:** `WASD`/arrows to move, `LMB` to punch, `E` for a quick dash,
  `Q` for the first class super and `R` for the second, mouse for menus and chat, `Esc` back, `F12`
  screenshot.

The game logic is shared with Android (`src/game`, `src/engine`); the PC layer
is the window, a software rasterizer instead of Vulkan, WinHTTP instead of JNI
and a keyboard-to-touch bridge. Details: [docs/pc-version.md](docs/pc-version.md).

## Texture packs

The lobby has a small **Packs** button in the top-left corner. A texture pack is
a `.zip` or a folder in `<game data>/packs/<name>/` holding files named like the
ones in `assets`: `textures/`, `sounds/tracks/`, `sounds/sfx/`, `fonts/`. The
active pack replaces any picture, sound or font of the game without a rebuild: the choice is kept in
`packs/active.txt` and applied at once, textures are reloaded in place. Import
goes through the phone file manager (SAF) on Android and through the built-in
file manager on PC. Packs are made by players, so they must not redistribute the
game materials (see [LICENSE](LICENSE)).

## Packaged resource protection

The Android APK and Windows EXE packages encrypt every staged non-PNG resource
with XChaCha20-Poly1305 (random per-file nonce; the asset path is authenticated).
Only PNG images remain readable. This includes key and certificate files as well
as bundled third-party notices and licenses. Resources are decrypted in memory
when the game loads them.

This raises the effort needed for casual extraction; it cannot make a client
binary uncrackable. The decryption key must be available to the running app and
can be recovered from the APK/EXE or source. Do not use this asset key to protect
passwords, server credentials, or other secrets. The native game code and
`classes.dex` also remain executable code, not encrypted data. See
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Music

The ordinary and New Year lobby themes are **70 seconds** each. Azum versus
Astra uses the **55-second** `Eclipse Of Two.wav`; its author and copyright
holder is **Dmitry Gustenev**. The old `azum_vs_astra.wav` song and its source
mp3 are gone. Details: [docs/music.md](docs/music.md).

## Web admin panel

Besides the APK the repository contains [index.html](index.html), a modern
Firebase cleanup page. The database owner can sign in with the game nickname and
password, scan a snapshot, and delete selected junk such as retired fields,
spam, and broken slots. It intentionally has no event, banner, flag, ban, room,
profile, backup, or restore controls. No build step: open the file in a browser.

To practise without touching the live database run

```
python3 test/fake_firebase.py 8080
```

then open <http://localhost:8080/>, press the test-mode button and sign in as
`Dimasi4ek229` with the password `admin`. The page also detects obsolete
fields from older game versions (`gifts/emerald_hue`, `gifts/rose`) for
selection and cleanup; `emerald_hue` is no longer accepted by Firebase rules.
Details in [docs/admin-panel.md](docs/admin-panel.md).

## Legal

Age rating 12+. The Terms of Use, the personal data policy and the consent
form (in Russian) are in [docs/legal](docs/legal).

## License

Copyright (C) 2026 Дима Густенёв

All rights reserved. The code and materials of this project may not be
copied, used, modified or distributed without the copyright holder's written
permission. Full terms in the [LICENSE](LICENSE) file.

SPDX-License-Identifier: LicenseRef-Proprietary
