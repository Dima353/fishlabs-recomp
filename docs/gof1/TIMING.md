# Galaxy on Fire 1: timing and frame rate

How GoF1 ties its logic to time, from the bytecode (`reference/gof1/pseudo`), and how the port paces it. It works the same way as DEEP: [../deep/TIMING.md](../deep/TIMING.md).

## Loops

- `GOFMIDlet.run` calls the canvas frame, then `Thread.sleep(2)`, and repeats. Nothing else limits the rate.
- Each state measures its own delta from the wall clock and passes it down: `a = System.currentTimeMillis(); c = a - b; b = a` in `ay` (flight), `at` (cinematic scenes), `an` (menus), `bk`, `bv` (map), `cp`, `m` (station).
- Animations and timers add the delta: radio messages last `lines × 1500 + 1500` ms (`bt`), tutorial triggers wait for times such as 2000 or 25000 ms (`cn` type 5), and the flight's key repeat is 150 ms (`ay.d`).

So the logic scales with time. There is no fixed step.

## Integer truncation of the delta

As in DEEP, a few terms divide the delta as integers before using it:

| Where | Term | dt 2–4 ms (free loop) | dt 13–17 (60–72 Hz) | dt 50 (20 Hz phone) |
|--|--|--|--|--|
| `ag.a(long)` (the player ship) turning | `(c · dt) / 3` | 0–1 (0–75 % of the speed) | 4–5 (−6…−10 %) | exact |
| `ag.a(long)` roll return | `e ∓ dt / 5` | **0** (the ship never levels) | 2–3 (−10…−28 %) | exact |
| `au` (AI ships) | `dt / b`, `dt / 3` | 0 for b > dt | close | exact |
| `bv` (map scroll) | `c / 10` | 0 | 1 | exact |

At the 2–4 ms of a free-running loop on a PC, the player's ship would barely turn and never level out. The AI would turn by fits.

## The port

The fix is the same as DEEP's, in `cpp/app/midlet_game.cpp`, for every game. `flushGraphics` waits until the front end takes the frame, and the front end takes one every k-th vsync, k = round(refresh / 60), when that lands within 50–75 frames per second. Otherwise it takes one on a 60 Hz clock. So GoF1 runs at 60 frames per second on 60 Hz and 120 Hz screens, and at 72 on 144 Hz. The port setting "Frame rate" offers 60, 30 and 20 ("as phone"). `FL_FPS=N` fixes the rate, and `FL_FPS=0` gives the original free-running loop.

Checked on Windows: the log says `frame pacing: 144 Hz screen, game at 72.0 frames per second`. The ship turns and levels out, and the tutorial's timed radio messages come at their times.
