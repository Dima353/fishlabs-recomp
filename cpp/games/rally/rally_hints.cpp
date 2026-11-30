// RallyMaster Pro: button hints in place of phone keys (games/rally/hooks.txt). The original
// bodies run as *_orig.
//   de.a(String, x, y, font, anchor)  text: the soft key labels (cw / dc / ao / bd / fg / gh: x 2,
//                                     anchor 33, or x = width - 2, anchor 34, both at y = height - 2,
//                                     the bottom line) get the cap of their soft key, outside the
//                                     label; they are reported for Enter / the mouse (menu_input.hpp)
//   cf.a(int)                         text table: Help -> Controls (34), the camera tip (153) and
//                                     the mini-game rules (166, 167, 168) name the bound inputs
#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/menu_input.hpp"
#include "classes.hpp"

#include <string>

namespace {

const int CAP_COLOR = 0xFFFFFF;  // the soft keys' white

std::u16string u16(const std::string& s) { return std::u16string(s.begin(), s.end()); }

void replace(std::u16string& s, const std::u16string& from, const std::u16string& to) {
    for (size_t at = s.find(from); at != std::u16string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}

std::u16string label(int key) { return u16(app::key_label(key, true)); }

// "A, B": the two inputs' names, or the one there is.
std::u16string both(int a, int b) {
    const std::u16string x = label(a), y = label(b);
    if (x.empty() || y.empty() || x == y) return x.empty() ? y : x;
    return x + u", " + y;
}

// The label is the game's text `id` in the current language.
bool same_text(const jobj& s, int id) {
    const jobj t = j_cf::m_a__I_LString_orig(id);
    return t && jrt::str(t) == jrt::str(s);
}

} // namespace

void jhook::j_de__m_a__LStringIIBI_V(jobj s, int32_t x, int32_t y, int32_t font, int32_t anchor) {
    const int W = j_bg::f_w__I, H = j_bg::f_x__I;
    const bool bottom = (anchor & 32) && y == H - 2;
    const bool left = bottom && x == 2 && !(anchor & 2), right = bottom && x == W - 2 && (anchor & 2);
    // "LOADING" (text 41) stands where the right soft key's label goes but is no soft key.
    if (!(left || right) || !s || !j_de::f_a__LGraphics || jrt::str(s).empty() || same_text(s, 41)) {
        j_de::m_a__LStringIIBI_V_orig(s, x, y, font, anchor);
        return;
    }
    const int fh = j_de::m_b__I_I(font);
    // "Continue" (59, 138: on to the race) reads as a back word in Russian ("Продолжить", DEEP's
    // resume, menu_input.cpp): reported as "continue", so A presses it and B the other soft key
    // ("Main menu"), not the other way round.
    // "Pause" (29) alone on the bar: a mini-game (ca.a(): wheel nuts, air pressure). Its keys are
    // the game's: A is FIRE there, not the bar's only label (which would pause).
    if (right && same_text(s, 29)) app::menu_fire_screen();
    app::menu_soft_key(left, same_text(s, 59) || same_text(s, 138) ? std::u16string(u"continue") : jrt::str(s), y - fh - 2);
    midp::Graphics& g = jrt::field<j_javax_microedition_lcdui_Graphics>(j_de::f_a__LGraphics)->g;
    const int key = left ? app::KEY_SOFT_LEFT : app::KEY_SOFT_RIGHT;
    const int cap = app::key_cap(g, key, 0, 0, 0, false);
    if (!cap) {
        j_de::m_a__LStringIIBI_V_orig(s, x, y, font, anchor);
        return;
    }
    const int cy = y - fh + (fh - 9) / 2;  // the cap (9 high) centred on the label's line
    if (left) {
        j_de::m_a__LStringIIBI_V_orig(s, x + cap + 3, y, font, anchor);
        app::key_cap(g, key, x, cy, CAP_COLOR);
    } else {  // right-aligned at x (anchor 2)
        j_de::m_a__LStringIIBI_V_orig(s, x - cap - 3, y, font, anchor);
        app::key_cap(g, key, x - cap, cy, CAP_COLOR);
    }
}

jobj jhook::j_cf__m_a__I_LString(int32_t id) {
    jobj s = j_cf::m_a__I_LString_orig(id);
    if (!s || (id != 34 && id != 153 && id != 166 && id != 167 && id != 168)) return s;
    std::u16string t = jrt::str(s);
    const std::u16string l = label(app::KEY_LEFT), r = label(app::KEY_RIGHT), cam = label(app::KEY_NUM0);
    if (l.empty() || r.empty()) return s;
    if (id == 34) {
        replace(t, u"Steer left - 4, LEFT", u"Steer left - " + l);
        replace(t, u"Steer right - 6, RIGHT", u"Steer right - " + r);
        // The gas is a button in the port (rally_controls.cpp, ae.n).
        const std::u16string gas = both(app::KEY_NUM2, app::KEY_UP);
        if (!gas.empty())
            replace(t, u"Your car accelerates automatically, but it can still be braked.", u"Accelerate - " + gas);
        const std::u16string brake = both(app::KEY_NUM7, app::KEY_FIRE);
        if (!brake.empty()) replace(t, u"Brake - 5, OK, 7, 9, DOWN, 8", u"Brake - " + brake);
        if (!cam.empty()) replace(t, u"Press 0 on the numpad", u"Press " + cam);
        // The full release's Russian text (data/ru.lang).
        replace(t, u"Поворот влево - 4, ВЛЕВО", u"Поворот влево - " + l);
        replace(t, u"Поворот вправо - 6, ВПРАВО", u"Поворот вправо - " + r);
        if (!gas.empty())
            replace(t, u"Твой автомобиль ускоряется автоматически, но у тебя есть возможность тормозить.", u"Газ - " + gas);
        if (!brake.empty()) replace(t, u"Тормоз - 5, OK, 7, 9, ВНИЗ, 8", u"Тормоз - " + brake);
        if (!cam.empty()) replace(t, u"Нажми 0 для выбора", u"Нажми " + cam + u" для выбора");
    } else if (id == 153) {
        if (!cam.empty()) {
            replace(t, u"press 0 on the numpad", u"press " + cam);
            replace(t, u"нажми клавишу 0", u"нажми " + cam);
        }
    } else if (id == 166) {
        const std::u16string fire = label(app::KEY_FIRE);
        if (!fire.empty()) {
            replace(t, u"Press OK / 5", u"Press " + fire);
            replace(t, u"Нажми ОК / 5", u"Нажми " + fire);
        }
    } else if (id == 167) {
        replace(t, u"LEFT / 4 and RIGHT / 6", l + u" and " + r);
        replace(t, u"клавиши ВЛЕВО / 4 и ВПРАВО / 6", l + u" и " + r);
    } else {
        // The pipe puzzle has a cursor in the port (rally_minigames.cpp).
        const std::u16string fire = label(app::KEY_FIRE);
        if (!fire.empty()) {
            replace(t, u"Use keys 1 through 9 to rotate the corresponding yellow block. For example, 1 relates to the upper left corner, 2 to the upper center, and so on.",
                    u"Choose a yellow block with the arrows and rotate it with " + fire + u".");
            replace(t, u"Используй клавиши от 1 до 9 для вращения соответствующего желтого блока. Например: клавиша 1 относится к верхнему левому углу, 2 к верхнему среднему краю и так далее.",
                    u"Выбери желтый блок стрелками и поверни его кнопкой " + fire + u".");
        }
    }
    return jrt::string(t);
}
