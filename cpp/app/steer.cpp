// Analog steering: the shares the games' steering hooks read, the stick / mouse shaping and the
// Controls option (steer.hpp, docs/CONTROLS.md).
#include "app/steer.hpp"

#include "app/app.hpp"
#include "app/menu_input.hpp"
#include "app/settings.hpp"

#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace app {
namespace {

std::atomic<int> g_scale[128];  // per phone key (+16): permille, 0 = unset (1)
std::atomic<unsigned> g_flight_ms{0};
std::atomic<int> g_mode{2};

std::atomic<int>& slot(int key) { return g_scale[size_t(key + 16) % 128]; }

constexpr float DEAD = 0.15f;   // the stick's dead zone
constexpr float FULL = 0.92f;   // full rate from here to the rim
constexpr float HYST = 0.04f;   // let go a little inside the dead zone

} // namespace

// Slots hold permille + 1000 while the key is held, permille alone after it was let go.
float steer_scale(int phone_key) {
    int v = slot(phone_key).load(std::memory_order_relaxed);
    if (v > 1000) v -= 1000;
    return v <= 0 || v >= 1000 ? 1.0f : float(v) / 1000.0f;
}
float steer_axis(int key_a, int key_b) {
    const bool a = slot(key_a).load(std::memory_order_relaxed) > 1000;
    const bool b = slot(key_b).load(std::memory_order_relaxed) > 1000;
    if (a != b) return steer_scale(a ? key_a : key_b);  // the held one's
    return std::min(steer_scale(key_a), steer_scale(key_b));
}

void steer_flight_tick() {
    const unsigned t = SDL_GetTicks();
    g_flight_ms.store(t ? t : 1, std::memory_order_relaxed);
}

int steer_bank(int bank, int sign, float scale, long long step) {
    if (scale >= 1.0f || step <= 0) return bank;
    const int cap = int(384.0f * scale);
    if (sign > 0 && bank > cap) return int(std::max<long long>(cap, bank - step));
    if (sign < 0 && bank < -cap) return int(std::min<long long>(-cap, bank + step));
    return bank;
}

int steer_units(float share, int dir, int dt, float af, float& carry) {
    const float full = af * float((dir * dt) / 3);  // the original's turn, before the cut
    if (dir == 0 || full == 0.0f) { carry = 0.0f; return dir * 1000; }
    const float want = share * full + carry;
    const int k = std::max(1, std::min(1000, int(std::lround(want / full * 1000.0f))));
    const float got = float(int((af / 1000.0f) * float((dir * k * dt) / 3)));
    carry = std::max(-std::fabs(full), std::min(std::fabs(full), want - got));
    return dir * k;
}

void steer_trace(float yaw_share, int yaw, int dt) {
    static const bool on = [] { const char* s = std::getenv("FL_STEER_TRACE"); return s && *s == '1'; }();
    static int n = 0;
    if (!on || !yaw || ++n % 10) return;
    std::printf("steer: yaw share %.2f, yaw %d in %d ms\n", double(yaw_share), yaw, dt);
    std::fflush(stdout);
}

bool steer_analog_input(int in) { return in >= PAD_LS_UP && in <= PAD_RS_RIGHT; }

void steer_set_scale(int phone_key, float scale, bool held) {
    const int v = scale >= 1.0f ? 1000 : std::max(1, int(scale * 1000.0f + 0.5f));
    slot(phone_key).store(held ? v + 1000 : v, std::memory_order_relaxed);
}

bool steer_in_flight() {
    const unsigned t = g_flight_ms.load(std::memory_order_relaxed);
    return t && SDL_GetTicks() - t < 300 && !menu_screen();
}

int steer_mode() { return g_mode.load(std::memory_order_relaxed); }

float steer_stick(float d) {
    static const float EXP[4] = {1.0f, 2.2f, 1.6f, 1.1f};
    const float t = std::min(1.0f, std::max(0.0f, (d - DEAD) / (FULL - DEAD)));
    return std::pow(t, EXP[std::min(3, std::max(0, steer_mode()))]);
}
bool steer_stick_on(float d, bool was_on) { return d > DEAD || (was_on && d > DEAD - HYST); }

float steer_mouse_full() {
    static const float PX[4] = {900.0f, 1500.0f, 900.0f, 500.0f};
    return PX[std::min(3, std::max(0, steer_mode()))];
}

void register_steer_option() {
    Option o{"steer", "Analog steering", "Аналоговое руление",
                       {{"off", "Off", "Выкл", ""}, {"1", "Low", "Низкая", ""}, {"2", "Normal", "Средняя", ""}, {"3", "High", "Высокая", ""}},
                       "2", [](const std::string& v) { g_mode = v == "off" ? 0 : std::max(1, std::min(3, std::atoi(v.c_str()))); }};
    o.help_en = "Stick and mouse turn by how far they move; Off: on / off as the d-pad";
    o.help_ru = "Стик и мышь поворачивают плавно; Выкл: рывками, как крестовина";
    o.section = "controls";
    settings::add(o);
}

// ---- sticks

SteerSticks::Src& SteerSticks::src(int who) {
    for (int i = 0; i < used_; ++i) if (src_[i].who == who) return src_[i].s;
    for (int i = 0; i < used_; ++i) if (src_[i].who == -1) { src_[i] = Entry{who, Src{}}; return src_[i].s; }
    if (used_ < int(sizeof src_ / sizeof src_[0])) { src_[used_] = Entry{who, Src{}}; return src_[used_++].s; }
    static Src spare;  // more pads than slots: they share one
    return spare;
}

void SteerSticks::axis(int who, int a, int value) {
    if (a < 0 || a > 3) return;
    src(who).raw[a] = std::max(-1.0f, std::min(1.0f, float(value) / 32767.0f));
}

void SteerSticks::pad_gone(int who, Out& out) {
    for (int i = 0; i < used_; ++i) {
        if (src_[i].who != who) continue;
        for (float& r : src_[i].s.raw) r = 0.0f;
        update(SDL_GetTicks(), flight_, look_, out);  // its directions go up
        src_[i].who = -1;
    }
}

void SteerSticks::mouse_move(int dx, int dy) {
    mouse_acc_[0] += float(dx);
    mouse_acc_[1] += float(dy);
}

void SteerSticks::update(long long now_ms, bool flight, bool look, Out& out) {
    static const int NEG[4] = {PAD_LS_LEFT, PAD_LS_UP, PAD_RS_LEFT, PAD_RS_UP};
    static const int POS[4] = {PAD_LS_RIGHT, PAD_LS_DOWN, PAD_RS_RIGHT, PAD_RS_DOWN};
    const bool switched = flight != flight_, look_switched = look != look_;
    flight_ = flight;
    look_ = look;
    float rs[2] = {};  // the right stick pushed furthest (orbit camera)
    // The mouse as a stick: its speed against steer_mouse_full(), measured over at least 16 ms (the
    // loop may run faster than the mouse reports) and smoothed over a few of those.
    if (!flight) {
        Src& m = src(MOUSE);
        mouse_acc_[0] = mouse_acc_[1] = mouse_v_[0] = mouse_v_[1] = m.raw[0] = m.raw[1] = 0.0f;
        mouse_ms_ = now_ms;
    } else if (now_ms - mouse_ms_ >= 16) {
        Src& m = src(MOUSE);
        const float dt = float(std::min(100LL, now_ms - mouse_ms_));
        mouse_ms_ = now_ms;
        for (int i = 0; i < 2; ++i) {
            const float target = std::max(-1.0f, std::min(1.0f, mouse_acc_[i] * 1000.0f / dt / steer_mouse_full()));
            mouse_acc_[i] = 0.0f;
            float& v = mouse_v_[i];
            v += (target - v) * std::min(1.0f, dt / 40.0f);
            if (target == 0.0f && std::fabs(v) < 0.02f) v = 0.0f;
            m.raw[i] = v;
        }
    }
    float share[8] = {};
    struct Change { int who, in; bool down; };
    Change changes[9 * 8];
    int n = 0;
    for (int i = 0; i < used_; ++i) {
        if (src_[i].who == -1) continue;
        Src& s = src_[i].s;
        const bool mouse = src_[i].who == MOUSE;
        for (int a = 0; a < 4; ++a) {
            const float r = s.raw[a], d = std::fabs(r);
            const int sign = r < 0 ? -1 : 1;
            int& state = s.state[a];
            int now;
            float v = 1.0f;
            if (mouse) {
                now = flight && d > 0.01f ? sign : 0;
                v = d;
            } else if (a >= 2 && look) {
                // The right stick in flight turns the camera (orbit_update) and presses no key.
                now = 0;
                if (d > std::fabs(rs[a - 2])) rs[a - 2] = r;
            } else if (!flight || a >= 2) {
                // Menus, and the right stick off flight (GoF2 skips the intro with it): as the
                // d-pad, past half, let go under a quarter (afresh after flight).
                const int was = (a >= 2 ? look_switched : switched) ? 0 : state;
                now = r < -0.49f ? -1 : r > 0.49f ? 1 : (d < 0.245f ? 0 : was);
            } else {
                now = steer_stick_on(d, state == sign && !switched) ? sign : 0;
                v = steer_stick(d);
            }
            if (now) {
                const int in = now < 0 ? NEG[a] : POS[a];
                share[in - PAD_LS_UP] = std::max(share[in - PAD_LS_UP], v);
            }
            if (now != state) {
                if (state) changes[n++] = Change{src_[i].who, state < 0 ? NEG[a] : POS[a], false};
                if (now) changes[n++] = Change{src_[i].who, now < 0 ? NEG[a] : POS[a], true};
                state = now;
            }
        }
    }
    // The shares first, so a direction that goes down now gives its share at once; one going up
    // keeps its last (the game's tick that reads the release still turns once).
    for (int k = 0; k < 8; ++k)
        if (share[k] > 0.0f && share[k] != sent_[k]) { sent_[k] = share[k]; out.analog(PAD_LS_UP + k, share[k]); }
    for (int k = 0; k < n; ++k) out.press(changes[k].who, changes[k].in, changes[k].down);
    const float dt = look_ms_ ? float(std::max(0LL, std::min(100LL, now_ms - look_ms_))) : 0.0f;
    look_ms_ = now_ms;
    orbit_update(rs[0], rs[1], dt, look);
}

// ---- orbit camera

namespace {
std::atomic<int> g_yaw{0}, g_pitch{0};  // 1/100000 radian
float o_yaw = 0.0f, o_pitch = 0.0f;     // main thread
constexpr float PI = 3.14159265f;
constexpr float ORBIT_DEAD = 0.18f;     // radial dead zone of the right stick
constexpr float YAW_RATE = 3.2f, PITCH_RATE = 2.2f;  // radian / s at full push
constexpr float RETURN_MS = 160.0f;     // let go: the time constant of the swing back
} // namespace

void orbit_update(float x, float y, float dt_ms, bool look) {
    if (!look) {
        o_yaw = o_pitch = 0.0f;
    } else {
        const float m = std::sqrt(x * x + y * y);
        if (m > ORBIT_DEAD) {
            // Past the dead zone the push sets the turn rate, finer near the centre.
            const float t = std::min(1.0f, (m - ORBIT_DEAD) / (FULL - ORBIT_DEAD));
            const float k = std::pow(t, 1.6f) / m * dt_ms / 1000.0f;
            o_yaw += x * k * YAW_RATE;
            o_pitch = std::max(-ORBIT_PITCH_MAX, std::min(ORBIT_PITCH_MAX, o_pitch - y * k * PITCH_RATE));
            if (o_yaw > PI) o_yaw -= 2.0f * PI;
            if (o_yaw < -PI) o_yaw += 2.0f * PI;
        } else if (o_yaw != 0.0f || o_pitch != 0.0f) {
            // Let go: back behind the ship the short way round.
            const float f = std::exp(-dt_ms / RETURN_MS);
            o_yaw *= f;
            o_pitch *= f;
            if (std::fabs(o_yaw) < 0.002f && std::fabs(o_pitch) < 0.002f) o_yaw = o_pitch = 0.0f;
        }
    }
    g_yaw.store(int(std::lround(o_yaw * 100000.0f)), std::memory_order_relaxed);
    g_pitch.store(int(std::lround(o_pitch * 100000.0f)), std::memory_order_relaxed);
}

bool orbit_rotation(const double fwd[3], const double up[3], int right_sign, double q[3][3]) {
    double yaw = g_yaw.load(std::memory_order_relaxed) / 100000.0;
    double pitch = g_pitch.load(std::memory_order_relaxed) / 100000.0;
    // FL_ORBIT="yaw,pitch" (degrees, checks): a fixed turn without a pad.
    static const double* fixed = [] {
        static double v[2];
        const char* s = std::getenv("FL_ORBIT");
        if (!s || std::sscanf(s, "%lf,%lf", &v[0], &v[1]) < 1) return (const double*)nullptr;
        v[0] *= PI / 180.0;
        v[1] *= PI / 180.0;
        return (const double*)v;
    }();
    if (fixed) { yaw = fixed[0]; pitch = fixed[1]; }
    if (yaw == 0.0 && pitch == 0.0) return false;
    auto dot = [](const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    auto unit = [&](double* a) {
        const double l = std::sqrt(dot(a, a));
        if (l <= 0.0) return false;
        for (int i = 0; i < 3; ++i) a[i] /= l;
        return true;
    };
    // An orthonormal frame of the original camera: forward F, up U (square to F), right R.
    double F[3] = {fwd[0], fwd[1], fwd[2]}, U[3] = {up[0], up[1], up[2]};
    if (!unit(F)) return false;
    const double fu = dot(U, F);
    for (int i = 0; i < 3; ++i) U[i] -= fu * F[i];
    if (!unit(U)) return false;
    const double R[3] = {right_sign * (F[1] * U[2] - F[2] * U[1]), right_sign * (F[2] * U[0] - F[0] * U[2]),
                         right_sign * (F[0] * U[1] - F[1] * U[0])};
    // Yaw turns F towards R (look right), then pitch turns it towards U (look up).
    const double cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    double F1[3], R1[3], F2[3], U2[3];
    for (int i = 0; i < 3; ++i) {
        F1[i] = F[i] * cy + R[i] * sy;
        R1[i] = R[i] * cy - F[i] * sy;
    }
    for (int i = 0; i < 3; ++i) {
        F2[i] = F1[i] * cp + U[i] * sp;
        U2[i] = U[i] * cp - F1[i] * sp;
    }
    // q takes the old frame onto the new one: q = F2 F^T + R1 R^T + U2 U^T.
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) q[i][j] = F2[i] * F[j] + R1[i] * R[j] + U2[i] * U[j];
    return true;
}

} // namespace app
