# RallyMaster Pro (j2cpp)

RallyMaster Pro 1.0.1 by Fishlabs (MIDP 2.0, Mascot Capsule micro3D v3), the full 240x320
release (`MIDlet-1: Main.MainMIDlet`, art in `data/interface/interface240/`, all 18 track layouts,
Russian text, no online module). The logic is translated from the player's JAR by `tools/j2cpp`
like the other games (docs/J2CPP.md). The first port (2026-11-29, morning) was made from the
"Connected" release; [FEASIBILITY.md](FEASIBILITY.md) compares the Connected JARs.

## Releases (checked 2026-11-29)
| File | 3D | Tracks | Text | Classes, signature | Use |
|---|---|---|---|---|---|
| `Rally240x320.jar` (1 184 624 B, MD5 `bb67a49dcd81210a843862850f584da1`) | Mascot | t1..t18 | ru.lang | 179, `0x9357d6fafc7b6d15` | **the port**, as `rally_master_pro.jar` |
| `rally_master_pro_240x320-113481.jar` (Connected, 1 177 686 B, MD5 `49c33c74ae89b866e9cecd6dfae996d0`) | Mascot | t1, t2 | gb.lang | 219 | English text, as `rally_master_pro_connected.jar` |
| `Rally176x220.jar`, `Rally128x160.jar` | Mascot | t1..t18 | ru.lang | 179, `0x948a7d8cb23e84df` | other HUD layout: refused |
| `fishlabs-rally-master-pro.jar` (Connected 176) | Mascot | t1, t2 | gb.lang | 219 | refused |
| `Rally240x320nokia.jar`, `rally_master_pro_touch_hd.jar` | own `.aem` models (data/jsr/) | t1..t18 | ru.lang | 180 / 182 | another engine: not supported |
| `DiRT3_HD_240x320noks60.jar` ("DIRT 3 mobile", the HD mod by evrih, 5 896 247 B, MD5 `177925a33391e113cd28107fb355dbe0`) | `.aem` (Nokia build) | t1..t18 | ru.lang | 182 | sounds and textures, as `rally_dirt3_hd.jar` |

The full and the Connected release share every resource but the track layouts, the font
`font_small_ru.png` and the text (193 strings in the same order); their WAV and MIDI files are the
same bytes (English co-driver). The Connected one has 40 more classes (the online module) and
other obfuscated names: no class keeps its name. Hooks moved by structure (tools in the session:
methods, fields, string constants): t -> ae (car), fg -> cm (race), ak -> bp (camera base), eo ->
bk, bm -> de (font), as -> cf (texts), en -> bg (statics), bb -> cs (key bits: j`I -> b`I), au ->
ch (menu stack), co -> fk, fi -> cq, fk -> ct, cj -> ez, ai -> bm, dc -> g, dp -> ak, cw -> fu,
i -> p (pipe mini-game), eq -> bn, hj -> fs, do -> aj. Renamed methods: fg.b() -> cm.c(),
ak.a(III) -> bp.f(III).

The touch HD JAR differs from the Nokia one in three 640x360 splash screens only (and a touch
screen wrapper); its textures are the Nokia build's 128x128 PNGs. The HD mod is DiRT3_HD (below).

## DiRT 3 HD (the mod's sounds and textures)
The mod, on the Nokia build: 20 sounds replaced (a Russian co-driver; 16-bit PCM 8 kHz under the
game's names), MP3 music (no MIDI), track atlases at 512x512 in four sets (textur01 summer,
texturos autumn, texturzi winter, textur02 night), skies (skybon, skybo1 day, skybox night), cars
1, 2 and 4 at 512x512, new .aem pieces and 37 changed classes (a texture set per map, night).
Taken into the port (CMake, FL_JAR_RALLY_HD, rally_hd.inc, rally_sounds.cpp):
- the 20 sounds, through GameInfo::resource_override, when the Sound option "Co-driver voice" is
  DiRT 3 HD (the default when built in). The game opens its players once; switching while it runs
  gives every player's voice the other clip (audio::Mixer::replace_clip, jrt::media_clip);
- textur01, textur02 (winter) and skybox, made by tools/make_rally_hd.py in the Mascot layout
  (<build>/rally_hd/port/textures/<name>.png). Not built in (0.9 MB in every program): a separate
  texture pack, rally-hd-textures.zip (tools/package_release.py), unpacked by the player into the
  data folder as textures/<name>.png (midp.cpp apply_pack); the Graphics option Texture packs
  switches them. Track atlases go by 32x32 cells, the sky by whole parts (the dome halves,
  32-pixel horizon strips); a part keeps the Mascot art where the mod disagrees on what is
  see-through or its colour is far off (moved trees, the car's shadow, night cells).
Not taken: car textures (the Mascot atlases cars / cars2 pack several cars in another layout), the
MP3 music (no MP3 decoder in the port), the per-map sets, night and the .aem pieces (another engine).

## Build
`cmake --preset windows -DFL_JAR_RALLY=<full 240x320 jar> -DFL_JAR_RALLY_EN=<Connected jar>` (or
`rally_master_pro.jar` and `rally_master_pro_connected.jar` in `FL_JARS_DIR`), then
`cmake --build --preset windows --target rally`. The full release's JAR is built into the
executable (fl_embed_jar, tools/embed_jar.py: the same as for DEEP and GoF, taken over from the main
checkout's work): nothing has to lie next to the game. A `rally_master_pro.jar` next to it or in the
folder given on the command line is used instead when it is the same build; another build there
(the Connected release, the 176 / 128 ones) is skipped with a line in the log and the built-in JAR
runs. Without a built-in JAR (a build without FL_JAR_RALLY) the messages say which file is needed
(GameInfo::jar_hint_en / _ru). Without FL_JAR_RALLY_EN the game is Russian only.

## Language
cf.a(int) reads /data/<folder>.lang by bg.v (0 de, 1 gb, 2 es, 3 fr, 4 it, 5 cz, 6 ru, 7 pl, 8 pt);
the full release sets bg.v = 6. CMake takes data/gb.lang from the Connected JAR into
<build>/lang/rally/data/ and builds it in as a language pack (fl_lang_pack_files). The Language
option picks the JAR the texts come from (RALLY_LANG_RESOURCES: data/gb.lang, data/ru.lang); the
bg.<clinit> hook sets bg.v to it before dn.a() loads the texts, reload_texts calls cf.a(bg.v) again.
Menus the game has already built (the stacks ch.a(ak) has seen) are translated in place:
rally_retranslate maps each old string to its text number and puts in the new one (page titles,
rows cq / fu / g / ct, soft keys), port section names by their English / Russian pair. The font stays font_small_ru.png (Latin and Cyrillic). Port rows (Controls, Screen
and the options) follow the language; the help texts name the bound buttons in both languages.

## Files
- `cpp/games/rally/rally_jrt.cpp`: GameInfo (240x320 base canvas, wide by default, `MainMIDlet`),
  create_game, the language (bg.<clinit>, reload_texts, the English pack).
- `cpp/games/rally/rally_controls.cpp`: pad and keyboard -> phone keys, analog steering, the gas.
- `cpp/games/rally/rally_widescreen.cpp`: the camera frustum on a wide canvas, the Screen option.
- `cpp/games/rally/rally_hints.cpp`: key caps on the soft key labels, key names in the help texts.
- `cpp/games/rally/rally_options.cpp`: the port's settings as rows of the game's Options menu.
- `cpp/games/rally/rally_minigames.cpp`: the pipe mini-game (Cable Connect) with a cursor.
- `cpp/games/rally/hooks.txt`: ae.b / ae.c (steering), ae.n (gas), cm.c (race update), bp.f(III)
  (frustum), de.a(String,IIBI) / cf.a(I) (hints), ch.a(ak) / fk.a() (settings), p.a / p.b (pipe
  game), bg.<clinit> (language), cm.b(I) (Start pauses), ef.a()Z (port toggles step in place).
- `cpp/games/rally/rally_sounds.cpp`: the DiRT 3 HD mod's sounds and textures (resource_override).
- `tools/make_rally_hd.py`: the mod's atlases in the Mascot layout (run by CMake).

## Button hints and the port menu
Soft key labels are drawn by de.a(text, x, y, font, anchor) on the bottom line (y = height - 2):
the left one at x 2 (anchor 33), the right one right-aligned at width - 2 (anchor 34). Both get
the cap of their soft key outside the label and are reported to menu_input (Enter confirms by the
label, the mouse clicks the bar). cf.a(int) texts that name phone keys name the bound inputs:
Help -> Controls (34; "Accelerate - RT" in place of the automatic gas; the brake is the first input
of down and fire: "LT, A", "DOWN, SPACE"), the
camera tip (153), the tyre and timing mini-games (166, 167), the pipe mini-game (168: the cursor).

The port's settings are rows of the game's own menu, by theme (settings.hpp kSections). Menus are
pages (dp: backdrop he and list cj) on a stack (au); rows fi(action, text) and fk("Label:Value",
fire steps the value); co(au, n) is "show page n"; the left soft key dc says "Change" on the fk
rows and "OK" on the others. The main and the pause menu build Options (Graphics, Sound,
Vibration, Reset Game), Graphics (Particles, Lens flare, Range of vision) and Sound pages, told
apart by their rows when ch.a(dp) adds them:
- Graphics and Sound get the port's graphics / sound options after the game's rows, as fk rows.
- Options: Vibration moves to a new Controls page, rows Controls and Screen follow Sound. Their
  pages (Vibration + the port's controls options; the port's screen options) are built when
  first opened, after the game's pages, so the game's page numbers stay; Back returns to Options.
A port row steps its option on fire (section_step), as the game's toggles, then every port row is
read again (keeping the row's highlight: ct.a(byte) clears ex.c`Z). Fire on a row asks its action's
ef.a()Z first (ak.d()): true slides the rows out and runs the action once they are gone (pages),
false runs it at once (the game's toggles m, ax, at, ... override it with false). The port rows'
action is fk (show page), which says true: the hook says false for fk numbers from kRowBase, so
they step in place. (ex.c()Z is whether a row can be selected at all: bm.a() / bm.b() skip rows
that say false.)
Soft key caps: none on the loading label (text 41); "Continue" (59, 138) is reported as continue,
so A confirms it in both languages. "Pause" (29) alone on the bar is a mini-game (ca.a(): wheel
nuts, air pressure; the pipe game marks itself): reported as a fire screen, so A is FIRE (bs: fire
tightens a nut; dd: left / right) and not the bar's only label, which would pause. The old separate port menu window is not used.

## Controls (from the bytecode, cm.c() / cm.b(int) / cm.a(int), and the game's own help)
cs.c(int) turns the Sony Ericsson codes into the bits of cs.b`I (fire / 5 4096, left 8192, right
16384, up 32768, down 65536, 0..9 1 / 2 / 4 / 8 / 16 / - / 64 / 128 / 256 / 512, * 1024, # 2048,
soft left 131072, soft right 262144). A race runs in 50 ms steps (cm.c(), independent of the frame
rate). The car accelerates by itself (ae.n; in the port only with the gas, below); left / 4 steer
left (ae.b), right / 6 right (ae.c); down,
fire, 7, 8, 9 brake and, once stopped, drive backwards (ae.a(J)); letting go of down or 7 ends the
braking (ae.d). 0 changes the camera, the right soft key pauses, # slows a replay down. Menus: up / 2,
down / 8, fire, soft keys. The pipe mini-game uses 1..9.

| Pad | Phone key | Keyboard |
|---|---|---|
| D-pad / left stick | arrows (steer; up gas, down brake; menus) | arrows, WASD |
| ZR (Vita: R) | up (gas) | Up, W |
| ZL (Vita: L) | down (brake / reverse) | Shift, Down, S |
| A | fire / 5 (OK; race: brake) | Space |
| B | right soft key (back; race: pause) | Esc, Backspace, P, F2 |
| X, Y, Select | 0 (camera) | C, 0 |
| L, R (not Vita) | *, # | |
| Start | left soft key (OK / menu; race: pause) | Enter, F1 |

Start in the race (port deviation): cm.b(int) pauses on the right soft key (262144) while a race
runs (b`J & 16, not 2 | 224); the hook turns the left one (131072) into it there, so Start pauses
as on other consoles.

The gas (port deviation, asked for by the player): ae.n() speeds the car up each step while it is
not braked (d += the wheels' acceleration up to the top speed e). In the port it runs only while
up / 2 is held (cm.c reads cs.b`I; a partly pushed stick gives its share). Let go, the car coasts
down by half its acceleration a step: the original has no other drag on d, so without it the car
would roll on at its speed. Reversing (d < 0) is the original's.

Analog steering (app/steer.hpp, the Stick / mouse option): ae.b / ae.c set the steering f = +-g`F
(times a factor at low speed) for one step and turn the front wheels (a`I by p`I up to h`I). A partly
pushed stick gives that share of f, and the wheels stop at that share of h; keys and the d-pad are
the original. cm.c() marks the race as on screen for the stick's dead zone and the mouse. A stick
leaning a little down while steering would brake (down past the 15 % dead zone): down held by the
stick alone brakes only past about half way (share 0.25); the d-pad, keys and triggers brake as on
the phone (a port deviation).

## Wide screen
The game lays everything out from getWidth / getHeight (dn.a(): bg.w, bg.x): menus, overview
screens, HUD (corners, the progress bar across). The camera bk.f(fov, near, far) takes fov as the
vertical angle and the width from w / h (setPerspective), so a landscape canvas is Hor+ by itself.
Its base bp.f(III) culls with six planes and set the side ones from the vertical half angle (a
square cone, as DEEP's am): on a landscape canvas they get the screen's own half angle,
atan(tan(fov / 2) * w / h). Portrait (Screen option, FL_PORTRAIT=1) is unchanged. The Screen option
sets bg.w / bg.x and resizes every camera; a screen already laid out keeps its layout until the game
builds it again.

jrt additions for this game (lib.hpp, lang.cpp, midp.cpp): DataInputStream readFloat /
readFully / readUnsignedByte / readUnsignedShort / read([B) / skipBytes, DataOutputStream
writeFloat, Math abs / min / max for float and long, Runtime (freeMemory: a fixed 2 MB, only
printed), Calendar / Date (the online module's id), Random(long) / nextFloat, Vector capacity /
trimToSize, Graphics fillRoundRect / getClip*, `Connection.close` and the interfaces
InputConnection / OutputConnection / ContentConnection (no network: Connector.open throws).
`Graphics.drawString` draws nothing: there is no system font; the game uses it only for
"RESUME" in gc (the screen after an interruption).

## Status (2026-11-29, Windows)
Wide (640x360 canvas in a 1280x720 window) by default. The full release (Russian and English) runs
through the sound prompt, the Fishlabs / Abyss logos, the main menu over the 3D fly-by,
Career, name entry, rally overview (3D car), track overview, ranking and loading, and the first
race: the car drives and steers, the HUD and the tutorial tips show.

Seen in the log, both as on the phone: `resource missing: data/v3/meshes/*.mtra` followed by a
caught NullPointerException (ck tries an action table for every mesh; most have none), and
RecordStoreNotFoundException for `FL_RMP_OPT` on the first start.

## Cable Connect (the pipe mini-game, class p)
p.a(key, released) maps a key to one of the 3x3 blocks as on the phone's keypad (1..9; up / left /
right / down / fire: 2 / 4 / 6 / 8 / 5), turns it a quarter and shows it pressed (a`Z, e`I) until
the key is let go: on a pad only five blocks could be reached. Port deviation, asked for by the
player: the arrows / d-pad / stick move a cursor (the pressed look, kept on: e`I the cursor,
starting in the middle), fire (A / Cross) turns the block under it, the right soft key (B /
Circle) pauses (ao.b(int), as before); every other key does nothing there. The bar reads "OK" /
"Pause" and the confirm button pressed "OK" (left soft key, ignored there): p.b() marks the screen
a fire screen, so it sends fire. The gas / brake triggers send 2 / 7 (not up / down) so they do
not move the cursor.

## Music
The MIDI tracks need a SoundFont. The shared embedded subset (cpp/assets/soundfont/fishlabs.sf2.zlib
from dist/soundfont/used-notes.json, docs/build/soundfont.md) has only the 11 instruments of DEEP
and GoF; rally's tracks use 30 more, which would make it four times larger (16 MB of samples in
memory on PSP / 3DS for every game). Rally embeds its own subset instead:
dist/soundfont/used-notes-rally.json -> assets/soundfont/rally.sf2.zlib (2.6 MB, 38 instruments;
`cmake -P cpp/cmake/full_build.cmake` or FL_FULL_BUILD makes it; fl_soundfont_sources in CMake).
Without it rally gets the shared one and plays with missing instruments.

## Speed (Vita: the race at 22-35 fps, 3d 19-31 ms a frame)
The time is micro3D on the game thread (renderFigure: vertices, lighting, the painter's sort). On
the PC, per frame: ~45 figures, ~5000 triangles queued, 43 % of the front faces wholly off screen.
Graphics3D::renderFigure now drops a triangle whose three clip-space vertices lie past one plane of
the view volume (what the GPU's clipper drops anyway; near / far not with figure_slices, sky domes
kept), projects each triangle's vertices once, keeps its vertex buffers between figures and rounds
colours without lround, and projects each vertex once per figure (the off-view test reads these
clip positions before a triangle gets its uv and colour). On the PC the race's 3d went from
0.8-1.1 ms to 0.5 ms a frame, half the vertices sent; DEEP, GoF1, GoF2 checked on the PC. Vita
after the first half of this (2026-11-29): 3d 13-23 ms in the race, 30-48 fps (was 19-31 ms,
22-35 fps). The game's own Range of vision (High 3 track tiles around the car, Medium
2, Low 1: c.a(byte)) cuts the geometry further. Vertex buffers are plain statics (not
thread_local: one game thread), and stats.txt splits 3d into cover / sort / emit (prof Sort3D,
Emit3D) for the next step.
Vita after that (2026-11-29): sort ~1 ms and emit ~1 ms of 9-12 ms; the rest is renderFigure itself
(~5000 vertices, ~2400 triangles a frame). So renderFigure now drops a whole figure whose box (the
posed vertices', kept by FigureM) lies past one clip plane before posing any vertex (~27 % of the
race's vertices on the PC: tiles behind and beside the camera), takes the matrix as floats once per
figure and projects in the same loop, skips the blended pass when a figure has no blended polygon,
and flush sorts (key, index) pairs instead of the queued triangles. Vita with these: 3d 8-12 ms
(was 10-14), the race at 45-58 fps; short drops remain.

## The Connected release (the first base, left)
Its names in this section. It holds only data/v3/tracks/t1.w3t and t2.w3t (a track's layout of
the 84 .w3p pieces, all in the JAR). en.c(int) read the layout from the JAR for tracks 0 and 1;
bd.a() (before a race: track n = rally * 9 + position) sent n >= 2 to screen 9 (eh: "This is a
connected version ...", a myFISHLABS login over http://flabso.fishlabs.net) unless cf.a(n) had
downloaded it into the record store. The server is gone: from the third track on the career
stopped there. Its logo read "RALLY MASTER PRO / CONNECTED" (logo_con.png; the port loaded
logo.png in its place). The full release has all layouts, no online module and loads logo.png
itself: neither hook is needed.

## Consoles (2026-11-29, built, not run)
`FL_JAR_RALLY=<full jar>` and `FL_JAR_RALLY_EN=<Connected jar>` in tools/build_all.sh (Switch,
Vita, Linux, PortMaster) and tools/build_psp_3ds.sh (PSP, 3DS); find_jars.py / ci_fetch_jars.py
know `rally_master_pro.jar` (`Main.MainMIDlet`, interface240, t3.w3t) and
`rally_master_pro_connected.jar` (the same without t3.w3t, with Connected/), make_art.py draws the icons from
`logo.png` (without "Connected") and `icon_46x46.png`. Built in WSL Ubuntu-24.04-heroeslore:
rally.nro 11.0 MB, rally.vpk 3.0 MB (title FLJM00004, `ux0:data/Rally_j2me/`), PSP
`PSP/GAME/RALLY/EBOOT.PBP` 7.9 MB, rally.3dsx 5.4 MB / rally.cia 2.7 MB. PortMaster: rally-portmaster.zip 2.1 MB
(cpp/dist/portmaster: `Rally Master Pro.sh`, rally/port.json; the JAR goes to ports/rally/). PSP needed the whole
libpthread (the same change as in the main checkout's uncommitted work).

## Next
- Check on a pad: analog steering, the stick's brake threshold, gas / brake triggers, coasting.
- Port rows step forward only (fire), as the game's toggles: a volume wraps from 100 % to 0 %.
- The Screen option switched while a menu is open (only bg.w / bg.x and the cameras follow).
- The striped menu background is the original's: pattern.png (84x90, every other row 0x595454,
  the rest transparent) tiled over the 3D view. Even at whole scales (the 2x window, 3x); at
  1.7x (a 960x544 snapshot) it beats into wider bands.
- Depth in the race (`Graphics3D::frame_depth`) if the track shows sort errors.
- The port menu's Draw distance does nothing for rally yet (the game has its own Range of vision).
- Menu rows for the mouse.
- A language switched while a menu is open: that menu keeps its texts until the game builds it again.
- Consoles: check on hardware. The public export takes rally with the other tracked files once committed.
