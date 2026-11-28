# Galaxy on Fire 1 controls

## What the original reads
`ap` (the GameCanvas) ORs `getKeyStates()` with its own bits from `keyPressed` / `keyReleased` (1, 3, 0, the soft keys, Clear, the Sony Ericsson back key). `ay.a(int)` (flight) then reads:

| Phone key | Bit | Flight (`ay`) | Elsewhere |
|--|--|--|--|
| Up / Down (2 / 8) | 2 / 64 | pitch (inverted by default, Options) | move in menus |
| Left / Right (4 / 6) | 4 / 32 | turn | move in menus |
| Fire / 5 | 256 | fire (`ag.a(J)`) | select (`an`: `a()`) |
| 7 (GAME_A) | 512 | fire; with Auto fire on (the default), toggles auto fire | |
| 1 | 32768 | change weapon (`ag.c()`) | |
| 3 | 65536 | boost (`ag.a()`) | |
| 0 | 131072 | rear view (`q.a`), again: chase view | |
| * (GAME_C) | 2048 | left side view (`q.c`) | |
| # (GAME_D) | 4096 | right side view (`q.b`) | |
| left soft key (-6) | 16384 | change weapon, as 1 | dialogues: Back |
| right soft key (-7) | 8192 | boost, as 3 | dialogues: Next; `an` menus: back |
| Clear (-8), SE back (-11) | 524288, 262144 | pause menu | `m`: leave the screen |

Each action fires at most every 150 ms (`ay.d` timer); the views every 300 ms.

### GAME_A..D are 7, 9, *, #

The game's Help → Controls lists "(Auto) Fire 7, Change weapon 1, Afterburner 3, Pause C / Back, Change camera *, 0, #". The tutorial says "use the 1 button to switch … among weapons, and the 5, 7 or Fire buttons to fire" and "press the 7 button only one time and the ship will fire automatically". That is the Nokia layout of the game keys: GAME_A = 7, GAME_B = 9, GAME_C = *, GAME_D = #. The port used to give GAME_A..D to 1, 3, 7, 9, as some Sony Ericsson phones do. Then 1 (change weapon) also sent GAME_A, so it fired or toggled auto fire, and 7 turned the camera instead of firing. `GameInfo::game_keys` now sets GoF1's layout (`gof1_jrt.cpp`); DEEP and GoF2 keep 1, 3, 7, 9.

## Analog steering (port)

In flight the left stick and the mouse hold the direction keys with a share of the turn rate ([../CONTROLS.md](../CONTROLS.md#analog-steering-stick-and-mouse)). `ay.a(int)` calls `ag.c / d(dt)` for left / right (d = ±1, l = ±j, j the ship's handling from `ag.a[]`; the bank `e` grows by dt to 384) and `ag.e / f(dt)` for up / down (c = ±1, k = ±j; swapped by the invert option). `ag.b(dt)` turns the ship by `(c * dt) / 3 + k` (pitch) and `(d * dt) / 3 + l` (yaw), then clears c, d, k, l. The hooks (`gof1_controls.cpp`) set k / l so the sum is the share, and stop the bank at the share of 384. Keys and the d-pad run the original unchanged. The right stick turns the camera about the ship in flight (port, [orbit camera](../CONTROLS.md#orbit-camera-right-stick), hook `cb.a(long)`).

## Port bindings (`cpp/games/gof1/gof1_controls.cpp`)

| Action | Pad | Keyboard |
|--|--|--|
| Steer / move in menus | left stick, d-pad | WASD, arrows |
| Fire / select | A | Space |
| (Auto) fire (7): fires; with Auto fire on, toggles it | ZR | R, Left Ctrl |
| Right soft key (Next, back, boost) | B | Esc, Backspace |
| Left soft key (Back in dialogues) | Select (−) | Enter |
| Change weapon (1) | X | Tab, F |
| Boost (3) | ZL, L3 | Shift |
| Rear view (0) | Y | C |
| Left / right view (* / #) | L / R | Q / E |
| Pause (Clear) | Start (+) | P, Delete |

The keyboard digits, `*` and numpad `*` and `/` (#) work as phone keys.

## Button hints (`gof1_hints.cpp`)

- The soft key labels on the bottom bar get the cap of the bound input, left of the left label and right of the right one. The hook is on the text drawing `av.a(Graphics, x, y, String, colour)`, which recognises the bar by its row (`y = height − al.a() + 2`) and the label's side by its position.
- Help → Controls: the key column (text 24) lists the bound inputs of the current device instead of phone keys.
- The English tutorial names the bound inputs instead of phone digits (texts 204, 206, 211). The Russian text names the actions ("кнопку смены оружия"), so it needs no change.

The caps follow the device last used (no setting). On menus the soft key labels get the confirm / back button by their meaning (../CONTROLS.md).
