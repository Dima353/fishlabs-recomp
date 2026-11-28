# Platforms

All targets share the engine, the display list and one front end (`cpp/app/main.cpp`). Only the GL path and the packaging differ.

| Platform | GL path | Package | Data folder (saves, optional JAR) | Status |
|--|--|--|--|--|
| Windows x64 | fixed-function GL 1.1 (opengl32) | `deep.exe`, static SDL2/zlib | folder given on the command line, or the current folder | builds, snapshots checked |
| Linux x86_64 | fixed-function GL | `deep` (system SDL2) | same | builds |
| Nintendo Switch | GLES2 + GLSL (switch-mesa via SDL2/EGL) | `deep.nro` | `sdmc:/switch/deep/` | builds; not run on hardware |
| PS Vita | vitaGL fixed function (VitaSDK's SDL2 has no GL; SDL is used only for the pad) | `deep.vpk`, `gof1.vpk`, `gof2.vpk` (title IDs `FLJM00001..3`, names Deep_j2me, GoF1_j2me, GoF2_j2me) | `ux0:data/Deep_j2me/`, `GoF1_j2me/`, `GoF2_j2me/` | DEEP and GoF1 run on hardware (user report) |
| PSP | sceGu, `GU_TRANSFORM_2D` (clipping and the divide by w on the CPU) | `PSP/GAME/<GAME>/EBOOT.PBP` (`DEEP`, `GOF1`, `GOF2`) | the EBOOT's folder | builds; not run on hardware |
| Nintendo 3DS | citro3d, one vertex shader (`engine/gfx/c3d.v.pica`) | `<game>.3dsx`, `<game>.cia` | `sdmc:/3ds/<game>/` | builds; not run on hardware |
| PortMaster (aarch64) | GLES2 + GLSL | `deep-portmaster.zip` (glibc 2.17 symbols; SDL2 and GLESv2 come from the device) | `ports/deep/` | builds; not run on hardware |

Build: `tools/build_all.sh [out]` in WSL `Ubuntu-24.04-heroeslore` (Linux, Switch, Vita; PortMaster in Docker `ubuntu:22.04` with the arm64 sysroot `~/arm64-sysroot`). Windows: `cmake --preset windows && cmake --build --preset windows` from a VS 2022 developer prompt.

The GLSL backend also runs on desktop GL 2.0 (`-DFL_GL_SHADERS=ON`). On Windows its frame matches the fixed-function one, so the Switch/PortMaster shader path can be checked without a console.

The JAR the port is built from is built into the program (compressed, `cpp/CMakeLists.txt` `fl_embed_jar`, read from memory: `deep::Jar::open_compressed`), so the data folder only needs to exist for saves. A JAR on disk replaces it, and only the same build is accepted: the translated code and the port's own texts and art (`fl_lang_packs`) come from the build's JAR. On disk it has a fixed name in the data folder (`GameInfo::jar_name`): `deep_submarine_odyssey.jar`, `galaxy_on_fire_3d.jar`, `galaxy_on_fire_2.jar`. Its manifest is still checked (`MIDlet-1` names `DeepMIDlet`, `GOFMIDlet`, `GOF2MIDlet`, in any package, and the classes match the build): a JSR-184 edition (only `.m3g` files, no `.mbac`) or another build is refused with a message naming it, and a JAR of the game under another name gets a message saying what to rename it to. A `.jar` given on the command line is taken as it is. The Russian texts are built into the executable (`cpp/lang/<id>/`, [PORT_MENU.md](PORT_MENU.md)). The languages are read from the text of the `.lang` files (Cyrillic or Latin, then the folder or the accented letters), not from the folder names: GoF2's English text sits in `data/lang/ru`.

Titles everywhere (window, NACP, PARAM.SFO, SMDH, port.json, PortMaster launcher): Deep 3D Submarine Odyssey, Galaxy on Fire, Galaxy on Fire 2. The Vita bubbles are Deep_j2me, GoF1_j2me, GoF2_j2me (other Vita ports of these games are installed under the usual names).

PSP and 3DS: `tools/build_psp_3ds.sh [out]` in the same WSL (`FL_JAR_DEEP` / `FL_JAR_GOF1` / `FL_JAR_GOF2=<jar>`, `ONLY="psp"` or `"3ds"`). The PSP builds in Docker from `cpp/cmake/Dockerfile.psp` (the pspdev snapshot Heroes Lore uses, plus Python for j2cpp); the 3DS with devkitARM, citro3d, `makerom` and `bannertool` from `/opt/devkitpro`. Results: `build/out-psp-3ds/psp/PSP/GAME/<GAME>/EBOOT.PBP`, `build/out-psp-3ds/3ds/3ds/<game>/<game>.3dsx`, `build/out-psp-3ds/3ds/<game>.cia`. Each `.cia` has its own unique ID (`0xF4D3E` DEEP, `0xF4D3F` GoF1, `0xF4D40` GoF2).

## Pad → phone keys
D-pad / left stick: arrows · A (bottom): FIRE · B (right): right soft key · Start: left soft key · X / Y: 1 / 3 · L / R: 7 / 9 · Select: `*`.
Keyboard: arrows, Enter/Space = FIRE, F1 = left soft key, Esc/Backspace = right soft key, digits.
These are placeholders until DEEP's `dd.keyPressed` is ported; the mapping will follow its actions.

## Weaker targets
The original ran on 2007 phones (ARM9 at about 200 MHz with micro3D hardware or a software renderer and 1-2 MB of heap). The display list holds clip-space triangles, so a new GPU only needs a backend that draws them.

| Target | Verdict | How |
|--|--|--|
| PSP | builds | sceGu backend. Divide by w and clip at the near plane on the CPU, then draw `GU_TRANSFORM_2D` with depth. Textures are affine, as on the phones. 32 MB RAM is enough. Music and AMR need their own path, as in Heroes Lore. |
| 3DS | builds | citro3d backend (or picaGL, which is GL 1.x on PICA200). The 400x240 top screen suits the game. Old 3DS: run logic and rendering at the original rate, no MSAA. |
| Nintendo DS | not planned | 4 MB RAM against a 0.6-1.4 MB JAR plus decoded models and textures. The hardware draws 2048 triangles per frame and 512 KB of VRAM holds the textures. DEEP's scenes (stations of up to 400 polygons, fish swarms, sky) and GoF2 (1.4 MB JAR) do not fit. DSi mode (16 MB) could be measured later for DEEP only. |

Order: the games first on the five working targets, then PSP and 3DS backends.

## PSP and 3DS

Both draw the display list with their own GPU API (`engine/gfx/console_backend.hpp`, `gu_backend.cpp`, `c3d_backend.cpp`) behind the same calls as `GLBackend`, so `app/main.cpp` stays one loop. They read the pad directly (`app/console_psp.cpp`, `console_3ds.cpp`). SDL2 is used only for the clock and the sound: pspdev's SDL2 on the PSP, SDL 2.30.9 fetched and built on the 3DS.

- **Drawing.**
  - PSP: each triangle is clipped on the CPU at the near plane and at a guard band of two screens (the GE's 2D coordinates are 12.4 fixed point), then divided by w. Textures are affine, as on the phones. Textures stay in RAM, swizzled, 16 bits per texel (5551 for colour-keyed images, 4444 when alpha has steps), at powers of two up to 512. Lines use `GU_LINES`.
  - 3DS: the vertices go to the GPU as they are. The shader maps the logical viewport onto the rotated top screen and moves GL's depth range to the PICA's `[-w, 0]`, and the hardware clips. Textures are RGBA8 Morton tiles up to 1024. The PICA has no lines, so lines become quads one logical pixel wide. The bottom screen stays black.
  - Neither uses a depth buffer: micro3D batches come sorted.
- **Canvas.** DEEP's 240x320 is fitted to the screen height: 204x272 on the PSP, 180x240 on the 400x240 3DS top screen. No getenv on the consoles, so a different `FL_CANVAS` has to come from the widescreen work (a setting). The backends fit any canvas aspect.
- **Rate.** The screens are drawn at 30 frames per second (PSP: every second vblank; 3DS: `C3D_FrameRate(30)`). The game reports 60 Hz to the frame pacing (`midlet_game.cpp`), so it makes one game frame per drawn frame, dt about 33 ms; the logic is time based (docs/deep/TIMING.md).
- **Audio** (`FL_LOW_POWER`): the mixer at 22 050 Hz with 24 synth voices instead of 48 kHz and 64. SDL converts to the device.
- **Threads.** Java thread stacks are 512 KB (`FL_THREAD_STACK_DEFAULT_KB`; 8 MB elsewhere); main thread 512 KB on both. PSP: FPU exceptions off in every thread (Java's 1/0 is infinity), heap = all user memory but 4 MB (stacks come from the kernel partition), 333 MHz. 3DS: New 3DS speed-up, audio thread up to 80 % of the system core, linear heap 12 MB.
- **Data.** PSP: the folder of `EBOOT.PBP` (a JAR there under the game's fixed name, above, replaces the built-in one); `log.txt` and saves there too. 3DS: `sdmc:/3ds/deep/`, shared by the `.3dsx` and the `.cia` (the `.cia` carries no game files). Both log heap use every 10 s to `log.txt` (`memory: heap ... KB in use, ... KB free`).
- **Art.** Drawn at configure time from the build's JAR by `tools/make_art.py` (the logo and phone icon from the JAR on a gradient of the port's own) into `<build>/art/<game>/`: Switch icon, Vita icon0 / LiveArea, PSP ICON0 / PIC1, 3DS icon and banner, PortMaster screenshot. Local files in `cpp/assets/<platform>/<game>/` win; without a JAR the 3DS gets the plain gradient in `cpp/dist/3ds/`.

### Memory (measured 2026-11-15)

On the PC (Linux build, `LD_PRELOAD` heap meter that splits allocations by caller: the game executable, also through `operator new`, against the libraries), title screen with the 3D station and the name screen, 30 s:

| What | Size |
|--|--|
| game heap (Java objects, decoded images and models, display lists, mixer) | 1.4 MB after loading, 2.4 MB in the menu, 4.5 MB peak |
| GL driver (Mesa llvmpipe), SDL, PulseAudio | 36–41 MB (absent on the consoles) |
| process RSS | 124–134 MB |
| Java thread stack actually needed | under 128 KB (the game runs with `FL_THREAD_STACK_KB=128`) |
| built-in SoundFont | 1.8 MB compressed in the program, 1.9 MB of SF2; TinySoundFont keeps the samples as floats, about 3.7 MB |

Program sizes (text + data + bss):

| | Program | Left for the heap |
|--|--|--|
| PSP (`deep` ELF) | 8.6 MB code + 1.7 MB bss (0.5 MB of it the GE command list) = 10.3 MB | PSP-1000: about 24 MB of user memory − 10.3 − 4 MB for stacks ≈ 10 MB; PSP-2000 and later (`MEMSIZE 1`): about 52 MB − 14 ≈ 38 MB |
| PSP (`gof1` ELF) | 7.1 MB loaded (5.6 MB in the file) | PSP-1000 ≈ 13 MB; PSP-2000 and later ≈ 41 MB |
| PSP (`gof2` ELF) | 10.1 MB loaded (8.5 MB in the file) | PSP-1000 ≈ 10 MB; PSP-2000 and later ≈ 38 MB |
| 3DS (`deep.elf`) | 7.1 MB | Old 3DS: 64 MB for the application − 7 MB − 12 MB linear heap ≈ 45 MB (less under the Homebrew Launcher) |
| 3DS (`gof1.elf`, `gof2.elf`) | 4.5 MB, 7.0 MB (text + data + bss) | Old 3DS ≈ 47 MB, ≈ 45 MB |

GoF1 and GoF2 against DEEP on Windows (peak private bytes of the process in the first 40 s: logo, loading, menu; the GL driver is most of it): DEEP 88.5 MB, GoF1 88.9 MB, GoF2 103 MB. So GoF1 needs about what DEEP needs and GoF2 some 15 MB more on the PC; on the consoles the textures are smaller (16-bit on the PSP) and there is no desktop driver. Measured 2026-11-16 (`Get-Process` every second).

GoF2 used to reach 212 MB: its sound question screen ("Music On / Off", up until a key is pressed) repaints the same drawing into the GameCanvas every frame without covering the screen, so the list grew by about 800 vertices a frame without end (0.5 M vertices in 12 s, twice over with the front end's copy). That would have run a PSP-1000 out of memory while the screen waited. `GameCanvas.flushGraphics` now drops a frame that repeats the previous one exactly (`drop_repeated_frame`, jrt/midp.cpp): exact when the frame only overwrites (no blending, or images whose alpha is 0 or 255); a frame with soft alpha keeps 32 copies, after which another changes a pixel by less than 1/256 for any alpha from 0.16. The frames are the same pixel for pixel (`FL_KEEP_FRAMES=1` keeps every copy, for comparison). A display list that once grew past 256 K vertices gives the memory back at its next reset.

Needed on the console: game heap ≈ 2.5–4.5 MB + SoundFont ≈ 3.7 MB + textures (16-bit on the PSP, half of the PC's) ≈ 7–9 MB. So no caches had to shrink. The PSP-1000 is the tight one (about 1 MB to spare at the peak). Check the `memory:` lines in `log.txt` on hardware; if the PSP-1000 runs out, the SoundFont is the first thing to drop (the music only).

Not checked: anything on hardware (rendering, speed, sound, pad, HOME). The 3DS depth range and the screen rotation in the shader, the PSP scissor and the blend modes follow the APIs' documentation and the Heroes Lore code but have not been seen on a screen.

## Draw calls (Vita)

GoF1's menu ran at about 1 frame per second on the Vita: ~1200 draw calls a frame. Two causes, both fixed in the shared engine:
- **Sphere-mapped polygons.** micro3D draws a lit, sphere-mapped polygon as its opaque triangle and an additive copy; in painter's order they alternated, one draw call per triangle. On the GL backends (Windows, Linux, Switch, Vita, PortMaster) the opaque triangles are drawn in the same order, always passing the depth test and writing depth, and the copies follow as one batch, testing depth (LEQUAL, polygon offset towards the eye) without writing (`Graphics3D::flush`). No depth clear per batch: DEEP flushes per object, and a clear each time cost the Vita a third of its frame rate. PSP and 3DS have no depth buffer and keep painter's order.
- **Clipped pictures.** GoF1's font draws each letter as the whole sheet under a one-cell clip. `Graphics::drawRegion` cuts the picture to the clip on the CPU (texture coordinates with it) and draws it unclipped, so the letters of a screen join into one command.

Consoles write a line to log.txt every 5 s: `stats: screen N fps, game N fps, paint N ms, present N ms, N commands, N vertices` (main.cpp), so a player's log shows where a slow frame goes.

GoF1's menu: 16 to 30 commands a frame instead of ~1200 (`FL_DEBUG_LIST=1`, Windows); the hangar looks the same. Not yet measured on the Vita.
