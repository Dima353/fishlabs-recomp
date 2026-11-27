// DEEP's language switch and its port-menu font.
//
// The fan-made Russian build (Deep_3D.jar) differs from the official English one only in:
//   - data/lang/ru instead of data/lang/en, and data/interface/font_deep_white.png (Cyrillic glyphs);
//   - ba.a(char): the character -> glyph table of the font (lookupswitch; 1040..1103 added);
//   - ap.<clinit>: ap.b = 6 instead of 1, the index e.a(int) turns into the data/lang folder.
// The game runs from the English JAR; the Russian texts and font are built into the port
// (cpp/lang/deep/, lang_packs.hpp) and the Russian ba.a(char) table is deep_glyphs_ru.inc (taken
// from the fan build's class file, so no game code is kept). The texts come from the chosen
// language (GameInfo::lang_resources), the font and its table from the Russian pack whatever the
// language (GameInfo::script_resources): the Russian font holds every glyph the English text uses,
// so the language can change while the game runs (deep_options.cpp).
#include "app/app.hpp"
#include "app/language.hpp"
#include "app/port_menu.hpp"
#include "classes.hpp"

#include <cstdio>

namespace {

struct GlyphMap {
    std::map<int, int> map;
    int fallback = 0;
    bool ok = false;
};

// The Russian font's character -> glyph table (ba.a(char) of the fan build).
const int RU_GLYPHS[][2] = {
#include "deep_glyphs_ru.inc"
};
constexpr int RU_GLYPH_DEFAULT = 0;

// The table of a JAR's font: its own ba.a(char) when it has the class (the game's JAR), else the
// built-in Russian one (the language pack holds the Russian font only).
GlyphMap read_map(const deep::Jar& jar) {
    GlyphMap m;
    m.ok = app::switch_constants(jar, "ba", "a", "(C)I", m.map, m.fallback);
    if (!m.ok) {
        m.map.clear();
        for (const auto& g : RU_GLYPHS) m.map[g[0]] = g[1];
        m.fallback = RU_GLYPH_DEFAULT;
        m.ok = true;
    }
    return m;
}

const GlyphMap& glyphs() {
    static const GlyphMap m = [] {
        const app::Language* l = app::script_language();
        return l ? read_map(*l->jar) : GlyphMap{};
    }();
    return m;
}

// e.a(int): the data/lang folder per ap.b.
const char* const LANG_INDEX[] = {"de", "en", "es", "fr", "it", "cz", "ru", "pl", "pt"};

} // namespace

namespace jhook {

int32_t j_ba__m_a__C_I(j_ba* self, int32_t c) {
    const GlyphMap& m = glyphs();
    if (!m.ok) return self->m_a__C_I_orig(c);
    auto it = m.map.find(c);
    return it == m.map.end() ? m.fallback : it->second;
}

void j_ap__clinit() {
    const app::Language* l = app::language();
    if (!l) return;
    for (int i = 0; i < int(sizeof LANG_INDEX / sizeof LANG_INDEX[0]); ++i)
        if (l->folder == LANG_INDEX[i]) j_ap::f_b__I = i;
}

} // namespace jhook

namespace app {

extern const char* const DEEP_LANG_RESOURCES[];
// The HUD labels with words in them (HULL, PRESSURE, RADIATION, WARNING): Russian ones drawn by
// tools/make_ru_art.py.
const char* const DEEP_LANG_RESOURCES[] = {"data/lang/", "data/interface/hull.png", "data/interface/display_", nullptr};
extern const char* const DEEP_SCRIPT_RESOURCES[];
const char* const DEEP_SCRIPT_RESOURCES[] = {"data/interface/font_deep_white.png", nullptr};

// ba(String, Graphics): 16 x 11 cells, glyph 0 (space) 3 wide, 1 pixel between glyphs.
std::unique_ptr<MenuFont> deep_menu_font(const deep::Jar& jar) {
    deep::Bytes png;
    if (!deep::read_resource(jar, "data/interface/font_deep_white.png", png)) return nullptr;
    midp::ImagePtr img = midp::Image::createImage(png.data(), png.size());
    if (!img) return nullptr;
    GlyphMap m = read_map(jar);
    return std::make_unique<GridFont>(img, 16, 11, std::move(m.map), m.fallback, 3, 1);
}

} // namespace app

#include "app/port_options.hpp"

namespace deep_wide { void widen_frustum(j_am* cam); }

namespace jhook {

// ag.g(fov, near, far) -> am.g (frustum planes, am.a(du) culls against the far one) and
// FigureLayout.setPerspective. Draw distance scales far; am.g(int) passes the stored (already
// scaled) far am.f back in, kept as is. The last camera set up keeps its original values, so a
// changed option applies to it at once (app::set_draw_distance_hook).
namespace {
// Every camera set up so far with its original (unscaled) far; am keeps its angle c and near e.
// A changed draw distance re-runs all of them, a changed canvas the full-screen ones
// (app::deep_cameras_resized, audit F14). Kept until 16 newer ones.
struct Camera { jobj obj; int32_t zfar = 0; };
std::vector<Camera> g_cameras;
Camera& camera_of(j_ag* self) {
    for (auto& c : g_cameras) if (c.obj.get() == self) return c;
    if (g_cameras.size() >= 16) g_cameras.erase(g_cameras.begin());  // the oldest: long gone
    g_cameras.push_back({jobj(self), self->f_f__I});
    return g_cameras.back();
}
void reapply_draw_distance() {
    for (const Camera& c : g_cameras) {
        auto* cam = static_cast<j_ag*>(c.obj.get());
        cam->m_g__III_V_orig(cam->f_c__I, cam->f_e__I, int32_t(float(c.zfar) * app::draw_distance()));
        deep_wide::widen_frustum(cam);
    }
}
} // namespace

void j_ag__m_g__III_V(j_ag* self, int32_t fov, int32_t znear, int32_t zfar) {
    static const bool hooked = (app::set_draw_distance_hook(&reapply_draw_distance), true);
    (void)hooked;
    Camera& c = camera_of(self);
    // A far other than the stored one is a new original far; am.g(int) passes the stored (already
    // scaled) far back in with a new angle, and that camera keeps its original far (audit F15).
    if (zfar != self->f_f__I) {
        c.zfar = zfar;
        zfar = int32_t(float(zfar) * app::draw_distance());
    }
    self->m_g__III_V_orig(fov, znear, zfar);
    deep_wide::widen_frustum(self);  // side planes at the screen's width (deep_widescreen.cpp)
}

} // namespace jhook

namespace app {

// The canvas changed from old_w x old_h to w x h (deep_canvas_changed, game thread with the lock).
// am keeps its picture size (g, h) apart from ap.e / ap.f: every camera of the old full canvas
// takes the new one and runs ag.g(III) again with its angle, near and stored far, through the
// hook above (the far is not scaled twice, the side planes widen for the new width).
void deep_cameras_resized(int old_w, int old_h, int w, int h) {
    for (const auto& c : jhook::g_cameras) {
        auto* cam = static_cast<j_ag*>(c.obj.get());
        if (!cam || cam->f_g__I != old_w || cam->f_h__I != old_h) continue;
        cam->f_g__I = w;
        cam->f_h__I = h;
        cam->m_g__III_V(cam->f_c__I, cam->f_e__I, cam->f_f__I);
    }
}

} // namespace app

namespace jhook {

} // namespace jhook
