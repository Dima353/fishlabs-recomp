// Galaxy on Fire 1: pad and PC keyboard -> the phone keys the original reads. What each phone key
// does, from the bytecode (ap.keyPressed bits, ay flight, an / m screens): docs/gof1/CONTROLS.md.
#include "app/app.hpp"
#include "app/platform.hpp"
#include "app/steer.hpp"
#include "classes.hpp"

#include <SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace app {
namespace {

// The pad layout shared by the three games (docs/CONTROLS.md): A / ZR fire, X / ZL the second weapon
// (1), Y the autopilot (9), L auto fire (7), R / L3 boost (3), the right stick the camera in flight
// (app/steer.hpp; off flight left '*', right '#', down 0), R3 the rear view 0, Start the game's menu.
// It fits the Vita's buttons but for 0 in flight (R3); Select departs from a station (menu_input.hpp).
const Bind PAD[] = {
    {PAD_UP, {KEY_UP}}, {PAD_DOWN, {KEY_DOWN}}, {PAD_LEFT, {KEY_LEFT}}, {PAD_RIGHT, {KEY_RIGHT}},
    {PAD_LS_UP, {KEY_UP}}, {PAD_LS_DOWN, {KEY_DOWN}}, {PAD_LS_LEFT, {KEY_LEFT}}, {PAD_LS_RIGHT, {KEY_RIGHT}},
    {PAD_A, {KEY_FIRE}},          // fire; menus: select
    {PAD_ZR, {KEY_FIRE}},
    {PAD_B, {KEY_SOFT_RIGHT}},    // right soft key: dialogues "Next", menus back; flight: boost
    {PAD_X, {KEY_NUM1}},          // 1: change weapon
    {PAD_ZL, {KEY_NUM1}},
    {PAD_L, {KEY_NUM7}},          // 7 (GAME_A): fire; with Auto fire on, toggles it
    {PAD_R, {KEY_NUM3}},          // 3: boost
    {PAD_L3, {KEY_NUM3}},
    {PAD_START, {KEY_CLEAR}},     // flight: pause menu
    {PAD_SELECT, {KEY_SOFT_LEFT}},// left soft key: dialogues "Back"
    {PAD_RS_LEFT, {KEY_STAR}}, {PAD_RS_RIGHT, {KEY_POUND}},  // * / # (GAME_C / D): left / right side view
    {PAD_RS_DOWN, {KEY_NUM0}}, {PAD_R3, {KEY_NUM0}},          // 0: rear view (again: chase view)
};

const Bind KEYBOARD[] = {
    {SDLK_UP, {KEY_UP}}, {SDLK_DOWN, {KEY_DOWN}}, {SDLK_LEFT, {KEY_LEFT}}, {SDLK_RIGHT, {KEY_RIGHT}},
    {SDLK_w, {KEY_UP}}, {SDLK_s, {KEY_DOWN}}, {SDLK_a, {KEY_LEFT}}, {SDLK_d, {KEY_RIGHT}},
    {SDLK_SPACE, {KEY_FIRE}},
    {SDLK_RETURN, {KEY_SOFT_LEFT}}, {SDLK_KP_ENTER, {KEY_SOFT_LEFT}}, {SDLK_F1, {KEY_SOFT_LEFT}},
    {SDLK_ESCAPE, {KEY_SOFT_RIGHT}}, {SDLK_BACKSPACE, {KEY_SOFT_RIGHT}}, {SDLK_F2, {KEY_SOFT_RIGHT}},
    {SDLK_p, {KEY_CLEAR}}, {SDLK_DELETE, {KEY_CLEAR}},            // pause
    {SDLK_LSHIFT, {KEY_NUM3}}, {SDLK_RSHIFT, {KEY_NUM3}},         // boost
    {SDLK_TAB, {KEY_NUM1}}, {SDLK_f, {KEY_NUM1}},                 // change weapon
    {SDLK_c, {KEY_NUM0}}, {SDLK_q, {KEY_STAR}}, {SDLK_e, {KEY_POUND}},  // rear, left, right view
    {SDLK_r, {KEY_NUM7}}, {SDLK_LCTRL, {KEY_NUM7}},                   // (auto) fire
    {SDLK_0, {KEY_NUM0}}, {SDLK_1, {KEY_NUM1}}, {SDLK_2, {KEY_NUM2}}, {SDLK_3, {KEY_NUM3}}, {SDLK_4, {KEY_NUM4}},
    {SDLK_5, {KEY_NUM5}}, {SDLK_6, {KEY_NUM6}}, {SDLK_7, {KEY_NUM7}}, {SDLK_8, {KEY_NUM8}}, {SDLK_9, {KEY_NUM9}},
    {SDLK_KP_0, {KEY_NUM0}}, {SDLK_KP_1, {KEY_NUM1}}, {SDLK_KP_2, {KEY_NUM2}}, {SDLK_KP_3, {KEY_NUM3}}, {SDLK_KP_4, {KEY_NUM4}},
    {SDLK_KP_5, {KEY_NUM5}}, {SDLK_KP_6, {KEY_NUM6}}, {SDLK_KP_7, {KEY_NUM7}}, {SDLK_KP_8, {KEY_NUM8}}, {SDLK_KP_9, {KEY_NUM9}},
    {SDLK_KP_MULTIPLY, {KEY_STAR}}, {SDLK_KP_DIVIDE, {KEY_POUND}}, {SDLK_HASH, {KEY_POUND}}, {SDLK_ASTERISK, {KEY_STAR}},
};

} // namespace

extern const Controls GOF1_CONTROLS;
const Controls GOF1_CONTROLS{PAD, int(sizeof PAD / sizeof PAD[0]), KEYBOARD, int(sizeof KEYBOARD / sizeof KEYBOARD[0])};

} // namespace app

// ---- The ship's attitude
// k.d(pitch, yaw, roll) turns the ship by multiplying its AffineTrans by a fresh rotation every tick
// (b.mul(c), 12-bit fixed point, products >> 12) and nothing ever squares the matrix up again. Its
// axes drift: after half a minute of turning in all directions they are 3-4 % off their length and
// 5-6 degrees off square (FL_SHIP_TRACE=1 prints them). The chase camera (cb.a(long)) looks along
// the ship with the ship's own up axis, so a skewed matrix shows the ship hanging tilted while no
// key is held. Deviation from the original: after each update of the player's ship (ag.b) its
// axes are made unit and square again: forward (z) keeps its direction, up (y) is made square to
// it, right (x) = y x z. The position (m03 / m13 / m23) is untouched.
namespace {
void square_up(j_com_mascotcapsule_micro3d_v3_AffineTrans* m) {
    double z[3] = {double(m->f_m02__I), double(m->f_m12__I), double(m->f_m22__I)};
    double y[3] = {double(m->f_m01__I), double(m->f_m11__I), double(m->f_m21__I)};
    auto dot = [](const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    auto norm = [&](double* a) {
        const double l = std::sqrt(dot(a, a));
        if (l <= 0.0) return false;
        for (int i = 0; i < 3; ++i) a[i] /= l;
        return true;
    };
    if (!norm(z)) return;
    const double d = dot(y, z);
    for (int i = 0; i < 3; ++i) y[i] -= d * z[i];
    if (!norm(y)) return;
    const double x[3] = {y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]};
    auto fx = [](double v) { return int32_t(std::lround(v * 4096.0)); };
    m->f_m00__I = fx(x[0]); m->f_m10__I = fx(x[1]); m->f_m20__I = fx(x[2]);
    m->f_m01__I = fx(y[0]); m->f_m11__I = fx(y[1]); m->f_m21__I = fx(y[2]);
    m->f_m02__I = fx(z[0]); m->f_m12__I = fx(z[1]); m->f_m22__I = fx(z[2]);
}
void square_up_ship(j_ag* self) {
    auto* ship = dynamic_cast<j_b*>(self->f_a__Lk.get());
    auto* m = ship ? jrt::field<j_com_mascotcapsule_micro3d_v3_AffineTrans>(ship->f_b__LAffineTrans) : nullptr;
    if (!m) return;
    static const bool trace = [] { const char* s = std::getenv("FL_SHIP_TRACE"); return s && *s == '1'; }();
    static int n = 0;
    if (trace && ++n % 50 == 0) {
        auto len = [](double a, double b, double c) { return std::sqrt(a * a + b * b + c * c) / 4096.0; };
        std::printf("ship: |x| %.3f |y| %.3f |z| %.3f, y.z %.3f\n", len(m->f_m00__I, m->f_m10__I, m->f_m20__I),
                    len(m->f_m01__I, m->f_m11__I, m->f_m21__I), len(m->f_m02__I, m->f_m12__I, m->f_m22__I),
                    (double(m->f_m01__I) * m->f_m02__I + double(m->f_m11__I) * m->f_m12__I + double(m->f_m21__I) * m->f_m22__I) / 16777216.0);
        std::fflush(stdout);
    }
    square_up(m);
}
} // namespace

// ---- Analog steering (app/steer.hpp, hooks.txt)
// ay.a(int) calls ag.c / d(dt) for a held left / right (d = +-1, l = +-j, the ship's handling; the
// bank e grows by dt to 384) and ag.e / f(dt) for up / down (c = +-1, k = +-j; the Options' invert
// swaps them). ag.b(dt) then turns the ship by pitch (c * dt) / 3 + k, yaw (d * dt) / 3 + l and
// clears c, d, k, l. A partly pushed stick gets its share of that turn through k / l (c and d stay,
// the bank code reads d); the keys (share 1) run the original unchanged.
void jhook::j_ag__m_b__J_V(j_ag* self, int64_t dt) {
    app::steer_flight_tick();
    const int32_t c = self->f_c__I, d = self->f_d__I;
    const float sp = c ? app::steer_axis(app::KEY_UP, app::KEY_DOWN) : 1.0f;
    const float sy = d ? app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT) : 1.0f;
    const int32_t t = int32_t(dt);
    if (self->f_a__Z || (sp >= 1.0f && sy >= 1.0f)) {
        if (d && !self->f_a__Z) app::steer_trace(sy, (d * t) / 3 + self->f_l__I, t);
        self->m_b__J_V_orig(dt);
        square_up_ship(self);
        return;
    }
    if (sp < 1.0f) {
        const int32_t base = (c * t) / 3;
        self->f_k__I = int32_t(std::lround(sp * float(base + self->f_k__I))) - base;
    }
    if (sy < 1.0f) {
        const int32_t base = (d * t) / 3;
        self->f_l__I = int32_t(std::lround(sy * float(base + self->f_l__I))) - base;
    }
    if (d) app::steer_trace(sy, (d * t) / 3 + self->f_l__I, t);
    self->m_b__J_V_orig(dt);  // with a`Z clear it always reaches the clearing of c, d, k, l
    square_up_ship(self);
}
void jhook::j_ag__m_c__J_V(j_ag* self, int64_t dt) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    self->m_c__J_V_orig(s >= 1.0f ? dt : int64_t(std::llround(double(dt) * s)));
    self->f_e__I = app::steer_bank(self->f_e__I, 1, s, dt / 5);
}
void jhook::j_ag__m_d__J_V(j_ag* self, int64_t dt) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    self->m_d__J_V_orig(s >= 1.0f ? dt : int64_t(std::llround(double(dt) * s)));
    self->f_e__I = app::steer_bank(self->f_e__I, -1, s, dt / 5);
}

// ---- Orbit camera (app/steer.hpp, hooks.txt): cb.a(long) is the chase camera. Following a ship
// (a`Z clear), it moves its eye a towards the ship's matrix times d (by 1/8), sets b to the ship's
// matrix times c minus a (the look) and e to the ship's up, and calls lookAt(a, b, e). With the
// right stick pushed, the eye, look and up are turned about a + b (the look point) and lookAt runs
// again; a (the eye the smoothing follows) and the rest of cb stay the original's.
void jhook::j_cb__m_a__J_V(j_cb* self, int64_t t) {
    using V = j_com_mascotcapsule_micro3d_v3_Vector3D;
    const bool chase = self->f_a__Lk && !self->f_a__Z;
    self->m_a__J_V_orig(t);
    if (!chase || !self->f_a__LVector3D || !self->f_b__LVector3D || !self->f_e__LVector3D || !self->f_a__LAffineTrans) return;
    auto* ev = jrt::field<V>(self->f_a__LVector3D);
    auto* lv = jrt::field<V>(self->f_b__LVector3D);
    auto* uv = jrt::field<V>(self->f_e__LVector3D);
    double look[3] = {double(lv->f_x__I), double(lv->f_y__I), double(lv->f_z__I)};
    double up[3] = {double(uv->f_x__I), double(uv->f_y__I), double(uv->f_z__I)};
    double q[3][3];
    if (!app::orbit_rotation(look, up, 1, q)) return;
    static jobj pos, dir, upo;
    if (!pos) { pos = jrt::make<V>(); dir = jrt::make<V>(); upo = jrt::make<V>(); }
    const double target[3] = {double(ev->f_x__I) + look[0], double(ev->f_y__I) + look[1], double(ev->f_z__I) + look[2]};
    app::orbit_apply(q, look);
    app::orbit_apply(q, up);
    auto put = [](const jobj& o, double x, double y, double z) {
        auto* p = jrt::field<V>(o);
        p->f_x__I = int32_t(std::lround(x)); p->f_y__I = int32_t(std::lround(y)); p->f_z__I = int32_t(std::lround(z));
    };
    put(pos, target[0] - look[0], target[1] - look[1], target[2] - look[2]);
    put(dir, look[0], look[1], look[2]);
    put(upo, up[0], up[1], up[2]);
    jrt::field<j_com_mascotcapsule_micro3d_v3_AffineTrans>(self->f_a__LAffineTrans)->m_lookAt__LVector3DLVector3DLVector3D_V(pos, dir, upo);
}
