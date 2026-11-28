// Galaxy on Fire 2: the original classes translated by tools/j2cpp from the player's JAR, on the jrt runtime.
#include "app/lang_packs.hpp"
#include "app/language.hpp"
#include "app/midlet_game.hpp"
#if FL_LANG_PACKS
#include "lang_packs.inc"
#endif
#include "app/port_menu.hpp"
#include "app/port_options.hpp"
#include "micro3d/graphics3d.hpp"
#include "classes.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <unordered_map>

namespace jrt { void register_game_classes(); extern const unsigned long long game_class_signature; extern const char game_build_version[]; }

namespace jhook {

// o.a(fov, near, far): sets ba's far g (its frustum planes) and the FigureLayout far plane.
// Draw distance scales far; ba.a(int) passes the stored (already scaled) far back in, kept as is.
// The last camera set up keeps its original values: a changed option applies to it at once.
namespace {
// ba culls every object with ba.a(ax), a sphere against six planes. ba.a(III) sets the side planes
// 2 and 3 from the same half angle fov / 2 as the top and bottom ones, a square cone, while the
// picture spans the vertical angle and w / h times its tangent across (ba.i = ba.h * w / h, o.a's
// setPerspective). On the 240x320 phone the cone is wider than the screen; on a landscape canvas it
// is narrower, and ships and asteroids vanish before the screen edge. Where the screen is wider than
// high, the side planes get its own half angle atan(tan(fov / 2) * w / h); portrait is unchanged.
void widen_frustum(j_ba* cam, int32_t fov) {
    const int w = cam->f_a__I, h = cam->f_d__I;
    if (w <= h || h <= 0) return;
    constexpr double kPi = 3.14159265358979;
    const double half = double(fov >> 1) * kPi / 2048.0;  // j units: 4096 = full turn
    const double wide = std::atan(std::tan(half) * double(w) / double(h));
    const int32_t a = int32_t(std::lround(wide * 2048.0 / kPi));
    j_j::jclinit();
    const int32_t s = j_j::m_a__I_I(a), c = j_j::m_b__I_I(a);
    jobj planes = cam->f_a__ALcy;
    jrt::field<j_cy>(jrt::array<jobj>(planes)->at(2))->m_a__III_V(c, 0, -s);
    jrt::field<j_cy>(jrt::array<jobj>(planes)->at(3))->m_a__III_V(-c, 0, -s);
}
// Every camera set up so far, with its last angle and near and its original (unscaled) far; ba
// keeps no angle, only h / i made from it. A changed draw distance re-runs all of them, a changed
// canvas the full-screen ones (app::gof2_cameras_resized, audit F14). Kept until 16 newer ones.
struct Camera { jobj obj; int32_t fov = 0, znear = 0, zfar = 0; };
std::vector<Camera> g_cameras;
Camera& camera_of(j_o* self) {
    for (auto& c : g_cameras) if (c.obj.get() == self) return c;
    if (g_cameras.size() >= 16) g_cameras.erase(g_cameras.begin());  // the oldest: long gone
    g_cameras.push_back({jobj(self), 0, 0, self->f_g__I});
    return g_cameras.back();
}
void reapply_draw_distance() {
    for (const Camera& c : g_cameras) {
        auto* cam = static_cast<j_o*>(c.obj.get());
        cam->m_a__III_V_orig(c.fov, c.znear, int32_t(float(c.zfar) * app::draw_distance()));
        widen_frustum(cam, c.fov);
    }
}
} // namespace

void j_o__m_a__III_V(j_o* self, int32_t fov, int32_t znear, int32_t zfar) {
    static const bool hooked = (app::set_draw_distance_hook(&reapply_draw_distance), true);
    (void)hooked;
    Camera& c = camera_of(self);
    // A far other than the stored one is a new original far; ba.a(int) passes the stored (already
    // scaled) far back in with a new angle, and that camera keeps its original far (audit F15).
    if (zfar != self->f_g__I) {
        c.zfar = zfar;
        zfar = int32_t(float(zfar) * app::draw_distance());
    }
    c.fov = fov;
    c.znear = znear;
    self->m_a__III_V_orig(fov, znear, zfar);
    widen_frustum(self, fov);
}

// h.b(): the sky, drawn as 2D pictures at the projected points of its 3D directions: nebulae and
// stars (drawImage, centred), the planet (a Sprite about its centre) and the sun (a Sprite quarter
// four times about the shared corner). With a larger interface (app::ui_image_scale) the canvas is
// smaller and these would grow with the menus: they are drawn at that scale about their points, so
// they keep their size on screen. The positions are the original's.
void j_h__m_b___V(j_h* self) {
    midp::Graphics::image_scale = app::ui_image_scale();
    struct Reset { ~Reset() { midp::Graphics::image_scale = 1.0f; } } reset;
    self->m_b___V_orig();
}

} // namespace jhook

namespace app {

// The canvas changed from old_w x old_h to w x h (gof2_canvas_changed, game thread with the lock).
// ba keeps its picture size (a, d) apart from bh.f / bh.g: every camera of the old full canvas
// takes the new one and runs o.a(III) again with its angle, near and stored far, through the hook
// above (the far is not scaled twice, the side planes widen for the new width). Cameras of a part
// of the screen (Main/r's preview) keep their size.
void gof2_cameras_resized(int old_w, int old_h, int w, int h) {
    for (const auto& c : jhook::g_cameras) {
        auto* cam = static_cast<j_o*>(c.obj.get());
        if (!cam || cam->f_a__I != old_w || cam->f_d__I != old_h) continue;
        cam->f_a__I = w;
        cam->f_d__I = h;
        cam->m_a__III_V(c.fov, c.znear, cam->f_g__I);
    }
}

} // namespace app

namespace jhook {

// Animated figures (bz: explosions, asteroid bursts, ...). bz.a(long) steps the key frame as
// f + (t - start) / b, a whole key, and bz.b() poses the figure at that key (setPosture(h << 16))
// and draws it. The explosion's 2000 ms over its keys is about 10 poses a second: unseen at a
// phone's 10-15 frames per second, a stutter at 60. a(long) also keeps the part of the key
// passed, and b() poses the figure there (the bones interpolate between keys; the polygon
// patterns of version 5 tables still switch on whole keys). Otherwise b() is the original.
namespace {
struct KeyPart { int32_t key = 0; int32_t part = 0; };  // part: 1/65536 of a key
std::unordered_map<const j_bz*, KeyPart> g_key_part;
} // namespace

void j_bz__m_a__J_V(j_bz* self, int64_t t) {
    self->m_a__J_V_orig(t);
    int32_t part = 0;
    const int32_t b = self->f_b__I;  // ms per key (ar.b, set by bz.f(int))
    if (self->f_d__Z && self->f_a__J != -1 && b > 0 && self->f_h__I < self->f_g__I) {
        const int64_t into = (t - self->f_a__J) - int64_t(self->f_h__I - self->f_f__I) * b;
        if (into > 0 && into < b) part = int32_t((into << 16) / b);
    }
    if (g_key_part.size() > 4096) g_key_part.clear();  // figures that are gone
    g_key_part[self] = {self->f_h__I, part};
}

void j_bz__m_b___V(j_bz* self) {
    jrt::field<j_dl>(self->f_a__Ldl)->m_a__AI_V(j_bz::f_a__AI);
    jrt::field<j_com_mascotcapsule_micro3d_v3_AffineTrans>(j_bz::f_a__LAffineTrans)->m_set__AI_V(j_bz::f_a__AI);
    jrt::field<j_com_mascotcapsule_micro3d_v3_FigureLayout>(self->f_a__LFigureLayout)->m_setAffineTrans__LAffineTrans_V(j_bz::f_a__LAffineTrans);
    if (self->f_a__LActionTable) {
        const auto it = g_key_part.find(self);
        const int32_t part = it != g_key_part.end() && it->second.key == self->f_h__I ? it->second.part : 0;
        const int32_t frame = self->f_a__B == 3 ? ((self->f_g__I - self->f_h__I) << 16) - part : (self->f_h__I << 16) + part;
        jrt::field<j_com_mascotcapsule_micro3d_v3_Figure>(self->f_a__LFigure)->m_setPosture__LActionTableII_V(self->f_a__LActionTable, 0, frame);
    }
    j_dd::jclinit();
    jrt::field<j_com_mascotcapsule_micro3d_v3_Graphics3D>(j_dd::f_a__LGraphics3D)
        ->m_renderFigure__LFigureIILFigureLayoutLEffect3D_V(self->f_a__LFigure, 0, 0, self->f_a__LFigureLayout,
                                                          self->f_b__LEffect3D ? self->f_b__LEffect3D : j_bz::f_a__LEffect3D);
}

// Engine trail (ac.b: the ribbon of a ship's last positions, ac.c the world corners, width +-ac.a
// along x). A ship hanging still (the opening's pirates, "engines switched off") keeps a stub of a
// few hundred units bobbing up and down through its hull; the stub is not drawn. Ships in flight
// always trail far longer (1600..7700), so only hanging ships lose it.
void j_ac__m_b___V(j_ac* self) {
    if (self->f_c__AI) {
        const auto& c = jrt::array<int32_t>(self->f_c__AI)->v;
        int32_t lo[3] = {INT32_MAX, INT32_MAX, INT32_MAX}, hi[3] = {INT32_MIN, INT32_MIN, INT32_MIN};
        for (size_t i = 0; i + 2 < c.size(); i += 3)
            for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], c[i + k]); hi[k] = std::max(hi[k], c[i + k]); }
        const int64_t dx = std::max<int64_t>(0, int64_t(hi[0]) - lo[0] - 2 * int64_t(self->f_a__I));
        const int64_t dy = int64_t(hi[1]) - lo[1], dz = int64_t(hi[2]) - lo[2];
        constexpr int64_t kMinTrail = 400;  // the opening's hanging pirates: 190..305
        if (std::max(dx, std::max(dy, dz)) < kMinTrail) return;
    }
    self->m_b___V_orig();
}

} // namespace jhook

namespace app {

// cz's font (z.a: font_w.png, 15 rows x 16 columns): width = the rightmost opaque column + 1,
// 1 pixel between glyphs, glyph 0 (space) 4 wide; characters by cz.a(char), read from the JAR.
std::unique_ptr<MenuFont> gof2_menu_font(const deep::Jar& jar) {
    deep::Bytes png;
    if (!jar.read("data/interface/font_w.png", png)) return nullptr;
    midp::ImagePtr img = midp::Image::createImage(png.data(), png.size());
    if (!img) return nullptr;
    std::map<int, int> map;
    int def = 0;
    if (!switch_constants(jar, "cz", "a", "(C)I", map, def)) return nullptr;
    auto q = map.find('?');
    return std::make_unique<GridFont>(img, 16, 15, std::move(map), q == map.end() ? 0 : q->second, 4, 1, false);
}

// Texts from the chosen language's JAR: the English and Russian builds differ only in data/lang.
extern const char* const GOF2_LANG_RESOURCES[];
// The HUD label "HULL" is an image: its Russian one is drawn by tools/make_ru_art.py.
const char* const GOF2_LANG_RESOURCES[] = {"data/lang/", "data/interface/hud_hull_alarm.png", nullptr};

extern const Controls GOF2_CONTROLS;  // gof2_controls.cpp
void gof2_reload_texts();                // gof2_options.cpp
void gof2_canvas_changed(int w, int h);  // gof2_options.cpp
void gof2_register_options();            // gof2_options.cpp
// The Russian translation built in (lang_packs.hpp, cpp/lang/gof2/).
static void gof2_language_packs(std::vector<std::shared_ptr<deep::Jar>>& out) {
#if FL_LANG_PACKS
    add_lang_packs(LANG_PACK_FILES, out);
#else
    (void)out;
#endif
}
// The texts (and GoF1's fonts) of the language chosen in the port settings come from that
// language's JAR (language.hpp): translations of the same build differ only there.
const GameInfo& game_info() {
    // 1.0.3 is the 240x320 Mascot Capsule build; the MIDlet class sits in package Main. Like DEEP it
    // lays every screen out from getWidth / getHeight (bh.f / bh.g): widescreen (docs/gof2/README.md).
    static const GameInfo info = [] {
        GameInfo i{"gof2", "Galaxy on Fire 2", "GOF2MIDlet", 240, 320, &GOF2_CONTROLS, true,
                   GOF2_LANG_RESOURCES, &gof2_menu_font, &gof2_language_packs};
        i.reload_texts = &gof2_reload_texts;
        i.canvas_changed = &gof2_canvas_changed;
        i.register_options = &gof2_register_options;
        i.class_signature = jrt::game_class_signature;
        i.build_version = jrt::game_build_version;
        i.jar_name = "galaxy_on_fire_2.jar";
        return i;
    }();
    return info;
}
std::unique_ptr<Game> create_game() {
    // GoF2's ships and stations: painter's order alone let a ship's overlapping parts swap from
    // frame to frame and a station's towers (figures of their own) come through one another
    // (Vita videos 2026-11-27); the frame's depth sorts them (graphics3d.hpp).
    m3d::Graphics3D::frame_depth = true;
    m3d::Graphics3D::equal_copies = true;
    // Its objects all stand on a sphere about the eye: each draw call its own depth slice.
    m3d::Graphics3D::figure_slices = true;
    return create_midlet_game(&jrt::register_game_classes);
}
} // namespace app
