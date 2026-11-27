// GoF2's own Options page holds the port menu's sections (settings.hpp kSections) and nothing else;
// the game's own options (Music, Sound, Vibration, Inv. Controls) moved into those sections.
//
// Main/l is every menu of the game, built as DEEP's bu: page l.g, selected row l.f, rows per page in
// the static l.a[] (page 3, Options, from the main menu, the flight pause menu Main/o and the station's
// Game Options Main/p). l.e() draws page 3 as a window a.a(title, a, b, c, (rows + 2) * d) and one
// a.a(text, a, m + i * d, c, selected) per row. Here page 3 has one row per section: the game's own
// rows are not drawn (a.a skipped while l.e paints page 3) and the sections are drawn in their
// place. Fire and right go to l.c() (l.b(): page 3 -> l.c()), left to l.b()V: a row opens the port
// menu at its section.
//
// The game's options keep living in the game: the port menu reads bh.a (music level 0..3: Low,
// Medium, High, Off; l.i() sets the volume 60 / 80 / 100 or stops), bh.b (sound effects level, l.h()),
// bh.c (vibration), bh.d (inverted controls), and changes them as the original page does: l.c() on
// that row (row 0: l.i + 1 and l.i(); row 1: l.j + 1 and l.h(); row 2: bh.c toggled with a 150 ms
// buzz; row 3: bh.d toggled). Leaving the page saves them (l.c()Z: page 3 -> al.b()), as in the
// original.
#include "app/language.hpp"
#include "app/menu_input.hpp"
#include "app/section_page.hpp"
#include "app/settings.hpp"
#include "classes.hpp"

#include <algorithm>
#include <string>

namespace {

constexpr int kPage = 3, kGameRows = 4;

jobj g_menu;          // the Main/l that last painted
bool g_hide = false;  // l.e is painting page 3: the game's own rows are not drawn
int g_section_row = 0;       // the section list's row an open section returns to
constexpr int kWidth = 117;  // l.c, the menus' width (l's constructor)

// The rows of page 3: the sections, or the options of the open one (section_page.hpp).
void set_rows(int n) {
    auto& rows = jrt::array<int32_t>(j_Main_l::f_a__AI)->v;
    if (int(rows.size()) > kPage) rows[size_t(kPage)] = n;
}
void close_section(j_Main_l* l) {
    app::section_set(-1);
    set_rows(app::kSectionCount);
    l->f_f__I = g_section_row;
}

// In the language of the game's text.
jobj section_label(int k) {
    const app::Language* l = app::language();
    const bool ru = l && l->code == "ru";
    return jrt::string(ru ? app::kSections[k].ru : app::kSections[k].en);
}

bool on_page(j_Main_l* l) { return l && !l->f_a__Las && !l->f_a__Z && l->f_g__I == kPage; }

// The game's own option on page 3 row `row`: l.c() until it reads `want` (each call steps once).
void step_to(int row, const std::string& want, std::string (*read)()) {
    auto* l = static_cast<j_Main_l*>(g_menu.get());
    if (!on_page(l)) return;
    const int sel = l->f_f__I;
    for (int n = 0; n < 8 && read() != want; ++n) {
        l->f_f__I = row;
        l->m_c___V_orig();
    }
    l->f_f__I = sel;
}

std::string music() { return std::to_string(j_bh::f_a__I); }
std::string sound() { return std::to_string(j_bh::f_b__I); }
std::string vibration() { return j_bh::f_c__Z ? "on" : "off"; }
std::string inverted() { return j_bh::f_d__Z ? "on" : "off"; }

} // namespace

namespace jhook {

void j_Main_l__clinit() {
    auto& rows = jrt::array<int32_t>(j_Main_l::f_a__AI)->v;
    if (int(rows.size()) > kPage && rows[size_t(kPage)] == kGameRows) rows[size_t(kPage)] = app::kSectionCount;
}

// Fire / right: open the selected section, or the next value of the selected option.
void j_Main_l__m_c___V(j_Main_l* self) {
    if (on_page(self)) {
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
void j_Main_l__m_b___V(j_Main_l* self) {
    if (on_page(self)) {
        if (app::section_open() >= 0) app::section_step(self->f_f__I, -1);
        return;
    }
    self->m_b___V_orig();
}

// Back (l.c()Z: page 3 saves the options and leaves): from a section to the section list.
int32_t j_Main_l__m_c___Z(j_Main_l* self) {
    if (on_page(self) && app::section_open() >= 0) {
        close_section(self);
        return 0;
    }
    return self->m_c___Z_orig();
}

// The window of page 3 (a.a(title, x, y, w, h)): an open section's name as its title.
void j_a__m_a__LStringIIII_V(jobj title, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (g_hide && app::section_open() >= 0) title = jrt::string(app::section_title().c_str());
    j_a::m_a__LStringIIII_V_orig(title, x, y, w, h);
}

void j_Main_l__m_e___V(j_Main_l* self) {
    g_menu = jobj(self);
    if (app::section_open() >= 0 && !on_page(self)) close_section(self);  // left the page
    g_hide = on_page(self);
    // The menus' width (l.c, set in l's constructor) widens to an open section's rows; the left
    // edge, (bh.f - c) >> 1 from the constructor, follows a canvas changed by the Screen option.
    int width = kWidth;
    if (g_hide && app::section_open() >= 0)
        for (int i = 0; i < app::section_rows(); ++i)
            width = std::max<int>(width, j_z::m_a__LStringI_I(jrt::string(app::section_row(i).c_str()), 1) + 30);
    j_Main_l::f_c__I = std::min<int>(width, j_bh::f_f__I - 8);
    j_Main_l::f_a__I = (j_bh::f_f__I - j_Main_l::f_c__I) >> 1;
    self->m_e___V_orig();
    const bool page = g_hide;
    g_hide = false;
    if (page) {
        const bool open = app::section_open() >= 0;
        const int n = open ? app::section_rows() : app::kSectionCount;
        for (int k = 0; k < n; ++k)
            j_a::m_a__LStringIIIZ_V(open ? jrt::string(app::section_row(k).c_str()) : section_label(k), j_Main_l::f_a__I,
                                    self->f_m__I + k * self->f_d__I, j_Main_l::f_c__I, self->f_f__I == k ? 1 : 0);
    }
    j_Main_l::f_c__I = kWidth;  // other pages keep the game's width
}

// Every menu row of the game is drawn by a.a(text, x, y, w, selected, centred, locked), one font
// line high from y. The mouse picks rows by them (menu_input.hpp).
void j_a__m_a__LStringIIIZZZ_V(jobj s, int32_t x, int32_t y, int32_t w, int32_t selected, int32_t centred, int32_t locked) {
    if (g_hide) return;
    j_a::m_a__LStringIIIZZZ_V_orig(s, x, y, w, selected, centred, locked);
    app::menu_row(x, y, w, 12, selected != 0);
}

} // namespace jhook

namespace app {

// The game's own options, in the port menu's sections.
void gof2_register_options() {
    const std::vector<Choice> levels = {
        {"0", "Low", "Тихо", ""}, {"1", "Medium", "Средне", ""}, {"2", "High", "Громко", ""}, {"3", "Off", "Выкл", ""}};
    const std::vector<Choice> on_off = {{"on", "On", "Вкл", ""}, {"off", "Off", "Выкл", ""}};
    Option m{"game_music", "Music", "Музыка", levels, "1", [](const std::string& v) { step_to(0, v, &music); }};
    m.current = &music;
    m.section = "sound";
    settings::add(m);
    Option s{"game_sound", "Sound effects", "Звуки", levels, "1", [](const std::string& v) { step_to(1, v, &sound); }};
    s.current = &sound;
    s.section = "sound";
    settings::add(s);
    Option v{"game_vibration", "Vibration", "Вибрация", on_off, "on", [](const std::string& x) { step_to(2, x, &vibration); }};
    v.current = &vibration;
    v.section = "controls";
    settings::add(v);
    Option i{"game_inverted", "Inverted controls", "Инверсия управления", on_off, "on",
             [](const std::string& x) { step_to(3, x, &inverted); }};
    i.current = &inverted;
    i.section = "controls";
    settings::add(i);
}

// The Screen option changed: Main/n.b() took the size into bh.f / bh.g once; every screen lays
// itself out from them.
void gof2_cameras_resized(int old_w, int old_h, int w, int h);  // gof2_jrt.cpp

void gof2_canvas_changed(int w, int h) {
    const int old_w = j_bh::f_f__I, old_h = j_bh::f_g__I;
    j_bh::f_f__I = w;
    j_bh::f_g__I = h;
    gof2_cameras_resized(old_w, old_h, w, h);  // the 3D picture: size, centre, projection, frustum
}

// The Language option changed: do.a(index) reads every text again (from the chosen language's JAR,
// midlet_game.cpp). Both builds keep their text in data/lang/ru, so the index stays.
void gof2_reload_texts() {
    auto* text = static_cast<j_do*>(j_bh::f_a__Ldo.get());
    if (text) text->m_a__I_V(j_do::f_a__I);
}

} // namespace app
