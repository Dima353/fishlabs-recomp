// DEEP on a wide screen: what the layout from getWidth / getHeight alone gets wrong (hooks.txt).
//
// Map (bp.d): station marks are placed in percent of the panel, bf.e = W - 5 wide and
// bf.f = H - 25 high, but the range circle is n = 2 * (bf.e / 6) - 2 pixels both ways
// (bp.b, grown by the range upgrade). On the 240x320 phone it covered 33 % of the map's width
// and 26 % of its height; on 640x360 the same circle covers 70 % of the height. It is drawn as
// an ellipse of the same width and n * (f / e) / (295 / 235) height: the phone's coverage in both
// directions, and exactly the original circle on a portrait screen.
//
// Frustum (am.g(fov, near, far), called from the ag.g hook in deep_language.cpp): am culls every
// object with am.a(du), a sphere against six planes. The side planes 2 and 3 are set from the same
// half angle fov / 2 as the top and bottom ones, a square cone. The picture spans the vertical angle
// and w / h times its tangent across (am.j = am.i * w / h, ag.g's setPerspective). On the portrait
// phone (w / h = 0.75) the cone is wider than the screen; on a landscape canvas it is narrower and
// ships and rocks vanish before the screen edge. The side planes get the screen's own half angle,
// atan(tan(fov / 2) * w / h), where the screen is wider than high; portrait stays as it was.
#include "app/hints.hpp"
#include "app/menu_input.hpp"
#include "classes.hpp"
#include "midp/graphics.hpp"

#include <cmath>

namespace deep_wide {
void widen_frustum(j_am* cam) {
    const int w = cam->f_g__I, h = cam->f_h__I;
    if (w <= h || h <= 0) return;
    constexpr double kPi = 3.14159265358979;
    const double half = double(cam->f_c__I >> 1) * kPi / 2048.0;  // dt units: 4096 = full turn
    const double wide = std::atan(std::tan(half) * double(w) / double(h));
    const int32_t a = int32_t(std::lround(wide * 2048.0 / kPi));
    j_dt::jclinit();
    const int32_t s = j_dt::m_a__I_I(a), c = j_dt::m_b__I_I(a);
    jobj planes = cam->f_a__ALv;
    jrt::field<j_v>(jrt::array<jobj>(planes)->at(2))->m_a__III_V(c, 0, -s);
    jrt::field<j_v>(jrt::array<jobj>(planes)->at(3))->m_a__III_V(-c, 0, -s);
}
} // namespace deep_wide

// Map buttons (bp.a(I), docs/deep/CONTROLS.md). On the station map (bp.k == 0) the original reads
// fire for everything: on the Navigate / Species menu (bp.g) it takes the row, on the cursor (bp.h)
// it opens the depth map of the stations under the cursor box. The left soft key ("Menu") shows /
// hides that menu. The confirm button would press "Menu" by its label, so the map is a
// fire screen: A / Enter press fire, Start the "Menu" soft key; the confirm cap stands at the
// cursor's corner while it moves.
static void deep_map_buttons(j_bp* self) {
    if (self->f_k__I != 0) return;
    app::menu_fire_screen();
    if (self->f_g__Z || !self->f_h__Z) return;
    midp::Graphics& g = jrt::field<j_javax_microedition_lcdui_Graphics>(j_ap::f_a__LGraphics)->g;
    const int x = int(self->f_a__F) + self->f_g__I + 2, y = int(self->f_b__F) + self->f_h__I + 2;
    const int old = g.getColor();
    app::confirm_cap(g, x, y, j_bf::f_a__I);
    g.setColor(old);
}

void jhook::j_bp__m_d___V(j_bp* self) {
    const int e = j_bf::f_e__I, f = j_bf::f_f__I, n = self->f_n__I;
    if (e > 0 && f > 0 && n > 0) {
        midp::Graphics::arc_from = n;
        midp::Graphics::arc_to = int(int64_t(n) * f * 235 / (int64_t(e) * 295));
    }
    self->m_d___V_orig();
    midp::Graphics::arc_from = midp::Graphics::arc_to = 0;
    deep_map_buttons(self);
}
