# DEEP controls

The original reads phone keys only. This file lists what each key does, as the bytecode shows it, and the pad and PC keyboard layout of the port (`cpp/games/deep/deep_controls.cpp`).

## How the original reads keys

`dd` (the GameCanvas) keeps its own key mask in `keyPressed` / `keyReleased`. It does not use `getKeyStates`. Each frame, `dd.c()` passes two values to the current screen (`bq` → a `do` subclass):
- `a(int)`: the key just pressed (an edge). The screens compare it with `==`, so only the last press of a frame counts.
- `b(int)`: the mask of held keys. Flight steering and fire read it.

All keys are on / off. Turning ramps up while it is held (`bb.c(J)`: up to 384 ms), as on the phone.

Analog steering (port, [../CONTROLS.md](../CONTROLS.md#analog-steering-stick-and-mouse)): in flight the stick and the mouse hold the direction keys with a share of the turn rate. `br.b(int)` calls `bb.c / d(dt)` for left / right (h = ±1, the bank `i` grows by dt to 384) and `bb.e / f(dt)` for up / down (g = ±1, swapped by Inv. Controls); `bb.b(dt)` turns the sub by `aF * ((g * dt) / 3)` (pitch, also added to `m`) and `aF * ((h * dt) / 3)` (yaw, `l`), then clears g and h. The hooks (`deep_controls.cpp`) give g / h the share in thousandths and aF / 1000 for that update, and stop the bank at the share of 384. Keys and the d-pad run the original unchanged; menus keep the stick on the d-pad logic. The right stick turns the camera about the sub in flight (port, [orbit camera](../CONTROLS.md#orbit-camera-right-stick), hook `ce.a()`).

| Bit | Phone key (QWERTY phones also send these letters) |
|--|--|
| 2 | up, 2 (t, y) |
| 64 | down, 8 (b, v) |
| 4 | left, 4 (d, f) |
| 32 | right, 6 (j, k) |
| 256 | fire, 5 (g, h) |
| 32768 | 1 (e, r) |
| 65536 | 3 (i, u) |
| 512 | 7 (c, x) |
| 1024 | 9 (m, n) |
| 131072 | 0 (space) |
| 2048 | * |
| 4096 | # |
| 16384 | left soft key (-6) |
| 8192 | right soft key (-7) |
| 524288 | clear (-8) |
| 262144 | -11 (a Motorola soft key, the same as the left one in menus) |

## What each key does

The original Help → Controls page (`bu`, strings 21, 12, 22, 323, 137, 23, 24) lists: Fire 5, Auto fire 7, Change weapon 1, Autopilot 9, Boost 3, Camera `*` `0` `#`, Dock 0.

### Flight (`br`)
| Key | Action | Bytecode |
|--|--|--|
| up / down (held) | pitch. Options → Inv. Controls (`ap.c`, on by default) swaps them | `br.b`: `bb.e` / `bb.f` |
| left / right (held) | turn | `br.b`: `bb.c` / `bb.d` |
| 5 / fire (held) | fire the selected weapon | `br.b`: `bb.a(J)` |
| 1 | change weapon (guns / harpoon) | `br.a`: `bb.d()` |
| 3 | boost, once you own a booster | `br.a`: `bb.b()` |
| 7 | auto fire on / off | `br.a`: `br.b` flag |
| 9 | autopilot: opens the target list (S.T.R.E.A.M. OUT, stations); pressed again it switches the autopilot off | `br.a`: `new w`, `bb.a(null)` |
| 0 | dock at a station or enter the S.T.R.E.A.M. when in range (held mask, `br.a(int,int)`); also the front camera | `ad.a(ce)` |
| # | right side camera; again: chase camera | `ad.b(ce)` |
| * | left side camera; again: chase camera | `ad.c(ce)` |
| left soft key | pause menu (Options, Help, Mission, Cargo, Exit) | `br.a`: `bu.d()` |
| right soft key | nothing in flight; closes lists and dialogs | |

In transmissions (`bo`) fire or the left soft key ("Next") turns the page; the right soft key closes. In the target list (`w`) up / down choose, fire takes the target, 9 closes.

### Menus (`bg`, `bu`, station screens `ch`, map `bp`, shop / trade `cn`, `ai`, `ds`, `bv`)
| Key | Action |
|--|--|
| up / down | move in a list |
| left / right | switch station pages (Hangar ↔ Shop, Missions ↔ Job board, Trade ↔ Factory, Status ↔ Medals), change values |
| fire, left soft key | confirm (the left soft key label: OK, Next, Proceed) |
| right soft key | back (label Back / Resume) |
| 0 | on a station screen: that screen's help card |

### Station map (`bp`)
The map opens from the station menu (Map) and when docking at the S.T.R.E.A.M.; `bp.a(int)` reads:

| State | Key | Action |
|--|--|--|
| map, menu shown (`bp.g`, at open) | up / down | Navigate / Species |
| | fire | Navigate: hide the menu, the cursor moves (`bp.h`); Species: the list of caught species (`dq`, `k` 5) |
| map, cursor (`bp.h`) | arrows (held) | move the cursor (`bp.a(II)`, `dt / 20` pixels per ms), kept inside the range circle |
| | fire | the depth map of the stations under the cursor (within half its size of its centre); none: nothing |
| map | left soft key ("Menu") | show / hide the Navigate / Species menu (hiding it turns the cursor on) |
| | right soft key ("Back") | leave the map |
| depth map (`k` 2) | left / right | choose a station |
| | fire, left soft key ("OK") | "Travel to this station?" (`k` 4): left / right Yes / No, fire takes it |
| | right soft key | back to the map |

On the phone fire was 5 and the label "Menu" sat on the left soft key. On a pad the confirm button
would follow that label, so A would only show / hide the menu and the cursor could not be fired.
The port makes the map a fire screen (`bp.d` hook, `cpp/games/deep/deep_widescreen.cpp`;
`menu_fire_screen`, docs/CONTROLS.md):

| Pad | Keyboard | On the map |
|--|--|--|
| d-pad, left stick | arrows, WASD | menu rows; move the cursor; on the depth map choose a station |
| A, ZR | Enter | fire: take the menu row (Navigate), open the depth map under the cursor, ask "Travel to this station?", answer it |
| Start (+) | P, F1 | "Menu": show / hide Navigate / Species |
| B | Esc | back: depth map → map → station |

The bar shows `+ Menu` and `B Back`, and an A cap stands at the cursor's corner while it moves.
The cursor is the original's: a circle a sixth of the map wide (about 105 of 640 canvas pixels),
which takes every station within half its size, so it needs no snapping; several stations under it
are chosen with left / right on the depth map.

At start, the sound screen (`l`): up / down choose, fire or the left soft key confirms, 1 changes the language.

### Name entry (`ct`)
Multi-tap on 2–9 as on a phone keypad; the right soft key or clear deletes a letter; the left soft key confirms. The text goes into `ct.a` (a String, at most `ct`'s int `a` = 10 letters); `bu.c()` takes it (`dj.a(name)`), the right soft key on an empty name goes back (`bu.d(8192)`).

The port replaces the multi-tap with a keyboard (`cpp/app/text_input.cpp`, `cpp/games/deep/deep_hints.cpp`):
- Switch: the system keyboard (swkbd); Vita: the IME dialog. Cancel goes back.
- PC keyboard: type the name; Backspace deletes, Enter takes it, Esc goes back.
- A pad on PC, Steam Deck, PortMaster: a keyboard on screen. D-pad / stick choose, A types, B deletes (on an empty name: back), X space, Start takes the name.
- Up to 16 characters instead of 10: Latin and Cyrillic letters, digits, spaces (the font has them all), as long as the name fits the name row of the window (`bu.c` = 114 px, from x + 10); longer input is cut. The save keeps it with `writeUTF` (`cw`), so any length loads back; the dialogues (`#` in the texts) and the status page wrap it. The on-screen keyboard shows Cyrillic first when the language is Russian.

## Button hints
The soft key bar, Help → Controls and the texts that name keys (strings 270, 271, 342, 343, 346: "Press 0 to dock") show the input of the last device used: PC keys, or the pad's buttons (Xbox, Nintendo, PlayStation shapes). `FL_BUTTONS=keyboard|xbox|nintendo|playstation` fixes the style for checks.

## Port layout

Pad buttons are named by their label. On Nintendo pads (Switch, a Switch Pro Controller or Joy-Cons on PC) A is the right face button and B the bottom one; on Xbox and PlayStation pads A / cross is the bottom one. The front end reads button positions (`SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS=0`) and swaps A↔B, X↔Y for Nintendo pads, so A confirms on every pad. The layout follows the TheWWWorm Abyssal port where the action exists in the original (B back, X/Y face actions, triggers fire, Select camera, Shift boost, E dock, R autopilot, Q auto fire, C camera, Tab change weapon).

| Action | Pad | Keyboard | Phone key |
|--|--|--|--|
| Steer / move in menus | left stick, d-pad | WASD, arrows | arrows |
| Fire / confirm | A, ZR | Space | 5 |
| Back | B | Esc, Backspace | right soft key |
| Pause menu / OK | Start (+) | Enter, P, F1 | left soft key |
| Dock, S.T.R.E.A.M.; station help | X | E | 0 |
| Autopilot (target list) | Y | R | 9 |
| Change weapon (guns / harpoon) | L | Tab, F | 1 |
| Boost | R, L3 | Shift | 3 |
| Auto fire on / off | ZL, R3 | Q | 7 |
| Camera: chase → right → left → chase | Select (−) | C | # then * then * |
| Phone keys as they are | | 0–9, numpad, numpad `*` and `/` (#) | |
| Delete a letter | | Delete | clear |

PS Vita has no ZL, ZR, L3 or R3: fire is A, and auto fire is also in Options. Up / down pitch follows the game's Inv. Controls option.

Two inputs on one phone key (stick and d-pad, A and ZR) act as one: the key is released when the last of them is let go.

The port's settings are rows of the game's Options page (docs/PORT_MENU.md). In a section: up / down pick, left / right (L / R) or A change, B, Start, Select or Esc go back.

Scripted checks: `FL_KEYS="ms:pN"` presses pad input N (`app::Pad`, by label: 0 A, 1 B, 2 X, 3 Y, 4 Select, 6 Start, 9 L, 10 R, 11–14 d-pad, 32 ZL, 33 ZR), `ms:kN` an SDL keycode, `ms:N` a raw phone key.
