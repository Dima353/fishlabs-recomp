// Galaxy on Fire 2 methods the port replaces (games/gof2/hooks.txt): button hints in place of
// phone keys. The original bodies run as *_orig.
//   a.b(String,String,Z)  soft key bar: every screen draws it through here (a.a(String,String[,Z]) call it)
//   do.a(I)               text table: tips and the Help -> Controls page name phone keys
#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/menu_input.hpp"
#include "classes.hpp"
namespace {

midp::Graphics& screen() {
    return jrt::field<j_javax_microedition_lcdui_Graphics>(j_bh::f_a__LGraphics)->g;
}

jobj make_string(const std::u16string& s) {
    jobj o = jrt::make<j_java_lang_String>();
    static_cast<j_java_lang_String*>(o.get())->s = s;
    return o;
}

std::u16string widen(const std::string& s) { return std::u16string(s.begin(), s.end()); }

// The phone key a digit names: 5 is fire (the bytecode reads 5 and the fire key as one bit).
int digit_key(char16_t c) {
    if (c == u'5') return app::KEY_FIRE;
    return app::KEY_NUM0 + (c - u'0');
}

bool quote(char16_t c) {
    return c == u'\'' || c == u'"' || c == u'\x2018' || c == u'\x2019' || c == u'\x201C' || c == u'\x201D' ||
           c == u'\x00AB' || c == u'\x00BB';
}
bool word(char16_t c) {
    return (c >= u'0' && c <= u'9') || (c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z') || (c >= 0x400 && c <= 0x4FF);
}

// Replace the digit at i by the name of its input; false when nothing on this device sends it.
bool name_digit(std::u16string& s, size_t& i) {
    const std::string label = app::key_label(digit_key(s[i]), true);
    if (label.empty()) return false;
    const std::u16string to = widen(label);
    s.replace(i, 1, to);
    i += to.size() - 1;
    return true;
}

// "Press '9'", "нажми \"5\"": a single quoted digit is a phone key in every language.
void quoted_digits(std::u16string& s) {
    for (size_t i = 1; i + 1 < s.size(); ++i)
        if (s[i] >= u'0' && s[i] <= u'9' && quote(s[i - 1]) && quote(s[i + 1])) name_digit(s, i);
}

// "key 3" / "кнопкой 3" (tip 306): a lone digit 3.
void lone_digit(std::u16string& s, char16_t d) {
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] == d && (i == 0 || !word(s[i - 1])) && (i + 1 >= s.size() || !word(s[i + 1]))) name_digit(s, i);
}

// Help -> Controls (text 22): lines "5: Select, Fire" ... and a last "Softkey right: Action menu".
// The action menu is bit 16384 (Main/o.b, Main/p.b), the key the port sends as the left soft key.
void controls_page(std::u16string& s) {
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find(u'\n', start);
        if (end == std::u16string::npos) end = s.size();
        const size_t colon = s.find(u':', start);
        if (colon != std::u16string::npos && colon < end && colon > start) {
            std::string label;
            if (colon == start + 1 && s[start] >= u'0' && s[start] <= u'9') label = app::key_label(digit_key(s[start]), true);
            else if (!(s[start] >= u'0' && s[start] <= u'9')) label = app::key_label(app::KEY_SOFT_LEFT, true);
            if (!label.empty()) {
                const std::u16string to = widen(label);
                s.replace(start, colon - start, to);
                end = end + to.size() - (colon - start);
            }
        }
        start = end + 1;
    }
}

bool has_text(const jobj& s) { return s && !jrt::str(s).empty(); }

// Spaces before (left) or after (right) a label that make room for a key cap of width w.
jobj padded(const jobj& s, int w, bool before) {
    if (!has_text(s) || w <= 0) return s;
    const std::u16string t = jrt::str(s);
    const int base = j_z::m_a__LStringI_I(s, 1);
    std::u16string pad;
    for (int n = 0; n < 12; ++n) {
        pad += u' ';
        const std::u16string p = before ? pad + t : t + pad;
        if (j_z::m_a__LStringI_I(make_string(p), 1) - base >= w + 3) return make_string(p);
    }
    return make_string(before ? pad + t : t + pad);
}

} // namespace

// ---- the station (Main/p). Its main screen: no sub-screen or box up (Main/p.b(int) reads them in
// this order: the "as" box, the 6 s arrival, a tip m, then the Hangar / Trade / Map ... flags and the
// Options page d). There the list (c, open from the start, Main/p.b()) took fire and the left soft key
// closed it, the right soft key (8192) departs (Main/p.e()) the list open or not. The port keeps the
// list open and draws no "Menu" label; A picks rows, Select departs (menu_station_screen).
namespace {
bool g_station_main = false;  // Main/p.a(int) is drawing the station's main screen
bool station_main(const j_Main_p* p) {
    return p->f_u__Z && !p->f_a__Las && p->f_e__J >= 6000 && !p->f_m__Z && !p->f_k__Z && !p->f_g__Z && !p->f_h__Z &&
           !p->f_i__Z && !p->f_f__Z && !p->f_j__Z && !p->f_l__Z && !p->f_e__Z && !p->f_d__Z;
}
} // namespace

void jhook::j_Main_p__m_a__I_V(j_Main_p* self, int32_t dt) {
    g_station_main = station_main(self);
    if (g_station_main) {
        self->f_c__Z = 1;  // closed by an older build or a key before this one
        app::menu_station_screen();
    }
    self->m_a__I_V_orig(dt);
    g_station_main = false;
}

void jhook::j_Main_p__m_b__I_V(j_Main_p* self, int32_t key) {
    if (key == 16384 && station_main(self)) return;  // the left soft key: the list stays open
    self->m_b__I_V_orig(key);
}

// ---- soft key bar: a.b(left, right, skip icon). The left label is drawn from x = 10, the right
// one right-aligned at width - 10, both with their bottom at height - 4 in an 11-pixel font.
void jhook::j_a__m_b__LStringLStringZ_V(jobj left, jobj right, int32_t skip) {
    midp::Graphics& g = screen();
    if (g_station_main) left = jobj();  // the station's list stays open: no "Menu" (Main/p hooks)
    const int lw = has_text(left) ? app::key_cap(g, app::KEY_SOFT_LEFT, 0, 0, 0, false) : 0;
    const int rw = has_text(right) ? app::key_cap(g, app::KEY_SOFT_RIGHT, 0, 0, 0, false) : 0;
    j_a::m_b__LStringLStringZ_V_orig(padded(left, lw, true), padded(right, rw, false), skip);
    const int W = j_bh::f_f__I, H = j_bh::f_g__I, y = H - 14;  // inside the bar box (drawRect at H - 16, 12 high)
    app::menu_soft_keys(has_text(left) ? jrt::str(left) : std::u16string(), has_text(right) ? jrt::str(right) : std::u16string(),
                        H - 17);
    if (lw) app::key_cap(g, app::KEY_SOFT_LEFT, 10, y, j_a::f_c__I);
    if (rw) app::key_cap(g, app::KEY_SOFT_RIGHT, W - 10 - rw, y, j_a::f_c__I);
}

// ---- text table: tips that name phone keys.
jobj jhook::j_do__m_a__I_LString(j_do* self, int32_t id) {
    jobj s = self->m_a__I_LString_orig(id);
    if (!s) return s;
    std::u16string t = jrt::str(s);
    const std::u16string before = t;
    if (id == 22) controls_page(t);
    else if (id == 306) lone_digit(t, u'3');
    quoted_digits(t);
    return t == before ? s : make_string(t);
}

// ---- message boxes that close with fire only (Main.p / Main.o / Main.g / Main.c ... read 256 while
// they are up): a tip (m.c, the box at the top with an OK row), "Info" / Yes-No (bq.c), a medal won
// (Main/j.a). The confirm button presses fire there (menu_input.hpp), and its cap stands beside OK.
void jhook::j_m__m_c___V(j_m* self) {
    self->m_c___V_orig();
    app::menu_popup();
    auto* box = static_cast<j_cp*>(self->f_a__Lcp.get());
    if (!box) return;
    midp::Graphics& g = screen();
    // The OK row: a.a(text 35, 10, 10 + h, width - 20, selected, centred), text centred at y + 1.
    const int W = j_bh::f_f__I, y = 10 + box->m_a___I();
    app::menu_popup_button(10, y - 2, W - 20, 16, app::KEY_FIRE);
    auto* text = static_cast<j_do*>(j_bh::f_a__Ldo.get());
    const int ok = text ? j_z::m_a__LStringI_I(text->m_a__I_LString(35), 2) : 12;
    const int cw = app::confirm_cap(g, 0, 0, 0, false);
    app::confirm_cap(g, W / 2 - ok / 2 - cw - 4, y + 2, j_a::f_c__I);
}

namespace {
// The OK of bq and Main/j: "OK" left-aligned at (x + w / 2 - its width / 2, e) in font 2.
void ok_cap(int x, int w, int e) {
    app::menu_popup_button(x, e - 3, w, 18, app::KEY_FIRE);
    midp::Graphics& g = screen();
    const int ok = j_z::m_a__LStringI_I(jrt::string("OK"), 0);
    const int cw = app::confirm_cap(g, 0, 0, 0, false);
    app::confirm_cap(g, x + w / 2 - ok / 2 - cw - 4, e + 1, j_a::f_c__I);
}
} // namespace

void jhook::j_bq__m_c___V(j_bq* self) {
    self->m_c___V_orig();
    app::menu_popup();
    const int x = self->f_a__I, w = self->f_c__I, e = self->f_e__I;
    if (!self->f_b__Z) { ok_cap(x, w, e); return; }
    // Yes (text 38) centred at x + w / 3, No (39) at x + w - w / 3; left picks Yes, right No (the
    // screens call bq.a() / bq.b() on 4 / 32), fire takes the one picked. No cap: two answers.
    app::menu_popup_button(x, e - 3, w / 2, 18, app::KEY_LEFT, app::KEY_FIRE);
    app::menu_popup_button(x + w / 2, e - 3, w - w / 2, 18, app::KEY_RIGHT, app::KEY_FIRE);
}

void jhook::j_Main_j__m_a___V(j_Main_j* self) {
    self->m_a___V_orig();
    app::menu_popup();
    ok_cap(self->f_a__I, self->f_c__I, self->f_e__I);
}

// ---- tabs (Main.i.k, Main.h.k with three): the row under the window's title, b + 14 .. b + 28.
// Left / right switch them; L / R (Q / E) press those there, their caps at the row's two ends.
namespace {
void tab_caps(j_Main_i* self) {
    if (!self->f_b__Z) return;  // a list without tabs
    app::menu_tabs();
    midp::Graphics& g = screen();
    const int y = self->f_b__I + 14 + 3, color = j_a::f_c__I;
    const int rw = app::tab_cap(g, true, 0, 0, 0, false);
    app::tab_cap(g, false, self->f_a__I + 5, y, color);
    app::tab_cap(g, true, self->f_a__I + self->f_c__I - 5 - rw, y, color);
}
} // namespace

void jhook::j_Main_i__m_k___V(j_Main_i* self) {
    self->m_k___V_orig();
    tab_caps(self);
}

void jhook::j_Main_h__m_k___V(j_Main_h* self) {
    self->m_k___V_orig();
    tab_caps(self);
}
