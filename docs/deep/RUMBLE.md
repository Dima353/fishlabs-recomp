# DEEP: vibration

From the JAR bytecode (`reference/deep/javap`). All game vibration goes through one helper:

```
ap.a(int ms):  if (ap.b) ap.a /*Display*/ .vibrate(ms)
```

`ap.b` is the game's own **Options → Vibration** switch: on by default (`ap.<clinit>`), toggled in `bu.c()`, saved in the `Deep_Options` record store (`cw.a` / `cw.b`, second boolean).

## Calls

There are three, nothing else calls `Display.vibrate`:

| Where | When | ms |
|---|---|---|
| `bb.b(J)` (the player sub, every logic tick) | shield + armour + hull (`cm.a()` = `c + d + a`) is below the lowest total seen so far (`bb.j`). That is any hit: gun, harpoon, torpedo, mine, ramming, all through `cm`. `bb.j` then takes the new total, so a sub repaired at a station does not buzz again until it drops below that mark. `bb.a()` (from `br`) resets the mark. | 110 |
| `br.h()` | the sub is destroyed (`cm.a() <= 0`, game over screen `z`) | 0 (stop) |
| `bu.c()` | Options: Vibration switched on (a preview buzz) | 150 |

No explosion, collision or alarm has its own call: they vibrate only when they take shield, armour or hull. A stream of hits in successive ticks calls `vibrate(110)` once per tick.

`com/nokia/mid/ui/DeviceControl` is used only for `setLights(0, 100)` (backlight on, `ad`, six calls); its `startVibra` is never called.

## Port

`jrt::Host::vibrate(ms)` → `app::rumble_request` (`cpp/app/rumble.cpp`); the main loop applies it in `app::rumble_update`:

- ms > 0 runs the motors until now + ms; a new request extends that end time, never adds up. A burst of hits is one buzz that ends 110 ms after the last hit.
- ms = 0 stops them.
- A phone motor has one strength. On pads: low (heavy) / high (light) motor 0.15 / 0.22 (weak), 0.3 / 0.45 (medium, the default), 0.6 / 0.9 (strong: the old fixed level, Abyssal's `buzz`), from the port menu's Vibration strength (`app::set_rumble_strength`). `app::rumble_test()` plays a 200 ms buzz at the chosen strength, sent even while one runs (the menu's preview).
- PC, Vita, PortMaster: `SDL_GameControllerRumble` on every open pad.
- Switch: libnx `hidSendVibrationValues` on the handheld Joy-Cons and player 1 (Pro Controller, Joy-Con pair or single). devkitPro SDL2 2.28.5 reports no rumble and its calls do nothing.
- `app::set_rumble_enabled(bool)`: a front-end switch on top of the game's option, on by default (for the port settings menu).
- The first 8 requests go to stdout: `rumble 110 ms: <pad> ok` (`unsupported` where SDL has no rumble for the pad, `no pad` with none).
