// Galaxy on Fire 1.1.2: the original classes translated by tools/j2cpp from the player's JAR, on the jrt runtime.
#include "app/midlet_game.hpp"
#include "app/port_menu.hpp"
#include "app/port_options.hpp"
#include "classes.hpp"
#include "micro3d/graphics3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace jrt { void register_game_classes(); extern const unsigned long long game_class_signature; extern const char game_build_version[]; }

namespace jhook {

// bz.a(x, y, z, r): the camera's sphere test, which drops objects past its far value b (32767,
// the same as its FigureLayout far plane). Draw distance: the test with b scaled for the call.
//
// Its sides are a cone, max(|x|, |y|) - r < z * tan (tan = bz.a`F, half the angle across the
// width). The sphere's distance to a side plane is (|x| - z * tan) / sqrt(1 + tan^2), so the test
// drops a sphere that still overlaps the screen edge by up to r * (1 - 1 / sqrt(1 + tan^2)): 7 % of
// its radius at the phone's 44 degrees in flight, 27 % at the 87 degrees of a 640x360 canvas
// (wide_angle), where big ships and asteroids vanish while their edge is still in view. On a canvas
// wider than 3 : 4, a sphere the original drops is kept when it touches the screen's own pyramid:
// tan across, tan * h / w down, each with the plane distance. Portrait is unchanged.
int32_t j_bz__m_a__IIII_Z(j_bz* self, int32_t x, int32_t y, int32_t z, int32_t r) {
    const int32_t far = self->f_b__I;
    const int32_t far_now = int32_t(float(far) * app::draw_distance());
    self->f_b__I = far_now;
    int32_t out = self->m_a__IIII_Z_orig(x, y, z, r);
    self->f_b__I = far;
    const int w = app::canvas_w(), h = app::canvas_h();
    if (!out && w * 4 > h * 3 && h > 0 && z + r > self->f_a__I && z - r < far_now) {
        const float tx = self->f_a__F, ty = tx * float(h) / float(w);
        const float fz = float(z), fr = float(r);
        if (float(std::abs(x)) - fr * std::sqrt(1.0f + tx * tx) < fz * tx &&
            float(std::abs(y)) - fr * std::sqrt(1.0f + ty * ty) < fz * ty) {
            out = 1;
        }
    }
    return out;
}

// bz's field of view: an angle across the screen width (bz.a`F = tan(angle / 2) is what be uses to
// place the HUD markers, x = w/2 + w/2 / tan * X / Z). On a landscape canvas the same angle would
// crop the picture vertically to less than half of the portrait one. Hor+: the angle is widened so
// the vertical view stays that of the 240x320 original; the markers and the culling cone follow,
// because they use the same tan.
static int32_t wide_angle(int32_t angle) {
    const int w = app::canvas_w(), h = app::canvas_h();
    if (w * 4 <= h * 3) return angle;  // the original portrait shape or narrower
    const double t = std::tan(double(angle) * 3.14159265358979 / 4096.0);  // angle / 2 in radians
    const double wide = t * (320.0 / 240.0) * double(w) / double(h);
    return int32_t(std::lround(std::atan(wide) * 4096.0 / 3.14159265358979));
}

// The cameras made so far with their original angle, so a canvas changed by the Screen option
// re-centres them and widens the angle again (gof1_cameras_resized). The few latest are kept.
namespace {
struct Camera { jobj obj; int32_t angle; };
std::vector<Camera> g_cameras;
void remember(j_bz* self, int32_t angle) {
    for (auto& c : g_cameras)
        if (c.obj.get() == self) { c.angle = angle; return; }
    g_cameras.push_back({jobj(self), angle});
    if (g_cameras.size() > 8) g_cameras.erase(g_cameras.begin());
}
} // namespace

void j_bz__m_init__IIIII_V(j_bz* self, int32_t znear, int32_t zfar, int32_t angle, int32_t w, int32_t h) {
    remember(self, angle);
    self->m_init__IIIII_V_orig(znear, zfar, wide_angle(angle), w, h);
}
void j_bz__m_a__I_V(j_bz* self, int32_t angle) {
    remember(self, angle);
    self->m_a__I_V_orig(wide_angle(angle));
}
void j_bz__m_a__III_V(j_bz* self, int32_t znear, int32_t zfar, int32_t angle) {
    remember(self, angle);
    self->m_a__III_V_orig(znear, zfar, wide_angle(angle));
}

// cc.b(name, w, h) loads an image and cc.b(Image, w, h) scales it by w / 176 across and h / 220
// down, each on its own. On the 1.1.2 build's 240x320 screen that is 1.36 x 1.45; on a landscape
// canvas (640x360: 3.64 x 1.64) the Fishlabs / Abyss splashes and the title would be stretched
// across. These three pictures and the equipment icons (/data/interface/equipment/: items and ships
// in the trophies box aw, the hangar's and shop's lists d, r, cu), the portraits (/data/interface/char/,
// the status page bc) and the status page's loyalty bar and slider (rating.png, ratingSlider.png)
// get one scale with the proportions they have on 240x320: the height
// scale stays the original's (the menu below the title is laid out from its height), the width
// follows it, at most w / 176. Both are drawn centred (f.a: HCENTER | VCENTER; ba: HCENTER | TOP).
// On 240x320 the arguments come out unchanged. Panels and bars (bar.png) still fill their areas.
jobj j_cc__m_b__LStringII_LImage(jobj name, int32_t w, int32_t h) {
    static const char* const pictures[] = {"/data/interface/fishlabs_logo.png", "/data/interface/abyss_logo.png",
                                           "/data/interface/title.png", "/data/interface/rating.png",
                                           "/data/interface/ratingSlider.png"};
    if (name && w > 0 && h > 0) {
        const std::string n = jrt::utf8(name);
        if (n.rfind("/data/interface/equipment/", 0) == 0 || n.rfind("/data/interface/char/", 0) == 0 ||
            std::find_if(std::begin(pictures), std::end(pictures), [&](const char* p) { return n == p; }) != std::end(pictures)) {
            const double native = (240.0 / 176.0) / (320.0 / 220.0);  // across / down on 240x320
            const double across = std::min(double(w) / 176.0, double(h) / 220.0 * native);
            w = int32_t(std::lround(across * 176.0));
            h = int32_t(std::lround(across / native * 220.0));
        }
    }
    return j_cc::m_b__LStringII_LImage_orig(name, w, h);
}

// bc.<init>(): the status page. Its portrait is the 46x64 picture s.a(0) scaled by cc.b(Image, w, h),
// w / 176 across and h / 220 down (640x360: 3.6 x 1.6, a smear of pixels); it is scaled again
// from s.a(0) with one scale and its 240x320 proportions (about 1.5, 69x96 on 640x360). The slider moves over a = cc.a(56, w) = 56 * w / 176 pixels of the
// rating bar (a / 2 each side of its middle, bc.a()); the bar now keeps its proportions (above), so
// the range is scaled by the bar's own width scale over w / 176. On 240x320 it is unchanged.
void j_bc__m_init___V(j_bc* self) {
    self->m_init___V_orig();
    const double w = double(j_ab::f_b__I), h = double(j_ab::f_c__I);
    if (w < 176.0 || h <= 0.0) return;  // small phones: rating_small.png, not scaled
    const double native = (240.0 / 176.0) / (320.0 / 220.0);
    const double across = std::min(w / 176.0, h / 220.0 * native);
    self->f_a__I = int32_t(std::lround(double(self->f_a__I) * across / (w / 176.0)));
    if (jobj portrait = j_s::m_a__I_LImage(0))
        self->f_a__LImage = j_cc::m_b__LImageII_LImage(portrait, int32_t(std::lround(across * 176.0)),
                                                        int32_t(std::lround(across / native * 220.0)));
}

// r.i(): the tab strip over the hangar's lists (Ship / Cargo / Shop, m.a(); r overrides l.i()). The
// original draws one panel al.a(p, g, h - 5, s + 2), a highlight as wide as the name + 1 behind the
// selected one and the names one after the other from the left; the Russian names run past it. Drawn here as the station's tabs (bk.d):
// equal boxes over the strip's width (al.a, al.d / al.c colours), the selected one lighter with its
// name in yellow (no animated frame: it distracts), the names centred. Same panel area, same tabs and state.
void j_r__m_i___V(j_r* self) {
    auto* font = static_cast<j_av*>(j_ab::f_a__Lav.get());
    auto* names = self->f_a__ALString ? jrt::array<jobj>(self->f_a__ALString) : nullptr;
    if (!self->f_a__Z || !font || !names || names->length() <= 0) {
        self->m_i___V_orig();
        return;
    }
    const int n = names->length();
    const int x0 = self->f_p__I, width = self->f_h__I - 5, y = self->f_g__I, h = self->f_s__I + 2;
    const int w = (width - 2 * (n - 1)) / n;
    for (int k = 0; k < n; ++k) {
        const int x = x0 + k * (w + 2);
        const int bw = k == n - 1 ? x0 + width - x : w;  // the last one takes the rounding
        const bool sel = k == self->f_l__I;
        if (sel) j_al::m_c___V(); else j_al::m_d___V();
        j_al::m_a__IIII_V(x, y, bw, h);
        const jobj name = names->data()[k];
        const int tw = font->m_a__LString_I(name);
        font->m_a__LGraphicsIILStringI_V(j_ab::f_a__LGraphics, x + (bw - tw) / 2, y + (h - self->f_s__I) / 2, name, sel ? 1 : 0);
    }
}

// ag.a(bz, g3d, effect, Z, Z): the player's ship, then (chase view) e's engine glow, which
// flushes first, and last, while boosting (ag.b), the afterburner trail cf: twelve quads from the
// ship's centre back along its path. Queued after the flush, the trail lay over the whole hull from
// its centre to the tail (from the chase camera that half of the trail is under the hull). It is
// queued before the ship here, sorted no nearer than the ship's far side (its centre plus the
// radius of b.a's sphere test), so the hull covers it and it streams out from behind the ship.
void j_ag__m_a__LbzLGraphics3DLEffect3DZZ_V(j_ag* self, jobj cam, jobj g3d, jobj effect, int32_t p3, int32_t p4) {
    auto* view = cam ? jrt::field<j_com_mascotcapsule_micro3d_v3_AffineTrans>(jrt::field<j_bz>(cam)->f_a__LAffineTrans) : nullptr;
    auto* ship = dynamic_cast<j_b*>(self->f_a__Lk.get());
    auto* pos = ship ? jrt::field<j_com_mascotcapsule_micro3d_v3_AffineTrans>(ship->f_b__LAffineTrans) : nullptr;
    if (!self->f_b__Z || !self->f_a__Lcf || !g3d || !view || !pos || self->m_c___Z()) {
        self->m_a__LbzLGraphics3DLEffect3DZZ_V_orig(cam, g3d, effect, p3, p4);
        return;
    }
    m3d::Graphics3D& g = jrt::field<j_com_mascotcapsule_micro3d_v3_Graphics3D>(g3d)->g3d;
    const float z = (float(view->f_m20__I) * float(pos->f_m03__I) + float(view->f_m21__I) * float(pos->f_m13__I) +
                     float(view->f_m22__I) * float(pos->f_m23__I)) / 4096.0f + float(view->f_m23__I);
    struct Restore {
        j_ag* self; m3d::Graphics3D& g;
        ~Restore() { g.set_key_floor(-1e30f); self->f_b__Z = 1; }
    } restore{self, g};
    g.set_key_floor(z + float(std::max<int32_t>(0, ship->f_h__I)));
    jrt::field<j_cf>(self->f_a__Lcf)->m_a__LbzLGraphics3DLEffect3D_V(cam, g3d, effect);
    g.set_key_floor(-1e30f);
    self->f_b__Z = 0;  // the original's own trail call is skipped
    self->m_a__LbzLGraphics3DLEffect3DZZ_V_orig(cam, g3d, effect, p3, p4);
}

// l.a(int tab, Object[] lines): a text page's lines (help, the intro's captions) go into tab's row
// of l.a, made Object[tabs][50] with l.b[tab] = 50 lines. Wrapped to a narrow canvas (PSP, 3DS,
// portrait) the Russian text, longer than the English, passed 50 lines: an
// ArrayIndexOutOfBoundsException stopped the game on its first help page. A longer page gets a row
// and a limit (l.b, the bound of the paint and scroll loops) of its own length.
void j_l__m_a__IALObject_V(j_l* self, int32_t tab, jobj lines) {
    if (lines && self->f_a__AALObject && self->f_b__AI) {
        auto* rows = jrt::array<jobj>(self->f_a__AALObject);
        auto* limits = jrt::array<int32_t>(self->f_b__AI);
        const int32_t n = jrt::chk(lines)->array_length();
        if (tab >= 0 && tab < rows->length() && tab < limits->length() && rows->at(tab) &&
            n > jrt::chk(rows->at(tab))->array_length()) {
            rows->at(tab) = jrt::Array<jobj>::make(n);
            limits->at(tab) = n;
        }
    }
    self->m_a__IALObject_V_orig(tab, lines);
}

} // namespace jhook

namespace app {

// The Screen option changed: bz's constructor centred its layout on the canvas once.
void gof1_cameras_resized(int w, int h) {
    for (const auto& c : jhook::g_cameras) {
        auto* cam = static_cast<j_bz*>(c.obj.get());
        if (auto* layout = jrt::field<j_com_mascotcapsule_micro3d_v3_FigureLayout>(cam->f_a__LFigureLayout))
            layout->m_setCenter__II_V(w / 2, h / 2);
        cam->m_a__I_V_orig(jhook::wide_angle(c.angle));
    }
}

std::unique_ptr<MenuFont> gof1_menu_font(const deep::Jar& jar);           // gof1_language.cpp
void gof1_language_packs(std::vector<std::shared_ptr<deep::Jar>>& out);  // gof1_language.cpp
extern const Controls GOF1_CONTROLS;  // gof1_controls.cpp
void gof1_reload_texts();                // gof1_options.cpp
void gof1_canvas_changed(int w, int h);  // gof1_options.cpp
void gof1_register_options();            // gof1_options.cpp
// The texts (and GoF1's fonts) of the language chosen in the port settings come from that
// language's JAR (language.hpp): translations of the same build differ only there.
// GAME_A..D as the game's Help -> Controls names them: 7 (auto) fire, * and # the side views
// (docs/gof1/CONTROLS.md).
static const int GOF1_GAME_KEYS[4] = {KEY_NUM7, KEY_NUM9, KEY_STAR, KEY_POUND};
// The rating bar names the factions in its images (VOSSK, TERRA): Russian ones by tools/make_ru_art.py.
static const char* const GOF1_LANG_RESOURCES[] = {"data/gb.lang", "data/interface/fonts/", "data/interface/rating", nullptr};
const GameInfo& game_info() {
    // The 240x320 Mascot Capsule build (Sony Ericsson K-/W-series). Every screen is laid out from
    // getWidth / getHeight, so by default it fills a landscape screen (docs/gof1/WIDESCREEN.md).
    static const GameInfo info = [] {
        GameInfo i{"gof1", "Galaxy on Fire", "GOFMIDlet", 240, 320, &GOF1_CONTROLS, true, GOF1_LANG_RESOURCES,
                   &gof1_menu_font, &gof1_language_packs, GOF1_GAME_KEYS};
        i.reload_texts = &gof1_reload_texts;
        i.canvas_changed = &gof1_canvas_changed;
        i.register_options = &gof1_register_options;
        i.class_signature = jrt::game_class_signature;
        i.build_version = jrt::game_build_version;
        i.jar_name = "galaxy_on_fire_3d.jar";
        return i;
    }();
    return info;
}
std::unique_ptr<Game> create_game() {
    // bz sets its FigureLayout far plane in its constructor: scaled at the Mascot level, at draw
    // time, so a changed option applies at once.
    m3d::FigureLayout::far_scale = draw_distance();
    set_draw_distance_hook([] { m3d::FigureLayout::far_scale = draw_distance(); });
    return create_midlet_game(&jrt::register_game_classes);
}
} // namespace app
