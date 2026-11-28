// Galaxy on Fire 2: pad and PC keyboard -> the phone keys the original reads. Main/n.keyPressed
// turns each key into a bit (the phone key and its QWERTY twin: 2/t/y up, 4/d/f left, 5/g/h fire...);
// flight (Main/o.b(int)) acts on them: docs/gof2/CONTROLS.md.
#include "app/app.hpp"
#include "app/steer.hpp"
#include "classes.hpp"

#include <SDL.h>

#include <algorithm>
#include <cmath>

namespace app {
namespace {

// The pad layout shared by the three games (docs/CONTROLS.md): A / ZR fire, X / ZL the second weapon
// (1), Y the autopilot (9), L auto fire (7), R / L3 boost (3), the right stick the camera in flight
// (app/steer.hpp; off flight left '*', right '#', down 0), R3 the rear view 0, Start the game's menu.
// It fits the Vita's buttons but for 0 in flight (R3); Select departs from a station (menu_input.hpp).
const Bind PAD[] = {
    {PAD_UP, {KEY_UP}}, {PAD_DOWN, {KEY_DOWN}}, {PAD_LEFT, {KEY_LEFT}}, {PAD_RIGHT, {KEY_RIGHT}},
    {PAD_LS_UP, {KEY_UP}}, {PAD_LS_DOWN, {KEY_DOWN}}, {PAD_LS_LEFT, {KEY_LEFT}}, {PAD_LS_RIGHT, {KEY_RIGHT}},
    {PAD_A, {KEY_FIRE}},          // 5: fire / dock / mine; menus: confirm
    {PAD_ZR, {KEY_FIRE}},
    {PAD_B, {KEY_SOFT_RIGHT}},    // right soft key: back
    {PAD_X, {KEY_NUM1}},          // 1: secondary weapon
    {PAD_ZL, {KEY_NUM1}},
    {PAD_Y, {KEY_NUM9}},          // 9: autopilot
    {PAD_L, {KEY_NUM7}},          // 7: auto fire on / off
    {PAD_R, {KEY_NUM3}},          // 3: booster
    {PAD_L3, {KEY_NUM3}},
    {PAD_START, {KEY_SOFT_LEFT}}, // left soft key: action menu; menus: OK
    {PAD_RS_LEFT, {KEY_STAR}}, {PAD_RS_RIGHT, {KEY_POUND}},  // * / #: skip the intro
    {PAD_RS_DOWN, {KEY_NUM0}}, {PAD_R3, {KEY_NUM0}},          // 0: turret / rear view
};

const Bind KEYBOARD[] = {
    {SDLK_UP, {KEY_UP}}, {SDLK_DOWN, {KEY_DOWN}}, {SDLK_LEFT, {KEY_LEFT}}, {SDLK_RIGHT, {KEY_RIGHT}},
    {SDLK_w, {KEY_UP}}, {SDLK_s, {KEY_DOWN}}, {SDLK_a, {KEY_LEFT}}, {SDLK_d, {KEY_RIGHT}},
    {SDLK_SPACE, {KEY_FIRE}}, {SDLK_LCTRL, {KEY_FIRE}},
    {SDLK_RETURN, {KEY_SOFT_LEFT}}, {SDLK_KP_ENTER, {KEY_SOFT_LEFT}}, {SDLK_m, {KEY_SOFT_LEFT}}, {SDLK_F1, {KEY_SOFT_LEFT}},
    {SDLK_ESCAPE, {KEY_SOFT_RIGHT}}, {SDLK_BACKSPACE, {KEY_SOFT_RIGHT}}, {SDLK_F2, {KEY_SOFT_RIGHT}},
    {SDLK_DELETE, {KEY_CLEAR}},
    {SDLK_e, {KEY_NUM1}},                                   // secondary weapon
    {SDLK_LSHIFT, {KEY_NUM3}}, {SDLK_RSHIFT, {KEY_NUM3}},   // booster
    {SDLK_q, {KEY_NUM9}},                                   // autopilot
    {SDLK_f, {KEY_NUM7}},                                   // auto fire
    {SDLK_c, {KEY_NUM0}},                                   // view
    {SDLK_0, {KEY_NUM0}}, {SDLK_1, {KEY_NUM1}}, {SDLK_2, {KEY_NUM2}}, {SDLK_3, {KEY_NUM3}}, {SDLK_4, {KEY_NUM4}},
    {SDLK_5, {KEY_NUM5}}, {SDLK_6, {KEY_NUM6}}, {SDLK_7, {KEY_NUM7}}, {SDLK_8, {KEY_NUM8}}, {SDLK_9, {KEY_NUM9}},
    {SDLK_KP_0, {KEY_NUM0}}, {SDLK_KP_1, {KEY_NUM1}}, {SDLK_KP_2, {KEY_NUM2}}, {SDLK_KP_3, {KEY_NUM3}}, {SDLK_KP_4, {KEY_NUM4}},
    {SDLK_KP_5, {KEY_NUM5}}, {SDLK_KP_6, {KEY_NUM6}}, {SDLK_KP_7, {KEY_NUM7}}, {SDLK_KP_8, {KEY_NUM8}}, {SDLK_KP_9, {KEY_NUM9}},
    {SDLK_KP_MULTIPLY, {KEY_STAR}}, {SDLK_KP_DIVIDE, {KEY_POUND}}, {SDLK_HASH, {KEY_POUND}},
};

} // namespace

extern const Controls GOF2_CONTROLS;
const Controls GOF2_CONTROLS{PAD, int(sizeof PAD / sizeof PAD[0]), KEYBOARD, int(sizeof KEYBOARD / sizeof KEYBOARD[0])};

} // namespace app

// ---- Analog steering (app/steer.hpp, hooks.txt)
// Main/o calls dr.b / c(dt) for a held left / right (f = +-1; the bank g grows by aF * dt to 384)
// and dr.d / e(dt) for up / down (e = +-1; the Options' invert swaps them); in the turret view
// (dr.i) they turn the turret by dt themselves. dr.a(dt, ...) then turns the ship: pitch
// aF * ((e * dt) / 3), yaw aF * ((f * dt) / 3) (aF: the ship's handling), and clears e and f. A
// partly pushed stick gives e / f of its share in thousandths with aF / 1000 for that update, and a
// share of dt to the turret; the keys (share 1) run the original unchanged.
namespace {
int32_t steer_dt(int32_t dt, float s) { return s >= 1.0f ? dt : int32_t(std::lround(float(dt) * s)); }
float g_carry_pitch = 0.0f, g_carry_yaw = 0.0f;  // the turn lost to the cut (app::steer_units)
int32_t units(float s, int32_t dir, int32_t dt, float af, float& carry) {
    if (!dir || s >= 1.0f) { carry = 0.0f; return dir * 1000; }
    if (carry * float(dir) < 0.0f) carry = 0.0f;  // turned the other way
    return app::steer_units(s, dir, dt, af, carry);
}
} // namespace

void jhook::j_dr__m_a__ILcqLagLayI_V(j_dr* self, int32_t dt, jobj p2, jobj p3, jobj p4, int32_t p5) {
    app::steer_flight_tick();
    const int32_t e = self->f_e__I, f = self->f_f__I;
    const float sp = e ? app::steer_axis(app::KEY_UP, app::KEY_DOWN) : 1.0f;
    const float sy = f ? app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT) : 1.0f;
    if (self->f_a__Z || self->f_i__Z || (sp >= 1.0f && sy >= 1.0f)) {
        g_carry_pitch = g_carry_yaw = 0.0f;
        self->m_a__ILcqLagLayI_V_orig(dt, p2, p3, p4, p5);
        if (f) app::steer_trace(sy, self->f_k__I, dt);  // k: the yaw of this update
        return;
    }
    const float af = self->f_a__F;
    const int32_t e1 = units(sp, e, dt, af, g_carry_pitch), f1 = units(sy, f, dt, af, g_carry_yaw);
    self->f_e__I = e1;
    self->f_f__I = f1;
    self->f_a__F = af / 1000.0f;
    self->m_a__ILcqLagLayI_V_orig(dt, p2, p3, p4, p5);
    self->f_a__F = af;
    if (f) app::steer_trace(sy, self->f_k__I, dt);
    // Paths that leave e / f set (no turn this update) get the original values back.
    if (self->f_e__I == e1) self->f_e__I = e;
    if (self->f_f__I == f1) self->f_f__I = f;
}
void jhook::j_dr__m_b__I_V(j_dr* self, int32_t dt) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    self->m_b__I_V_orig(steer_dt(dt, s));
    if (!self->f_i__Z) self->f_g__I = app::steer_bank(self->f_g__I, 1, s, dt / 2);
}
void jhook::j_dr__m_c__I_V(j_dr* self, int32_t dt) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    self->m_c__I_V_orig(steer_dt(dt, s));
    if (!self->f_i__Z) self->f_g__I = app::steer_bank(self->f_g__I, -1, s, dt / 2);
}
void jhook::j_dr__m_d__I_V(j_dr* self, int32_t dt) {
    self->m_d__I_V_orig(steer_dt(dt, app::steer_axis(app::KEY_UP, app::KEY_DOWN)));
}
void jhook::j_dr__m_e__I_V(j_dr* self, int32_t dt) {
    self->m_e__I_V_orig(steer_dt(dt, app::steer_axis(app::KEY_UP, app::KEY_DOWN)));
}

// ---- Orbit camera (app/steer.hpp, hooks.txt): d.c() is the chase camera, as DEEP's ce.a(). Once
// per d.a(int) (e) it moves its eye c towards the target's matrix times g (by 1/8), looks at the
// target's matrix times f, builds the frame (d, a, b) from the target's up, shakes c when hit and
// sets the frame and c on its camera node. With the right stick pushed, the eye and the frame are
// turned about that look point and set again; c and the rest of d stay the original's.
void jhook::j_d__m_c___V(j_d* self) {
    const bool chase = self->f_e__Z && self->f_a__Z && !self->f_b__Z && self->f_a__Lar && self->f_c__Lar;
    self->m_c___V_orig();
    if (!chase || !self->f_b__Lcy || !self->f_a__Lcy || !self->f_d__Lcy || !self->f_c__Lcy || !self->f_f__Lcy) return;
    auto* bv = jrt::field<j_cy>(self->f_b__Lcy);
    auto* av = jrt::field<j_cy>(self->f_a__Lcy);
    const double s = self->f_c__Z ? -1.0 : 1.0;  // a camera node ba: b was turned round (z back)
    const double fwd[3] = {s * bv->f_a__I, s * bv->f_b__I, s * bv->f_c__I};
    const double up[3] = {double(av->f_a__I), double(av->f_b__I), double(av->f_c__I)};
    double q[3][3];
    if (!app::orbit_rotation(fwd, up, 1, q)) return;
    static jobj t, d, a, b, e;
    if (!t) {
        j_cy::jclinit();
        t = jrt::make<j_cy>(); d = jrt::make<j_cy>(); a = jrt::make<j_cy>(); b = jrt::make<j_cy>(); e = jrt::make<j_cy>();
    }
    jobj m = jrt::field<j_ar>(self->f_a__Lar)->m_b___Ldl();
    if (!m) return;
    auto* tv = jrt::field<j_cy>(jrt::field<j_dl>(m)->m_b__LcyLcy_Lcy(self->f_f__Lcy, t));
    auto* cv = jrt::field<j_cy>(self->f_c__Lcy);
    auto put = [&](const jobj& o, const double* x) {
        auto* p = jrt::field<j_cy>(o);
        p->f_a__I = int32_t(std::lround(x[0])); p->f_b__I = int32_t(std::lround(x[1])); p->f_c__I = int32_t(std::lround(x[2]));
    };
    auto turn = [&](j_cy* src, const jobj& dst) {
        double x[3] = {double(src->f_a__I), double(src->f_b__I), double(src->f_c__I)};
        app::orbit_apply(q, x);
        put(dst, x);
    };
    double off[3] = {double(cv->f_a__I) - tv->f_a__I, double(cv->f_b__I) - tv->f_b__I, double(cv->f_c__I) - tv->f_c__I};
    app::orbit_apply(q, off);
    const double eye[3] = {tv->f_a__I + off[0], tv->f_b__I + off[1], tv->f_c__I + off[2]};
    put(e, eye);
    turn(jrt::field<j_cy>(self->f_d__Lcy), d);
    turn(av, a);
    turn(bv, b);
    auto* cam = jrt::field<j_ar>(self->f_c__Lar);
    cam->m_a__LcyLcyLcy_V(d, a, b);
    cam->m_b__Lcy_V(e);
}
