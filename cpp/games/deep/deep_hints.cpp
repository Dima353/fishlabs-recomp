// DEEP methods the port replaces (games/deep/hooks.txt, tools/j2cpp/gen.py --hooks): button hints
// in place of phone keys, and the name entry on a real keyboard. The original bodies run as *_orig.
//   bf.a(String,String,Z,Z)  soft key bar: the input of each soft key beside its label
//   bm.a(String,IIII)        bitmap text: the key column of Help -> Controls (bu state 7)
//   e.a(I)                   text table: strings 270, 271, 342, 343 ("press 0", "pressing 9"), 346 ("key 3")
//   bu.e()                   menu paint: the Controls flag; name entry (state 11, ct) on the keyboard
#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/language.hpp"
#include "app/menu_input.hpp"
#include "app/text_input.hpp"
#include "classes.hpp"

namespace {

midp::Graphics& screen() {
    return jrt::field<j_javax_microedition_lcdui_Graphics>(j_ap::f_a__LGraphics)->g;
}

jobj make_string(const std::u16string& s) {
    jobj o = jrt::make<j_java_lang_String>();
    static_cast<j_java_lang_String*>(o.get())->s = s;
    return o;
}

bool has_text(const jobj& s) {
    if (!s) return false;
    for (char16_t c : jrt::str(s)) if (c != u' ') return true;
    return false;
}

bool g_controls_page = false;  // bu.e is drawing Help -> Controls

// Help -> Controls (bu.e state 7): the phone keys the original lists right of each action.
int controls_key(const std::u16string& s) {
    if (s == u"5") return app::KEY_FIRE;
    if (s == u"7") return app::KEY_NUM7;
    if (s == u"1") return app::KEY_NUM1;
    if (s == u"9") return app::KEY_NUM9;
    if (s == u"3") return app::KEY_NUM3;
    if (s == u"*,0,#") return app::KEY_STAR;  // the camera views: one input steps through them
    if (s == u"0") return app::KEY_NUM0;
    return 0;
}

// "Press 0 to dock": each lone digit `from` becomes the name of the input bound to `key`.
void name_key(std::u16string& s, char16_t from, int key) {
    const std::string label = app::key_label(key, true);
    if (label.empty()) return;
    const std::u16string to(label.begin(), label.end());
    auto word = [](char16_t c) { return (c >= u'0' && c <= u'9') || (c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z'); };
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != from || (i > 0 && word(s[i - 1])) || (i + 1 < s.size() && word(s[i + 1]))) continue;
        s.replace(i, 1, to);
        i += to.size() - 1;
    }
}

// ---- name entry (bu state 11, ct: multi-tap into ct.a String, max ct.a int letters)
// The game allows 10 letters A-Z (new ct(10), ct's key table). The name is saved with writeUTF
// (cw), so any length loads back. Here: up to kNameMax letters, digits and Cyrillic (the font has
// them), as long as the name and the cursor fit the name row of the window (bu.c = 114 px wide, the
// text from x + 10, font 0); the other screens that show the name wrap their text.
const int kNameMax = 16;
bool g_name_open = false;

int name_width(const std::u16string& s) {
    j_bm::jclinit();
    if (!j_bm::f_a__ALba) return 0;
    const auto& fonts = jrt::array<jobj>(j_bm::f_a__ALba)->v;
    if (fonts.empty() || !fonts[0]) return 0;
    return jrt::field<j_ba>(fonts[0])->m_a__LString_I(make_string(s));
}

// The name cut to what the row holds.
std::u16string fit_name(std::u16string s) {
    const int room = j_bu::f_c__I - 10 - 4 - name_width(u"_");
    while (!s.empty() && name_width(s) > room) s.pop_back();
    return s;
}

void set_name(j_ct* ct, const std::u16string& name) {
    ct->f_a__LString = make_string(name);
    ct->f_a__C = u' ';  // no letter pending in the multi-tap
    ct->f_b__I = 0;
    ct->f_c__I = 0;
    ct->f_e__I = 0;
}

void name_entry(j_bu* bu) {
    if (bu->f_g__I != 11 || !bu->f_a__Lct) {
        if (g_name_open) { app::text_close(); g_name_open = false; }
        return;
    }
    j_ct* ct = jrt::field<j_ct>(bu->f_a__Lct);
    if (!g_name_open) {
        // The letters the multi-tap offers (ct's key table), digits, and the Cyrillic letters of
        // the font (deep_language.cpp: the Russian font whatever the language).
        std::u16string latin, digits, cyrillic;
        j_ct::jclinit();
        if (j_ct::f_a__AAC)
            for (const jobj& row : jrt::array<jobj>(j_ct::f_a__AAC)->v)
                if (row) for (uint16_t c : jrt::array<uint16_t>(row)->v) latin += char16_t(c);
        for (char16_t c = u'0'; c <= u'9'; ++c) digits += c;
        for (char16_t c = 0x410; c <= 0x42F; ++c) cyrillic += c;
        const std::u16string charset = latin + digits + cyrillic;
        const app::Language* lang = app::language();
        const bool ru = lang && lang->code == "ru";
        const std::u16string grid = ru ? cyrillic + latin + digits : latin + digits;
        ct->f_a__I = kNameMax;  // the game's own multi-tap stops there as well
        std::string title = "Name";
        if (j_ap::f_a__Le) {
            const std::u16string q = jrt::str(jrt::field<j_e>(j_ap::f_a__Le)->m_a__I_LString_orig(299));  // "What is your name?"
            bool ascii = !q.empty();
            for (char16_t c : q) ascii = ascii && c < 0x80;
            if (ascii) title.assign(q.begin(), q.end());
        }
        std::u16string name = ct->f_a__LString ? jrt::str(ct->f_a__LString) : std::u16string();
        if (ct->f_a__C != u' ') name += char16_t(ct->f_a__C);
        app::text_open(name, kNameMax, charset, title, grid);
        g_name_open = true;
    }
    std::u16string text;
    bool changed = false;
    const app::TextState st = app::text_poll(text, changed);
    if (changed) {
        const std::u16string fit = fit_name(text);
        if (fit != text) app::text_set(fit);
        set_name(ct, fit);
    }
    if (st == app::TextState::done) {
        app::text_close();
        g_name_open = false;
        if (has_text(ct->f_a__LString)) bu->m_c___Z();  // as the left soft key: take the name
    } else if (st == app::TextState::cancelled) {
        app::text_close();
        g_name_open = false;
        set_name(ct, std::u16string());
        bu->m_d__I_V(8192);  // as the right soft key on an empty name: back
    }
}

const int PANEL = 0x0C1A24, FRAME = 0x7FB8E0, SELECT = 0x2E6C8C, TEXT = 0xFFFFFF;

// The built-in keyboard (pads on PC, Steam Deck, PortMaster) above the soft key bar.
void draw_grid() {
    app::TextGrid grid;
    if (!app::text_grid(grid) || grid.cols <= 0) return;
    midp::Graphics& g = screen();
    const int W = j_ap::f_e__I, H = j_ap::f_f__I;
    const int n = int(grid.cells.size()), rows = (n + grid.cols - 1) / grid.cols;
    const int cw = 22, ch = 15, pw = grid.cols * cw + 6, ph = rows * ch + 6 + 13;
    const int x0 = (W - pw) / 2, y0 = H - 18 - ph;
    const int old = g.getColor();
    g.setClip(0, 0, W, H);
    g.setColor(PANEL);
    g.fillRect(x0, y0, pw, ph);
    g.setColor(FRAME);
    g.drawRect(x0, y0, pw - 1, ph - 1);
    for (int i = 0; i < n; ++i) {
        const int cx = x0 + 3 + (i % grid.cols) * cw, cy = y0 + 3 + (i / grid.cols) * ch;
        if (i == grid.cursor) {
            g.setColor(SELECT);
            g.fillRect(cx, cy, cw - 1, ch - 1);
            g.setColor(FRAME);
            g.drawRect(cx, cy, cw - 2, ch - 2);
        }
        char16_t c = grid.cells[size_t(i)];
        if (c == app::TEXT_SPACE || c == app::TEXT_DELETE || c == app::TEXT_DONE) {
            const char* word = c == app::TEXT_SPACE ? "SPC" : c == app::TEXT_DELETE ? "DEL" : "OK";
            g.setColor(TEXT);
            app::micro_text(g, word, cx + (cw - 1 - app::micro_text_width(word)) / 2, cy + (ch - 1 - 5) / 2);
            continue;
        }
        if (grid.lower && ((c >= u'A' && c <= u'Z') || (c >= 0x410 && c <= 0x42F))) c = char16_t(c + 32);
        j_bm::m_a__LStringIIII_V_orig(make_string(std::u16string(1, c)), cx + (cw - 1) / 2, cy + (ch - 1) / 2, 1, 8 | 4);
    }
    // The pad buttons of the keyboard.
    int x = x0 + 4;
    const int y = y0 + ph - 12;
    g.setColor(TEXT);
    struct { int pad; const char* word; } hints[] = {
        {app::PAD_A, "TYPE"}, {app::PAD_B, "DEL"}, {app::PAD_X, "SPACE"}, {app::PAD_START, "OK"}};
    for (const auto& h : hints) {
        x += app::pad_cap(g, h.pad, x, y, FRAME) + 2;
        g.setColor(TEXT);
        app::micro_text(g, h.word, x, y + 2);
        x += app::micro_text_width(h.word) + 6;
    }
    g.setColor(old);
}

} // namespace

// ---- soft key bar: bf.a(left label, right label, ...) draws two boxes at the bottom.
void jhook::j_bf__m_a__LStringLStringZZ_V(jobj left, jobj right, int32_t p3, int32_t p4) {
    j_bf::m_a__LStringLStringZZ_V_orig(left, right, p3, p4);
    midp::Graphics& g = screen();
    const int W = j_ap::f_e__I, H = j_ap::f_f__I, box_w = j_bf::f_g__I, box_h = j_bf::f_i__I;
    const int y = (H - 3 - box_h) + (box_h - 9 + 1) / 2;
    app::menu_soft_keys(has_text(left) ? jrt::str(left) : std::u16string(), has_text(right) ? jrt::str(right) : std::u16string(),
                        H - 3 - box_h);
    if (has_text(left)) app::key_cap(g, app::KEY_SOFT_LEFT, 1 + 2, y, j_bf::f_a__I);
    if (has_text(right)) {
        const int w = app::key_cap(g, app::KEY_SOFT_RIGHT, 0, 0, 0, false);
        if (w) app::key_cap(g, app::KEY_SOFT_RIGHT, (W - 1) - 2 - w, y, j_bf::f_a__I);
    }
    (void)box_w;
}

// ---- bitmap text: on the Controls page the key column becomes key caps.
void jhook::j_bm__m_a__LStringIIII_V(jobj s, int32_t x, int32_t y, int32_t font, int32_t anchor) {
    if (g_controls_page && s) {
        if (const int key = controls_key(jrt::str(s))) {
            midp::Graphics& g = screen();
            const int w = app::key_cap(g, key, 0, 0, 0, false);
            if (w) {
                j_bm::f_a__I = font;  // the font the label would use, for its height
                const int h = j_bm::m_a___I();
                app::key_cap(g, key, (anchor & 2) ? x - w : x, y + (h - 9) / 2, j_bf::f_a__I);
            }
            return;  // nothing bound on this device (the Vita has no ZL): no key
        }
    }
    j_bm::m_a__LStringIIII_V_orig(s, x, y, font, anchor);
}

// ---- text table: hints that name phone keys.
// Story texts (ids from 622: data/lang/<lang>/<file>.lang, string <n>) that name phone keys.
// The same strings in the English and the Russian build. Each digit is the key it stands for.
struct StoryKeys { int file, index; const char* keys; };
static const StoryKeys STORY_KEYS[] = {
    {0, 11, "9"},   // [AUTOPILOT] press 9 ... pressing 9 again
    {1, 3, "0"},    // press 0 on any screen for help (station)
    {1, 4, "0"},    // 0 key for help
    {3, 1, "9"},    // [TRAVELLING 1] autopilot with key 9
    {4, 0, "17"},   // [FIGHTING] 1 switches weapons, 7 auto fire
    {4, 7, "1"},    // [RECOVER CRATES] press 1 to switch weapons
};

static int key_of_digit(char d) {
    switch (d) {
    case '0': return app::KEY_NUM0;
    case '1': return app::KEY_NUM1;
    case '3': return app::KEY_NUM3;
    case '7': return app::KEY_NUM7;
    case '9': return app::KEY_NUM9;
    default: return 0;
    }
}

// e.a(I) from 622 on: file c and string d as the original finds them (counts in e.a[I]).
static bool story_position(int id, int& file, int& index) {
    if (id < 622 || !j_e::f_a__AI) return false;
    const auto& counts = jrt::array<int32_t>(j_e::f_a__AI)->v;
    int rel = id - 622, sum = 0;
    for (size_t i = 0; i < counts.size(); ++i) {
        sum += counts[i];
        if (rel < sum) { file = int(i); index = rel - (sum - counts[i]); return true; }
    }
    return false;
}

jobj jhook::j_e__m_a__I_LString(j_e* self, int32_t id) {
    jobj s = self->m_a__I_LString_orig(id);
    if (!s) return s;
    int file = -1, index = -1;
    if (story_position(id, file, index)) {
        for (const StoryKeys& k : STORY_KEYS) {
            if (k.file != file || k.index != index) continue;
            std::u16string t = jrt::str(s);
            for (const char* d = k.keys; *d; ++d) name_key(t, char16_t(*d), key_of_digit(*d));
            return make_string(t);
        }
        return s;
    }
    if (id != 270 && id != 271 && id != 342 && id != 343 && id != 346) return s;
    std::u16string t = jrt::str(s);
    if (id == 346) {
        name_key(t, u'3', app::KEY_NUM3);  // boost
    } else {
        name_key(t, u'0', app::KEY_NUM0);  // dock, S.T.R.E.A.M.
        name_key(t, u'9', app::KEY_NUM9);  // autopilot
    }
    return make_string(t);
}

// ---- menu paint
namespace app { void deep_options_rows(j_bu* self); void deep_menu_layout(j_bu* self); }  // deep_options.cpp

void jhook::j_bu__m_e___V(j_bu* self) {
    app::deep_menu_layout(self);
    name_entry(self);
    g_controls_page = self->f_g__I == 7;
    self->m_e___V_orig();
    g_controls_page = false;
    if (self->f_g__I == 11) draw_grid();
    app::deep_options_rows(self);
}

// ---- message boxes that close with fire only (the screens read 256 while they are up): a tip
// (bo.c, with an OK row at the bottom), a list window's OK row (dq.n). The confirm button presses
// fire there (menu_input.hpp), and its cap stands beside OK.
namespace {
void ok_cap(int x, int y, int w) {
    app::menu_popup_button(x, y - 2, w, 16, app::KEY_FIRE);  // the OK row
    midp::Graphics& g = screen();
    auto* text = static_cast<j_e*>(j_ap::f_a__Le.get());
    const int ok = text ? j_bm::m_a__LString_I(text->m_a__I_LString(41)) : 12;
    const int cw = app::confirm_cap(g, 0, 0, 0, false);
    app::confirm_cap(g, x + w / 2 - ok / 2 - cw - 4, y + 2, j_bf::f_a__I);
}
} // namespace

void jhook::j_bo__m_c___V(j_bo* self) {
    self->m_c___V_orig();
    app::menu_popup();
    const int W = j_ap::f_e__I, H = j_ap::f_f__I;
    if (W >= 176) ok_cap(20, H - 30 - 16, W - 40);
    else ok_cap(10, H - 10 - 16, W - 20);
}

// bo.b(): a transmission. With its "Skip the dialogue?" box up (a, drawn by this.a.c()), bo.c(int)
// takes only fire (256: Yes skips, No closes the box) and left / right (the choice); the bar under
// it still says "Next", so A pressed the left soft key and the box never closed.
void jhook::j_bo__m_b___V(j_bo* self) {
    self->m_b___V_orig();
    if (self->f_a__Z) app::menu_popup();
}

void jhook::j_dq__m_n___V(j_dq* self) {
    self->m_n___V_orig();
    app::menu_popup();
    ok_cap(self->f_b__I, self->f_c__I + self->f_e__I - 16, self->f_d__I);
}

// ---- tabs (x.j: two, under the window's title, c + 11 .. c + 23, labels from each tab's left).
// Left / right switch them; L / R (Q / E) press those there, each cap at its tab's right end.
void jhook::j_x__m_j___V(j_x* self) {
    self->m_j___V_orig();
    if (!self->f_a__Z) return;  // a list without tabs
    app::menu_tabs();
    midp::Graphics& g = screen();
    const int y = self->f_c__I + 11 + 2, half = self->f_d__I / 2, color = j_bf::f_a__I;
    const int lw = app::tab_cap(g, false, 0, 0, 0, false), rw = app::tab_cap(g, true, 0, 0, 0, false);
    app::tab_cap(g, false, self->f_b__I + half - 12 - lw, y, color);
    app::tab_cap(g, true, self->f_b__I + self->f_d__I - 14 - rw, y, color);
}

// ch.f(): the station screen, soft keys "Menu" (67) and "Depart" (241) unless a page of it is open
// (k, c: #275 on both). ch.a(int) departs on the right soft key (8192: ch.g()) with the station
// menu open or closed, and fire takes the menu's row: so B departs, A takes the row, Start the menu,
// as on GoF2's station (menu_station_screen).
void jhook::j_ch__m_f___V(j_ch* self) {
    self->m_f___V_orig();
    if (!self->f_k__Z && !self->f_c__Z) app::menu_station_screen();
}
