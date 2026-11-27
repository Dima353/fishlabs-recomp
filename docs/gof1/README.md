# Galaxy on Fire 1

Galaxy on Fire 1.1.2 (`galaxy_on_fire_3d_240x320.jar`, Mascot Capsule micro3D v3, 101 classes, MIDlet `GOFMIDlet`) on the same pipeline as DEEP: the classes are translated by `tools/j2cpp` at configure time and run on `cpp/engine/jrt`.

Build: pass `-DFL_JAR_GOF1=<jar>` to CMake (Windows) or set `FL_JAR_GOF1` for `tools/build_all.sh`. Target `gof1` (`gof1.exe`, `gof1.nro`, `gof1.vpk` with Vita title ID `FLJM00002`, name GoF1_j2me, `gof1-portmaster.zip`). Canvas 240x320. Saves (`GOF_0..3`, `GOF_Options`) go to the data folder as `.rms` files.

## Status (Windows)
GoF1 has what DEEP has:
- **widescreen**, Hor+ ([WIDESCREEN.md](WIDESCREEN.md));
- **integer scaling** and the canvas rule shared with DEEP;
- **English and Russian**: Russian is the fan translation of the Symbian build as a language pack, and the font has Cyrillic letters ([LANGUAGE.md](LANGUAGE.md));
- **button hints** on the soft key labels, in Help → Controls and in the tutorial ([CONTROLS.md](CONTROLS.md));
- **vibration** (`ab.a(int)` → `Display.vibrate`, the port's rumble);
- **enhanced graphics**, depth haze and **draw distance**;
- **60 frames per second** pacing ([TIMING.md](TIMING.md));
- every port setting.

Deliberate deviations:
- **The ship's axes are squared up every tick.** `k.d()` turns the ship by `b.mul(rotation)` in 12-bit fixed point and never corrects the matrix; after half a minute of turning its axes were 3-4 % off length and 5-6° off square, and the chase camera (which looks with the ship's up axis) showed the ship hanging tilted with no key held. After each update of the player's ship (`ag.b`) the port makes the axes unit and square again, forward keeping its direction (`gof1_controls.cpp`, `FL_SHIP_TRACE=1` prints them).
- **Equipment icons, portraits and the loyalty bar keep their proportions.** `cc.b(name, w, h)` scales by `w / 176` across and `h / 220` down; on a landscape canvas the item and ship icons (trophies box `aw`, hangar and shop lists `d`, `r`, `cu`) were stretched across, as were the status page's portrait (the 46x64 `s.a(0)` scaled again by `cc.b(Image, w, h)` with one scale, `bc.<init>` hook) and loyalty bar (`rating.png`, `ratingSlider.png`; the slider's range `bc.a` follows the bar, `bc.<init>` hook). They get the splashes' rule: one scale with their 240x320 proportions ([WIDESCREEN.md](WIDESCREEN.md)).

GoF1 has no text entry, so there is no system keyboard to add.

Played through the tutorial, the station screens, saving and loading, and the start of mission 2: [PLAYTHROUGH.md](PLAYTHROUGH.md). Switch and Vita build. Nothing is run on hardware.

## Runtime gaps GoF1 needed
- **JPEG.** The character portraits (`data/interface/char/*.jpg`) are JPEG behind the same byte-swap envelope as the other resources (`cc.a`); stb_image now decodes JPEG as well as PNG.
- **Resource names.** The game asks for `data/sound/GoF_InGame.MID`, the JAR holds `GoF_Ingame.MID`; the JAR lookup falls back to a case-insensitive match, so the flight music plays.
- **Persistent GameCanvas buffer.** GoF1 never clears the screen: the skybox figure covers it every frame. The buffer only dropped old drawing on a full-screen `fillRect`, so the display list grew without bound (millions of vertices, about 5 MB per second, the game slowed down). `Graphics3D.flush` now checks whether its opaque, unclipped triangles cover every pixel of the screen and then drops what lies under them.
- **Lines and points** in `renderPrimitives` (one pixel wide, sorted with the polygons): `aa` and `bw` draw lines.
- **`Graphics3D.drawCommandList`** (Mascot command list v1.0, format as J2ME-Loader's `Render.drawCommandList`): `t` builds `VERSION_1_0, LINES | COLOR_PER_FACE | n << 16`, vertices, colours, `END`. CENTER / projection / ATTRIBUTE / TEXTURE commands are parsed; CLIP, lights and AFFINE_INDEX are skipped (GoF1 does not use them).
- **`AffineTrans.lookAt`** in 12-bit fixed point as J2ME-Loader (rows `look x up`, `look x row0`, `look`; a zero vector becomes (0, 0, 4096) instead of keeping the old matrix). `setRotationZ` is a rotation that keeps the translation.
- `FL_TRACE_THROW=1` prints every runtime exception jrt throws, including the ones the game catches (how the JPEG gap showed up).
- `FL_CONTROL=<dir>` (desktop checks): a hidden window driven while it runs; `<dir>/keys` takes FL_KEYS presses (times from now), `<dir>/snap` a .bmp path, `<dir>/quit` exits.

Font: `Font.getFont(32, 1, 8)` and `setFont` run on the existing jrt code. TiledLayer: used by `bv` (two layers, 2x2 and 5x5 cells); that screen was not reached yet.

## Other JARs
- `galaxy_on_fire_128x160-127978.jar`: the same 101 classes byte for byte and the same `gb.lang`; only the resources for the small screen differ. Not used.
- `Galaxy_On_Fire_Multiscreen-424878-mobiles24.jar`: 1.2.9 on M3G (JSR-184), like `reference/gof1_m3g`. Not used.

Controls: [CONTROLS.md](CONTROLS.md).
