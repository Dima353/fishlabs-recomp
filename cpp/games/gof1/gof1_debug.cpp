// Galaxy on Fire 1: a check tool, off unless FL_GOF1_AUTOPILOT=1 (docs/gof1/PLAYTHROUGH.md).
// Scripted keys cannot fly a 3D ship to a waypoint, so for the playthrough checks the port can
// steer by itself, with the same key bits a player sends:
//   be.a(bz, ad)  the HUD projects each marked object into camera space (be.a Vector3D): the
//                 nearest enemy (be.a[]) and the waypoint (ce's current one) are remembered;
//   ay.a(int)     the flight frame gets left / right / up / down toward the nearest enemy, else the
//                 waypoint, fire when an enemy is in front, boost toward a far waypoint.
// The flight itself runs unchanged: only the key bits of the frame differ.
#include "app/app.hpp"
#include "classes.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

bool enabled() {
    static const bool on = [] { const char* e = std::getenv("FL_GOF1_AUTOPILOT"); return e && *e && *e != '0'; }();
    return on;
}

struct Target {
    bool valid = false;
    double x = 0, y = 0, z = 0;
    int health = 0;  // bp.d of the object, percent (the bar under its marker)
    double dist() const { return std::sqrt(x * x + y * y + z * z); }
};
int g_enemies = 0, g_enemies_next = 0;
Target g_enemy, g_waypoint, g_enemy_next, g_waypoint_next;


bool in(const jobj& arr, const jobj& o) {
    if (!arr) return false;
    for (const jobj& e : jrt::array<jobj>(arr)->v) if (e.get() == o.get()) return true;
    return false;
}

} // namespace

void jhook::j_be__m_a__LbzLad_V(j_be* self, jobj cam, jobj obj) {
    self->m_a__LbzLad_V_orig(cam, obj);
    if (!enabled() || !self->f_a__LVector3D) return;
    const auto* v = jrt::field<j_com_mascotcapsule_micro3d_v3_Vector3D>(self->f_a__LVector3D);
    Target t;
    t.valid = true;
    t.x = v->f_x__I; t.y = v->f_y__I; t.z = v->f_z__I;
    if (auto* ad = dynamic_cast<j_ad*>(obj.get()))
        if (ad->f_a__Lbp) t.health = jrt::field<j_bp>(ad->f_a__Lbp)->f_d__I;
    if (in(self->f_a__ALad, obj)) {
        ++g_enemies_next;
        if (!g_enemy_next.valid || t.dist() < g_enemy_next.dist()) g_enemy_next = t;
    } else if (!in(self->f_b__ALad, obj)) {
        g_waypoint_next = t;  // neither an enemy nor a friend: the waypoint
    }
}

void jhook::j_be__m_a__LbpLbz_V(j_be* self, jobj p1, jobj p2) {
    g_enemy_next = Target{};
    g_waypoint_next = Target{};
    g_enemies_next = 0;
    self->m_a__LbpLbz_V_orig(p1, p2);
    g_enemy = g_enemy_next;
    g_waypoint = g_waypoint_next;
    g_enemies = g_enemies_next;
}

void jhook::j_ay__m_a__I_V(j_ay* self, int32_t keys) {
    // The pause (ay.c, ba page 5 and the Options page opened from it, gof1_options.cpp) goes back
    // on C / the left soft key only; the port's back button is the right soft key there (no bar,
    // menu_input.hpp), as on the title menu, where an takes both. The pause branch returns before
    // the flight code reads the key bits.
    if (self->f_c__Z && (keys & 8192)) keys |= 16384;
    if (enabled()) {
        const Target& t = g_enemy.valid ? g_enemy : g_waypoint;
        // A ship turns slower than a close target passes: too close and off the nose, fly straight
        // on with boost until there is room to turn in again.
        static bool extend = false;
        if (g_enemy.valid) {
            const bool aligned = t.z > 0 && std::fabs(std::atan2(t.x, t.z)) < 0.3 && std::fabs(std::atan2(t.y, t.z)) < 0.3;
            if (!extend && t.dist() < 5000 && !aligned) extend = true;
            if (extend && t.dist() > 15000) extend = false;
        } else {
            extend = false;
        }
        if (extend) keys |= 65536;
        else if (t.valid) {
            const double ax = std::atan2(t.x, t.z), ay = std::atan2(t.y, t.z);
            const double dead = g_enemy.valid ? 0.03 : 0.06;
            if (t.z <= 0) keys |= 32;                // behind: keep turning right
            else if (ax > dead) keys |= 32;          // right
            else if (ax < -dead) keys |= 4;          // left
            if (t.z > 0 && std::fabs(ay) > dead) {
                // Which of up / down brings the target toward the centre is learnt: when the
                // vertical angle grew over half a second of pitching, the other key is used.
                static int sign = 1, frames = 0;
                static double start = 0;
                if (frames == 0) start = std::fabs(ay);
                if (++frames >= 30) {
                    if (std::fabs(ay) > start + 0.02) sign = -sign;
                    frames = 0;
                }
                keys |= ((ay < 0) == (sign > 0)) ? 2 : 64;
            }
            if (g_enemy.valid && t.z > 0 && std::fabs(ax) < 0.08 && std::fabs(ay) < 0.08) keys |= 256;  // fire
            if (!g_enemy.valid && t.z > 0 && std::fabs(ax) < 0.2 && t.dist() > 3000) keys |= 65536;   // boost
        }
    }
    self->m_a__I_V_orig(keys);
    if (enabled()) {
        static int frame = 0;
        if (++frame % 300 == 0) {
            std::printf("autopilot: %d enemies, nearest %.0f health %d (x %.0f y %.0f z %.0f), waypoint %s %.0f, keys %d\n",
                        g_enemies, g_enemy.dist(), g_enemy.health, g_enemy.x, g_enemy.y, g_enemy.z,
                        g_waypoint.valid ? "yes" : "no", g_waypoint.dist(), keys);
            std::fflush(stdout);
        }
    }

}
