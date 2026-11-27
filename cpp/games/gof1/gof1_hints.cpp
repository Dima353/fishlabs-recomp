// Galaxy on Fire 1: button hints in place of phone keys (games/gof1/hooks.txt). The original
// bodies run as *_orig.
//   av.a(Graphics,x,y,String,colour)  text: a soft key label on the bar (y = height - al.a() + 2,
//                                     or the bottom line of "Try again?")
//                                     gets the cap of its soft key, left of it on the left side,
//                                     right of it on the right side
//   c.a(int)                          text table: 24 (the key column of Help -> Controls) lists the
//                                     bound inputs; 204, 206, 211 (tutorial) name them
#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/menu_input.hpp"
#include "classes.hpp"

#include <algorithm>
#include <string>

namespace app { extern int gof1_menu_rows; }  // gof1_options.cpp: row height while ba paints

namespace {

const int CAP_COLOR = 0x9CCCE6;  // the blue of the font (font700_eu.png)

std::u16string u16(const std::string& s) { return std::u16string(s.begin(), s.end()); }

void replace(std::u16string& s, const std::u16string& from, const std::u16string& to) {
    for (size_t at = s.find(from); at != std::u16string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}

std::u16string label(int key) {
    const std::string l = app::key_label(key, true);
    return l.empty() ? std::u16string() : u16(l);
}

bool has_text(const jobj& s) {
    if (!s) return false;
    for (char16_t c : jrt::str(s)) if (c != u' ') return true;
    return false;
}

} // namespace

void jhook::j_av__m_a__LGraphicsIILStringI_V(j_av* self, jobj g, int32_t x, int32_t y, jobj s, int32_t color) {
    // The status page writes the hero's name from a literal (bc.a(): "Keith Maxwell"); in Russian it is
    // "Кейт Максвелл", as the translated text and GoF2 call him (tools/make_gof1_ru.py).
    if (s && jrt::str(s) == u"Keith Maxwell") {
        auto* text = static_cast<j_c*>(j_ab::f_a__Lc.get());
        const jobj probe = text ? text->m_a__I_LString(97) : jobj();  // "Hangar" / "Ангар"
        const std::u16string p = probe ? jrt::str(probe) : std::u16string();
        if (!p.empty() && p[0] >= 0x400 && p[0] < 0x500) s = jrt::string("Кейт Максвелл");
    }
    const int W = j_ab::f_b__I, H = j_ab::f_c__I;
    // The bar row, or the bottom line of the screens without the bar (ay: "Try again?" No / Yes
    // at y = height - font height - 2).
    const bool bar = j_al::f_a__LImage && y == H - j_al::m_a___I() + 2;
    // A menu row of ba (label at x 10): the mouse picks rows by them (gof1_options.cpp).
    if (g && x == 10 && !bar && app::gof1_menu_rows > 0 && has_text(s))
        app::menu_row(5, y - 2, std::max<int>(self->m_a__LString_I(s) + 5, W / 2 - 10), app::gof1_menu_rows, false);
    if (!g || !has_text(s) || !(bar || y == H - self->m_a___I() - 2)) {
        self->m_a__LGraphicsIILStringI_V_orig(g, x, y, s, color);
        return;
    }
    // The soft key bar: labels sit at x = 5 (left) or end near the right edge.
    midp::Graphics& gr = jrt::field<j_javax_microedition_lcdui_Graphics>(g)->g;
    const int w = self->m_a__LString_I(s);
    const bool left = x <= 8, right = x + w >= W * 3 / 4;
    if (left || right) app::menu_soft_key(left, jrt::str(s), y - 2);
    const int key = left ? app::KEY_SOFT_LEFT : app::KEY_SOFT_RIGHT;
    const int cap = (left || right) ? app::key_cap(gr, key, 0, 0, 0, false) : 0;
    if (!cap) {
        self->m_a__LGraphicsIILStringI_V_orig(g, x, y, s, color);
        return;
    }
    // The text is drawn with a clip per glyph; the cap goes on after, outside it.
    if (left) {
        self->m_a__LGraphicsIILStringI_V_orig(g, x + cap + 3, y, s, color);
        gr.setClip(0, 0, W, H);
        app::key_cap(gr, key, x, y + 2, CAP_COLOR);
    } else {
        const int tx = x + w + cap + 3 > W - 2 ? W - 2 - cap - 3 - w : x;
        self->m_a__LGraphicsIILStringI_V_orig(g, tx, y, s, color);
        gr.setClip(0, 0, W, H);
        app::key_cap(gr, key, tx + w + 3, y + 2, CAP_COLOR);
    }
}

jobj jhook::j_c__m_a__I_LString(j_c* self, int32_t id) {
    jobj s = self->m_a__I_LString_orig(id);
    if (!s || (id != 24 && id != 204 && id != 206 && id != 211)) return s;
    std::u16string t = jrt::str(s);
    if (id == 24) {
        // "7\n1\n3\nC, Back\n*, 0, #" beside "(Auto) Fire, Change weapon, Afterburner, Pause, Change camera".
        const std::u16string fire = label(app::KEY_NUM7), weapon = label(app::KEY_NUM1), boost = label(app::KEY_NUM3),
                             pause = label(app::KEY_CLEAR), l = label(app::KEY_STAR), rear = label(app::KEY_NUM0),
                             r = label(app::KEY_POUND);
        if (fire.empty() || weapon.empty() || boost.empty() || pause.empty() || rear.empty()) return s;
        std::u16string cams = l.empty() ? rear : l + u", " + rear;
        if (!r.empty()) cams += u", " + r;
        t = fire + u"\n" + weapon + u"\n" + boost + u"\n" + pause + u"\n" + cams;
    } else {
        // The English tutorial names phone keys ("the 1 button", "the 5, 7 or Fire buttons").
        const std::u16string fire = label(app::KEY_FIRE), autofire = label(app::KEY_NUM7);
        if (!fire.empty() && !autofire.empty()) replace(t, u"the 5, 7 or Fire buttons", u"the " + fire + u" or " + autofire + u" buttons");
        for (char16_t d : {u'1', u'3', u'7'}) {
            const std::u16string l = label(d == u'1' ? app::KEY_NUM1 : d == u'3' ? app::KEY_NUM3 : app::KEY_NUM7);
            if (l.empty()) continue;
            replace(t, std::u16string(u"the ") + d + u" button", u"the " + l + u" button");
            replace(t, std::u16string(u"Press ") + d + u" again", u"Press " + l + u" again");
        }
    }
    return jrt::string(t);
}

// ---- the message box (bn.a: text, OK centred at its bottom): bk / ay and the others read only fire
// (256) while it is up. The confirm button presses fire there (menu_input.hpp), its cap beside OK.
void jhook::j_bn__m_a___V(j_bn* self) {
    self->m_a___V_orig();
    app::menu_popup();
    app::menu_popup_button(self->f_a__I, self->f_b__I + self->f_e__I - 3, self->f_c__I, 18, app::KEY_FIRE);  // OK's line
    auto* font = static_cast<j_av*>(j_ab::f_a__Lav.get());
    if (!font || !j_ab::f_a__LGraphics) return;
    midp::Graphics& g = jrt::field<j_javax_microedition_lcdui_Graphics>(j_ab::f_a__LGraphics)->g;
    const int ok = font->m_a__LString_I(jrt::string("OK"));
    const int cw = app::confirm_cap(g, 0, 0, 0, false);
    app::confirm_cap(g, self->f_a__I + self->f_c__I / 2 - ok / 2 - cw - 4, self->f_b__I + self->f_e__I + 1, CAP_COLOR);
}

// bk.d(): the station screen, tabs Hangar / Bar / Map (story mode: Hangar alone) with a frame on the
// selected one, soft keys "Меню" and (story mode) "Дальше". Fire opens the selected tab (bk.a(int)
// 256: ab.a[3] the hangar), the right soft key goes on with the story (8192: ab.a[6]). So A takes
// fire there (menu_step_screen), B the "Дальше" and Start the "Меню" (menu_station_screen); not
// while its message box (bk.b) is up.
void jhook::j_bk__m_d___V(j_bk* self) {
    self->m_d___V_orig();
    if (!self->f_b__Z) app::menu_step_screen();
    // "Дальше" shown (e) and the station menu closed (a): bk.a(int) leaves on the right soft key
    // (8192: ab.a[6]); there B presses it and Start "Меню", as on GoF2's station.
    if (!self->f_b__Z && !self->f_a__Z && self->f_e__Z) app::menu_station_screen();
}
// m.c(): the hangar, the same way: tabs Ship / Cargo / Shop with a frame on the selected one (page
// f = 5), soft keys "Назад" and "Статус". Fire opens the tab, the right soft key the status page.
// A takes fire, Start "Статус", B "Назад"; not while its message box (m.b) is up.
// Page f = 0, the list of the chosen tab under a strip of the three tabs: left / right switch them
// (m.a(int) 4 / 32), so L / R do too (menu_tabs). Fire on a row is the row's action (Ship / Shop:
// its details, then "Вид" / "Купить"; Cargo: selling it); "Сведения" on the right only shows the
// details or the price, so it is not A's (menu_input informs: Start presses it).
void jhook::j_m__m_c___V(j_m* self) {
    self->m_c___V_orig();
    if (self->f_b__Z) return;
    if (self->f_f__I == 5) app::menu_step_screen();
    if (self->f_f__I == 0) app::menu_tabs();
}
