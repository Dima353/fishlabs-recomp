# Galaxy on Fire 2: timing and frame rate

How GoF2 ties its logic to time (`reference/gof2/pseudo`), compared with DEEP (docs/deep/TIMING.md). The two games share the Abyss engine, and the result is the same.

## Loops

- `Main/GOF2MIDlet.run`: runs the current state, then `Thread.sleep(2)`, and repeats. Nothing else limits the rate.
- `Main/n.b()` (the GameCanvas, synchronized) reads the key latch and calls the state's `b(int keys)` through `bi`: `Main/a` (menus), `Main/p` (station), `Main/o` (flight), `Main/f` (Game over).
- `Main/n.d()` (pause screen) keeps its own clock and moves the play time `cf` back by the paused time.

## The step is a time delta

Each state measures its own delta from the wall clock, as DEEP does:

```
a = System.currentTimeMillis(); c = a - b; b = a;     // Main/o.a(int), Main/a, Main/k, Main/p
```

`Main/o.a(int)` (flight) adds it to its timers `e`, `d`, `f`, to the play time `cf.b(long)`, to `a.a(int)` and to the mission clock `cf.b` (count-down), and passes it to the world and the ships. Ship motion, turning and AI use the delta as a `long` or a `float` factor.

## Integer truncation of the delta

The terms that divide the delta as an integer (all in menus, text and small HUD effects; none in ship motion):

| Where | Term | What | dt 14 (72 Hz) | dt 16–17 (60 Hz) | dt 50 (phone) |
|--|--|--|--|--|--|
| `Main/c`, `Main/g` | `p2 / 8` | text box scrolling | 1 (−43 %) | 2 (−0…−6 %) | 6 (−4 %) |
| `cp.b/c(int)` | `p1 / 10` | list scrolling | 1 (−29 %) | 1 (−40 %) | exact |
| `ag` | `p1 / 3` | HUD bar run-down `n` | 4 (−14 %) | 5 (−6…−12 %) | 16 (−4 %) |
| `dr` | `p1 / 2` | camera offset `g` | 7 | 8 | exact |

Shifts of the delta in motion code (`cb`, `av`, `dn`, `ch`: `dt >> 1`, `dt >> 2`) lose less than one unit per frame.

The free-running original on a PC (dt 2–4 ms) would make most of these 0. The port's frame pacing (`cpp/app/midlet_game.cpp`, docs/deep/TIMING.md) gives one game frame per shown frame at 60 (72 on a 144 Hz screen, 75 on 75 Hz), so scrolling is a little slower than on a phone and the gameplay itself is unaffected. `FL_FPS=N` fixes the rate, `FL_FPS=0` restores the free loop, `FL_DEBUG_FPS=1` prints the rate.

The port menu's Frame rate (60 / 30 / 20) applies to GoF2 as to DEEP: 30 and 20 bring the truncated terms closer to the phone's.
