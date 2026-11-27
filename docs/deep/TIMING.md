# DEEP: timing and frame rate

How DEEP ties its logic to time, as the bytecode shows it (`reference/deep/pseudo`, `javap`), and how the port paces it.

## Loops

- **Main loop.** `DeepMIDlet.run` runs `dd.c()` (state `1`), then calls `Thread.sleep(2)`, and repeats. Nothing else limits the rate.
- **One frame.** `dd.c()` (synchronized) does the following:
  - reads the keys (`bf.e`, `e`/`f` key latches);
  - calls `bq.b(int keys)`, which goes to the current state's `b(int)` in `ap.a[]`: `l` logo, `bg` menu, `ch` station / hub, `br` flight;
  - ends with `flushGraphics()`.
- **Loading thread.** `cr.run` is the loading screen thread. It calls `a()` (draws the progress screen), then `flushGraphics()`, then `sleep(10)`, while its flag is set. It is not a logic thread.

## The step is a time delta, not a fixed per-frame step

Each state's `b(int)` measures its own delta from the wall clock:

```
a = System.currentTimeMillis(); c = a - b; b = a;   // bg, ch, br, l
```

It then passes `(int)c` down the tree:

- `br.b(int)` (flight) does this:
  - adds the delta to its timers `d`, `e`, `f`, `g` (for example, the hints at `f > 20000` ms);
  - adds it to the play time `dj.b(J)` and to `bf.a(I)`;
  - passes it to the sub `bb.b(J)` and to the world `cy.b(J)` / `cy.c(J)`, which run the figure animations and the light cycle.
- **Sub** `bb.b(long p1)`:
  - movement: `a.a((int)p1 * f)`;
  - turning: `a.c((int)(a * ((g * (int)p1) / 3)))`;
  - pitch: `bb.c/d(long)` add `i += p1` while up or down is held (capped at ±384). When the key is released, pitch returns by `i -= p1 / 5` each frame;
  - timers: `k += p1`, `a += p1`, `b += p1` (with the 600 ms period).
- **AI units** (`bl.a(long)`) and others: `x * dt` with a float factor.
- **Animations** (`dg.a(long)`): the frame is `g + (t - t0) / period`, where `t` is absolute time. So animation already depends only on time.
- **Menus** (`bu`, `bp`, `dc`): scroll and slide by `dt / 2`, `dt / 20.0f`, `dt / 10`.

**Conclusion.** The logic scales by the time delta. There is no fixed step, so there is nothing to interpolate between steps. Rendering already shows the state at the moment of the frame.

## The catch: integer truncation of the delta

Several terms divide the delta as integers before using it:

| Where | Term | dt = 2–4 ms (free loop) | dt = 16–17 (60 Hz) | dt = 13–14 (72 Hz) | dt = 50 (20 Hz phone) |
|---|---|---|---|---|---|
| `bb.b` pitch return | `p1 / 5` | **0** (the sub never levels out) | 3 (180/s, −10 %) | 2 (−28 %) | 10 (200/s, exact) |
| `bb.b` turning | `(g * p1) / 3`, g = ±1 | 0 or 1 (0–60 % of the speed) | 5 (−6…−12 %) | 4 (−10…−14 %) | exact |
| `dc` menu slide | `p1 / 10` | **0** | 1 (−40 %) | 1 | exact |
| `ad`, `dm` | `p1 / 4` | 0–1 | 4 (−0…−6 %) | 3 | exact |
| `bb.a(int)`, `bv`, `at` | `p1 >> 1`, `p2 / 2` | 1–2 | 8 | 6–7 | exact |
| `af` drag | `a *= 1 − p1/100` | close | close | close | close |

The game was written for phone frame rates, about 10–25 frames per second (dt 40–100 ms). At those rates the truncations are small.

## What the port did before the fix

`dd.c` draws into the `GameCanvas` buffer. `flushGraphics` hands the display list to the front end, which draws the latest one on vsync. The game thread was not tied to the screen.

Measured with `FL_DEBUG_FPS=1` (Windows, RTX 4070):

```
fps 375 (dt min 2 avg 2.7 max 4 ms)
```

On a PC this is the original free-running loop (the same as a J2ME emulator with no frame cap). At dt = 2–4 ms:

- `p1 / 5` and `p1 / 10` are 0;
- turning comes out at an uneven fraction of its speed.

So the gameplay was off, not only the smoothness.

## The fix (default)

The fix is in `cpp/app/midlet_game.cpp`. Generated code is untouched.

- **Pacing.** `flushGraphics` (`Host::present`) releases the jrt lock and waits until the front end takes the frame. The timeout is 100 ms, so the game keeps going when the window is minimised or the applet is suspended. As a result the game produces exactly one frame per frame shown.
- **How often a new frame is taken.** The front end takes a new game frame every k-th vsync, with k = round(refresh / 60), when the result lands within 50–75 frames per second. Otherwise it takes one on a 60 Hz clock. The refresh rate comes from `SDL_GetWindowDisplayMode` and is checked again on window events. Vita is fixed at 60.

  | Screen | Game rate |
  |---|---|
  | 60 Hz and 120 Hz | 60 |
  | 144 Hz | 72 |
  | 75 Hz | 75 |
  | 240 Hz | 60 |

  Each game frame stays on screen for a whole number of vsyncs, so there is no judder.
- **Environment variables.**
  - `FL_FPS=N` fixes the rate at N.
  - `FL_FPS=0` restores the original free-running loop, for comparison.
  - `FL_DEBUG_FPS=1` prints the game frames per second and dt once a second.

Measured with the fix (144 Hz monitor):

```
frame pacing: 144 Hz screen, game at 72.0 frames per second
fps 72 (dt min 13 avg 13.9 max 15 ms)
```

With `FL_FPS=60` it runs at 60 frames per second, average dt 16.7. On the 144 Hz screen that gives uneven 2-3 vsync repeats, which is why it is not the default there.

## Speed check against the original loop

- **Load to menu** (first 3D frame), `FL_KEYS=5000:-5`:

  | `FL_FPS` | Load time |
  |---|---|
  | 0 | 11.03 s |
  | default (72) | 11.10 s |
  | 60 | 11.11 s |
  | 20 | 11.33 s |

  Loading flushes are paced too. At 60–72 this costs less than 0.1 s.
- **Menu fly-by camera.** The path is random on each run, so screenshots taken at the same time cannot be compared. Instead, a temporary probe measured the camera position from the view matrix:
  - method: median displacement of the figures over 0.5 s windows, 28 s, two runs per mode;
  - `FL_FPS=0` gave 1875 / 1834 units per second, default 1721 / 1756, `60` gave 1986 / 1827, `20` gave 1653 / 1878;
  - the spread between runs of the same mode is as large as the spread between modes, so camera speed does not depend on the frame rate.
- **Time-driven rotation in flight.** A temporary probe followed the first figure's rotation matrix every 0.5 s for 9 s. The curves for `FL_FPS=0` and the default match to within a few units of 4096. For example, at 5 s the values are 3731/−1671 and 3752/−1625.
- **Not measured automatically: the pitch return in flight.** The dark open water and the scripted keys did not give a clean probe. To check it:
  1. Hold up for a second, then release.
  2. With the default rate, the sub levels out in about 2 s.
  3. With `FL_FPS=0`, it should stay tilted, because `dt / 5 = 0`.

## Consoles

The same code runs on Switch and PortMaster: `SDL_GetWindowDisplayMode` reports 60 Hz there, so the game runs at 60. Vita is fixed at 60. If the game cannot keep up with 60, it simply runs slower with a larger dt, because the logic is time based. The 100 ms wait timeout keeps it from stalling.
