// GoF1's own Options page holds the port menu's sections (settings.hpp kSections) and nothing else;
// the game's own options (Music, Vibration, Inverted Controls, Auto fire) moved into those sections.
//
// ba is the main menu (made by an, ay, bk: the title and the in-game menus): page ba.c, selected row
// ba.b, rows per page in the static ba.a[] (page 3, Options: four rows, as many as there are
// sections). Fire, left and right on page 3 go to ba.f() (ba.a(), ba.e()): a row opens the port menu
// at its section.
//
// ba.h() draws page 3 bottom up, row k at y = H - k * a - 2k + 2 (a: the row height): the title at
// k = 7, the rows at k = 5..2 with av at x 10, the selected one framed by al.c(5, y - 2, label width
// + 5, a + 1). Page 3 is drawn here the same way with the section names in the rows.
//
// The game's options keep living in the game: the port menu reads ab.a (music), ab.b (vibration),
// ab.c (inverted controls), ab.d (auto fire) and changes them as the original page does: ba.f() on
// that row (row 0: ab.a toggled, the music started or stopped; rows 1..3 toggled). Leaving the page
// saves them (ba.b(): page 3 -> cd.b(), the GOF_Options record store), as in the original.
//
// The pause in flight (ay: ba.g() opens page 5) had only Resume (text 20) and Quit (text 5, with its
// "are you sure" box). DEEP's and GoF2's pause menus reach their Options page; GoF1's page 5 gets
// Options (text 3) between them: rows Resume, Options, Quit at k = 5..3. Options opens page 3, and
// Back there returns to page 5 (after the original's save) instead of the title page 0.
#include "app/language.hpp"
#include "app/menu_input.hpp"
#include "app/section_page.hpp"
#include "app/settings.hpp"
#include "classes.hpp"

#include <string>

namespace app {
jobj gof1_menu;  // the main menu, for a changed canvas
int gof1_menu_rows = 0;  // while ba.h() paints: its row height (the rows are reported, gof1_hints.cpp)
void gof1_cameras_resized(int w, int h);  // gof1_jrt.cpp
}

namespace {

constexpr int kPage = 3, kGameRows = 4;
constexpr int kPause = 5, kPauseRows = 2;  // the pause page and its original rows (Resume, Quit)
int g_section_row = 0;  // the section list's row an open section returns to
jobj g_from_pause;      // the menu whose page 3 was opened from its pause page

// The rows of page 3: the sections, or the options of the open one (section_page.hpp).
void set_rows(int n) {
    auto& rows = jrt::array<int32_t>(j_ba::f_a__AI)->v;
    if (int(rows.size()) > kPage) rows[size_t(kPage)] = n;
}
void close_section(j_ba* ba) {
    app::section_set(-1);
    set_rows(app::kSectionCount);
    ba->f_b__I = g_section_row;
}

// The game's own option on page 3 row `row`: ba.f() until it reads `want` (each call toggles).
void step_to(int row, const std::string& want, std::string (*read)()) {
    auto* ba = static_cast<j_ba*>(app::gof1_menu.get());
    if (!ba || ba->f_c__I != kPage || ba->f_a__Z) return;
    const int sel = ba->f_b__I;
    for (int n = 0; n < 4 && read() != want; ++n) {
        ba->f_b__I = row;
        ba->m_f___V_orig();
    }
    ba->f_b__I = sel;
}

std::string music() { return j_ab::f_a__Z ? "on" : "off"; }
std::string vibration() { return j_ab::f_b__Z ? "on" : "off"; }
std::string inverted() { return j_ab::f_c__Z ? "on" : "off"; }
std::string auto_fire() { return j_ab::f_d__Z ? "on" : "off"; }

jobj section_label(int k) {
    const app::Language* l = app::language();
    const bool ru = l && l->code == "ru";
    return jrt::string(ru ? app::kSections[k].ru : app::kSections[k].en);
}

} // namespace

namespace jhook {

void j_ba__clinit() {
    auto& rows = jrt::array<int32_t>(j_ba::f_a__AI)->v;
    if (int(rows.size()) > kPage && rows[size_t(kPage)] == kGameRows) rows[size_t(kPage)] = app::kSectionCount;
    if (int(rows.size()) > kPause && rows[size_t(kPause)] == kPauseRows) rows[size_t(kPause)] = kPauseRows + 1;
}

// Fire (ba.a()): on the pause page, row 1 (Options) opens page 3; row 2 is the original's row 1
// (Quit and its box).
int32_t j_ba__m_a___Z(j_ba* self) {
    if (self->f_c__I == kPause && !self->f_a__Z && self->f_b__I == 1) {
        g_from_pause = jobj(self);
        self->f_c__I = kPage;
        self->f_b__I = 0;
        return 0;
    }
    if (self->f_c__I == kPause && self->f_b__I == 2) {
        self->f_b__I = 1;
        const int32_t r = self->m_a___Z_orig();
        if (self->f_c__I == kPause && self->f_b__I == 1) self->f_b__I = 2;
        return r;
    }
    return self->m_a___Z_orig();
}

// Fire / right: open the selected section, or the next value of the selected option.
void j_ba__m_f___V(j_ba* self) {
    if (!self->f_a__Z && self->f_c__I == kPage) {
        if (app::section_open() < 0) {
            g_section_row = self->f_b__I;
            app::section_set(self->f_b__I);
            set_rows(app::section_rows());
            self->f_b__I = 0;
        } else {
            app::section_step(self->f_b__I, 1);
        }
        return;
    }
    self->m_f___V_orig();
}

// Left (ba.e(): on page 3 the original toggles as right does): the previous value.
void j_ba__m_e___V(j_ba* self) {
    if (!self->f_a__Z && self->f_c__I == kPage) {
        if (app::section_open() >= 0) app::section_step(self->f_b__I, -1);
        return;
    }
    self->m_e___V_orig();
}

// Back (ba.b(): page 3 saves the options and leaves): from a section to the section list.
int32_t j_ba__m_b___Z(j_ba* self) {
    if (!self->f_a__Z && self->f_c__I == kPage && app::section_open() >= 0) {
        close_section(self);
        return 0;
    }
    // Page 3 opened from the pause: saved as the original leaves it, then back on the pause page.
    if (!self->f_a__Z && self->f_c__I == kPage && g_from_pause.get() == self) {
        self->m_b___Z_orig();
        g_from_pause = jobj();
        self->f_c__I = kPause;
        self->f_b__I = 1;
        return 0;
    }
    return self->m_b___Z_orig();
}

namespace {
void paint_page(j_ba* self);
}

void j_ba__m_h___V(j_ba* self) {
    app::gof1_menu = jobj(self);
    app::gof1_menu_rows = self->f_a__I + 1;
    paint_page(self);
    app::gof1_menu_rows = 0;
    // ba.h() draws the back arrow at the bottom left on every page but the title's first one
    // before a game (c != 0 || cl.a() > 0). The station (bk) and the pause (ay) leave the menu on
    // the left soft key only (the title an takes both): the back buttons press that one.
    if (self->f_c__I != 0 || j_cl::m_a___J() > 0) app::menu_back_left();
}

// al.c(x, y, w, h): the frame around the selected row, drawRect(x + 1, y + 1, w - 2, h - 2).
//
// The original frames its text unevenly: ba's rows (al.c(5, y - 2, label width + 5, a + 1), the
// text at x 10, y) get 3 free pixels on the left and none on the right (the width table counts one
// pixel of spacing after the last letter), and a row height a = 16 * H / 220 tall: the letters (cell
// rows 3..9) sit at the top with 13 pixels under them at 360 pixels high. The box's buttons (ae.c:
// x = text - 7, width + 10, from y - 1, font height) have 5 on the left, 3 on the right. Both get
// 3 free pixels on every side of the letters, the descender row inside the bottom gap.
namespace {
bool g_box_frame = false;  // ae.c() paints its Yes / No / OK frame
}
void j_ae__m_c___V(j_ae* self) {
    g_box_frame = true;
    struct Reset { ~Reset() { g_box_frame = false; } } reset;
    self->m_c___V_orig();
}
void j_al__m_c__IIII_V(int32_t x, int32_t y, int32_t w, int32_t h) {
    if (g_box_frame) {
        x += 2;      // text x - 4
        y -= 1;
        w -= 2;      // text width + 8
        h = 16;
    } else if (app::gof1_menu_rows > 0 && x == 5) {
        w += 3;      // right line 4 pixels after the last letter's ink, as the left one before the first
        h = 16;      // lines at text y - 1 and y + 13 around the letters' rows y + 3 .. y + 9
    }
    j_al::m_c__IIII_V_orig(x, y, w, h);
    if (app::gof1_menu_rows > 0) app::menu_row_selected(x, y, w, h);
}

namespace {
void paint_page(j_ba* self) {
    if (app::section_open() >= 0 && (self->f_c__I != kPage || self->f_a__Z)) close_section(self);  // left the page
    if (g_from_pause.get() == self && self->f_c__I != kPage) g_from_pause = jobj();  // the pause closed
    if ((self->f_c__I != kPage && self->f_c__I != kPause) || (self->f_c__I == kPage && self->f_a__Z)) {
        self->m_h___V_orig();
        return;
    }
    auto* g = jrt::field<j_javax_microedition_lcdui_Graphics>(j_ab::f_a__LGraphics);
    auto* font = static_cast<j_av*>(j_ab::f_a__Lav.get());
    auto* text = static_cast<j_c*>(j_ab::f_a__Lc.get());
    if (!g || !font || !text) { self->m_h___V_orig(); return; }
    const int H = j_ab::f_c__I, a = self->f_a__I;
    auto y_of = [&](int k) { return H - k * a - 2 * k + 2; };
    if (self->f_c__I == kPause) {
        // ba.h() page 5 with the Options row: the title (19) at k = 7, the rows at k = 5..3, the
        // frame on the selected one unless the Quit box is up, the box, the back arrow.
        g->m_drawImage__LImageIII_V(self->f_a__LImage, j_ab::f_b__I / 2, 10, 17);
        font->m_a__LGraphicsIILStringI_V(j_ab::f_a__LGraphics, 10, y_of(7), text->m_a__I_LString(19), 1);
        const int ids[3] = {20, 3, 5};
        for (int k = 0; k < 3; ++k) {
            const int y = y_of(5 - k);
            const jobj label = text->m_a__I_LString(ids[k]);
            font->m_a__LGraphicsIILStringI_V(j_ab::f_a__LGraphics, 10, y, label, 1);
            if (self->f_b__I == k && !self->f_a__Z) j_al::m_c__IIII_V(5, y - 2, font->m_a__LString_I(label) + 5, a + 1);
        }
        if (self->f_a__Z && self->f_a__Lae) jrt::field<j_ae>(self->f_a__Lae)->m_c___V();
        g->m_drawImage__LImageIII_V(self->f_b__LImage, 3, H - 3, 36);
        return;
    }
    // The title picture and the page title, as ba.h().
    g->m_drawImage__LImageIII_V(self->f_a__LImage, j_ab::f_b__I / 2, 10, 17);
    // The page title (an open section's name) and its rows, as the original lays out its four
    // switches: bottom up, the title two rows above the first; an option's value after its name.
    const bool open = app::section_open() >= 0;
    const int n = open ? app::section_rows() : app::kSectionCount;
    const jobj title = open ? jrt::string(app::section_title().c_str()) : text->m_a__I_LString(3);
    font->m_a__LGraphicsIILStringI_V(j_ab::f_a__LGraphics, 10, y_of(n + 3), title, 1);
    for (int k = 0; k < n; ++k) {
        const int y = y_of(n + 1 - k);
        std::string row = open ? app::section_row(k) : std::string();
        std::string value;
        if (open) {
            const size_t colon = row.rfind(": ");
            if (colon != std::string::npos) { value = row.substr(colon + 2); row.resize(colon); }
        }
        const jobj label = open ? jrt::string(row.c_str()) : section_label(k);
        font->m_a__LGraphicsIILStringI_V(j_ab::f_a__LGraphics, 10, y, label, 1);
        const int w = font->m_a__LString_I(label);
        if (!value.empty()) font->m_a__LGraphicsIILStringI_V(j_ab::f_a__LGraphics, 10 + w + 10, y, jrt::string(value.c_str()), 0);
        if (self->f_b__I == k) j_al::m_c__IIII_V(5, y - 2, w + 5, a + 1);
    }
    // The back arrow (ba.h() after its pages; page 3 is never the first page).
    g->m_drawImage__LImageIII_V(self->f_b__LImage, 3, H - 3, 36);
}
} // namespace

} // namespace jhook

namespace app {

// The Screen option changed: ap took the size into ab.b / ab.c once; the menus are laid out
// from them (page 3 from the bottom, above).
void gof1_canvas_changed(int w, int h) {
    j_ab::f_b__I = w;
    j_ab::f_c__I = h;
    gof1_cameras_resized(w, h);
    // ba's constructor scaled the title picture to the canvas (cc.b, gof1_jrt.cpp).
    if (auto* menu = static_cast<j_ba*>(gof1_menu.get()))
        menu->f_a__LImage = j_cc::m_b__LStringII_LImage(jrt::string("/data/interface/title.png"), w, h);
}

// The game's own options, in the port menu's sections.
void gof1_register_options() {
    const std::vector<Choice> on_off = {{"on", "On", "Вкл", ""}, {"off", "Off", "Выкл", ""}};
    const struct { const char* key; const char* en; const char* ru; const char* section; int row; std::string (*read)(); } opts[] = {
        {"game_music", "Music", "Музыка", "sound", 0, &music},
        {"game_vibration", "Vibration", "Вибрация", "controls", 1, &vibration},
        {"game_inverted", "Inverted controls", "Инверсия управления", "controls", 2, &inverted},
        {"game_autofire", "Auto fire", "Автоогонь", "controls", 3, &auto_fire},
    };
    for (const auto& d : opts) {
        const int row = d.row;
        std::string (*read)() = d.read;
        Option o{d.key, d.en, d.ru, on_off, "on", [row, read](const std::string& v) { step_to(row, v, read); }};
        o.current = read;
        o.section = d.section;
        settings::add(o);
    }
}

// The Language option changed: c.a(index) reads every text again (data/gb.lang of the chosen
// language: the built-in Russian pack or the JAR's English, midlet_game.cpp).
void gof1_reload_texts() {
    auto* text = static_cast<j_c*>(j_ab::f_a__Lc.get());
    if (text) text->m_a__I_V(j_c::f_a__I);
}

} // namespace app
