# Galaxy on Fire 1: widescreen

GoF1 1.1.2 targets 240 × 320 portrait phones. The port runs it on a landscape canvas that fills the console screen, chosen by the same rule as DEEP's (`landscape_canvas` in `cpp/app/main.cpp`, [../deep/WIDESCREEN.md](../deep/WIDESCREEN.md)): 640 × 360 on the Switch, 480 × 272 on the Vita. Portrait stays available with `FL_PORTRAIT=1` or the "Screen" option.

## 2D: laid out from the canvas

`ap` (the GameCanvas) stores `getWidth()` / `getHeight()` in `ab.b` / `ab.c`, and every screen is placed from them:
- panels such as `aj`, `ch`, `ac` and `w` are created as `(5, 5, ab.b - 10, ab.c - 5 - al.a())`;
- the soft key labels sit at `x = 5` and `ab.b - cc.a(24, ab.b)`, on `y = ab.c - al.a() + 2`;
- the HUD markers (`be`) are placed from `ab.b / 2`, `ab.c / 2`.

Some sizes are taken relative to the 176 × 220 phones the game was first made for: `cc.a(v, w) = v * w / 176`, `cc.b(v, h) = v * h / 220`, for example the panel headers `cc.b(16, ab.c)` and the bottom bar `bar.png` scaled to `(ab.b, ab.c)`. On a landscape canvas they grow with the canvas, the same as they do on a bigger phone.

Images loaded through `cc.b(name, w, h)` are scaled by `cc.b(Image, w, h)` with `w / 176` across and `h / 220` down, each on its own, on every canvas, not only on small phones. On 240 × 320 that is 1.36 × 1.45; on 640 × 360 it is 3.64 × 1.64, so the pictures are stretched across. For panels and `bar.png` this is right, they must fill their areas. The content pictures are not: the Fishlabs and Abyss splashes (`f.a`) and the title (`ba.<init>`) go through a hook of `cc.b(String, II)` (`gof1_jrt.cpp`), which passes `w`, `h` giving one scale with their 240 × 320 proportions. The height scale stays the original's, because the menu below the title is laid out from its height, and the width follows it. Both are drawn centred, so they stay in the middle; on 240 × 320 the arguments are unchanged. Not checked yet: the status picture, `rating.png` and `ratingSlider.png` (`bc`), which use the same scaler.

A search for portrait constants (240, 320, 176, 208, 220) finds only those 176 / 220 reference sizes and `ab.c >= 160`, `ab.b >= 176` checks for small phones.

## 3D: the field of view

`bz` is the camera. Its constructor, `bz.a(int)` (boost) and `bz.a(int, int, int)` store `tan(angle / 2)` in `bz.a` (a float) and call `FigureLayout.setPerspective(near, far, angle)`. The subclasses `by`, `cb` and `cm` construct it with 1024. The cinematic scenes (`at`, camera `by`) then set 800, and flight (`ay`, camera `cb`) sets 500, and 500 + boost × 400 while boosting.

The angle spans the screen width. `be.a(bz, ad)` places each HUD marker at `x = w/2 + (w/2 / tan) · X / Z` and `y = h/2 + (h/2 / (tan · h / w)) · Y / Z`, the same scale for both axes. This is the projection the markers must match, and `micro3d` already draws the FOV mode this way.

On a 640 × 360 canvas that angle would leave only 0.56 × tan vertically, against 1.33 × tan in the 240 × 320 original. The picture would be cropped to less than half its height and look zoomed in. The hooks on the three `bz` methods (`gof1_jrt.cpp`, `wide_angle`) widen the angle on a canvas wider than 3 : 4:

```
tan(angle' / 2) = tan(angle / 2) · (320 / 240) · (w / h)
```

The vertical view stays that of the original phone, and the sides open up (Hor+), as in DEEP. Because the game computes `bz.a` from the widened angle, several things follow it without further changes:
- the HUD markers stay on their objects;
- `bz.a(x, y, z, r)`, the camera's cone test `max(|x|, |y|) - r < z · tan`, culls with the widened angle (see the next section for its edge error);
- boost still widens the view, by the same relative amount.

## Culling at the screen edge

Every 3D object (`ai`, `am`, `b`, `bj`, `n`: ships, asteroids, stations, junk) is drawn only when `bz.a(x, y, z, r)` passes, with its centre in camera space and its bounding radius. The test compares `|x| - r` with `z · tan`. The sphere's real distance to a side plane is `(|x| - z · tan) / √(1 + tan²)`, so the test drops a sphere that still overlaps the edge by up to `r · (1 - 1 / √(1 + tan²))`:
- 7 % of the radius at the phone's 44° in flight, hardly visible;
- 27 % at the 87° of a 640 × 360 canvas, where big ships and asteroids vanish while part of them is on screen.

The vertical side is not the problem: the test uses the width's `tan` for `|y|` too, and on a landscape canvas that is wider than the screen.

The `bz.a(IIII)Z` hook (`gof1_jrt.cpp`, already there for the draw distance) runs the original first. On a canvas wider than 3 : 4, a sphere the original drops is kept when it touches the screen's pyramid: `tan` across and `tan · h / w` down, each with the `√(1 + tan²)` plane distance, and within near and far. So it never drops more than the original, and portrait is unchanged.

Checked on Windows, 640 × 360: in the story screens' fly-bys and the tutorial flight (`FL_GOF1_AUTOPILOT`), the hook keeps objects the original would drop several times a second. In those frames an asteroid, the station and a large ship sit across the left or right edge. Portrait 240 × 320 looks as before.

In flight the angle 500 (44° across 240 pixels) becomes about 87° across 640 × 360. The ship and the targets keep the size they have relative to the screen height in the original.

## Canvas per screen

The same as DEEP's: [../deep/WIDESCREEN.md](../deep/WIDESCREEN.md#canvas-per-screen). The Switch gets 640 × 360 (2× handheld, 3× docked), the Vita 480 × 272 (2×), a 640 × 480 handheld 320 × 240 (2×).

## Checked on Windows (640 × 360)

- Main menu over the 3D fly-by, in English and Russian.
- Story screens, the hangar dialogue with both portraits, the bottom bar with the credits.
- Flight: the HUD corners, waypoint markers and distance, radio messages across the top.
- The tutorial: asteroids, the training targets, hits.
- Cameras.
