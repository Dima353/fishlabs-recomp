// DEEP's own Options page holds the port menu's sections (settings.hpp kSections) and nothing else;
// the game's own options (Music, Vibration, Inv. Controls) moved into those sections.
//
// bu is every menu of the game: page bu.g, selected row bu.f, rows per page in the static bu.a[]
// (page 3, Options, from the main menu and the pause menu). bu.e() draws page 3 as a window bf.a(title,
// a, b, c, (rows + 2) * d) and one bf.a(text, a, b + 12 + i * d, c, selected) per row. Here page 3
// has one row per section: the game's own rows are not drawn (bf.a skipped while bu.e paints page 3)
// and the sections are drawn in their place. Fire and right go to bu.c() (bg.a(int): 256 -> bu.a()
// -> bu.c() on page 3, 32 -> bu.c()), left to bu.b(): a row opens the port menu at its section.
//
// The game's options keep living in the game: the port menu reads ap.a (music level 0..3: Low,
// Medium, High, Off; bu.f() sets the volume 60 / 80 / 100 or stops), ap.b (vibration), ap.c
// (inverted controls), and changes them as the original page does: bu.c() on that row (row 0: bu.i
// + 1 and bu.f(); row 1: ap.b toggled with a 150 ms buzz; row 2: ap.c toggled). Leaving the page
// saves them (bu.b(): page 3 -> cw.b(), the Deep_Options record store), as in the original.
#include "app/language.hpp"
#include "app/menu_input.hpp"
#include "app/section_page.hpp"
#include "app/settings.hpp"
#include "classes.hpp"

#include <algorithm>
#include <string>

namespace {

constexpr int kPage = 3, kGameRows = 3;

jobj g_menu;            // the bu that last painted (the Options page the game shows)
bool g_hide = false;    // bu.e is painting page 3: the game's own rows are not drawn
int g_section_row = 0;  // the section list's row an open section returns to
constexpr int kWidth = 114;  // bu.c, the menus' width (bu's constructor)

// The rows of page 3: the sections, or the options of the open one (section_page.hpp).
void set_rows(int n) {
    auto& rows = jrt::array<int32_t>(j_bu::f_a__AI)->v;
    if (int(rows.size()) > kPage) rows[size_t(kPage)] = n;
}
void close_section(j_bu* bu) {
    app::section_set(-1);
    set_rows(app::kSectionCount);
    bu->f_f__I = g_section_row;
}

// In the language of the game's text: the game's font has the letters of that language.
jobj section_label(int k) {
    const app::Language* l = app::language();
    const bool ru = l && l->code == "ru";
    return jrt::string(ru ? app::kSections[k].ru : app::kSections[k].en);
}

// The game's own option on page 3 row `row`: bu.c() until it reads `want` (each call steps once).
void step_to(int row, const std::string& want, std::string (*read)()) {
    auto* bu = static_cast<j_bu*>(g_menu.get());
    if (!bu || bu->f_g__I != kPage || bu->f_b__Z) return;
    const int sel = bu->f_f__I;
    for (int n = 0; n < 8 && read() != want; ++n) {
        bu->f_f__I = row;
        bu->m_c___V_orig();
    }
    bu->f_f__I = sel;
}

std::string music() { return std::to_string(j_ap::f_a__I); }
std::string vibration() { return j_ap::f_b__Z ? "on" : "off"; }
std::string inverted() { return j_ap::f_c__Z ? "on" : "off"; }

} // namespace

namespace jhook {

void j_bu__clinit() {
    auto& rows = jrt::array<int32_t>(j_bu::f_a__AI)->v;
    if (int(rows.size()) > kPage && rows[size_t(kPage)] == kGameRows) rows[size_t(kPage)] = app::kSectionCount;
}

// Fire / right: open the selected section, or the next value of the selected option.
void j_bu__m_c___V(j_bu* self) {
    if (!self->f_b__Z && self->f_g__I == kPage) {
        if (app::section_open() < 0) {
            g_section_row = self->f_f__I;
            app::section_set(self->f_f__I);
            set_rows(app::section_rows());
            self->f_f__I = 0;
        } else {
            app::section_step(self->f_f__I, 1);
        }
        return;
    }
    self->m_c___V_orig();
}

// Left: the previous value of the selected option; nothing on the section list.
void j_bu__m_b___V(j_bu* self) {
    if (!self->f_b__Z && self->f_g__I == kPage) {
        if (app::section_open() >= 0) app::section_step(self->f_f__I, -1);
        return;
    }
    self->m_b___V_orig();
}

// Back (the right soft key, bg.a: 8192 -> bu.b()Z): from a section to the section list; from the
// list the game's own way out of the page (saving its options).
int32_t j_bu__m_b___Z(j_bu* self) {
    if (!self->f_b__Z && self->f_g__I == kPage && app::section_open() >= 0) {
        close_section(self);
        return 0;
    }
    return self->m_b___Z_orig();
}

// The window of page 3 (bf.a(title, x, y, w, h)): an open section's name as its title.
void j_bf__m_a__LStringIIII_V(jobj title, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (g_hide && app::section_open() >= 0) title = jrt::string(app::section_title().c_str());
    j_bf::m_a__LStringIIII_V_orig(title, x, y, w, h);
}

// Every menu row of the game (lists, windows, station pages) is drawn by bf.a(text, x, y, w,
// selected, centred, locked): 12 lines high from y. The mouse picks rows by them (menu_input.hpp).
void j_bf__m_a__LStringIIIZZZ_V(jobj s, int32_t x, int32_t y, int32_t w, int32_t selected, int32_t centred, int32_t locked) {
    if (g_hide) return;
    j_bf::m_a__LStringIIIZZZ_V_orig(s, x, y, w, selected, centred, locked);
    app::menu_row(x, y, w, 12, selected != 0);
}

} // namespace jhook

namespace app {

// Before bu.e(): the menus' left edge, set once in bu's constructor as (ap.e - c) >> 1, follows a
// canvas changed by the Screen option (ap.e is the canvas width, taken every frame by dd.c()). On
// page 3 the game's own rows are left out, and an open section widens the window to its rows.
void deep_menu_layout(j_bu* self) {
    g_menu = jobj(self);
    if (app::section_open() >= 0 && (self->f_g__I != kPage || self->f_b__Z)) close_section(self);  // left the page
    g_hide = self->f_g__I == kPage && !self->f_b__Z;
    int width = kWidth;
    if (g_hide && app::section_open() >= 0)
        for (int i = 0; i < app::section_rows(); ++i)
            width = std::max<int>(width, j_bm::m_a__LString_I(jrt::string(app::section_row(i).c_str())) + 24);
    j_bu::f_c__I = std::min<int>(width, j_ap::f_e__I - 8);
    j_bu::f_a__I = (j_ap::f_e__I - j_bu::f_c__I) >> 1;
}

// After bu.e(): the rows of page 3, the sections or the open section's options (deep_hints.cpp).
void deep_options_rows(j_bu* self) {
    const bool page = g_hide;
    g_hide = false;
    if (!page) return;
    const bool open = app::section_open() >= 0;
    const int n = open ? app::section_rows() : kSectionCount;
    for (int k = 0; k < n; ++k)
        j_bf::m_a__LStringIIIZ_V(open ? jrt::string(app::section_row(k).c_str()) : section_label(k), j_bu::f_a__I,
                                 j_bu::f_b__I + 12 + k * self->f_d__I, j_bu::f_c__I, self->f_f__I == k ? 1 : 0);
    j_bu::f_c__I = kWidth;  // other pages keep the game's width
}

// The game's own options, in the port menu's sections.
void deep_register_options() {
    Option m{"game_music", "Music", "Музыка",
             {{"0", "Low", "Тихо", ""}, {"1", "Medium", "Средне", ""}, {"2", "High", "Громко", ""}, {"3", "Off", "Выкл", ""}},
             "1", [](const std::string& v) { step_to(0, v, &music); }};
    m.current = &music;
    m.section = "sound";
    settings::add(m);
    Option v{"game_vibration", "Vibration", "Вибрация", {{"on", "On", "Вкл", ""}, {"off", "Off", "Выкл", ""}}, "on",
             [](const std::string& x) { step_to(1, x, &vibration); }};
    v.current = &vibration;
    v.section = "controls";
    settings::add(v);
    Option i{"game_inverted", "Inverted controls", "Инверсия управления", {{"on", "On", "Вкл", ""}, {"off", "Off", "Выкл", ""}},
             "on", [](const std::string& x) { step_to(2, x, &inverted); }};
    i.current = &inverted;
    i.section = "controls";
    settings::add(i);
}

// The Screen option changed: dd.c() took the size into ap.e / ap.f once, bf.b() the panel sizes
// from them (bf.e, bf.f, the soft key bar); menus are centred again in deep_menu_layout.
void deep_cameras_resized(int old_w, int old_h, int w, int h);  // deep_language.cpp

void deep_canvas_changed(int w, int h) {
    const int old_w = j_ap::f_e__I, old_h = j_ap::f_f__I;
    j_ap::f_e__I = w;
    j_ap::f_f__I = h;
    j_bf::m_b___V();
    deep_cameras_resized(old_w, old_h, w, h);  // the 3D picture: size, centre, projection, frustum
}

// The Language option changed: e.a(index) reads every text again (from the chosen language's JAR,
// midlet_game.cpp) and empties its caches; ap.b is the index of the language's data/lang folder.
void deep_reload_texts() {
    static const char* const folders[] = {"de", "en", "es", "fr", "it", "cz", "ru", "pl", "pt"};
    auto* text = static_cast<j_e*>(j_ap::f_a__Le.get());
    const Language* l = language();
    if (!text || !l) return;
    for (int i = 0; i < int(sizeof folders / sizeof folders[0]); ++i)
        if (l->folder == folders[i]) j_ap::f_b__I = i;
    text->m_a__I_V(j_ap::f_b__I);
}

} // namespace app
