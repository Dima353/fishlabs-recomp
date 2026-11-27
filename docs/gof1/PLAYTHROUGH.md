# Galaxy on Fire 1: playthrough checks (Windows)

Played on Windows at 640 × 360 (`FL_WINDOW=1280x720`), in English and Russian, with live snapshots (`FL_CONTROL`). Nothing here was run on a console.

## Tools

- `FL_CONTROL=<dir>`: the hidden window is driven while it runs. `<dir>/keys` takes `FL_KEYS` presses, `<dir>/snap` a `.bmp` path, `<dir>/quit` quits.
- `FL_GOF1_AUTOPILOT=1` (`cpp/games/gof1/gof1_debug.cpp`): a check tool, off by default. Scripted keys cannot fly a 3D ship to a waypoint, so the port can steer by itself with the same key bits a player sends. Hooks:
  - `be.a(bz, ad)`: the HUD projects every marked object into camera space. The tool remembers the nearest enemy (`be.a[]`) and the current waypoint.
  - `ay.a(int)`: each flight frame gets left / right / up / down toward the nearest enemy, else the waypoint. It fires when the enemy is on the nose and boosts toward a far waypoint. When an enemy is close and off the nose, it flies straight on with boost until there is room to turn in. Which of up / down raises the nose is learnt during flight.
  - Every 300 frames it prints the number of enemies, the nearest one's distance and health (`bp.d`, the bar under its marker), the waypoint distance and the keys.
- `FL_TRACE_THROW=1` prints every exception jrt throws, including the ones the game catches.

## Route

| Step | Result |
|--|--|
| Main menu, new game, the story screens | ok, both languages; the soft key labels carry the pad caps |
| Hangar dialogue (Maxwell, Hammond portraits) | ok |
| Launch, the tutorial flight (Hammond's radio messages across the top) | ok: waypoints 1–3, the asteroid field, the weapon messages |
| Training targets | ok: hits count (health 100 → 91 → … → 2), all destroyed; "That was the last one" |
| Return and dock at Eden Prime | ok: the station grows as the ship comes in, and docking happens at the waypoint |
| Autosave | `GOF_3.rms` written after the tutorial ("The game is automatically saved after each mission") |
| Station screen, Hangar: Ship, Cargo, Shop | ok, the tabs fill the width; the hints of each screen show |
| Selling cargo | ok: Energy cells 1t → 0t, credits 5000 → 5250, hold 5/10 → 4/10 |
| Menu → Save game, slot 1 | ok: "Game saved.", the slot shows "00:21 Mission 2"; `GOF_0.rms` |
| Help → Controls | ok: the key column lists the pad inputs (RT, X, LT, MENU, LB, Y, RB on an Xbox pad) |
| Restart, Load game, slot 1 (Russian) | ok: "Результат игры загружен.", the station with the same credits |
| Mission 2 (Vlad Borsikov, clear the space junk in 2 minutes) | runs: the briefing, the 28 junk objects, the timer. The autopilot destroyed 22 before the time ran out; "Time out. Try again?" works |

### Not reached

- The star map (`bv`, the two `TiledLayer`s) and the mission board are unlocked later in the story (text 400, "Now the mission board and star map are available to you"). The autopilot is too slow a pilot for the timed missions, so the story past mission 2 was not played. The map code was read in the bytecode only: it lays out from `ab.b` / `ab.c` like every other screen.
- The later story missions (escort, capture, the battleship, the end).

## Findings

- **GAME_A..D were on the wrong keys.** The port gave them to 1, 3, 7, 9, so 1 (change weapon) also fired or toggled auto fire, and 7 turned the camera. The game's Help and tutorial use 7, 9, *, #. Fixed with `GameInfo::game_keys` ([CONTROLS.md](CONTROLS.md)).
- **Hits on targets work.** The earlier session had not seen a hit; the health bars go down and the targets explode.
- **The station "keeping its distance".** On the return to Eden Prime, the station grew as the ship approached, and the ship docked. The earlier observation came from the launch, where the chase camera and the first waypoint lie away from the station. Not reproduced.
- **A caught `NullPointerException`** was printed once, during the first tutorial run near the targets. It was caught by the game (`printStackTrace`), and the flight went on. It did not come back in two more runs with `FL_TRACE_THROW=1`, so its source is not known.
- **A yellow streak below the ship while boosting.** It is a filled shape from the ship toward the bottom of the screen, not one of the one-pixel lines. It is the afterburner trail (`cf`, twelve quads from the ship's centre back along its path), which `ag` queues after `e`'s flush, so it lay over the hull from the centre to the tail. Now queued before the ship and sorted behind it (`ag.a(…ZZ)V`, gof1_jrt.cpp): it streams out from under the tail.
- **Story screens skipped presses.** On a frame longer than a tap, the press and the release reached the game in the same gap, and `ap` (soft key bits set and cleared by keyPressed / keyReleased, read once per frame) never saw it: the narration stalled on the 3D scenes. A release now waits until the game made a frame after its press (midlet_game.cpp).
- **Station and planet names stay English in Russian.** They come from `data/txt/stations.txt` ("Eden Prime"), not from the `.lang` file, as in the Symbian build.
