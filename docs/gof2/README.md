# Galaxy on Fire 2

Reference JAR: `galaxyonfi_tiblixfc.jar` (1.0.3, English, 240x320, Mascot Capsule micro3D v3): 154 classes, 1788 methods, 141k instructions. The MIDlet is `Main.GOF2MIDlet`: 19 classes sit in package `Main`, the rest in the default package. The structure of the game (story, systems, stations, items) is documented by the Godot remake `../galaxian2me` (Apache-2.0) and its wiki.

## JARs
- `galaxyonfi_tiblixfc.jar`: English, the one the port is built and checked with.
- `Galaxy_on_Fire_2_v1_0_3.jar`: a Russian translation of the same build. Only `data/lang/ru/ru.lang` (119807 bytes, English: 69599; the English text sits under the same name) and the manifest's vendor differ; every class and every other resource is byte-identical. With `-DFL_LANG_JARS_GOF2=<it>` its text is built into the executable, so the Language option offers English and Russian with either JAR ([../PORT_MENU.md](../PORT_MENU.md)); a JAR next to the game works too.
- `Galaxy_On_Fire_2_240x320-485321-mobiles24.jar` is a JSR-184 (M3G) build and is not used.

## Build
`-DFL_JAR_GOF2=<jar>` adds the `gof2` target (`cpp/games/gof2/`): the classes are translated by `tools/j2cpp` like DEEP's. Without it there is no `gof2` target. `tools/build_all.sh` takes `FL_JAR_GOF2` too. PortMaster: `cpp/dist/portmaster/GOF2.sh` and `gof2/`. Vita title ID `FLJM00003`, name GoF2_j2me, data `ux0:data/GoF2_j2me/` (another GoF2 port for the Vita is installed as `gof2`).

## Status (Windows, checked with snapshots)
- Music prompt, the start logos, the main menu over the 3D fly-by of the system's stations, suns and nebulae, the Load game slots.
- New game: the opening (narration, Keith's and the pirates' lines, the 3D cut scenes), then the fight with the three pirates. Lost fight: "Game over" and "Load the autosave?".
- Skipping the opening (`*` / `#`): Var Hastar's hangar with Keith's ship, the autosave, the story dialogue, the station menu (Hangar, Space Lounge, Map, Missions, Status, Game Options; locked sections answer "Not available"). Checked with both JARs.
- Launch ("Depart" on the right soft key): the launch sequence past the station with the tip box, then flight with the HUD (corner panels, icons), asteroids and Keith's radio lines.
- Widescreen (as DEEP): the main menu, help, the station, Status and Medals, dialogues and tip boxes, the opening fight, flight with the HUD, "Game over". See "Port features" below.
- Loading the autosave from Load game; the station dialogue again.
- The mining tutorial (Gunant Breh: mine 10 tons): the target list (9), the autopilot to the asteroid field. Locking an asteroid needs steering by hand; the scripted runs did not get past it, so trading, the map, jumps and further missions are not reached yet (docs/gof2/PLAYTHROUGH.md).
- Audio: the players are created (the log shows the MIDI tracks); not listened to yet. MIDI needs the SoundFont (`cpp/assets/soundfont`, local) or a `soundfont.sf2` next to the game.
- Switch and Vita build (`tools/build_all.sh`); not run on hardware.

## Scripted checks
`FL_KEYS` timings for the default 144 Hz desktop (the game paces to 72 frames per second there):

| Step | Keys |
|--|--|
| Music on | `2000:-5` |
| New game | `15000:-5` (the menu is up at about 12 s) |
| Skip the opening | `22000:42` |
| Station dialogue | `-6` every 2.5 s from 30 s to 70 s |
| Close the station menu, depart | `76000:-6,78000:-7,80000:-5` |

Each run writes saves to `FL_SAVE_DIR` (`GOF2_3.rms`, `GOF2_C0..8.rms`, `GOF2_Preview_3.rms`).

## Findings
- Resources: `png` files carry the Fishlabs envelope (290 of 295), `mbac`, `mtra` and `bmp` do not (docs/FORMATS.md).
- Package names: `Main/m` and `m` are different classes, so j2cpp keeps the package in mangled type names of game classes (`LMain_m`); library types keep their simple names (`LString`).
- Suns are a `Sprite` of one quarter of the glow with the reference pixel at its corner (`Main/r`), drawn four times with mirror transforms. `Sprite.setTransform` must keep the reference pixel in place (MIDP); without that the four quarters overlapped into a square.
- The opening gives the player 9999999 hull (`ed`, `ak.b(9999999)`) for the cut scenes and sets it back to 200 for the fight (`ak.b(200)`): the fight can be lost.
- The caught `NullPointerException`s are the original's own (traced with `FL_TRACE_THROW=2`, docs/gof2/PLAYTHROUGH.md): faces are put together from `data/interface/faces/<race>_<layer>_<n>.png` (`g.a(byte[])` → `at.a(String, boolean)`); race 11 has only layer 0 in the JAR, so layers 1–3 come back as a null stream, `DataInputStream.available()` throws and `at.a` catches `Exception` and returns no image. This happens in flight (`ay`) and in the message box of "Game over" (`m.d` → `cp`). Another one is `cn.d()` stopping a music player that was never created (the first track), caught inside `cn.d`. A phone does the same; nothing to fix.

## Port features (as DEEP)
- **Widescreen.** Every screen is laid out from `bh.f` / `bh.g` (`Main/n.b()` stores `getWidth()` / `getHeight()` there), like DEEP's `ap.e` / `ap.f`: the soft key bar `a.b` (`bh.g - 17`, labels at 10 and `bh.f - 10`), dialogues and message boxes, menus centred with `bh.f >> 1`, the HUD corners `ag` (`bh.f - width`, `bh.g - height`). The camera `o.a(fov, near, far)` keeps the vertical angle and widens (Hor+). No layout hook was needed; `GameInfo::widescreen` is on, and the port menu offers Widescreen / Portrait (from the next start). The bottom HUD corners are small arcs in both portrait and landscape (the original draws them so until the secondary weapon and the other icons appear).
- **Integer scaling.** The shared front end (canvas per screen as DEEP: Switch 640x360, Vita 480x272, docs/deep/WIDESCREEN.md).
- **Languages.** English (`galaxyonfi_tiblixfc.jar`) and Russian (`Galaxy_on_Fire_2_v1_0_3.jar`); checked on the menus, help, station, status, dialogues and tips in both.
- **Button hints** (`gof2_hints.cpp`, hooks in `hooks.txt`): `a.b(String, String, boolean)` (every soft key bar goes through it) pads the labels with spaces and draws the cap of the bound input beside each; `do.a(int)` (the text table) names the bound input for a quoted digit in any language ("Press '9'", "нажми «5»", 5 is fire), for "key 3" in tip 306, and on the Help → Controls page (text 22: "5: Select, Fire" → "A: Select, Fire"; its last line, "Softkey right: Action menu", gets the key that opens the action menu, bit 16384 = the left soft key). Text 853 ("2, 4, 6 and 8") is left as it is.
- **Text input.** The game has none (no `TextBox` / `TextField`, the pilot is Keith): no system keyboard.
- **Vibration.** `bh.a(int)` calls `Display.vibrate` when the game's own option is on (`bh.c`); the shared `rumble_request` takes it, with the port's Vibration option on top.
- **Graphics.** Texture filtering, MSAA, texture packs as DEEP. Depth haze: kept. It only switches on when a sky figure (eye-centred, its own flush) is drawn and takes the colour of that sky, so in space distant stations sink into the dark backdrop instead of a fog colour; on the menu fly-by the difference to the original look is small.
- **Draw distance.** `o.a(III)V` scales far (port option Draw distance).
- **60 FPS.** docs/gof2/TIMING.md.
