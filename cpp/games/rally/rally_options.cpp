// RallyMaster Pro: the port's settings as rows of the game's own Options menu, by theme
// (settings.hpp kSections, section_page.hpp; docs/rally/README.md).
//
// Menus are pages (dp: the 3D backdrop he and a list cj) on a stack au: ch.a(dp) adds one,
// ch.a(int) shows page n. A list has a title cf.a(id), rows ci added by bm.a(ci) and two soft
// keys (bm.a / bm.b: cw, or dc, whose label is "Change" on the rows its int[] names and "OK" on
// the others). Rows: fi(action, text) runs its action on fire; fk(action, label, values...)
// shows "Label:Value" and steps its value on fire. co(au, n) is the action "show page n". The
// main menu (gi) and the pause menu (fg) each build an Options page (Graphics, Sound, Vibration,
// Reset Game ...) and its Graphics and Sound pages; they are told apart by their rows.
//
// When such pages are added (ch.a(dp)):
// - Graphics (Particles ...) and Sound (Music ...): the port's options of that theme follow the
//   game's rows, as fk rows of the game.
// - Options: Vibration moves to a new Controls page; rows Controls and Screen follow Sound.
//   Their pages (the port's controls / screen options) are built when first opened, after the
//   game's own pages, so the game's page numbers stay as they are; Back returns to Options.
// A port row's value steps on fire, as the game's own toggles (section_step), and every port row
// is read again after a step (one option can change what another shows).
#include "app/section_page.hpp"
#include "app/language.hpp"
#include "app/settings.hpp"
#include "classes.hpp"

#include <algorithm>
#include <map>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr int32_t kControlsPage = 1000, kScreenPage = 1001;  // co page numbers no menu has
constexpr int32_t kRowBase = 2000;                            // co(au, kRowBase + n): port row n
constexpr int kSound = 0, kControls = 1, kGraphics = 2, kScreen = 3;  // kSections order

struct PortRow { jobj row; int section, index; };
std::vector<PortRow> g_rows;  // every port row made (rows of menus left behind stay harmless)

// Per au (a menu stack): the Vibration row taken from its Options page and its own pages.
struct Stack { jobj au, vibration; int controls = -1, screen = -1; };
std::vector<Stack> g_stacks;
Stack& stack_of(j_ch* au) {
    for (auto& s : g_stacks)
        if (s.au.get() == au) return s;
    g_stacks.push_back({jobj(au), jobj()});
    if (g_stacks.size() > 6) g_stacks.erase(g_stacks.begin());
    return g_stacks.back();
}

// A section's name in the game's language (its font has the letters of that language).
const char* section_name(int k) {
    const app::Language* l = app::language();
    return l && l->code == "ru" ? app::kSections[k].ru : app::kSections[k].en;
}

bool is(const jobj& o, const char* cls) { return o && std::strcmp(o->java_class_name(), cls) == 0; }

std::u16string text(int id) {
    const jobj s = j_cf::m_a__I_LString(id);
    return s ? jrt::str(s) : std::u16string();
}
// A row's label (fi: its text, fk: its name).
std::u16string label(const jobj& row) {
    if (is(row, "ct")) { auto* r = static_cast<j_ct*>(row.get()); return r->f_a__LString ? jrt::str(r->f_a__LString) : u""; }
    if (is(row, "cq")) { auto* r = static_cast<j_cq*>(row.get()); return r->f_a__LString ? jrt::str(r->f_a__LString) : u""; }
    return u"";
}
std::vector<jobj>& rows_of(j_ez* list) {
    if (!list->f_a__ALex) list->f_a__ALex = jrt::Array<jobj>::make(0);
    return jrt::array<jobj>(list->f_a__ALex)->v;
}
int find_row(j_ez* list, int text_id) {
    const std::u16string want = text(text_id);
    auto& rows = rows_of(list);
    for (size_t i = 0; i < rows.size(); ++i)
        if (!want.empty() && label(rows[i]) == want) return int(i);
    return -1;
}

// The left soft key reads "Change" on the toggles (fk), "OK" on the others, as the game's pages.
void fix_soft_key(j_ez* list) {
    if (!is(list->f_a__Lex, "g")) return;
    std::vector<int32_t> toggles;
    auto& rows = rows_of(list);
    for (size_t i = 0; i < rows.size(); ++i)
        if (is(rows[i], "ct")) toggles.push_back(int32_t(i));
    jobj a = jrt::Array<int32_t>::make(int32_t(toggles.size()));
    jrt::array<int32_t>(a)->v = toggles;
    static_cast<j_g*>(list->f_a__Lex.get())->f_a__AI = a;
}

jobj make_co(j_ch* au, int32_t n) {
    jobj co = jrt::make<j_fk>();
    static_cast<j_fk*>(co.get())->m_init__LchI_V(jobj(au), n);
    return co;
}

// A port row shows "Label:Value" as the game's toggles; all its values are the current one, so
// the toggle's own step (ct.f: the next of its two values) changes nothing by itself.
void refresh(const PortRow& r) {
    auto* fk = static_cast<j_ct*>(r.row.get());
    app::section_set(r.section);
    if (r.index >= app::section_rows()) return;
    const std::string s = app::section_row(r.index);
    const size_t colon = s.find(": ");
    const std::string name = colon == std::string::npos ? s : s.substr(0, colon);
    const std::string value = colon == std::string::npos ? std::string() : s.substr(colon + 2);
    fk->f_a__LString = jrt::string(name.c_str());
    fk->f_b__LString = fk->f_c__LString = fk->f_d__LString = jrt::string(value.c_str());
    const int8_t selected = fk->f_c__Z;  // ct.a(byte) clears the row's highlight (ex.c`Z)
    fk->m_a__B_V(0);  // the row's width from the new texts
    fk->f_c__Z = selected;
}
void refresh_all() {
    const int open = app::section_open();
    for (const auto& r : g_rows) refresh(r);
    app::section_set(open);
}

// The port's options of section k as rows of `list`.
void add_port_rows(j_ch* au, j_ez* list, int k) {
    const int open = app::section_open();
    app::section_set(k);
    const int n = app::section_rows();
    app::section_set(open);
    for (int i = 0; i < n; ++i) {
        jobj row = jrt::make<j_ct>();
        // Built as the game's Vibration toggle (texts 17, 25, 26); refresh() puts the option's.
        static_cast<j_ct*>(row.get())->m_init__LefIIIZ_V(make_co(au, kRowBase + int32_t(g_rows.size())), 17, 25, 26, 1);
        g_rows.push_back({row, k, i});
        refresh(g_rows.back());
        list->m_a__Lex_V(row);
    }
}

// A page of the stack: the backdrop and title picture of its Options page, the rows, Back to
// page `back`.
int add_page(j_ch* au, const jobj& backdrop, const jobj& picture, const jobj& title, int back,
             const std::vector<jobj>& first_rows, int k) {
    jobj list = jrt::make<j_ez>();
    auto* cj = static_cast<j_ez*>(list.get());
    cj->m_init__LImageLString_V(picture, title);
    for (const auto& r : first_rows) cj->m_a__Lex_V(r);
    add_port_rows(au, cj, k);
    jobj right = jrt::make<j_fu>();
    static_cast<j_fu*>(right.get())->m_init__ILefZ_V(45, make_co(au, back), 0);  // "Back"
    cj->f_b__Lex = right;
    jobj left = jrt::make<j_g>();
    static_cast<j_g*>(left.get())->m_init__IIAILbmLefZ_V(44, 27, jrt::Array<int32_t>::make(0), list, jobj(), 1);  // "OK" / "Change"
    cj->f_a__Lex = left;
    fix_soft_key(cj);
    jobj page = jrt::make<j_ak>();
    auto* dp = static_cast<j_ak*>(page.get());
    dp->m_init___V();
    dp->f_a__Lfm = backdrop;
    dp->f_a__Lbm = list;
    const int index = au->f_a__ALak ? jrt::array<jobj>(au->f_a__ALak)->length() : 0;
    au->m_a__Lak_V_orig(page);
    return index;
}

j_ez* list_of(const jobj& page) {
    auto* dp = static_cast<j_ak*>(page.get());
    return dp && is(dp->f_a__Lbm, "ez") ? static_cast<j_ez*>(dp->f_a__Lbm.get()) : nullptr;
}

// Every menu stack seen (the latest few): a language switched while a menu is open is put into
// the texts its pages already hold (rally_retranslate).
std::vector<jobj> g_all_stacks;
void remember_stack(j_ch* au) {
    for (auto& a : g_all_stacks)
        if (a.get() == au) return;
    g_all_stacks.push_back(jobj(au));
    if (g_all_stacks.size() > 12) g_all_stacks.erase(g_all_stacks.begin());
}

// The Options page whose rows open our pages: the page shown when one of them is chosen.
jobj g_options_page;

} // namespace

void jhook::j_ch__m_a__Lak_V(j_ch* self, jobj page) {
    self->m_a__Lak_V_orig(page);
    remember_stack(self);
    j_ez* list = list_of(page);
    if (!list) return;
    if (find_row(list, 19) >= 0) {  // Graphics: Particles, Lens flare, Range of vision
        add_port_rows(self, list, kGraphics);
        fix_soft_key(list);
        return;
    }
    if (find_row(list, 13) >= 0) {  // Sound: Music (menu) ...
        add_port_rows(self, list, kSound);
        fix_soft_key(list);
        return;
    }
    const int vib = find_row(list, 17), sound = find_row(list, 6);
    if (vib < 0 || sound < 0) return;  // not an Options page
    // Options: Vibration to the Controls page; Controls and Screen after Sound.
    auto& rows = rows_of(list);
    Stack& st = stack_of(self);
    st.vibration = rows[size_t(vib)];
    st.controls = st.screen = -1;
    rows.erase(rows.begin() + vib);
    const int at = find_row(list, 6) + 1;
    auto open_row = [&](int32_t page_no, const char* name) {
        jobj row = jrt::make<j_cq>();
        static_cast<j_cq*>(row.get())->m_init__LefLString_V(make_co(self, page_no), jrt::string(name));
        return row;
    };
    rows.insert(rows.begin() + at, open_row(kScreenPage, section_name(kScreen)));
    rows.insert(rows.begin() + at, open_row(kControlsPage, section_name(kControls)));
    fix_soft_key(list);
}

void jhook::j_fk__m_a___V(j_fk* self) {
    const int32_t n = self->f_a__I;
    if (n >= kRowBase && n - kRowBase < int32_t(g_rows.size())) {
        const PortRow& r = g_rows[size_t(n - kRowBase)];
        const int open = app::section_open();
        app::section_set(r.section);
        if (app::section_row_enabled(r.index)) app::section_step(r.index, 1);
        app::section_set(open);
        refresh_all();
        return;
    }
    if ((n == kControlsPage || n == kScreenPage) && self->f_a__Lch) {
        auto* au = static_cast<j_ch*>(self->f_a__Lch.get());
        Stack& st = stack_of(au);
        const int options = au->f_a__I;
        auto& pages = jrt::array<jobj>(au->f_a__ALak)->v;
        if (options < 0 || options >= int(pages.size())) return;
        const jobj from = pages[size_t(options)];
        j_ez* list = list_of(from);
        if (!list) return;
        int& index = n == kControlsPage ? st.controls : st.screen;
        if (index < 0) {
            const auto* dp = static_cast<j_ak*>(from.get());
            std::vector<jobj> first;
            if (n == kControlsPage && st.vibration) first.push_back(st.vibration);
            const jobj title = n == kControlsPage ? j_cf::m_a__I_LString(33) : jrt::string(section_name(kScreen));
            index = add_page(au, dp->f_a__Lfm, list->f_a__LImage, title, options, first,
                             n == kControlsPage ? kControls : kScreen);
        }
        refresh_all();
        au->m_a__I_V(index);
        return;
    }
    self->m_a___V_orig();
}

namespace app {
// The Language option changed while menus are built: the game's own pages keep the texts they took
// when built (until the game builds them again: after a race, the next start). Each text of the old
// language they hold (titles, rows, toggles' names and values, soft key labels) is replaced by the
// same text of the new one (cf.a's table before and after the switch); our section rows and the
// port rows follow the language too.
void rally_retranslate(const std::vector<std::u16string>& before, const std::vector<std::u16string>& after) {
    std::map<std::u16string, size_t> index;
    for (size_t i = 0; i < before.size() && i < after.size(); ++i) index.emplace(before[i], i);
    auto fix = [&](jobj& s) {
        if (!s) return;
        const std::u16string t = jrt::str(s);
        auto it = index.find(t);
        if (it != index.end()) { s = jrt::string(after[it->second]); return; }
        for (int k = 0; k < app::kSectionCount; ++k) {
            const std::string en = app::kSections[k].en, ru = app::kSections[k].ru;
            if (jrt::utf8(s) == en || jrt::utf8(s) == ru) { s = jrt::string(section_name(k)); return; }
        }
    };
    auto fix_row = [&](const jobj& row) {
        if (is(row, "cq")) fix(static_cast<j_cq*>(row.get())->f_a__LString);
        else if (is(row, "fu")) fix(static_cast<j_fu*>(row.get())->f_a__LString);
        else if (is(row, "g")) { auto* g = static_cast<j_g*>(row.get()); fix(g->f_a__LString); fix(g->f_b__LString); }
        else if (is(row, "ct")) {
            auto* t = static_cast<j_ct*>(row.get());
            fix(t->f_a__LString); fix(t->f_b__LString); fix(t->f_c__LString); fix(t->f_d__LString);
            const int8_t selected = t->f_c__Z;
            t->m_a__B_V(t->f_a__B);  // its width from the new texts
            t->f_c__Z = selected;
        }
    };
    for (auto& a : g_all_stacks) {
        auto* au = static_cast<j_ch*>(a.get());
        if (!au->f_a__ALak) continue;
        for (auto& page : jrt::array<jobj>(au->f_a__ALak)->v) {
            j_ez* list = list_of(page);
            if (!list) continue;
            fix(list->f_a__LString);
            for (auto& row : rows_of(list)) fix_row(row);
            fix_row(list->f_a__Lex);
            fix_row(list->f_b__Lex);
        }
    }
    refresh_all();
}
} // namespace app

// ef.a()Z: whether fire on a row first slides the page's rows out (ak.d(): the action runs once
// they are gone). The game's own toggles (m, ax, at, ...) override it with false and step in place;
// fk, which opens a page, keeps ef's true. The port's toggles are fk rows (kRowBase + n): false,
// so they step in place as the game's do.
int32_t jhook::j_ef__m_a___Z(j_ef* self) {
    if (std::strcmp(self->java_class_name(), "fk") == 0 &&
        static_cast<j_fk*>(self)->f_a__I >= kRowBase) return 0;
    return self->m_a___Z_orig();
}
