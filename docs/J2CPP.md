# j2cpp: bytecode → C++ translation

The games' logic is translated into C++ straight from the player's JAR. Nothing is rewritten by hand. The translator lives in `tools/j2cpp/`, the runtime in `cpp/engine/jrt/`.

## Why
The three games together have 310,700 bytecode instructions in 3,950 methods (DEEP 103k, GoF1 67k, GoF2 141k). A hand port class by class, as Heroes Lore was done, would take months and risks quiet differences from the original. The translator keeps the original logic instruction by instruction, and the same tool serves all three games. That is not a proof of identical behaviour: the runtime (`jrt`) has its own limits (reference counting without cycle collection, one global lock instead of per-object monitors, reference arrays without their element type), and semantic checks against a JVM exist only for single cases (exception tables, class initialisation). A system that needs changes (input, interface, enhancements) can get a hand-written replacement for single methods later.

## Pipeline
1. `cmake -DFL_JAR_DEEP=<jar>`: at configure time `tools/j2cpp/gen.py` reads every class of the JAR and writes `build/<preset>/gen/deep/` (`classes.hpp`, one `.cpp` per class, `registry.cpp`, `classes.cmake`).
2. The generated sources are compiled with `cpp/engine/jrt` (the Java and MIDP runtime) and `cpp/app` (front end).
3. At run time the front end reads the manifest, creates the `MIDlet-1` class through the registry, calls `startApp`, and forwards keys and frames.

The generated code is the game's own code. Like the JAR, it never enters the repository (`build/` is ignored). Binaries built this way contain the translated game and are for the owner of the JAR only. A public release must build from the player's JAR on the player's side.

## Translation model (gen.py)
- Class `X` → `struct j_X`; field `f_<name>__<type>`; method `m_<name>__<args>_<ret>`. Obfuscated JARs reuse names across types (`a:I`, `a:Lbq;`), so the type is part of every name. Library types are named by their simple name (`LString`); game classes in a package keep it (`LMain_m`, GoF2 has both `Main/m` and `m`).
- References are `jobj`, an intrusive reference-counted pointer to `j_java_lang_Object`. Reference cycles leak.
- Stack kinds (I J F D A) come from abstract interpretation. Every stack slot and local becomes a typed C++ variable (`s<depth>_<kind>`, `l<slot>_<kind>`), and branches become `goto`.
- Exceptions: `athrow` and runtime errors throw `jrt::Throw`. A method with an exception table runs inside `for (;;) try { switch (entry) … }`; the handler is picked by the last protected `pc`.
- Java semantics: int and long arithmetic wraps, shifts are masked, `/` and `%` throw `ArithmeticException` on zero (with the `MIN / -1` case), and float→int conversion saturates (NaN → 0). Arrays and fields are null-checked and arrays bounds-checked.
- Class initialisation: `jclinit()` runs before `new`, static access and static calls from other classes, with the superclass first.
- Interfaces: separate bases (`jrt::Interface`). `invokeinterface` uses `dynamic_cast`. When a superclass implements an interface method, the generator writes a forwarding override.
- Monitors are no-ops: one Java thread runs at a time.

## Runtime (jrt)
- `core.hpp`: references, arrays, arithmetic, exceptions, string literals (interned), class registry, the global lock.
- `lib.hpp` / `lang.cpp` / `midp.cpp`: every library member the three JARs use. The list comes from `py -I tools/j2cpp/libsig.py <jars>`, which prints the exact C++ declarations. It covers java.lang/util/io, lcdui (Canvas, GameCanvas, Graphics, Image, Sprite, TiledLayer), rms (`<save dir>/<name>.rms`), media (MIDI through TinySoundFont, AMR-NB and WAV clips over `engine/audio/mixer`), io (no network), and Mascot micro3D wrappers over `engine/micro3d`.
- Threads: `Thread.start` runs on a native thread under the global lock. `Thread.sleep` releases it. The main thread takes it to deliver keys and copy frames.
- Frames: `GameCanvas.flushGraphics` hands its display list to the front end. Images and textures used by a frame are held by the list until it is replaced.
- Persistent GameCanvas buffer: older drawing is dropped only once this frame's opaque drawing covers every pixel (`DisplayList::cover`: a bit per pixel; a pixel counts when its centre lies inside an opaque rectangle or triangle, with no slack, an edge two triangles share giving its centres to exactly one of them). **Deliberate deviation:** pixels within 2 of the screen's edge count as covered. GoF2's shop never paints the bottom 2 rows of its 640x360 canvas; on the phone they keep whatever was there, in the port they go blank, because keeping every older frame for them would replay a growing list each frame (up to the 300 000-vertex guard), too slow on the Vita (audit F21).
- micro3D sort key (`Graphics3D::renderFigure`): polygons are drawn far to near by their **farthest vertex**. **Deliberate deviation:** the port sorted by the mean depth, which put a long polygon over a nearer face it lies behind (DEEP's station tubes over the modules' ends, GoF2's stations), so faces flickered in and out as the camera turned. Against a depth-buffer render of the same frames the farthest vertex left 2.5x (DEEP) to 4x (GoF2) fewer wrong pixels; what remains are thin seams where polygons cut each other. GoF1 keeps this painter's order (opaque triangles `depth_always`).
- micro3D depth in DEEP and GoF2 (`Graphics3D::frame_depth`, set in each game's `create_game`). **Deliberate deviation:** the original draws in painter's order only; its sort errors showed as holes and parts swapping as a station turned (DEEP's modules, GoF2's towers). Opaque triangles now test and write a depth buffer cleared once per frame; blended ones test it; the order stays far to near. No extra clears or draw calls.
- GoF2 depth slices (`Graphics3D::figure_slices`). The game sets every object of a scene on a sphere about the eye (|t| ~ 20000, its scale shrunk by the ratio to its true distance) to keep it inside the far plane, so camera depths say nothing about which part is nearer, and it draws objects by layer, not by distance. Each draw call's true distance is |t| over the scale of its matrix rows; the calls of a batch are ranked by it, each gets its own 1/256 of the depth range (nearer call, nearer slice) and inside it its own depth from its nearest to its farthest vertex (`slice_groups`). Haze is off in GoF2: the fog reads the clip z this reshapes. The offscreen depth on PC is 24-bit (16 where a driver refuses it), or the slices are too coarse.
- GoF2 gloss copies (`Graphics3D::equal_copies`): the sphere-map copy of a lit polygon tests depth EQUAL on its triangle's very vertices instead of LEQUAL pulled forward by `glPolygonOffset(-1, -1)`, whose slope term grows on faces seen nearly edge-on and let their gloss come through nearer parts. DEEP and GoF1 keep the offset.
- vitaGL scissor (`GLBackend::draw`): vitaGL emulates the scissor with the stencil, two full-screen passes per `glScissor` / `glEnable(GL_SCISSOR_TEST)` (vitaGL `tests.c` `update_scissor_test`). The scissor is on only for a clip smaller than the frame and set again only when it changes; set per command the menus of DEEP and GoF1 ran at 15-35 fps on the Vita, now 60. The Vita draws straight at 960x544 (`sharp_scale = false`).

## Hooks
Single methods can be replaced by hand-written C++ without touching the translation: `gen.py --hooks <file>` (CMake: the third argument of `fl_translate`, e.g. `cpp/games/deep/hooks.txt`). One entry per line:
- `cls.name(desc)`: the method calls `jhook::j_<cls>__<method>(self, args…)`; the translated body stays as `<method>_orig` for the hook to call.
- `cls.<clinit>`: `jhook::j_<cls>__clinit()` runs after the class initialiser (to change a static constant).

The prototypes are at the end of the generated `classes.hpp`; the game's sources include it and define them. An entry missing from the JAR is reported at configure time.

## Checks
- `FL_SNAPSHOT=x.bmp FL_SNAPSHOT_MS=<ms>`: save a frame at a given time.
- `FL_SNAPSHOT_EVERY=<ms>`: with `FL_SNAPSHOT`, also save a numbered series `x.bmp.1.bmp`, `x.bmp.2.bmp`, … one per period (a whole scripted run in one go).
- `FL_KEYS="ms:code[:hold],…"`: scripted key presses (MIDP codes: -1..-4 arrows, -5 fire, -6/-7 soft keys, 48..57 digits). `kN` sends SDL key N through the event queue (a printable key also types its letter), `pN` a pad input. `mN` a left mouse click at window point (N / 10000, N % 10000). `xN` pushes a stick axis of a scripted pad while held: axis N / 1000 (0 left X, 1 left Y, 2 right X, 3 right Y) to N % 1000 − 100 percent (`0:x150:2000` holds the left stick half right for 2 s, `x1050` is half up). `rN` moves the mouse every frame while held by N / 1000 − 500, N % 1000 − 500 pixels (`r520500`: 20 px right per frame); it steers in flight without taking the real mouse. `FL_STEER_TRACE=1` prints what analog steering turns (docs/CONTROLS.md).
- `FL_CANVAS=WxH`: try another canvas size. `FL_SAVE_DIR`: where record stores go.
- `FL_TRACE_THROW=1`: print every exception jrt throws, also the ones the game catches and hides.
- `FL_CONTROL=<dir>` (desktop): a hidden window driven while it runs. Write FL_KEYS presses (times from now) to `<dir>/keys`, a .bmp path to `<dir>/snap` for the next frame, anything to `<dir>/quit`.
- `FL_KEEP_FRAMES=1`: keep every repeated GameCanvas frame (no `drop_repeated_frame`), to compare snapshots with and without it. `FL_DEBUG_LIST=1` prints the GameCanvas list size every 30 flushes, and every 300 its commands by kind (primitive, blend, textured, depth, haze) with their vertices. `FL_NO_COVER=1` keeps the drawing the frame's opaque 2D and 3D covers (`DisplayList::cover`), `FL_DEBUG_COVER=1` prints the 4x4 cells not fully covered when the list grows past 40 000 vertices. `FL_COVER_JITTER=1` moves every 3D point by up to 0.05 pixel in that count, as another CPU's rounding would (the Switch's fused multiply-add once left single points of a seam uncovered).

Status: GoF2 1.0.3 runs through the menus, the opening, the first station and flight (docs/gof2/README.md). DEEP 1.0.3 (English and the Russian fan build) runs through the Fishlabs logo, the main menu over the 3D station fly-by, name entry and character selection.
