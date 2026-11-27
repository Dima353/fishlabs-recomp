# Port menu

The port's own settings (`cpp/app/port_options.cpp`, menu `cpp/app/port_menu.cpp`, file `settings.cfg`). Every option applies at once, while the game runs; nothing waits for a restart.

## Opening and closing

- The settings live only in each game's own **Options** page (title menu and the in-game pause / station menus: DEEP `bu`, GoF1 `ba`, GoF2 `Main/l`). The page holds four rows and nothing else: **Sound**, **Controls**, **Graphics**, **Screen** (Звук, Управление, Графика, Экран in Russian); the game's own switches moved into those sections.
- A section is a page of that menu, drawn by the game itself: its window and rows (DEEP `bf.a`, GoF2 `a.a`, GoF1 the `av` text rows with `al.c`'s frame), the section's name as the title, one "Label: Value" row per option; the window widens to the longest row (`cpp/app/section_page.cpp` and each game's `*_options.cpp`). The game keeps running, as on its own pages.
- Confirm (A, Enter, a click) on a section opens it; there Confirm or right gives the next value, left the previous; Back (B, Start, Select, Esc, a right click) returns to the section list, Back again leaves the Options page as the game does (saving its own options). One logic for all buttons: [CONTROLS.md](CONTROLS.md). There is no separate hotkey menu (F10 and a held Select were removed).

An option changes on the game thread, inside the game's own key handling, so it may touch the game's objects; what the renderer reads (the canvas, texture packs) is changed on the main thread with the game held (`Game::with_lock`).

## Sections

| Section | Options (the game's own first) |
|--|--|
| Sound | DEEP: Music Low / Medium / High / Off. GoF2: Music, Sound effects (the same levels). GoF1: Music on / off. Then the port's Music volume and Effects volume (the mixer, over the game's levels) |
| Controls | Vibration, Inverted controls (all three), Auto fire (GoF1); Vibration strength Off / Weak / Medium (default) / Strong; Analog steering Off / Low / Normal (default) / High (`steer` in settings.cfg, [CONTROLS.md](CONTROLS.md#analog-steering-stick-and-mouse)). Button icons are not an option: they follow the device last used |
| Graphics | Graphics Enhanced / Original, Texture filtering, Depth haze (not on PSP / 3DS), Texture packs, Antialiasing off / 4x (not on PSP / 3DS), Draw distance |
| Screen | Language, Screen widescreen / portrait, Interface Normal / Medium +30% / Large +50% (widescreen games: a smaller landscape canvas, 640x360 -> 492x277 / 427x240 on 720 lines, fitted to the screen, so menus, HUD and font are larger and 3D keeps its view; GoF2's sky pictures (`h.b()`: nebulae, sun, planet, stars) are drawn at the inverse scale and keep their size; `FL_UI_SIZE=1.3` for checks), Scale, Frame rate |

The game's own options stay the game's: the menu reads their fields and changes them through the game's own page code, one step per call, as a press on that row of the original page would (`Option::current`; DEEP `bu.c()` on rows 0..2 of `ap.a` / `ap.b` / `ap.c`, GoF2 `l.c()` on rows 0..3 of `bh.a` / `bh.b` / `bh.c` / `bh.d`, GoF1 `ba.f()` on rows 0..3 of `ab.a` .. `ab.d`). Their values are not in settings.cfg: leaving the Options page saves them in the game's own record store as the original does (DEEP `cw.b()`, GoF2 `al.b()`, GoF1 `cd.b()`). The port's own vibration switch is no longer in the menu (the game's option governs rumble); a settings.cfg that turned it off is still obeyed. The port's **Vibration strength** (`rumble_strength` in settings.cfg: `off`, `1` weak, `2` medium, `3` strong; default medium) scales both pad motors (`app::set_rumble_strength`, `cpp/app/rumble.cpp`): strong is the old fixed level (~0.6 / ~0.9, far too hard on the Switch's HD Rumble), medium half of it, weak a quarter. It is greyed out while the game's Vibration is off. Changing it, or switching the game's Vibration on, plays a 200 ms buzz at the chosen strength (`app::rumble_test`). DEEP's and GoF2's start prompt "Music on / off" sets the music level itself (DEEP `l`: on → Medium, off → Off), as in the original.

Every option belongs to one of the three sections, so each is reachable from the games' Options pages.

## Applied while the game runs

| Option | How |
|--|--|
| Language | `GameInfo::reload_texts`: the game's own loader reads every text again from the chosen language's JAR (DEEP `e.a(ap.b)`, GoF1 `c.a(c.a)`, GoF2 `do.a(do.a)`); texts a screen copied when it was built (lists made in a constructor) change when that screen is made again |
| Graphics, filtering, haze | flags read every frame (`m3d::Graphics3D`) |
| Texture packs | every texture made so far is kept with its resource name (`jrt/midp.cpp`); the switch replaces or restores them (`TextureM::restore`) |
| Antialiasing | the window always gets a 4x buffer; the option switches `GL_MULTISAMPLE` (GLES: `EXT_multisample_compatibility`). Vita: vitaGL is set up with the value at start, the switch then only works when it started on |
| Draw distance | DEEP `ag.g` / GoF2 `o.a`: the last camera keeps its original far value and is set up again with the new factor (`set_draw_distance_hook`); GoF1: `FigureLayout::far_scale` at draw time, `bz.a(IIII)Z` reads it per call |
| Screen | the canvas is taken again (`canvas_update`, main.cpp), the GameCanvas buffer takes the new size (`Graphics::resize_persistent`), and `GameInfo::canvas_changed` writes it into the statics each game took it into once: DEEP `ap.e` / `ap.f` + `bf.b()` (panels, soft key bar), GoF2 `bh.f` / `bh.g`, GoF1 `ab.b` / `ab.c` + its cameras (`bz` centre and Hor+ angle) and the title picture. The menus' left edge (DEEP `bu.a`, GoF2 `l.a`) is centred again every frame. While the menu is open the game's old frame is not shown at the new size |
| Scale, frame rate, vibration, button icons, volumes | read every frame / on every request |

## Language: always English and Russian

The Language option offers English and Russian. The game runs from one JAR, the English one it is built from; the English text comes from it and the Russian from packs built into the executable. No Russian J2ME edition was released officially, so the packs live in the source tree, in `cpp/lang/<id>/` at their paths inside the JAR; the images with English words (HUD labels, DEEP's font) are drawn from the player's JAR at configure time by `tools/make_ru_art.py` into `<build>/lang/<id>/` (`fl_ru_art`), so no game image is in the repository; `fl_lang_packs` (CMake) turns both into `lang_packs.inc` (`cpp/app/lang_packs.hpp`):

- DEEP: the fan translation (`Deep_3D.jar`): `data/lang/ru/*.lang` and the Cyrillic cells of `data/interface/font_deep_white.png`: only the pixels the fan build changed are kept (`cpp/lang/deep/font_deep_white.overlay.png`), laid over the English JAR's font at configure time. Its `ba.a(char)` glyph table is `cpp/games/deep/deep_glyphs_ru.inc`, read out of the fan build's class file, so no class file is kept.
- GoF2: the fan translation (`Galaxy_on_Fire_2_v1_0_3.jar`): `data/lang/ru/ru.lang`.
- GoF1: the fan translation of a later Symbian build (`ru.lang`), re-indexed by `tools/make_gof1_ru.py` into `cpp/lang/gof1/data/gb.lang` ([gof1/LANGUAGE.md](gof1/LANGUAGE.md)).

A language without the game's text (GoF1 without its pack) still switches the port's own texts and the section rows; the game keeps the text it has.

DEEP's Russian font covers the English text too, so the font and its glyph table always come from the Russian pack (`GameInfo::script_resources`): the language can change without loading the font again.

## The games' Options pages

| Game | Page | Hooks |
|--|--|--|
| DEEP | `bu` page 3 | `bu.<clinit>`: `bu.a[3]` 3 → 4 rows; `bu.c()V` (fire / right): a row opens its section; `bu.b()V` (left): nothing; `bu.e()` (deep_hints.cpp): the game's rows are skipped (`bf.a(String, IIIZZZ)` not drawn while page 3 paints) and the sections drawn with `bf.a(String, x, y, w, selected)` |
| GoF2 | `Main/l` page 3 | `Main/l.<clinit>` 4 → 4 rows; `Main/l.c()V`; `Main/l.b()V`; `Main/l.e()V`: the game's rows skipped, the sections drawn with `a.a(String, x, y, w, selected)` |
| GoF1 | `ba` page 3 | `ba.<clinit>` 4 → 4 rows; `ba.f()V` (fire, left, right); `ba.h()V` draws page 3 itself as the original lays it out, the sections in the four rows. The pause in flight (page 5: Resume, Quit) gets an Options row between them (`ba.<clinit>` 2 → 3 rows, `ba.a()Z`, `ba.h()V`); Back on page 3 then returns to page 5, and in the pause the right soft key goes back as C does (`ay.a(I)V`) |

The rows are written in the language of the game's text, since the game's font has that language's letters.

## PC keyboard and mouse in the games' menus

`cpp/app/menu_input.cpp`. The games report what their menus show: the soft key bar with its labels (DEEP `bf.a(String, String, Z, Z)`, GoF2 `a.b(String, String, Z)`, GoF1 the bar labels drawn by `av`) and every menu row (DEEP `bf.a(String, IIIZZZ)`, GoF2 `a.a(String, IIIZZZ)`, GoF1 the labels `ba` draws at x 10 with `al.c`'s frame on the selected one). Flight draws no soft key bar and no menu rows in any of the three, so "a bar or a row was drawn in the last 0.4 s" means a menu (GoF1's own menus have rows but no bar: there Enter is FIRE).

- **Enter** presses the soft key whose label confirms, on whichever side the screen puts it (GoF2 dialogues: Next on the left, Back on the right; elsewhere OK left, Back right). A label that leaves (Back, No, Cancel, Exit, Resume, Назад, Нет, Отмена, Выход, Продолжить …) never takes Enter; with no confirming label Enter is FIRE. **Esc / Backspace** press the soft key whose label leaves. Beside the labels the bar shows ENTER and ESC accordingly.
- **Space** does nothing in menus; in flight it stays fire. Without a bar every key keeps the game's own binding.
- **Mouse**: a left click on a menu row steps the selection there (up / down presses, 180 ms apart: the games take one press per logic step) and confirms; on the soft key bar it presses that half's soft key; the right button is the back soft key; the wheel steps up / down. In the port menu a click selects a row, a click on the selected row changes it (left half back, right half on), a click outside closes the menu.
- Checks: `FL_KEYS` takes `mN`, a left click at window point (N / 10000, N % 10000).

Not covered yet: screens that draw their rows by other means (GoF1 station screens, map cursors, the name entry keyboard) take no mouse clicks on rows; their soft keys still work by mouse.
