// RallyMaster Pro: pad and PC keyboard -> the phone keys the original reads. cs.c(int) takes
// the Sony Ericsson codes (-1..-4 arrows, -5 fire, -6 / -7 soft keys, -8 clear, 0-9, *, #) and sets
// the bits bg.b..en.u of cs.j (fire / 5 4096, left 8192, right 16384, up 32768, down 65536, 0..9
// 1, 2, 4, 8, 16, (5), 64, 128, 256, 512, * 1024, # 2048, soft left 131072, soft right 262144).
//
// In a race (cm.b(), one step of 50 ms each): the car accelerates by itself (ae.n; in the port only
// while up / 2 is held, see below); left / 4
// (8208) steer left (ae.b), right / 6 (16448) right (ae.c); down, fire, 7, 8, 9 (70528) brake and,
// once stopped, drive backwards (ae.a(J)); letting go of down or 7 ends the braking (cm.a(int),
// ae.d). 0 changes the camera (cm.b(int), flag 4096), the right soft key pauses. The game's own
// help (gb.lang) says the same. Menus read up / 2 (32772) and down / 8 (65792).
#include "app/app.hpp"
#include "app/platform.hpp"
#include "app/steer.hpp"
// The translated classes exist only in a build from the JAR.
#if __has_include("classes.hpp")
#include "classes.hpp"
#define FL_RALLY_CLASSES 1
#endif

#include <SDL.h>

#include <algorithm>

namespace app {
namespace {

// The first input of a key is the one the hints name (Help -> Controls: "Accelerate - RT, UP",
// "Brake - LT, A"). The gas is up / 2 (ae.n hook below), the brake down / 7 / fire. The triggers
// send 2 and 7, not up and down: the race reads them the same (32772, 70528), menus take 2 as up
// (7 as nothing), and the pipe mini-game, which ignores digits in the port, leaves them alone.
const Bind PAD[] = {
#if FL_VITA
    // No ZL / ZR on the Vita: R gas, L brake.
    {PAD_R, {KEY_NUM2}},
    {PAD_L, {KEY_NUM7}},
#else
    {PAD_ZR, {KEY_NUM2}},
    {PAD_ZL, {KEY_NUM7}},
#endif
    {PAD_UP, {KEY_UP}}, {PAD_DOWN, {KEY_DOWN}}, {PAD_LEFT, {KEY_LEFT}}, {PAD_RIGHT, {KEY_RIGHT}},
    {PAD_LS_UP, {KEY_UP}}, {PAD_LS_DOWN, {KEY_DOWN}}, {PAD_LS_LEFT, {KEY_LEFT}}, {PAD_LS_RIGHT, {KEY_RIGHT}},
    {PAD_A, {KEY_FIRE}},          // OK / 5: menus confirm; race: brake
    {PAD_B, {KEY_SOFT_RIGHT}},    // right soft key: back; race: pause
    {PAD_X, {KEY_NUM0}},          // 0: camera
    {PAD_Y, {KEY_NUM0}},
#if !FL_VITA
    {PAD_L, {KEY_STAR}},
    {PAD_R, {KEY_POUND}},         // #: replay slow motion
#endif
    {PAD_START, {KEY_SOFT_LEFT}}, // left soft key: OK / menu
    {PAD_SELECT, {KEY_NUM0}},
#if FL_VITA
    {PAD_RS_LEFT, {KEY_NUM0}}, {PAD_RS_RIGHT, {KEY_NUM0}},
#endif
};

const Bind KEYBOARD[] = {
    {SDLK_UP, {KEY_UP}}, {SDLK_DOWN, {KEY_DOWN}}, {SDLK_LEFT, {KEY_LEFT}}, {SDLK_RIGHT, {KEY_RIGHT}},
    {SDLK_w, {KEY_UP}}, {SDLK_s, {KEY_DOWN}}, {SDLK_a, {KEY_LEFT}}, {SDLK_d, {KEY_RIGHT}},
    {SDLK_SPACE, {KEY_FIRE}},
    {SDLK_RETURN, {KEY_SOFT_LEFT}}, {SDLK_KP_ENTER, {KEY_SOFT_LEFT}}, {SDLK_F1, {KEY_SOFT_LEFT}},
    {SDLK_ESCAPE, {KEY_SOFT_RIGHT}}, {SDLK_BACKSPACE, {KEY_SOFT_RIGHT}}, {SDLK_F2, {KEY_SOFT_RIGHT}},
    {SDLK_p, {KEY_SOFT_RIGHT}},                            // pause
    {SDLK_DELETE, {KEY_CLEAR}},
    {SDLK_c, {KEY_NUM0}},                                  // camera
    {SDLK_LSHIFT, {KEY_NUM7}}, {SDLK_RSHIFT, {KEY_NUM7}},  // brake
    {SDLK_0, {KEY_NUM0}}, {SDLK_1, {KEY_NUM1}}, {SDLK_2, {KEY_NUM2}}, {SDLK_3, {KEY_NUM3}}, {SDLK_4, {KEY_NUM4}},
    {SDLK_5, {KEY_NUM5}}, {SDLK_6, {KEY_NUM6}}, {SDLK_7, {KEY_NUM7}}, {SDLK_8, {KEY_NUM8}}, {SDLK_9, {KEY_NUM9}},
    {SDLK_KP_0, {KEY_NUM0}}, {SDLK_KP_1, {KEY_NUM1}}, {SDLK_KP_2, {KEY_NUM2}}, {SDLK_KP_3, {KEY_NUM3}}, {SDLK_KP_4, {KEY_NUM4}},
    {SDLK_KP_5, {KEY_NUM5}}, {SDLK_KP_6, {KEY_NUM6}}, {SDLK_KP_7, {KEY_NUM7}}, {SDLK_KP_8, {KEY_NUM8}}, {SDLK_KP_9, {KEY_NUM9}},
    {SDLK_KP_MULTIPLY, {KEY_STAR}}, {SDLK_KP_DIVIDE, {KEY_POUND}}, {SDLK_HASH, {KEY_POUND}}, {SDLK_ASTERISK, {KEY_STAR}},
};

} // namespace

extern const Controls RALLY_CONTROLS;
const Controls RALLY_CONTROLS{PAD, int(sizeof PAD / sizeof PAD[0]), KEYBOARD, int(sizeof KEYBOARD / sizeof KEYBOARD[0])};

} // namespace app

#if FL_RALLY_CLASSES
// ---- Analog steering (app/steer.hpp, hooks.txt)
// ae.b() / ae.c(), once per 50 ms step while left / right is held: the steering f = +-g`F (times a
// factor that grows at low speed), used by ae.b(J) for that step and cleared; the front wheels' angle
// a`I grows by p`I to +-h`I. A partly pushed stick gives that share of f, and the wheels stop at that
// share of h; the keys (share 1) run the original unchanged.
// The gas held in this race step (cm.b): 0, the stick's share, or 1.
static float g_gas = 0.0f;
constexpr float kCoast = 0.5f;

static void steer_share(j_ae* self, int sign) {
    const float s = app::steer_axis(app::KEY_LEFT, app::KEY_RIGHT);
    if (s >= 1.0f) return;
    self->f_f__F *= s;
    const int32_t cap = int32_t(float(j_ae::f_h__I) * s);
    if (sign > 0 && self->f_a__I > cap) self->f_a__I = std::max(cap, self->f_a__I - j_ae::f_i__I);
    if (sign < 0 && self->f_a__I < -cap) self->f_a__I = std::min(-cap, self->f_a__I + j_ae::f_i__I);
}
void jhook::j_ae__m_b___V(j_ae* self) { self->m_b___V_orig(); steer_share(self, 1); }
void jhook::j_ae__m_c___V(j_ae* self) { self->m_c___V_orig(); steer_share(self, -1); }

// cm.b(): the race's update. It marks the race as on screen for the stick (its dead zone, the
// mouse). Down brakes there; a stick pushed for a turn often leans a little down too, and its own
// dead zone (15 %) would brake the car. Down held by the stick alone brakes only past half way
// (a share of 0.25 of the curve, Normal); the d-pad, keys and triggers brake as in the original.
void jhook::j_cm__m_c___V(j_cm* self) {
    // b`J 16: driving (the 50 ms steps); 2 / 8192 a menu over it, 4 / 8 the start, 256 / 512 the end.
    const int64_t state = self->f_b__J;
    if ((state & 1) && (state & 16) && !(state & (2 | 8192 | 4 | 8 | 256 | 512))) app::steer_flight_tick();
    const int32_t keys = self->f_b__I;
    constexpr int32_t DOWN = 65536;
    const bool stick_only = (keys & DOWN) && app::steer_scale(app::KEY_DOWN) < 0.25f;
    if (stick_only) self->f_b__I = keys & ~DOWN;
    // Up / 2 (32772): the gas, its share when the stick alone holds it.
    constexpr int32_t UP = 32768 | 4;
    g_gas = (keys & UP) ? ((keys & 4) ? 1.0f : app::steer_scale(app::KEY_UP)) : 0.0f;
    self->m_c___V_orig();
    if (stick_only && self->f_b__I == (keys & ~DOWN)) self->f_b__I = keys;
}

// ae.n(): each step while not braking, the original speeds the car up by itself (d += the wheels'
// acceleration, up to the top speed e): RallyMaster Pro has no gas key ("Your car accelerates
// automatically"). Port deviation, asked for by the player: the gas is a button (up / 2: RT, R
// on the Vita, Up / W), a partly pushed stick gives its share. Let go, the car coasts down by
// half its acceleration a step (the original has no other drag on d; with none it would roll on
// at its speed for ever). Reversing (d < 0) keeps the original's handling.
void jhook::j_ae__m_n___V() {
    const float d0 = j_ae::f_d__F;
    if (g_gas > 0.0f) {
        j_ae::m_n___V_orig();
        if (g_gas < 1.0f) j_ae::f_d__F = d0 + (j_ae::f_d__F - d0) * g_gas;
        return;
    }
    if (d0 <= 0.0f) return;
    j_ae::f_d__F = 0.0f;
    j_ae::m_n___V_orig();  // from a standstill: one step of acceleration (0 off the ground)
    const float step = j_ae::f_d__F;
    j_ae::f_d__F = std::max(0.0f, d0 - step * kCoast);
}
#endif // FL_RALLY_CLASSES

#if FL_RALLY_CLASSES
// cm.b(int): a key pressed in the race. The original pauses on the right soft key only (262144,
// while driving: b`J 16 without 2 / 224). Start sends the left soft key, which does nothing there:
// players reach for Start to pause, so in a running race it pauses too (port deviation).
void jhook::j_cm__m_b__I_V(j_cm* self, int32_t key) {
    const int64_t state = self->f_b__J;
    if (key == 131072 && (state & 16) && !(state & (2 | 224))) key = 262144;
    self->m_b__I_V_orig(key);
}
#endif
