# Galaxy on Fire 1: languages

GoF1 1.1.2 reads all its text from `data/gb.lang`. Every J2ME build found next to the game is English:

| JAR | `data/*.lang` | Strings |
|--|--|--|
| `galaxy_on_fire_3d_240x320.jar` (the port's build) | `gb.lang`, 27 348 bytes | 539 |
| `galaxy_on_fire_128x160-127978.jar` | the same file | 539 |
| `galaxy_on_fire_3d_176x220.jar`, `galaxy_on_fire_208x208multiscreen.jar`, `Galaxy_On_Fire_Multiscreen-424878-mobiles24.jar` (1.2.9) | `gb.lang`, 28 082 bytes (adds "About", "Auto gas") | 556 |

None of them has a Cyrillic letter. So the Russian text comes from elsewhere: the fan translation (`ru.lang`) of a later Symbian build; there was no official Russian edition. The port has two languages, English from the JAR and Russian from a language pack.

## The file format

The text is loaded by `c.a(int lang)`, which `ap` calls with `ab.a` (1, set in `ab.<clinit>`). The method opens `/data/de.lang`, `gb`, `es`, `fr`, `it`, `cz`, `ru`, `pl` or `pt` by that index (1 is `gb`; the code still has a slot for `ru.lang`, but no build ships one). It then reads exactly `c.a[].length` (539) strings with `DataInputStream.readUTF()`, and `c.a(int)` returns string *n*. So a `.lang` file is a list of strings, each a big-endian 16-bit length followed by modified UTF-8 bytes. There is no header or index table, so the strings are addressed only by their position.

The Symbian `ru.lang` (63 703 bytes) has the same format, with 675 strings in UTF-8.

## Matching the Symbian file to 1.1.2

The Symbian file is a later edition (2005–2010). It adds Survival and Quick game, touch and accelerometer controls, the lite version ("Купить полную версию", "End of lite version", "Get it now"), audio settings, high scores and ranks. It also drops some strings, so its indices differ from `gb.lang`.

`tools/make_gof1_ru.py` takes each `gb.lang` index from a table of runs: from English index *g*, *n* strings come from Russian index *r*. The table came from an automatic alignment (string lengths, line breaks, numbers, Latin names) and was then checked line by line against the English text:

| English (gb.lang) | Russian (Symbian) | What |
|--|--|--|
| 0–4 | 0–4 | Start new game .. Help |
| 5 | 6 | Exit (Symbian 5 is "Инфо", a menu entry 1.1.2 lacks) |
| 6 | 564 | Music (Symbian 7 is "Звук", sound; 564 "Музыка" is the later sound menu's) |
| 8–22 | 8–22 | Language .. Credits |
| 23 | 558, 560, 561, 19, 562 | Help → Controls labels: the Symbian file keeps them in English; they are joined from its control names (fire, change weapon, boost, pause, change camera) |
| 25–85 | 24–84 | copyright .. Flight costs |
| 86 | 73 | OK |
| 87–204 | 85–202 | Planet .. the tutorial up to "Use the 1 button …" (Symbian: "the weapon change button") |
| 205–210 | 204–209 | tutorial: allies .. inverted steering |
| 211 | 203 | tutorial: auto fire (Symbian 210, missiles, has no 1.1.2 string) |
| 212–520 | 211–519 | the end of the tutorial, the story, missions, ranks, clients, their lines |
| 521 | 578 | "The RED button is for shooting!" → "Большая кнопка предназначена для стрельбы!" |
| 522–538 | 520–536 | client complaints, the help pages |

### Strings that stay English

| Index | English | Why |
|--|--|--|
| 7 | Vibration | the Symbian build has no vibration option |
| 24 | `7\n1\n3\nC, Back\n*, 0, #` | the key column of Help → Controls; the port replaces it with the bound buttons anyway (`gof1_hints.cpp`) |

### Quirks of the translation, kept as they are

- 456 "Wanted" and 460 "Escort" are lower case fragments ("преступника", "охранение конвоя"): the Symbian build builds mission titles from them.
- The tutorial names Symbian buttons generically ("кнопку смены оружия", "кнопки Boost (ускорение)"), not phone digits.
- The Symbian help pages say "ты" where the story says "Вы".

### Terms brought in line with GoF2

The fan text names some things differently from GoF2's Russian. `make_gof1_ru.py` fixes them after
the mapping (`FIXES`, `WORD_FIXES`; `--fix` applies them to a built `gb.lang` in place, idempotent):

| Was | Now | Where |
|--|--|--|
| Кит | Кейт | the hero's name, 11 lines; the status page's literal "Keith Maxwell" (`bc.a()`) becomes "Кейт Максвелл" in Russian (`gof1_hints.cpp`) |
| Фрахт, фрахта, ФРАХТ | Груз, груза, ГРУЗ | the hangar tab, the cargo tips |
| кредитки, кредиток | кредиты, кредитов | the currency |
| Кредитки (22, the authors' list) | Авторы | main menu |
| Параметры | Настройки | main menu |
| Результат игры сохранён / загружен | Игра сохранена / загружена | save, load |
| С. поле | Щит | the hangar's shield column |
| Поломка, Бронирование, Эл-роника | Повреждение, Броня, Электроника | ship stats, cargo |
| "Предметы, который", "в наличие" | "которые", "в наличии" | typos |

Kept as they are: Терранец / Нивелианец (GoF2: Терран / Нивелиан), Дальше (GoF2: Вперед), the
ship and goods names.

## The language pack

The pack is a translation of the game's text, so it is not in git. The player makes it from files they own:

```
python -I tools/make_gof1_ru.py <galaxy_on_fire_3d.jar> <Symbian ru.lang>
```

The script writes `cpp/lang/gof1/data/gb.lang` (kept in the source tree, like DEEP's and GoF2's Russian), a `gb.lang` with the same 539 indices. It stops if the JAR's `gb.lang` does not have 539 strings or the Russian file is not the 675-string one. If that file exists when CMake configures, `fl_lang_packs` (`cpp/CMakeLists.txt`) turns it into `lang_packs.inc` in the generated sources, like DEEP's and GoF2's Russian. `gof1_language.cpp` then registers it through `GameInfo::language_packs`, an in-memory JAR (`deep::Jar::add`) that holds `data/gb.lang`.

`languages_init` (`cpp/app/language.cpp`) treats a pack like another JAR: it detects its language from the text (Cyrillic → `ru`). A real JAR of the same language would win over the pack. The language is the port setting "Language"; its default is the system language. The game reads `data/gb.lang` (in `GameInfo::lang_resources`) from the chosen language's JAR. Any other resource with that prefix that the pack lacks comes from the game's JAR (`midlet_game.cpp`). Without the pack the port builds and runs in English only.

## Cyrillic letters in the font

The game font is `av`. On 240-wide and larger screens it uses `data/interface/fonts/font700_eu.png` (blue) and `font700_eu_1.png` (yellow, the highlighted entries). Each is a grid of 16 × 10 cells, 16 pixels each. A glyph is drawn from cell *character − 32*, with widths from the static `byte[160]` `av.a` set in `av.a()`. `av.a(String)` maps the accented Latin letters it knows to the codes 128..191 and drops every other character above 127. So the original font has no Cyrillic, and Russian text came out empty.

`gof1_language.cpp` hooks two methods:
- `av.a()`: after the original loads the font, both images get five more rows of cells holding the 66 Cyrillic letters (А..я, Ё, ё), and the width table grows by 66 entries.
- `av.a(String)`: a Cyrillic letter becomes the code 192 + its index (glyph 160 + index). The rest of the string goes through the original method, so the accented letters and ©, ®, ™ still work. The typographic dash (–, —) becomes `-` and the ellipsis (…) becomes `...`, because the font has neither.

The letters are drawn by the port in the font's own style rather than taken from GoF2 or DEEP: those fonts have a different pixel style and size. They follow the font's metrics:
- capitals are 5 × 7 on cell rows 3–9;
- lower case sits on rows 5–9, with ascenders on row 3 and a descender on row 10;
- accents (Й, й) are on row 1, like the font's Ë;
- the advance is the width plus one pixel, as in the original table (A: 5 + 1);
- each pixel row takes the colour the original glyphs use on that row (dark edge, light middle row), read from the image, so the blue and yellow fonts both match.

Letters shaped like Latin ones copy those cells (А В Е К М Н О Р С Т Х, а е о р с у х), and Ё / ё copy Ë / ë. Д, Ц, Щ (and д, ц, щ) use the descender row. Щ / щ are one pixel wider.

The port menu uses the same extended image (`gof1_menu_font`), so the settings menu is in Russian with the game's font as well.

The small font (`font500_eu*.png`, 8-pixel cells) is used only on 128-pixel-wide screens, which the port never has. It gets no Cyrillic, so there the hook drops Cyrillic letters, as the original does.

## Checked on Windows

- The main menu, the story screens, and the hangar dialogue in Russian at 640 × 360.
- The settings menu.
- Long lines wrap in the dialogue boxes, because the width table covers the new glyphs.
