# DEEP play-through on Windows (2026-11-16)

The port played through on Windows (Release, `deep.exe`, canvas 640x360 in a 1280x720 window, fixed-function GL), driven by `FL_CONTROL` (scripted keys and snapshots). JARs: `deep_submarine_odyssey.jar` (English) with `Deep_3D.jar` next to it (Russian through the port's language switch). Nothing here was run on a console.

How it was driven: a hidden window with `FL_CONTROL=<dir>` and `FL_SAVE_DIR=<dir>`. A small Python helper wrote `keys` / `snap` files. A pixel bot aimed by colour at fish (the harpoon rope's end once hooked) and at enemies (red marks) for the parts that need aiming. Gotcha: two `deep.exe` processes reading the same control folder mix their snapshots, which looks like a flickering, half-drawn frame. Kill stale processes first.

## What was played

| Part | Result |
|--|--|
| Start | Music on / off prompt, logos, title fly-by, main menu. Name entry typed on the PC keyboard (Enter takes it), face choice, "keep these settings?". |
| Intro | Fly-by with the scrolling story line, then M.A.I.'s and nemo's transmissions. "Skip the dialogue?" on fire. Pause menu (left soft key) over the intro. |
| Flight | HUD (cargo, depth gauge, station and S.T.R.E.A.M. marks with distance, reticle, weapon icons), turning, pitch (inverted by default), harpoon, auto fire, guns. |
| Fishing | Harpoon a fish, keep it in sight until it gives up. "Yeah! A great catch!". "This one slipped away" dialog when it escapes. |
| Autopilot | Target list (S.T.R.E.A.M. OUT, stations), flies there and docks by itself. "Can't dock while in a mission" before the catch. |
| Station | Arrival dialogue, cargo sold at a fixed price, station menu (Hangar, Missions / Map / Trade locked by the tutorial, Status, System, Depart), "buy the Railgun first" on Depart. |
| Hangar / shop | Ship and items with prices, left / right between pages, Info page (stats), Buy, "Railgun MK I mounted". |
| Status / medals | Both pages with portrait, statistics and the medal list with its scroll bar. |
| Saves | System → Save game into slot 1 ("Game saved"), autosave in slot 4 on arrival. Load game from the main menu brings back the station. The files are `Deep_0.rms`, `Deep_3.rms`, `Deep_Options.rms` in the save folder. |
| Depart | Departure shot with "Tips & Tricks" at the bottom. |
| Map | Map with 200 stations, Navigate / Species, depth map (radiation / pressure bands, stations left / right), "Travel to this station?", entering the S.T.R.E.A.M. (gate cut scene). |
| Fight | After the S.T.R.E.A.M.: [FIGHTING] and [RADAR] tutorials, "Hunt down the pirate!", hits on the pirate (its health in the corner), "HULL 25%" when hit. |
| Death | Too deep: the [PRESSURE] warning, the red top mark, hull damage, then an explosion and "Game Over". Killed by the pirate: "Game Over" → "Load autosave?". Yes loads the autosave. With no autosave yet, it goes back to the main menu. |
| Options | Music Low / Medium / High / Off, Vibration, Inv. Controls (pause → Options). Help → Controls shows the PC keys as caps. |

Checked on every screen above: wide screen layout (640x360), soft key bar with key caps (ENTER / ESC), text, 3D. Sound: the menu / station MIDI plays through the built-in SoundFont, and the AMR effects play in flight (the JAR has a single MIDI track, so flight has no music). Vibration: `rumble 110 ms` is logged for every hit taken (no pad was connected). Russian: the menus, load menu, story transmissions and station menu are in Russian, with the keys named in the story text ("нажми E", "Значит, E - это помощь").

Not reached: Trade, the factory, Missions and the job board (locked until later in the tutorial). Also the rest of the story after the first pirate, and travel beyond Nova Tirando.

## Found and fixed

1. **Story texts named phone keys.** The button hints covered `main.lang` (strings 270, 271, 342, 343, 346), but the tutorial transmissions live in the chapter files `data/lang/<lang>/<n>.lang` (`e.a(I)` from id 622), and those still said "press 9", "press 1 … and 7", "0 key for help". `e.a(I)` now finds the file and string as the original does (counts in `e.a[I]`) and names the bound input in six strings, in both builds: 0.lang 11 (autopilot), 1.lang 3 and 4 (help on the station), 3.lang 1 (autopilot to the S.T.R.E.A.M.), 4.lang 0 (change weapon, auto fire) and 4.lang 7 (change weapon). The digits elsewhere in those files (money, "5 minutes") are left alone. `cpp/games/deep/deep_hints.cpp`.
2. **Range circle on the wide map.** `bp` places the stations in percent of the panel (`bf.e = W − 5` by `bf.f = H − 25`), but draws the range circle `n = 2·(bf.e / 6) − 2` pixels both ways. On the 240x320 phone it covered 33 % of the map's width and 26 % of its height. On 640x360 the same circle covered 70 % of the height, so far more stations looked reachable. `bp.d()` is hooked: the circle of size `n` is drawn as an ellipse `n · (f / e) / (295 / 235)` high. That gives the phone's coverage on a wide screen and exactly the original circle in portrait. The engine part is `midp::Graphics::arc_from / arc_to`, and the hook is in `cpp/games/deep/deep_widescreen.cpp`.

## Looked at, not a bug

- "Fishes caught 0" in Status after the first catch: the catch was an alga, and algae (goods 13–17) are not counted as fish (`dj.g`, as Abyssal notes too).
- The black "FISHLABS" screen after "keep these settings?" is the loading screen before the intro.
- Transmissions over the station show no 3D behind them, and the dialogs with a centred "OK" have no soft key bar: both are as in the bytecode (`bo`, the dialog box).
- The orange glow when pitching far up is the sky dome near the radiation zone.

## Open

- The centred "OK" dialogs (tutorial pages on station screens, "Game saved", "Railgun mounted") take fire, but nothing shows which button that is. A key cap beside "OK" would help on pads.
- Trade, factory, job board and the later story: play on from a save at Nova Tirando.
- The name entry keeps lower-case letters typed on a PC keyboard. The phone's multi-tap gives capitals first. Harmless, the font has both.
