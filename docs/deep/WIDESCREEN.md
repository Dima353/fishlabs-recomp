# DEEP widescreen

DEEP 1.0.3 targets the Sony Ericsson K800i (240x320, portrait). The port runs it on a landscape canvas that fills the console screen. Portrait stays available: `FL_PORTRAIT=1`.

## Why it works without overrides

Fishlabs built one code base for many handsets, so the game takes every size from the canvas:
- `dd` (the GameCanvas) stores `getWidth()` / `getHeight()` in `ap.e` / `ap.f` in its frame step `dd.c()`.
- Full-screen panels use `bf.e = ap.e - 5` and `bf.f = ap.f - 25`. The soft key bar, dialogs, transmissions (`bo`), station screens (`ch`, `cn`, `ai`, `ds`, `bv`) and lists all use them. Menus (`bu`, 114 px wide) are centred with `(ap.e - c) >> 1`.
- The flight HUD (`bf`, `br`) places bars and markers from `ap.e` / `ap.f`.
- The map (`bp`) sizes its cells from the panel width (`c / 6`) and places stations in percent of the panel: `e + x% * c`, `f + y% * d`. On a landscape canvas the map is wider, with the same layout.
- The bytecode has no portrait constants. A search for 176 / 208 / 220 / 240 / 320 finds only `if (ap.f > 176)` in `bu` (small screens) and unrelated values.
- 3D: `ag.g(fov, near, far)` sets the near-plane height from the angle (`8192 * near * sin / cos`) and its width from height × `w / h`. The vertical angle stays fixed and the view widens (Hor+), as in the Godot remake (`../abyssal`, a vertical `camera.fov = 65`). Ships keep their on-screen height relative to the screen.

So no `class.method` overrides were needed, and `tools/j2cpp/gen.py` has no override table. If a screen turns out to need one later, add it there.

## Culling: the side planes

`am` (the camera behind `ag`) drops every object before drawing with `am.a(du)`, a bounding sphere tested against six planes (`u.a(am, t)` and `ay.a(am, t)` draw only what passes). `am.g(fov, near, far)` sets the side planes 2 and 3 from the same half angle `fov / 2` as the top and bottom ones, a square cone. The picture spans `tan(fov / 2)` up and `tan(fov / 2) · w / h` across (`am.j = am.i · w / h`, the same as `ag.g`'s `setPerspective`).

- On the 240x320 phone (`w / h = 0.75`) the cone is wider than the screen, so nothing popped.
- On 640x360 it covers only `1 / 1.78` of the half width. Ships, fish and station parts vanished well before the screen edge.

`deep_wide::widen_frustum` (`deep_widescreen.cpp`), called from the `ag.g` hook (`deep_language.cpp`, also when the draw distance option re-applies the camera), resets planes 2 and 3 to the screen's own half angle `atan(tan(fov / 2) · w / h)`. It does this only when the canvas is wider than high, so portrait keeps the original planes. Top, bottom, near and far are unchanged. The planes are written through `v.a(III)` like the original, in `dt`'s angle units.

Checked on Windows, 640x360, title fly-by with and without the change (same times): a fish at the top-right edge and the station's left block are drawn only with it. Portrait 240x320 looks as before.

## Canvas per screen

`landscape_canvas` in `cpp/app/main.cpp` picks the canvas at start (`GameInfo::widescreen`):
- the smallest integer scale `k` with `screen_h / k <= 360`;
- but not below 240 lines while a smaller `k` fits;
- the canvas is `screen / k`, and its width is at most 2:1 (wider screens get side bars).

| Screen | Canvas | Scale |
|--|--|--|
| Switch handheld 1280x720 | 640x360 | 2x, full screen |
| Switch docked 1920x1080 | 640x360 | 3x, full screen |
| Vita 960x544 | 480x272 | 2x, full screen |
| 640x480 (PortMaster) | 320x240 | 2x |
| 720x720 (PortMaster) | 360x360 | 2x |
| 480x320 | 480x320 | 1x |
| 854x480 | 427x240 | 2x |
| 1280x800 (Steam Deck) | 426x266 | 3x, 2 px bars |
| 3440x1440 (PC) | 720x360 | 4x, side bars |

The Switch uses 640x360 in both modes, so docking mid-game keeps an integer scale. At 2x handheld its pixels are as large as the Vita's and as in the portrait build. The canvas does not change after start, because the game caches sizes in statics.

Where the size comes from:
- Switch: 1280x720 (fixed);
- Vita: 960x544 (fixed);
- PC and PortMaster: the desktop display mode from SDL;
- PC with `FL_WINDOW=WxH`: that window size.

A screen taller than it is wide keeps the portrait canvas.

## Overrides for checks

- `FL_PORTRAIT=1`: the original 240x320.
- `FL_CANVAS=WxH`: any size; it wins over both.

## Checked on Windows

Canvases: 640x360, 480x272, 426x240, 400x240 and 320x180.

Screens:
- sound prompt and logos;
- main menu, load game, name entry, character choice and the settings dialog;
- the intro and transmissions with "skip the dialogue";
- station menu, hangar and shop, status and medals, tutorial pop-ups;
- flight HUD (cargo bar, frame, markers, harpoon), the target list (9) and autopilot;
- pause menu, options, mission, help menu.

The station map and the help pages (Instructions, Controls, Credits) were checked in the bytecode only. In the tutorial save the map is locked, and the scripted runs did not reach the help pages.

The 320x180 canvas also works, but it is tight for lists. The canvas rule keeps at least 240 lines.
