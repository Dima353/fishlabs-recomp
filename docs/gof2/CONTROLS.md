# Galaxy on Fire 2 controls

The original reads phone keys only. This file lists what each key does in flight, as the bytecode shows it, and the pad and PC keyboard layout of the port (`cpp/games/gof2/gof2_controls.cpp`).

## How the original reads keys

`Main/n` (the GameCanvas) keeps its own key mask in `keyPressed` / `keyReleased`, with the same bits as DEEP's `dd` (the Abyss engine): see docs/deep/CONTROLS.md for the bit table. QWERTY phones also send letters (1 = e / r, 3 = i / u, 2 = t / y ...), and the canvas accepts them too. All keys are on / off.

Each frame `Main/n.b()` passes the key just pressed to the current state. The states are `bh.a[0..3]`: `Main/a`, `Main/p` (station), `Main/o` (flight), `Main/f`.

## Flight (`Main/o.b(int)`)

| Phone key | Bit | Action |
|--|--|--|
| 2 4 6 8, arrows | 2 4 32 64 | steer |
| 5, fire | 256 | fire; on a locked station / gate / asteroid: dock, fly in, mine |
| 1 | 32768 | secondary weapon (`b(time, 1)`, when slot 1 is fitted) |
| 3 | 65536 | booster |
| 7 | 512 | auto fire on / off (message 1 / 2) |
| 9 | 1024 | autopilot: off when on; else follow the locked object, else the list (`bl`) |
| 0 | 131072 | camera: turret / rear view (`ch`) |
| left soft key | 16384 | action menu (`Main/l`) |
| `*` or `#` | 2048 / 4096 | skip the opening sequence while the story step is below 2 (`cf.b()`, then the station) |

## Analog steering (port)

In flight the left stick and the mouse hold the direction keys with a share of the turn rate ([../CONTROLS.md](../CONTROLS.md#analog-steering-stick-and-mouse)). `Main/o` calls `dr.b / c(dt)` for left / right (f = ±1; the bank `g` grows by aF * dt to 384) and `dr.d / e(dt)` for up / down (e = ±1; swapped by the invert option); in the turret view (`dr.i`) these turn the turret by dt themselves. `dr.a(dt, …)` turns the ship by `aF * ((e * dt) / 3)` (pitch) and `aF * ((f * dt) / 3)` (yaw, `k`), then clears e and f. The hooks (`gof2_controls.cpp`) give e / f the share in thousandths with aF / 1000 for that update (the cut-off fraction carried to the next tick), a share of dt to the turret, and stop the bank at the share of 384. Keys and the d-pad run the original unchanged; the right stick turns the camera about the ship in flight (port, [orbit camera](../CONTROLS.md#orbit-camera-right-stick), hook `d.c()`) and presses `*` / `#` off flight.

## Port layout

| Action | Pad | Keyboard |
|--|--|--|
| Steer / move in menus | left stick, d-pad | WASD, arrows |
| Fire / confirm | A, ZR | Space, Left Ctrl |
| Back / right soft key | B | Esc, Backspace |
| Action menu / OK (left soft key) | Start (+) | Enter, M |
| Secondary weapon (1) | L, ZL | E |
| Booster (3) | R, L3 | Shift |
| Autopilot (9) | Y | Q |
| Auto fire (7) | Select (−) | F |
| Camera (0) | X, R3 | C |
| Skip the opening (`*` / `#`) | right stick left / right (the cut scenes) | numpad `*` / `/` |

The keyboard digits, numpad `*` and `/` (#) work as phone keys.
