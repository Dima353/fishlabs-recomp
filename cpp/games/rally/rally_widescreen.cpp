// RallyMaster Pro on a wide screen (hooks.txt). The game lays out every screen and the HUD from
// getWidth / getHeight (dn.a(): bg.w, bg.x), and its camera (bk.f(fov, near, far)) takes fov as
// the vertical angle and the width from w / h (FigureLayout.setPerspective): Hor+ by itself.
//
// Frustum (bp.f(fov, near, far), the camera's base): bp culls with bp.a(aj), a sphere against six
// planes. The side planes 2 and 3 are set from the same half angle fov / 2 as the top and bottom
// ones, a square cone. On the portrait phone (w / h = 0.75) it is wider than the screen; on a
// landscape canvas it is narrower, and track parts and trees at the screen's sides would vanish
// before its edge. The side planes get the screen's own half angle, atan(tan(fov / 2) * w / h),
// where the screen is wider than high; portrait stays as it was (as DEEP's am).
#include "classes.hpp"

#include <cmath>
#include <vector>

namespace {
// The cameras made so far, so a canvas changed by the Screen option resizes them; the latest few.
std::vector<jobj> g_cameras;
void remember(j_bp* cam) {
    for (auto& c : g_cameras)
        if (c.get() == cam) return;
    g_cameras.push_back(jobj(cam));
    if (g_cameras.size() > 8) g_cameras.erase(g_cameras.begin());
}

void widen_frustum(j_bp* cam) {
    const int w = cam->f_d__I, h = cam->f_e__I;
    if (w <= h || h <= 0) return;
    constexpr double kPi = 3.14159265358979;
    const double half = double(cam->f_a__I >> 1) * kPi / 2048.0;  // fs units: 4096 = full turn
    const double wide = std::atan(std::tan(half) * double(w) / double(h));
    const int32_t a = int32_t(std::lround(wide * 2048.0 / kPi));
    j_fs::jclinit();
    const int32_t s = j_fs::m_a__I_I(a), c = j_fs::m_b__I_I(a);
    jobj planes = cam->f_a__ALaj;
    jrt::field<j_aj>(jrt::array<jobj>(planes)->at(2))->m_a__III_V(c, 0, -s);
    jrt::field<j_aj>(jrt::array<jobj>(planes)->at(3))->m_a__III_V(-c, 0, -s);
}
} // namespace

void jhook::j_bp__m_f__III_V(j_bp* self, int32_t fov, int32_t znear, int32_t zfar) {
    remember(self);
    self->m_f__III_V_orig(fov, znear, zfar);
    widen_frustum(self);
}

namespace app {
// The Screen option changed the canvas: the size the game took in dn.a(), and every camera's
// size, projection, centre and frustum (bk.f(III) sets them from bp.d / e). Screens laid out
// before (the open menu) keep their layout until the game builds them again.
void rally_canvas_changed(int w, int h) {
    j_bg::f_w__I = w;
    j_bg::f_x__I = h;
    for (auto& c : g_cameras) {
        auto* cam = static_cast<j_bp*>(c.get());
        cam->f_d__I = w;
        cam->f_e__I = h;
        cam->m_f__III_V(cam->f_a__I, cam->f_b__I, cam->f_c__I);
    }
}
} // namespace app
