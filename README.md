# fishlabs-recomp

[![Build](https://github.com/Dima353/fishlabs-recomp/actions/workflows/build.yml/badge.svg)](https://github.com/Dima353/fishlabs-recomp/actions/workflows/build.yml)

<p align="center"><img src="docs/screenshots/fishlabs-logo.png" width="200"></p>

## Intro

Native C++17 ports of four Fishlabs J2ME games, recompiled from the original bytecode: **Deep 3D Submarine Odyssey**, **Galaxy on Fire**, **Galaxy on Fire 2** and **RallyMaster Pro**. The game logic is translated from your own `.jar` into C++ when you build (`tools/j2cpp`), runs on the original tick and draws the Mascot Capsule (micro3D) scenes with OpenGL, sceGu or citro3d at the screen's resolution. The port reads every resource (models, textures, text, music) straight from the `.jar`, which is not included.

| Platform | Files | Guide |
|--|--|--|
| Windows x64 | `deep.exe`, `gof1.exe`, `gof2.exe`, `rally.exe` | [docs/build/windows.md](docs/build/windows.md) |
| Linux x64 and Steam Deck | `deep-linux-x86_64`, `gof1-…`, `gof2-…`, `rally-…` | [docs/build/linux.md](docs/build/linux.md) |
| Nintendo Switch | `deep.nro`, `gof1.nro`, `gof2.nro`, `rally.nro` | [docs/build/switch.md](docs/build/switch.md) |
| PlayStation Vita | `deep.vpk`, `gof1.vpk`, `gof2.vpk`, `rally.vpk` | [docs/build/vita.md](docs/build/vita.md) |
| PlayStation Portable | `PSP/GAME/DEEP/EBOOT.PBP`, `GOF1`, `GOF2`, `RALLY` | [docs/build/psp.md](docs/build/psp.md) |
| Nintendo 3DS | `deep.3dsx` / `deep.cia`, `gof1…`, `gof2…`, `rally…` | [docs/build/3ds.md](docs/build/3ds.md) |
| PortMaster (ARM64 handhelds) | `deep-portmaster.zip`, `gof1-…`, `gof2-…`, `rally-…` | [docs/build/portmaster.md](docs/build/portmaster.md) |

## Game files

The port needs **one English JAR per game**, the **Mascot Capsule (micro3D) edition** for Sony Ericsson phones, under a fixed name. The port is built from it, and the build carries it inside the program: nothing has to be copied next to the game.

| Game | Program | JAR name | Version, `MIDlet-1` class |
|--|--|--|--|
| Deep 3D Submarine Odyssey | `deep` | `deep_submarine_odyssey.jar` | 1.0.3, `DeepMIDlet` |
| Galaxy on Fire | `gof1` | `galaxy_on_fire_3d.jar` | 1.1.2, `GOFMIDlet` |
| Galaxy on Fire 2 | `gof2` | `galaxy_on_fire_2.jar` | 1.0.3, `Main.GOF2MIDlet` |
| RallyMaster Pro | `rally` | `rally_master_pro.jar` | 1.0.1, `Main.MainMIDlet` (the full 240x320 release, Russian) |
| RallyMaster Pro, English text (optional, build time) | `rally` | `rally_master_pro_connected.jar` | 1.0.1, the 240x320 "Connected" release |
| RallyMaster Pro, Russian co-driver and the HD texture pack (optional, build time) | `rally` | `rally_dirt3_hd.jar` | the "DIRT 3 mobile" HD mod (evrih), see [RallyMaster Pro: DiRT 3 HD](#rallymaster-pro-dirt-3-hd) |

**Russian is built into the port.** No Russian J2ME edition was released officially: all Russian texts are fan translations and live in the source tree (`cpp/lang/`). Galaxy on Fire's is the fan translation of a later Symbian build, re-indexed to the J2ME text by `tools/make_gof1_ru.py`. Choose the language in the port settings; a Russian JAR is not needed.

RallyMaster Pro is the other way round: the full 240x320 release with all 18 tracks is Russian, and the English text comes from the shorter "Connected" release (2 tracks, the same texts in the same order). With `rally_master_pro_connected.jar` in the JAR folder at build time both languages are built in; without it the game is Russian only.

### Checked JAR files

Rename (or copy) the file to the name in the first table. The original names are the ones these JARs are usually found under.

| Rename to | Original file | Size, bytes | MD5 | 3D |
|--|--|--|--|--|
| `deep_submarine_odyssey.jar` | `deep_submarine_odyssey.jar` | 603 187 | `28d550c1308408c29930901845026a5c` | 75 `.mbac` |
| `galaxy_on_fire_3d.jar` | `galaxy_on_fire_3d_240x320.jar` | 520 904 | `1869a7516f40859dd2206bb2deca2d76` | 46 `.mbac` |
| `galaxy_on_fire_3d.jar` | `galaxy_on_fire_128x160-127978.jar` (same classes) | 520 481 | `70eaa5db3e528d9043bd10fb73ac3c94` | 46 `.mbac` |
| `galaxy_on_fire_2.jar` | `galaxyonfi_tiblixfc.jar` | 1 431 301 | `2aa3dc73a6b3ba5c1d308d6727fb5ead` | 221 `.mbac` |
| `rally_master_pro.jar` | `Rally240x320.jar` | 1 184 624 | `bb67a49dcd81210a843862850f584da1` | 264 `.mbac` |
| `rally_master_pro_connected.jar` | `rally_master_pro_240x320-113481.jar` (English text only) | 1 177 686 | `49c33c74ae89b866e9cecd6dfae996d0` | 264 `.mbac` |
| `rally_dirt3_hd.jar` | `DiRT3_HD_240x320noks60.jar` (sounds and textures only) | 5 896 247 | `177925a33391e113cd28107fb355dbe0` | 232 `.aem` |

The Russian fan builds were the source of the built-in Russian and are not needed. They are the same builds, so renamed they also run (with Russian as the JAR's own text): `Deep_3D.jar` (623 316 bytes, MD5 `e7a13697ba8da5737126022581c92348`), `Galaxy_on_Fire_2_v1_0_3.jar` (1 438 878 bytes, MD5 `efb85344ed721fd59a5ff6b1933d8726`).

These do **not** work (the port shows "JSR-184 (M3G) edition" and stops):

| Game | File | Size, bytes | MD5 | Version | 3D |
|--|--|--|--|--|--|
| Galaxy on Fire | `galaxy_on_fire_3d_176x220.jar`, `galaxy_on_fire_208x208multiscreen.jar` (one file) | 303 380 | `0507d5654092ae2f03eabf70f55b7f57` | 1.2.9 | 26 `.m3g` |
| Galaxy on Fire | `Galaxy_On_Fire_Multiscreen-424878-mobiles24.jar` | 333 879 | `1818b951f5808f861524aea768908d6c` | 1.2.9 | 26 `.m3g` |
| Galaxy on Fire 2 | `Galaxy_On_Fire_2_240x320-485321-mobiles24.jar` (0.7 MB) | 706 839 | `437841e6b7335a37ab2c1aabc3f8207d` | 1.0.3 | 115 `.m3g` |
| RallyMaster Pro | `fishlabs-rally-master-pro.jar` (Connected 176x208: other classes) | 1 159 144 | `883639c9492e5faeaa89326b4b6e2f0a` | 1.0.1 | 264 `.mbac` |
| RallyMaster Pro | `Rally176x220.jar`, `Rally128x160.jar` (full 176 / 128: other classes) | 1 165 875 / 1 154 117 | `f0eb5caa187416e900d6025c4809a5e3` / `e99dcebba4e1cab8bc16896a23e51819` | 1.0.1 | 264 `.mbac` |
| RallyMaster Pro | `Rally240x320nokia.jar`, `rally_master_pro_touch_hd.jar` (own `.aem` 3D) | 973 317 / 1 487 595 | `03239ae9202f5c9809b435f4378ff34f` / `fd160b310206db65dd5acc8976d7271a` | 1.0.1 | 232 `.aem` |

A JAR not in the table is fine when its manifest names the same MIDlet class, its version matches and it holds `.mbac` files (not `.m3g`). `tools/find_jars.py` finds them by their manifest, whatever their names, and copies them under the right names:

```powershell
python -I tools/find_jars.py D:\downloads --copy D:\jars
```

A JAR next to the game (or given on the command line) replaces the built-in one, but only the same build will do: the game code and the port's own texts and art come from the JAR of the build. The port checks the file it finds: an M3G edition or another build of the game (other classes than the ones the port was translated from) is refused with a message, and a JAR of the game left under another name gets a message saying what to rename it to.

## Installation

- You **must** own the original J2ME game. There are **no prebuilt releases**: the game logic is translated from your `.jar` while you build, so a build holds the game's code and is not shared. Build the port yourself (below), it takes a few commands.
- Copy the program to the device. The JAR is built in; the data folder below is made for saves and `settings.cfg` (a JAR of the same build put there replaces the built-in one):

| Platform | Data folder: saves, `settings.cfg`, optional JAR |
|--|--|
| Windows, Linux | next to the program, or pass a folder or a `.jar` on the command line |
| Steam Deck | any folder, e.g. `~/Games/fishlabs/`; add the program to Steam as a non-Steam game |
| Switch | `sdmc:/switch/deep/`, `…/gof1/`, `…/gof2/`, `…/rally/` (the `.nro` anywhere under `sdmc:/switch/`) |
| PlayStation Vita | `ux0:data/Deep_j2me/`, `GoF1_j2me/`, `GoF2_j2me/`, `Rally_j2me/` (needs `ur0:data/libshacccg.suprx`) |
| PlayStation Portable | next to `EBOOT.PBP` in `PSP/GAME/DEEP/`, `GOF1/`, `GOF2/`, `RALLY/` (custom firmware) |
| 3DS | `sdmc:/3ds/deep/`, `…/gof1/`, `…/gof2/`, `…/rally/` (the `.3dsx` and the `.cia` use the same folder) |
| PortMaster | `ports/deep/`, `ports/gof1/`, `ports/gof2/`, `ports/rally/` |

- Optional: [GeneralUser GS](https://schristiancollins.com/generaluser.php) (`GeneralUser-GS.sf2`) or any `soundfont.sf2` in the same folder replaces the built-in music subset (Windows, Linux, Switch, Vita, PortMaster).

On consoles the log goes to `log.txt` in the same folder.

## Screenshots

<p align="center">
<img src="docs/screenshots/deep-menu.png" width="49%">
<img src="docs/screenshots/gof1-menu.png" width="49%">
<img src="docs/screenshots/gof2-menu.png" width="49%">
<img src="docs/screenshots/rally-menu.png" width="49%">
</p>

<p align="center">
<img src="docs/screenshots/rally-race.png" width="98%"><br>
<sub>RallyMaster Pro at 1280x720 with the DiRT 3 HD texture pack</sub>
</p>

## Improvements

- Native screen resolution: widescreen or portrait layout, integer or fit scaling
- 60 FPS or the original frame rate; the game logic stays on the original ticks
- 3D drawn with a depth buffer: no holes or parts swapping in the stations and ships as the phone's polygon sorting had
- Linear texture filtering with clean colour-key edges, MSAA, longer draw distance, depth haze under water (DEEP)
- Texture packs: the 3D models' textures replaced by your own PNGs at any resolution
- Gamepad and analog stick support, a camera that orbits the ship on the right stick, analog steering and trigger gas in RallyMaster Pro, one logic for menus in all four games, button icons for keyboard, Xbox, Nintendo and PlayStation pads
- Rumble with selectable strength
- Music through a SoundFont (a built-in GeneralUser GS subset, or your own `.sf2`), separate music and effects volume
- Russian language built in, from the fan translations of the games
- RallyMaster Pro: English and Russian in one program, the DiRT 3 HD mod's Russian co-driver voice and HD track and sky textures (optional)
- Platform specific:
  - PlayStation Vita: 960x544 at 60 FPS; the rear (or front) touch panel as L2 / R2 / L3 / R3
  - Switch, PortMaster: native resolution of the device

## Port settings

In each game's own **Options** page (title menu, pause menu, station menu): the page holds four rows, **Sound**, **Controls**, **Graphics** and **Screen**, each opening its section as a page of the game's own menu (the game's own music, vibration and inverted controls are in Sound and Controls); Back returns to the list. settings are saved to `settings.cfg` at once, and every one applies at once, without a restart ([docs/PORT_MENU.md](docs/PORT_MENU.md)).

- Sound: the game's music (and GoF2's sound) level, music and effects volume; RallyMaster Pro: co-driver voice (original English or DiRT 3 HD Russian)
- Controls: the game's vibration, inverted controls (GoF1: auto fire); vibration strength Off / Weak / Medium (default) / Strong, with a test buzz on change; button icons follow the device last used
- Graphics: original look, texture filtering, depth haze, texture packs, MSAA, draw distance
- Screen: language (English from the JAR, Russian built in), widescreen or portrait, scale (integer or fit), frame rate

The port's own texts (these settings, error messages) are in English and Russian and follow the game's language, or the system's before a JAR is found.

### Texture packs

The 3D models' textures can be replaced with your own pictures at any resolution:

- Put a PNG named after the game's texture into a `textures` folder inside the game's data folder (the folder of saves and `settings.cfg`, see Installation): for example `sdmc:/switch/gof2/textures/ships.png` replaces `data/textures/ships.bmp` from the JAR. The names are the `.bmp` files under `data/textures/` in the game's JAR.
- Transparent pixels (alpha under 128) stay see-through, as the colour key of the original texture.
- **Graphics → Texture packs** turns them on and off at once, without a restart; the log names every pack picture it loaded (`texture pack: ...`).
- Only the textures of 3D models are replaced; interface pictures (HUD, menus, fonts) are not.

### RallyMaster Pro: DiRT 3 HD

"DIRT 3 mobile" (`DiRT3_HD_240x320noks60.jar`) is a fan mod by evrih of RallyMaster Pro's Nokia build: a Russian co-driver, 512x512 track and sky textures, other 3D models. The Nokia build draws with its own engine, so the port does not run it, but takes two things from it when `rally_dirt3_hd.jar` lies in the JAR folder at build time:

- **Sounds** (built into `rally`): the 20 sound effects, with the co-driver's calls in Russian. **Sound → Co-driver voice** switches between them and the original English ones while the game runs (DiRT 3 HD is the default).
- **Textures** (a separate pack, `rally-hd-textures.zip`): the summer track atlas `textur01`, the winter one `textur02` and the sky `skybox`, redrawn by `tools/make_rally_hd.py` into the layout of the Mascot atlases. Where the mod's picture does not match the original (moved trees, the car's shadow, night cells) the original part is kept. The car textures, the MP3 music, night and the mod's own models are not used.

To install the textures, unpack `rally-hd-textures.zip` into the game's data folder, so that the pictures lie in a `textures` folder there:

| Platform | Texture folder |
|--|--|
| Windows, Linux | `textures\` next to `rally.exe` / the AppImage |
| Switch | `sdmc:/switch/rally/textures/` |
| PlayStation Vita | `ux0:data/Rally_j2me/textures/` |
| PlayStation Portable | `PSP/GAME/RALLY/textures/` |
| 3DS | `sdmc:/3ds/rally/textures/` |
| PortMaster | `ports/rally/textures/` |

**Graphics → Texture packs** turns them on and off. Without the folder the game has its original 128x128 textures. On the PSP and 3DS the 512x512 pictures cost memory and loading time; leave them out there if the game runs short.

The pack is made at build time from your two JARs (`<build>/rally_hd/port/textures/`); `tools/package_release.py` zips it as `rally-hd-textures.zip`. Like the builds, it is made from game files and is not to be shared.

## Controls

One logic in all four games ([docs/CONTROLS.md](docs/CONTROLS.md)): on every menu, dialogue and message box A (Enter, a click) confirms and B, Start, Select (Esc, a right click) go back, whichever soft key the screen labels so; the button that opened a menu closes it. In flight each game keeps its own layout (below). Button icons follow the device last used.

Pad buttons by their label (on Switch A is the right button; on Xbox and PlayStation pads, the bottom one). Full tables with what every phone key does in the original: [DEEP](docs/deep/CONTROLS.md), [Galaxy on Fire](docs/gof1/CONTROLS.md), [Galaxy on Fire 2](docs/gof2/CONTROLS.md). The keyboard digits, numpad `*` and `/` (#) work as phone keys.

One layout in flight for all three games (the right stick looks around, the shoulder buttons are auto fire and boost); on the PS Vita the rear touch panel stands for L2 / R2 (top corners) and L3 / R3 (bottom corners); Controls -> Touch panel switches to the front panel or off:

| Action | Pad | Keyboard (DEEP / GoF1 / GoF2) |
|--|--|--|
| Steer / move in menus | left stick, d-pad | WASD, arrows |
| Fire / confirm | A, ZR | Space |
| Back | B | Esc |
| Second weapon / change weapon (1) | X, ZL | Tab, F / Tab, F / E |
| Autopilot (9; DEEP, GoF2) | Y | R / — / Q |
| DEEP: dock, S.T.R.E.A.M. (0) | B | E |
| Auto fire (7) | L | Q / R / F |
| Boost (3) | R, L3 | Shift |
| Camera: look around the ship / sub (port feature) | right stick (let go: back behind) | — |
| Left / right view (`*` / `#`); GoF2: skip the opening | GoF2 opening: right stick left / right (the cut scenes) | C (cycles) / Q, E / numpad `*` `/` |
| Rear (front) view (0) | R3 | — / C / C |
| Game menu | Start (+) | Enter |
| Station: depart / go on | Select (−); Switch: + (− opens the station menu) | Backspace |

RallyMaster Pro ([docs/rally/README.md](docs/rally/README.md)): the left stick steers in proportion to how far it is pushed, the triggers are gas and brake. In the original the car accelerates by itself; in the port it drives on the gas.

| Action | Pad | Keyboard |
|--|--|--|
| Steer / move in menus | left stick, d-pad | arrows, WASD |
| Gas | ZR (Vita: R), d-pad up | Up, W |
| Brake / reverse | ZL (Vita: L), d-pad down, A | Down, S, Shift, Space |
| Camera (0) | X, Y, Select, right stick | C |
| Pause | Start, B | Esc, P |
| Replay: slow motion (#) | R (not Vita) | numpad `/` |
| Mini-games (pipes) | the cursor on the left stick, A | arrows, Space, digits |

## Building from source

Every platform builds the same way:

1. Install the platform's toolchain (the guides below start from a clean system).
2. Clone the repository: `git clone https://github.com/Dima353/fishlabs-recomp.git`.
3. Put your JARs into one folder under the names in [Game files](#game-files) (`tools/find_jars.py` renames them for you).
4. Configure with `-DFL_JARS_DIR=<that folder> -DFL_FULL_BUILD=ON` and build. The second option downloads GeneralUser GS once and builds the music SoundFont into the games (needs ffmpeg, [docs/build/soundfont.md](docs/build/soundfont.md)).
5. Copy the result to the device (the JAR is built in).

After `git pull`, configure again; if a program then crashes at start, delete its build folder (`cpp/build/<preset>` or `build/<preset>`) and build from scratch.

The source is in `cpp/` and builds with CMake presets (`cpp/CMakePresets.json`). `-DFL_JARS_DIR=<folder>` builds every game whose JAR is in that folder under its name (above); one JAR can also be given directly with `-DFL_JAR_DEEP=…`, `-DFL_JAR_GOF1=…`, `-DFL_JAR_GOF2=…`, `-DFL_JAR_RALLY=…` (and RallyMaster Pro's optional `-DFL_JAR_RALLY_EN=…` for the English text, `-DFL_JAR_RALLY_HD=…` for the DiRT 3 HD sounds and texture pack). The JAR is also built into the program, compressed (`tools/embed_jar.py`), so the game runs without it. The classes are translated at configure time into the build folder (never into the source tree), and the shortcut art (Switch icon, Vita LiveArea, PSP and 3DS icons and banner, PortMaster screenshot) is drawn from the JAR's own logo and icon by `tools/make_art.py`. Without any JAR the build makes an engine preview (`deep`, showing models from a JAR given at run time).

<details><summary>Windows</summary>

Visual Studio 2022, CMake preset `windows`. See [docs/build/windows.md](docs/build/windows.md).
</details>

<details><summary>Linux and Steam Deck</summary>

Ubuntu 22.04 or later (native or WSL2), CMake preset `linux`. See [docs/build/linux.md](docs/build/linux.md).
</details>

<details><summary>Nintendo Switch</summary>

devkitPro (devkitA64, libnx, switch-mesa), CMake preset `switch`. See [docs/build/switch.md](docs/build/switch.md).
</details>

<details><summary>PlayStation Vita</summary>

VitaSDK with vitaGL, CMake preset `vita`. See [docs/build/vita.md](docs/build/vita.md).
</details>

<details><summary>PlayStation Portable</summary>

pspdev in Docker, `tools/build_psp_3ds.sh`. See [docs/build/psp.md](docs/build/psp.md).
</details>

<details><summary>Nintendo 3DS</summary>

devkitPro (devkitARM, citro3d; makerom and bannertool for the `.cia`), CMake preset `3ds`. See [docs/build/3ds.md](docs/build/3ds.md).
</details>

<details><summary>PortMaster</summary>

aarch64 cross compiler in Docker with an Ubuntu 20.04 arm64 sysroot, `tools/build_all.sh`. See [docs/build/portmaster.md](docs/build/portmaster.md).
</details>

All of Linux, Switch, Vita and PortMaster at once: `tools/build_all.sh [out]`; Linux AppImages: `tools/package_appimage.sh [out]`; PSP and 3DS: `tools/build_psp_3ds.sh [out]` (all read `FL_JAR_DEEP`, `FL_JAR_GOF1`, `FL_JAR_GOF2`, `FL_JAR_RALLY`, `FL_JAR_RALLY_EN`, `FL_JAR_RALLY_HD`). `tools/find_jars.py <folder>` prints those variables for the JARs it finds there. `tools/package_release.py [out]` then packs one zip per game and platform (`<out>/<platform>/<game>.zip`) and the RallyMaster Pro texture pack (`<out>/rally-hd-textures.zip`).

Example (Windows, the JARs in `D:\jars`):

```powershell
cmake --preset windows -DFL_JARS_DIR=D:/jars -DFL_FULL_BUILD=ON
```

```powershell
cmake --build --preset windows
```

The programs are in `build\windows\` (`deep.exe`, `gof1.exe`, `gof2.exe`, `rally.exe`); with `rally_dirt3_hd.jar` in the folder the HD textures are in `build\windows\rally_hd\port\textures\`.

Example (WSL Ubuntu, every console):

```bash
set -a; eval "$(python3 tools/find_jars.py ~/jars)"; set +a
tools/build_all.sh build/out && tools/package_appimage.sh build/out && tools/build_psp_3ds.sh build/out
python3 tools/package_release.py build/out
```

> :information_source: **Music.** `-DFL_FULL_BUILD=ON` makes the built-in MIDI SoundFont, a subset of GeneralUser GS from a committed note list (no game files needed; Python 3 and ffmpeg): [docs/build/soundfont.md](docs/build/soundfont.md). Without it, MIDI needs a `.sf2` next to the game.

> :information_source: **CI.** [.github/workflows/build.yml](.github/workflows/build.yml) builds every platform. Pushes build the engine preview; a manual run can build the games from JARs kept in private storage: [docs/build/ci.md](docs/build/ci.md).

## Layout

```
cpp/engine/     shared engine: JAR reader, MIDP shim, micro3D loaders and renderer, GPU backends, jrt runtime
cpp/app/        front end: window, pads, main loop, port settings, languages, messages
cpp/games/      per-game glue (controls, hooks, language)
cpp/dist/       files that go into the packages (PortMaster launchers, Vita LiveArea template, 3DS fallback art)
tools/j2cpp/    bytecode → C++ translator (docs/J2CPP.md)
tools/          build, packaging, art and audit scripts
docs/           formats, platforms, per-game notes, build guides
```

## Legal

This project is not affiliated with or endorsed by Fishlabs or the owners of Deep 3D Submarine Odyssey, Galaxy on Fire and RallyMaster Pro, nor with the author of the DiRT 3 HD mod. It contains no game code or assets, apart from the Russian fan translations (texts and the Cyrillic glyphs of DEEP's font, `cpp/lang/`; the Russian HUD images are drawn from the player's JAR at build time; no Russian edition was released officially): the original `.jar` must be supplied by the player, and the C++ translated from it is generated in your build folder only. The code is published for educational, preservation and interoperability purposes. Do not distribute builds made from a JAR (they contain the translated game code), packages with a `.jar` inside, the RallyMaster Pro texture pack, or the generated sources.

## Credits

- [J2ME-Loader](https://github.com/nikita36078/J2ME-Loader) (Apache-2.0): the micro3D model and action loaders this engine's are ported from
- evrih, the author of the "DIRT 3 mobile" HD mod of RallyMaster Pro: the Russian co-driver and the HD track and sky textures (taken from the player's copy of the mod at build time)
- [TinySoundFont](https://github.com/schellingb/TinySoundFont) (MIT) for MIDI
- [GeneralUser GS](https://schristiancollins.com/generaluser.php) by S. Christian Collins
- [opencore-amr](https://sourceforge.net/projects/opencore-amr/) (Apache-2.0) for DEEP's AMR-NB sounds
- TheWWWorm's remakes [Abyssal](https://github.com/TheWWWorm/abyssal), [galaxian](https://github.com/TheWWWorm/galaxian) and [galaxian2me](https://github.com/TheWWWorm/galaxian2me) (Apache-2.0), whose research documents the games' behaviour
- [SDL2](https://www.libsdl.org/), [zlib](https://zlib.net/), [devkitPro](https://devkitpro.org/), [VitaSDK](https://vitasdk.org/) and [vitaGL](https://github.com/Rinnegatamante/vitaGL), [PSPDEV](https://github.com/pspdev), [PortMaster](https://portmaster.games/)

Licences of the bundled code: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Platform status: [docs/PLATFORMS.md](docs/PLATFORMS.md).
