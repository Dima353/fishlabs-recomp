# Galaxy on Fire 2: scripted play-through (Windows)

Checked with the release build on a 640x360 canvas (1280x720 window, 2x) and the original 240x320, in Russian (`Galaxy_on_Fire_2_v1_0_3.jar`, the system language) and English.

## How

- `FL_CONTROL=<dir>` drives a hidden window: `<dir>/keys` (FL_KEYS presses, times from now), `<dir>/snap` (a .bmp path for the next frame), `<dir>/quit`.
- `FL_KEYS` for fixed scripts, `FL_SNAPSHOT` + `FL_SNAPSHOT_EVERY` for series.
- `FL_SAVE_DIR` per run; a copy of the autosave folder starts the next run at the station.
- `FL_TRACE_THROW=1` prints every runtime exception (also caught ones) and each missing resource; `=2` adds the native frames, which need a build with a PDB (`-DCMAKE_BUILD_TYPE=RelWithDebInfo`). The frames name lines in `gen/gof2/j_<class>.cpp`, so the Java method.

MIDP keys: -1..-4 up / down / left / right, -5 fire, -6 left soft key, -7 right soft key, 42 `*`, 57 `9`.

## Steps

| Step | Keys | Seen |
|--|--|--|
| Music prompt, logos | `-5` at 2 s | Fishlabs logo, prompt in both languages |
| New game | `-5` at about 14 s | opening narration, cut scenes |
| Lose the first fight | none; `-6` on "Start" (about 100 s) | the fight, "Game over" → "Load the autosave?" |
| Skip the opening | `42` at about 20 s | Var Hastra hangar, "Game saved", the story dialogue (`-6` × 14) |
| Station menu | `-6`, arrows | Hangar, Space Lounge, Map, Missions locked; Status (status, medals, tip boxes) |
| Load game | menu → Load game → slot 4 "AUTOSAVE" | "Game loaded", the station dialogue again |
| Depart | `-7`, `-5` (Yes) | launch, Keith's and Gunant Breh's lines, the mining tip |
| Target list | `57` (9) | "Select target": Var Hastra station, Asteroid field; the autopilot flies there |
| Help | menu → Help → Instructions / Controls | tips and the controls page with button names |

Widescreen and portrait show the same screens; the HUD has the same elements in both.

## Not reached yet

The mining tutorial (mine 10 tons before the station opens) needs an asteroid locked in the crosshair, which means steering by hand. A pixel-tracking script (steer toward the grey blob nearest the crosshair) steered reliably but did not hold a lock in the asteroid field, so trading, the map, jumps, the later missions and saving into the numbered slots are still to be played (by hand, or with a story save). The Godot port (`../galaxian2me`) has the same story order: mining for Gunant Breh first, then the station opens.

## Findings

- No crash or hang in about 30 minutes of flight and menus.
- The caught exceptions are the original's (README, Findings): missing face layers of race 11 (`faces/11_1_0.png` … `11_3_0.png`, a null stream caught in `at.a`), the first `cn.d()` on a music player that does not exist yet, and `.mtra` files the game probes for (`stat_vossk_*`, `laser3/4`).
- "AUTOSAVE" in the load list (also in Russian) is a constant in the bytecode (`Main/l`), not a text of the language file; "00:00" is the play time of that autosave (made right after the opening).
