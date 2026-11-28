# Controls: one logic in all three games

Pad buttons are named by their label: on Nintendo pads (Switch) A is the right face button, on Xbox
pads A is the bottom one, on PlayStation pads the cross (bottom) takes A's place, the circle B's.
The front end reads button positions and swaps them for Nintendo pads, so "A" is always the button
labelled A. Button icons follow the device last used (a pad's family, or the keyboard); nothing is
set by hand (`FL_BUTTONS` still fixes them for checks).

## On every menu, dialogue and message box

A screen counts as a menu while it shows a soft key bar or a list (`cpp/app/menu_input.cpp`; in
flight none of the three games draws either). There:

| Role | Pad | Keyboard | Mouse | What it presses |
|--|--|--|--|--|
| Confirm | A | Enter | left click on a row / the bar | a list with a selected row: FIRE (the selection); else the soft key whose label confirms (OK, Next, Yes, Дальше …), on whichever side the screen puts it. A soft key that opens the screen's menu ("Меню" / "Menu") is not a confirm either: A takes the other label, B / Start / Select press "Меню". GoF1's station (`bk`: tabs Hangar / Bar / Map, in the story only Hangar, "Меню | Дальше"): A opens the selected tab (fire, as the original), Start presses "Дальше" (its cap is Start's), B / Select "Меню" (`menu_step_screen`). GoF1's hangar (`m`: Ship / Cargo / Shop, "Назад | Статус") the same way: A opens the tab, Start "Статус", B / Select "Назад". Inside, the tab's list under the strip of the three tabs: L / R (or left / right) switch tabs, A is the row's action (Ship / Shop: the details, then "Вид", "Купить"; Cargo: transfer mode, left / right move units, A confirms), Start the "Сведения" (details / price; `informs`). A soft key that only shows details ("Информация" / "Information", GoF2's shop and hangar) is not a confirm: A selects the row there (in the shop it starts moving the item; Left / Right then buy or sell, A finishes) and Start opens the details |
| Back | B, Start (+), Select (−) | Esc, Backspace | right click | the soft key whose label leaves (Back, No, Cancel, Exit, Resume, Назад …); on a list without a bar the soft key of its back arrow (GoF1's menus: the left one, ◁ at the bottom left; the station and the pause leave on it only), else the right soft key |
| Move / change | d-pad, left stick | arrows, WASD | wheel | up / down / left / right |
| Switch tabs | L / R | Q / E, Page Up / Page Down | | left / right, on a screen with tabs (GoF2 Status, DEEP's two-tab windows) |

Message boxes the games close with fire only (tips, "Info", Yes / No, a medal won: GoF2 `m`, `bq`,
`Main/j`; DEEP `bo`, `dq`; GoF1 `bn`): Confirm presses fire there whatever the bar under them says,
the confirm cap stands beside their OK, and the bar's confirm label loses its cap meanwhile. The
mouse clicks only the box's buttons then (OK: fire; Yes / No: that answer), a click elsewhere does
nothing; Space and the wheel follow the menu rules, also over flight.

So the button that opened a menu closes it: Start opens the pause menu in flight and Start (or B)
closes it again; a message box opened with A ("Info" in GoF2's hangar) closes with A. This does not
hang on the label: when Start went to the game's own binding and the soft key bar changed after it
(a screen Start opened), Start presses the right soft key there even if its label is not a known
"back" word (DEEP's Russian "Возобн."), also after Start or B came back from a page of that screen
(Help, Options). It is forgotten once no menu is on screen (`cpp/app/main.cpp`, `Router::start`).
A screen where fire acts on the screen itself and the left soft key opens the screen's own menu
(DEEP's station map: `menu_fire_screen`) takes A as fire and Start as that soft key. Space and the
pad's other buttons do not confirm on a menu. Beside the soft key labels the bar shows the confirm
button (A / ENTER) and the back button (B / ESC).

## In flight (no menu on screen): one layout in all three games

The same button does the same thing in every game; where a game lacks the action the button does
nothing. Everything but R3 has a button on the PS Vita too; there the touch panel stands for L2 / R2 / L3 / R3 (below).

| Button | Action | DEEP | Galaxy on Fire | Galaxy on Fire 2 |
|--|--|--|--|--|
| Left stick, d-pad | steer | | | |
| A, ZR | fire | 5 | 5 | 5 (also dock, mine) |
| X, ZL | second weapon (1) | change weapon (guns / harpoon) | change weapon | secondary weapon |
| Y | autopilot (9) | target list | — | autopilot |
| B | DEEP: dock (0); back on menus | dock / enter the S.T.R.E.A.M. | right soft key (boost) | right soft key |
| L | auto fire on / off (7) | 7 | 7 (fire; with auto fire on, toggles it) | 7 |
| R, L3 | boost (3) | 3 | 3 | 3 |
| Right stick | camera: look around the ship ([orbit camera](#orbit-camera-right-stick), port feature) | | | |
| Right stick left / right, off flight | `*` / `#` | | | skip the opening (cut scenes) |
| R3, right stick down off flight | rear / front view (0) | 0: front view | 0: rear view | 0: turret / rear view |
| Start (+) | the game's menu | pause (left soft key) | pause (Clear) | action menu (left soft key) |
| Select (−) | station: depart / go on (Switch: + departs, − opens the menu: the buttons as they lie) | | dialogues: "Back" (left soft key) | |

PS Vita: the rear touch panel (or the front one, or none: Controls -> Touch panel) is cut into
four, as in the GTA SA and re3 Vita ports: top left L2 (ZL), top right R2 (ZR), bottom left L3,
bottom right R3. So R3 (rear view, 0) is a touch at the bottom right.

Button caps: face buttons are round (PlayStation symbols in a disc, A / B / X / Y in a ring); on
consoles the caps never switch to the keyboard's (Enter / Esc), whatever SDL reports.

Keyboard in flight: Space fires, Enter is the left soft key, Esc the right one; the per-game letters
are in each game's CONTROLS.md ([DEEP](deep/CONTROLS.md), [GoF1](gof1/CONTROLS.md),
[GoF2](gof2/CONTROLS.md)).

## Analog steering (stick and mouse)

The originals know only on / off phone keys: a held direction turns the ship at its full rate. In
flight the port makes the stick and the mouse proportional (`cpp/app/steer.cpp`, the games' hooks
in `*_controls.cpp`):

- **Left stick**: a direction goes down past a 15 % dead zone, and its turn rate is the stick's
  share: 0 at the dead zone, a curve up to the full rate at 92 % of the way to the rim. Up / down and
  left / right are separate (each axis on its own). The right stick turns the camera in flight
  ([below](#orbit-camera-right-stick)) and keeps the d-pad logic elsewhere (GoF2's `*` / `#`).
- **Mouse** (PC): the first movement in flight takes the mouse (hidden, relative mode); its speed
  steers like a stick, smoothed over a few frames, so a steady move gives a steady turn and the
  turn stops when the mouse stops. The left button fires while the mouse is held. Any menu, message
  box or the port's menu lets the mouse go (the cursor comes back); the next movement in flight
  takes it again.
- **Keys, d-pad, scripted keys**: unchanged, the full rate (the original). When a key and the stick
  hold the same direction, the key wins.
- **Menus**: the stick keeps the d-pad logic (past half, let go under a quarter).
- **Invert**: the game's own option (Inv. Controls in DEEP, invert in GoF1 / GoF2) swaps up and down
  for the stick and the mouse as for the keys; the port adds none of its own.

Controls → **Analog steering**: Low / Normal (default) / High, or Off (the original on / off feel:
the stick presses a direction past half, the mouse does not steer). Low gives a softer stick curve
(exponent 2.2) and needs a faster mouse (1500 px/s for the full rate); Normal 1.6 and 900 px/s;
High 1.1 and 500 px/s.

How it reaches the games: the stick still holds the direction key, so each game runs its own
steering code at its own tick; the hooks scale what one update turns:

| Game | Key → direction | Update (turn per tick) | Scaled through |
|--|--|--|--|
| DEEP | `br.b(int)` → `bb.c / d(dt)` (h = ±1), `bb.e / f(dt)` (g = ±1) | `bb.b(dt)`: `aF * ((g or h) * dt / 3)` | g / h in thousandths of the share, aF / 1000 for that update |
| GoF1 | `ay.a(int)` → `ag.c / d(dt)` (d = ±1, l = ±j), `ag.e / f(dt)` (c = ±1, k = ±j) | `ag.b(dt)`: `(c or d) * dt / 3 + k or l` | k / l set so the sum is the share |
| GoF2 | `Main/o` → `dr.b / c(dt)` (f = ±1), `dr.d / e(dt)` (e = ±1) | `dr.a(dt, …)`: `aF * ((e or f) * dt / 3)` | as DEEP; the turret view gets a share of dt |

DEEP and GoF2 cut the fraction off a turn of a few units a tick (DEEP 4, GoF2 7 at 60 frames per
second), so a small share would round to no turn at all; the part cut off is carried to the next
tick (`app::steer_units`), and the mean turn is the share. The bank a turn tilts the ship to (384
in all three) stops at the same share of it. A stick let go keeps its share for the game's next
tick (the games read the release one tick late), so it does not turn once more at the full rate.
Only the player's ship goes through these methods (each is called from the flight screen alone).

`FL_STEER_TRACE=1` prints the yaw share, the yaw and dt of every 10th turning update; scripted checks:
`FL_KEYS` `xN` (a stick axis) and `rN` (mouse movement), see `docs/J2CPP.md`. The hidden check window
(`FL_CONTROL`) never takes the real mouse.

Checked on Windows (2026-11-20) with `FL_CONTROL`, scripted keys and the trace, in each game's first
flight (yaw per tick at about 14 ms; keys unchanged):

| Input | DEEP | GoF1 | GoF2 |
|--|--|--|--|
| Key left / right | 4 | 24 | 7 |
| Stick 80 % (share 0.76) | 3 | 20 (at longer ticks) | 6 |
| Stick 50 % (share 0.28) | 1–2, mean ≈ 1.3 | 7 | 2 |
| Stick 30 % (share 0.07) | 1 every third tick | | |
| Mouse 600 px/s (share 0.67) | 3 | 16 | 5 |
| Mouse 1200 px/s | | | 7 (full) |

Up on the stick gives no yaw; a pad and the real mouse were not used (no pad here); Switch: built,
not run.

## Orbit camera (right stick)

**Deliberate deviation (port feature, always on).** The originals have fixed camera positions only
(chase, side, rear / front views on `*`, `#`, 0). In flight the port's right stick turns the camera
about the point it looks at, just above the ship / sub: left / right all the way round (yaw 360°),
up / down to 75° (pitch). Pushed, it turns at a rate that grows with the push (an 18 % radial dead
zone, a curve to the full rate at 92 %: about 180° / s across, 125° / s up and down); stick up looks
up (the camera goes below the ship). Let go, the camera swings back behind the ship the short way
round (time constant 160 ms). It works with every view of the game (a side view turns about the same
point) and is put back at once when a game or port menu opens. In flight the right stick no longer
presses `*` / `#` / 0 (the side and rear views keep their keyboard keys, DEEP Select, and R3 for 0);
off flight it does as before (GoF2's opening skip in the cut scenes).

Only the picture turns: the ship flies and fires along its own nose; the HUD marks the games project
with the camera follow the turned picture (not checked one by one); GoF1 / GoF2's crosshair in the middle
of the screen is not the ship's aim while the camera is turned.

How: each game's chase camera runs unchanged, then a hook turns what it set up. The eye the camera's
smoothing follows stays the original's, so letting go of the stick goes straight back to the
original picture (`app::orbit_*` in `cpp/app/steer.cpp`, hooks in `*_controls.cpp`):

| Game | Chase camera | What it sets | The hook |
|--|--|--|--|
| DEEP | `ce.a()` | eye c → sub matrix × g (1/256 a call), look at sub matrix × f, frame (d, a, b) from the sub's up, set on its node `ae` | turns eye (about the look point), d, a, b; sets them on the node again |
| GoF1 | `cb.a(long)` | eye a → ship matrix × d (1/8), look b = ship matrix × c − a, up e; `lookAt(a, b, e)` | turns eye, look and up about a + b; `lookAt` again |
| GoF2 | `d.c()` | as DEEP (1/8, the hit shake), node `ar` | as DEEP |

Checks: `FL_ORBIT=yaw,pitch` (degrees) holds a fixed turn without a pad. Checked on Windows
(2026-11-28) with `FL_CONTROL` in each game's first flight: 90° shows the ship side-on with its nose
to the left of the screen in all three, 45° up shows its underside (DEEP: the surface light above),
180° (GoF2) its front; without the variable and the stick the frames are the original's. A real pad
was not used; consoles: not run. The 3DS C-stick and the PSP have no analog right stick: no orbit there.

## The port's settings

Inside each game's own Options page (title menu, pause menu, GoF2's station "Game Options"): the page
lists Sound, Controls, Graphics, Screen; Confirm opens one, drawn by the game in its own window and
rows ("Label: Value"); Confirm or right gives the next value, left the previous; Back returns to the
list, Back again leaves the page (the game saves its own options then). See [PORT_MENU.md](PORT_MENU.md).

Checked on Windows with scripted pad presses (`FL_KEYS` `pN`): DEEP and GoF1 Options and sections;
GoF2 dialogues (A: Next), the hangar's Info box (A closes it), the station's Game Options, Start
closing the menu it opened; GoF2's Status tips ([STATUS], [MEDALS]) closed with A, tabs with L / R
and Q / E. DEEP in Russian: Start opens and closes the pause menu in flight ("Возобн."), also after
Options or Help; at the station Start still shows / hides the station menu; the station map: A on
Navigate, A on the cursor (depth map), A on a station ("Travel?"), Start shows / hides Navigate /
Species, B back. DEEP's and GoF1's message boxes and DEEP's tabs: by the bytecode only. Not run on consoles.

GoF2's "Game saved / loaded" line at the station's arrival goes away after 6 seconds by itself
(Main/p, `e < 6000`; fire skips it): the original's timer, not a key from the port.
