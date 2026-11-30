# RallyMaster Pro: можно ли портировать

Оценка от 2026-11-29. Ветка `claude/rallymaster-e063de`, ничего не закоммичено.
Декомпиляция: `reference/rally/fishlabs/` (176) и `reference/rally/240x320/` (240), обе папки исключены через `reference/rally/.gitignore`.

## Итог
**Портировать стоит, и это самая дешёвая из четырёх игр.** Тот же Mascot Capsule micro3D v3, тот же MIDP 2.0 / CLDC 1.1, те же форматы (MBAC v5, MTRA v5, BMP-текстуры, MIDI, WAV). j2cpp транслирует весь JAR без единой ошибки. Не хватает 27 мелких библиотечных методов и 6 классов-заглушек в `jrt`. Основная работа — это не движок, а обвязка игры (управление, широкий экран, подсказки кнопок, меню порта), как у DEEP и GoF1.

**За основу берём `rally_master_pro_240x320-113481.jar`**: код тот же, но вся 2D-графика крупнее (interface240), и это тот же класс экранов, что у GoF1 240x320.

## 1. Сравнение двух JAR

| | `fishlabs-rally-master-pro.jar` | `rally_master_pro_240x320-113481.jar` |
|---|---|---|
| MIDlet-Version | 1.0.1 | 1.0.1 |
| MIDlet-1 | `Main.MainMIDlet` | то же |
| Профиль | MIDP-2.0, CLDC-1.1 | то же |
| Классы | 219 | 219, имена те же |
| Записи в JAR | 775 | 775 |
| Ресурсы, байт | 1 647 963 | 1 666 132 |
| 2D-графика | `data/interface/interface176/` | `data/interface/interface240/` |
| 3D, треки, звук, тексты | одинаковые (`data/v3/`, `data/sound/`, `.lang`) | |

Разница в коде: 23 класса отличаются строками путей `interface176` ↔ `interface240`. Без учёта путей отличаются только 9 классов (`ao bl bm bv cd cj et fr gp`, около 1100 строк javap): это координаты и размеры элементов HUD и меню (`bipush 10`→`16`, `iconst_2`→`3` и т. п.). Логика, физика и рендер одинаковые.

Холст не зашит: `fu` (GameCanvas) после `setFullScreenMode` берёт `getWidth()/getHeight()` в `en.x` и т. д. Значит, обе сборки работают на любом холсте, а размер задаёт только набор картинок интерфейса.

Языки: код (`en`) знает 9 банков текста: `/data/{de,gb,es,fr,it,cz,ru,pl,pt}.lang`, но в обоих JAR есть только `data/gb.lang`, то есть сборка только английская. Ещё 5 файлов `Connected/data/*.lang` относятся к онлайн-модулю. **Русский предусмотрен кодом** (`/data/ru.lang`): для перевода нужен файл в том же формате и кириллица в шрифте. Шрифт растровый, `drawString` вызывается один раз, для «RESUME» в `gc`.

## 2. Движок и API

| | RallyMaster Pro | Наши игры | Есть в engine/jrt |
|---|---|---|---|
| 3D | Mascot Capsule micro3D v3: `Figure`, `Texture`, `ActionTable`, `FigureLayout`, `AffineTrans`, `Effect3D`, `Light`, `Graphics3D.renderFigure / renderPrimitives / bind / flush / release`, `Figure.setPosture` | то же (DEEP, GoF1, GoF2) | да, всё, включая `renderPrimitives` и `setPosture` |
| M3G / JSR-184 | нет | нет | — |
| Свой софтверный 3D | нет | — | — |
| 2D | GameCanvas, `flushGraphics`, Image/Graphics | то же | да, кроме мелочей ниже |
| Звук | `Manager.createPlayer(InputStream, type)`: `audio/midi` (4 файла), `audio/x-wav` (20 клипов, PCM 8 бит 8 кГц моно), `VolumeControl`, `PlayerListener` | то же | да (TinySoundFont, mixer: 8/16-бит PCM) |
| Сохранения | RecordStore | то же | да |
| Сеть | `HttpConnection` → `http://flabso.fishlabs.net/flabsoOnRailsVIR.php` (онлайн-таблица «Connected») | нет сети | `Connector.open` уже есть без сети; нужны 3 интерфейса-заглушки |

Форматы ресурсов (проверено по всем файлам JAR):
- `.mbac` 264 файла, `.mtra` 25 и `.bmp` 5 (текстуры) хранятся **перемешанными**: `eq.a(String)` читает файл и меняет местами первые N байт с последними (N = 10+len%10 / 50+len%20 / 80+len%20 / 100+len%50 по длине), потом отдаёт их в `Figure(byte[])` / `Texture(byte[],bool)` / `Image.createImage`. После перестановки все 264 MBAC имеют заголовок `MB` v5, все MTRA `MT` v5, BMP `BM`. Это делает переведённый код игры, движку менять ничего не надо. Наш `model.cpp` понимает MBAC/MTRA v2–v5.
- PNG: 117 из 120 перемешаны так же, 3 лежат как есть.
- `.w3t` (2 трека), `.w3p` (84 части трассы), `.lang`: свои форматы FishLabs, читаются кодом игры через DataInputStream, трансляция покрывает их сама. Отдельный декодер на C++ нужен только для инструментов (например, для перевода `.lang`).
- MIDI и WAV не перемешаны.

## 3. Пробный прогон j2cpp

`py -I tools/j2cpp/gen.py <jar> build/rally_probe/gen --namespace rally`:
`219 classes, 1552 methods, 89133 instructions`, код 0, предупреждений нет. Для сравнения: DEEP 103k, GoF1 67k, GoF2 141k инструкций.

Не транслируется ничего, но в `jrt` нет следующих членов, на которые ссылается игра (`tools/j2cpp/libsig.py`, сверено с `cpp/engine/jrt`):

- `java.io.DataInputStream`: `readFloat`, `readFully([B)`, `readUnsignedByte`, `readUnsignedShort`, `read([B)`, `skipBytes`;
- `java.io.DataOutputStream.writeFloat`;
- `java.lang.Math`: `abs(F)`, `abs(J)`, `max(FF)`, `max(JJ)`, `min(FF)`;
- `java.lang.Runtime`: `getRuntime`, `freeMemory` (класса нет);
- `java.util.Calendar.getInstance / getTime`, `java.util.Date.getTime` (классов нет);
- `java.util.Random(long)`, `Random.nextFloat`;
- `java.util.Vector.capacity / trimToSize`;
- `Graphics.drawString`, `fillRoundRect`, `getClipX/Y/Width/Height`;
- классы-интерфейсы `javax.microedition.io.ContentConnection / InputConnection / OutputConnection` (без сети, только чтобы онлайн-меню упало в свою ветку ошибки).

Всего около 150–250 строк в `lib.hpp / lang.cpp / midp.cpp`, и всё это стандартная Java-семантика (float в DataStream — `floatToIntBits`, `Random(long)` и `nextFloat` по LCG). Для DEEP/GoF это аддитивные изменения: существующие объявления не меняются.

Компиляцию сгенерированного кода против `jrt` я не проверял: запуск g++ в WSL был отклонён. Это первый шаг, когда игра попадёт в CMake.

## 4. Что придётся добавить

1. **jrt**: недостающие члены из списка выше.
2. **CMake**: `FL_JAR_RALLY`, `fl_translate(rally …)`, `fl_add_game(rally "Rally Master Pro" …)` по образцу gof1, `fl_lang_packs` при появлении языков, `ci_fetch_jars.py / find_jars.py`.
3. **`cpp/games/rally/`**: `rally_jrt.cpp` (create_game, холст, depth), `rally_controls.cpp` (руль: стрелки → аналог стика / триггеры газ-тормоз через хуки, как `deep_controls` / `steer.hpp`), `rally_hints.cpp` (soft-кнопки), `rally_options.cpp` (меню порта), `hooks.txt`. У DEEP/GoF1/GoF2 это 840–1240 строк и 23–31 хук; здесь, скорее всего, столько же.
4. **Широкий экран**: игра берёт размер холста из `getWidth/getHeight`, но HUD нарисован под 240x320 (9 классов с координатами). Нужны хуки на камеру (Hor+, как `wide_angle` у GoF1) и, возможно, на раскладку HUD.
5. **Глубина**: гоночная трасса из сотен MBAC-частей с длинными полигонами дороги — тот же случай, что станции DEEP/GoF2. Почти наверняка понадобится `Graphics3D::frame_depth`.
6. **Онлайн «Connected»**: убедиться, что меню без сети не зависает; при необходимости скрыть пункт хуком.
7. **Русский (по желанию)**: `ru.lang` в формате игры, кириллица в растровом шрифте, упаковка как у `fl_lang_packs`.
8. **Документация**: `docs/rally/README.md`, CLASS_MAP, ROADMAP; запись в `tools/export_public.py`, когда дойдёт до публичной копии.

## 5. Оценка объёма

| Этап | Объём |
|---|---|
| jrt-дыры + CMake + первый запуск до меню | 1 сессия |
| Гонка проходится: управление, тик, звук, сохранения, без падений | 1–2 сессии |
| Широкий экран, depth, аналоговый руль, подсказки, меню порта | 2–3 сессии |
| Сборки на всех платформах (уже настроены) + проверка пользователем | 1 сессия + железо |
| Русский перевод (если нужен) | отдельно, 1–2 сессии |

Грубо 5–7 сессий до состояния «как GoF1». Это меньше любой из трёх уже портированных игр: движок общий, а сам код меньше DEEP.

## 6. Риски

- **Тайминг физики.** Главный цикл `fu` спит всего 2 мс, шаг, скорее всего, считается от `System.currentTimeMillis`. Если физика зависит от длины кадра, на 60 FPS машина может ехать иначе, чем на телефоне. Нужно прочитать цикл в байткоде до правок.
- **Порядок отрисовки** длинной дороги и откосов (см. п. 4.5).
- **Утечки по циклам ссылок** (`jrt` считает ссылки без сборки циклов). На треке с сотнями объектов и повторами (`replay/`) память может расти между гонками; проверить на Vita/PSP/3DS.
- **Производительность на PSP/3DS**: сотни MBAC на трек против станций GoF. Может понадобиться дальность прорисовки как у DEEP (`ag.g`).
- **Мини-игры** (3 штуки, `minigame*`) и replay — отдельные экраны со своим вводом; хуки ввода придётся писать и для них.
- **Только английский** в JAR: без своего перевода других языков не будет.

## 7. Рекомендация

Портировать, начиная с `rally_master_pro_240x320-113481.jar`. Версию 176 держать только для сверки: код тот же, кроме раскладки HUD. Первый шаг: закрыть 27 членов `jrt`, подключить `FL_JAR_RALLY` в CMake и собрать Windows-версию до главного меню.
