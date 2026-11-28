// DEEP: pad and PC keyboard -> the phone keys the original reads. What each phone key does,
// from the bytecode (dd.keyPressed bits, br / bu / ch screens): docs/deep/CONTROLS.md.
// Buttons follow the TheWWWorm Abyssal port where its actions exist in the original.
#include "app/app.hpp"
#include "app/platform.hpp"
#include "app/steer.hpp"
// The translated classes exist only in a build from the JAR; the engine preview (no JAR, deep_main.cpp)
// takes the bindings alone, without the steering hooks below.
#if __has_include("classes.hpp")
#include "classes.hpp"
#define FL_DEEP_CLASSES 1
#endif

#include <SDL.h>

#include <algorithm>
#include <cmath>

namespace app {
namespace {

// Camera (ad.a / b / c): '#' right side view, '*' left side view, the same key again back to
// the chase view. One button steps chase -> right -> left -> chase.
#define CAMERA {KEY_POUND, KEY_STAR, KEY_STAR}

// The pad layout shared by the three games (docs/CONTROLS.md): A / ZR fire, X / ZL the second weapon
// (1), Y the autopilot (9), L auto fire (7), R / L3 boost (3), the right stick the camera in flight
// (app/steer.hpp; off flight left '*', right '#', down 0), R3 the rear view 0, Start the game's menu.
// It fits the Vita's buttons but for 0 in flight (R3); Select departs from a station (menu_input.hpp).
const Bind PAD[] = {
    {PAD_UP, {KEY_UP}}, {PAD_DOWN, {KEY_DOWN}}, {PAD_LEFT, {KEY_LEFT}}, {PAD_RIGHT, {KEY_RIGHT}},
    {PAD_LS_UP, {KEY_UP}}, {PAD_LS_DOWN, {KEY_DOWN}}, {PAD_LS_LEFT, {KEY_LEFT}}, {PAD_LS_RIGHT, {KEY_RIGHT}},
    {PAD_A, {KEY_FIRE}},          // 5: fire; menus: confirm
    {PAD_ZR, {KEY_FIRE}},
    {PAD_B, {KEY_NUM0}},          // 0: dock / enter the S.T.R.E.A.M. (menus: back, by the router)
    {PAD_X, {KEY_NUM1}},          // 1: change weapon (guns / harpoon)
    {PAD_ZL, {KEY_NUM1}},
    {PAD_Y, {KEY_NUM9}},          // 9: autopilot (target list)
    {PAD_L, {KEY_NUM7}},          // 7: auto fire on / off
    {PAD_R, {KEY_NUM3}},          // 3: boost
    {PAD_L3, {KEY_NUM3}},
    {PAD_START, {KEY_SOFT_LEFT}}, // left soft key: pause menu; menus: OK
    {PAD_RS_LEFT, {KEY_STAR}}, {PAD_RS_RIGHT, {KEY_POUND}},  // left / right side view (again: chase view)
    {PAD_RS_DOWN, {KEY_NUM0}}, {PAD_R3, {KEY_NUM0}},          // 0: front view (and dock)
};

const Bind KEYBOARD[] = {
    {SDLK_UP, {KEY_UP}}, {SDLK_DOWN, {KEY_DOWN}}, {SDLK_LEFT, {KEY_LEFT}}, {SDLK_RIGHT, {KEY_RIGHT}},
    {SDLK_w, {KEY_UP}}, {SDLK_s, {KEY_DOWN}}, {SDLK_a, {KEY_LEFT}}, {SDLK_d, {KEY_RIGHT}},
    {SDLK_SPACE, {KEY_FIRE}},
    {SDLK_RETURN, {KEY_SOFT_LEFT}}, {SDLK_KP_ENTER, {KEY_SOFT_LEFT}}, {SDLK_p, {KEY_SOFT_LEFT}}, {SDLK_F1, {KEY_SOFT_LEFT}},
    {SDLK_ESCAPE, {KEY_SOFT_RIGHT}}, {SDLK_BACKSPACE, {KEY_SOFT_RIGHT}}, {SDLK_F2, {KEY_SOFT_RIGHT}},
    {SDLK_DELETE, {KEY_CLEAR}},
    {SDLK_e, {KEY_NUM0}},                                   // dock
    {SDLK_r, {KEY_NUM9}},                                   // autopilot
    {SDLK_TAB, {KEY_NUM1}}, {SDLK_f, {KEY_NUM1}},           // change weapon
    {SDLK_LSHIFT, {KEY_NUM3}}, {SDLK_RSHIFT, {KEY_NUM3}},   // boost
    {SDLK_q, {KEY_NUM7}},                                   // auto fire
    {SDLK_c, CAMERA},
    {SDLK_0, {KEY_NUM0}}, {SDLK_1, {KEY_NUM1}}, {SDLK_2, {KEY_NUM2}}, {SDLK_3, {KEY_NUM3}}, {SDLK_4, {KEY_NUM4}},
    {SDLK_5, {KEY_NUM5}}, {SDLK_6, {KEY_NUM6}}, {SDLK_7, {KEY_NUM7}}, {SDLK_8, {KEY_NUM8}}, {SDLK_9, {KEY_NUM9}},
    {SDLK_KP_0, {KEY_NUM0}}, {SDLK_KP_1, {KEY_NUM1}}, {SDLK_KP_2, {KEY_NUM2}}, {SDLK_KP_3, {KEY_NUM3}}, {SDLK_KP_4, {KEY_NUM4}},
    {SDLK_KP_5, {KEY_NUM5}}, {SDLK_KP_6, {KEY_NUM6}}, {SDLK_KP_7, {KEY_NUM7}}, {SDLK_KP_8, {KEY_NUM8}}, {SDLK_KP_9, {KEY_NUM9}},
    {SDLK_KP_MULTIPLY, {KEY_STAR}}, {SDLK_KP_DIVIDE, {KEY_POUND}}, {SDLK_HASH, {KEY_POUND}},
};

} // namespace

extern const Controls DEEP_CONTROLS;
const Controls DEEP_CONTROLS{PAD, int(sizeof PAD / sizeof PAD[0]), KEYBOARD, int(sizeof KEYBOARD / sizeof KEYBOARD[0])};

} // namespace app

#if FL_DEEP_CLASSES
// ---- Analog steering (app/steer.hpp, hooks.txt)
// br.b(int) calls bb.c / d(dt) for a held left / right (h = +-1, the bank i grows by dt to 384)
// and bb.e / f(dt) for up / down (g = +-1; Inv. Controls swaps them). bb.b(dt) then turns the sub:
// pitch aF * ((g * dt) / 3), yaw aF * ((h * dt) / 3) (aF: the sub's handling), and clears g and h.
// A partly pushed stick gives g / h of its share in thousandths with aF / 1000 for that update, so
// the turn is the share of the original's; the keys (share 1) run the original unchanged.
namespace {
int64_t steer_dt(int64_t dt, float s) { return s >= 1.0f ? dt : int64_t(std::llround(double(dt) * s)); }
float g_carry_pitch = 0.0f, g_carry_yaw = 0.0f;  // the turn lost to the cut (app::steer_units)
int32_t units(float s, int32_t dir, int32_t dt, float af, float& carry) {
    if (!dir || s >= 1.0f) { carry = 0.0f; return dir * 1000; }
    if (carry * float(dir) < 0.0f) carry = 0.0f;  // turned the other way
    return app::steer_units(s, dir, dt, af, carry);
}
} // namespace

void jhook::j_bb__m_b__J_V(j_bb* self, int64_t dt) {
    app::steer_flight_tick();
    const int32_t g = self->f_g__I, h = self->f_h__I;
    const float sp = g ? app::steer_axis(app::KEY_UP, app::KEY_DOWN) : 1.0f;
    const float sy = h ? app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT) : 1.0f;
    if (sp >= 1.0f && sy >= 1.0f) {
        g_carry_pitch = g_carry_yaw = 0.0f;
        self->m_b__J_V_orig(dt);
        if (h) app::steer_trace(sy, self->f_l__I, int(dt));  // l: the yaw of this update
        return;
    }
    const float af = self->f_a__F;
    const int32_t g1 = units(sp, g, int32_t(dt), af, g_carry_pitch), h1 = units(sy, h, int32_t(dt), af, g_carry_yaw);
    self->f_g__I = g1;
    self->f_h__I = h1;
    self->f_a__F = af / 1000.0f;
    self->m_b__J_V_orig(dt);
    self->f_a__F = af;
    if (h) app::steer_trace(sy, self->f_l__I, int(dt));
    // Paths that leave g / h set (no turn this update) get the original values back.
    if (self->f_g__I == g1) self->f_g__I = g;
    if (self->f_h__I == h1) self->f_h__I = h;
}
void jhook::j_bb__m_c__J_V(j_bb* self, int64_t dt) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    self->m_c__J_V_orig(steer_dt(dt, s));
    self->f_i__I = app::steer_bank(self->f_i__I, 1, s, dt / 5);
}
void jhook::j_bb__m_d__J_V(j_bb* self, int64_t dt) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    self->m_d__J_V_orig(steer_dt(dt, s));
    self->f_i__I = app::steer_bank(self->f_i__I, -1, s, dt / 5);
}

// ---- Orbit camera (app/steer.hpp, hooks.txt): ce.a() is the chase camera. It moves its eye c
// towards the sub's matrix times g (by 1/256 a call), looks at the sub's matrix times f, builds
// the frame (d, a, b) from the sub's up and sets it and c on its camera node. With the right stick
// pushed, the eye and the frame are turned about that look point and set again; c (the eye the
// smoothing follows) and the rest of ce stay the original's.
void jhook::j_ce__m_a___V(j_ce* self) {
    const bool chase = self->f_a__Z && !self->f_b__Z && self->f_a__Lae && self->f_c__Lae;
    self->m_a___V_orig();
    if (!chase || !self->f_b__Lv || !self->f_a__Lv || !self->f_d__Lv || !self->f_c__Lv) return;
    auto* bv = jrt::field<j_v>(self->f_b__Lv);
    auto* av = jrt::field<j_v>(self->f_a__Lv);
    const double s = self->f_c__Z ? -1.0 : 1.0;  // a camera node am: b was turned round (z back)
    const double fwd[3] = {s * bv->f_a__I, s * bv->f_b__I, s * bv->f_c__I};
    const double up[3] = {double(av->f_a__I), double(av->f_b__I), double(av->f_c__I)};
    double q[3][3];
    if (!app::orbit_rotation(fwd, up, 1, q)) return;
    static jobj t, d, a, b, e;
    if (!t) {
        j_v::jclinit();
        t = jrt::make<j_v>(); d = jrt::make<j_v>(); a = jrt::make<j_v>(); b = jrt::make<j_v>(); e = jrt::make<j_v>();
    }
    auto* target = jrt::field<j_ae>(self->f_a__Lae);
    if (!target->f_b__Lbn || !self->f_f__Lv) return;
    auto* tv = jrt::field<j_v>(jrt::field<j_bn>(target->f_b__Lbn)->m_a__LvLv_Lv(self->f_f__Lv, t));
    auto* cv = jrt::field<j_v>(self->f_c__Lv);
    auto put = [&](const jobj& o, double* x) {
        auto* p = jrt::field<j_v>(o);
        p->f_a__I = int32_t(std::lround(x[0])); p->f_b__I = int32_t(std::lround(x[1])); p->f_c__I = int32_t(std::lround(x[2]));
    };
    auto turn = [&](j_v* src, const jobj& dst) {
        double x[3] = {double(src->f_a__I), double(src->f_b__I), double(src->f_c__I)};
        app::orbit_apply(q, x);
        put(dst, x);
    };
    double off[3] = {double(cv->f_a__I) - tv->f_a__I, double(cv->f_b__I) - tv->f_b__I, double(cv->f_c__I) - tv->f_c__I};
    app::orbit_apply(q, off);
    double eye[3] = {tv->f_a__I + off[0], tv->f_b__I + off[1], tv->f_c__I + off[2]};
    put(e, eye);
    turn(jrt::field<j_v>(self->f_d__Lv), d);
    turn(av, a);
    turn(bv, b);
    auto* cam = jrt::field<j_ae>(self->f_c__Lae);
    cam->m_a__LvLvLv_V(d, a, b);
    cam->m_b__Lv_V(e);
}
#endif // FL_DEEP_CLASSES
