# Galaxy on Fire 2: widescreen

GoF2 1.0.3 lays every screen out from `getWidth()` / `getHeight()` (`bh.f` / `bh.g`), like DEEP. The camera `o.a(fov, near, far)` keeps the vertical angle and widens the view (Hor+). The layout is described in [README.md](README.md) ("Port features"). The canvas per screen is the same as DEEP's ([../deep/WIDESCREEN.md](../deep/WIDESCREEN.md#canvas-per-screen)).

## Culling: the side planes

GoF2 uses DEEP's engine camera, under other names (`ba` = DEEP's `am`, `o` = `ag`, `j` = `dt`).
- `ba.a(ax)` tests each object's bounding sphere against six planes. `aq`, `be` and `bz` draw only what passes.
- `ba.a(fov, near, far)` sets the side planes 2 and 3 from the same half angle `fov / 2` as the top and bottom ones, a square cone.
- The picture spans `tan(fov / 2)` up and `tan(fov / 2) · w / h` across (`ba.i = ba.h · w / h`, `o.a`'s `setPerspective`).

On the 240x320 phone the cone is wider than the screen. On 640x360 it covers only `1 / 1.78` of the half width, so asteroids, ships and planets vanished well before the edge.

The `o.a(III)V` hook (`gof2_jrt.cpp`, also used by the draw distance option) calls `widen_frustum` after the original. It resets planes 2 and 3 to the screen's own half angle `atan(tan(fov / 2) · w / h)` when the canvas is wider than high, written through `cy.a(III)` in `j`'s angle units. Portrait keeps the original planes; top, bottom, near and far are unchanged.

`ba.a(cy)` projects a point to the screen with `ba.i` / `ba.h` and checks the full canvas. It is used for markers and effects and was already right.

## Checked on Windows (640x360)

The opening was run with and without the change, snapshots at the same times. The asteroid field and the planet at the left and bottom edges are drawn only with it. Portrait 240x320 looks as before.
