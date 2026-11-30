#include "app/menu_input.hpp"

#include "app/app.hpp"
#include "app/platform.hpp"

#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <mutex>

namespace app {
namespace {

struct Row { int x, y, w, h; bool selected; };

std::mutex g_mutex;
std::u16string g_left, g_right;
int g_bar_y = 0;
uint32_t g_bar_ms = 0;           // when the bar was last drawn
std::vector<Row> g_drawing, g_rows;
std::u16string g_pend_left, g_pend_right;  // labels drawn one at a time (GoF1), this frame
int g_pend_bar_y = 0;
bool g_pend = false;
uint32_t g_rows_ms = 0;          // when g_rows were drawn
bool g_popup_drawing = false, g_tabs_drawing = false, g_fire_drawing = false, g_back_left_drawing = false;  // drawn in the frame being made
bool g_step_drawing = false, g_station_drawing = false;
uint32_t g_popup_ms = 0, g_tabs_ms = 0, g_fire_ms = 0, g_back_left_ms = 0;                                 // the last frame that had them
uint32_t g_step_ms = 0, g_station_ms = 0;
// A message box's buttons: their rectangle and the phone keys a click presses (OK: FIRE; Yes / No:
// the side's arrow, then FIRE). Being made / of the last frame that had the box.
struct Button { int x, y, w, h; std::vector<int> keys; };
std::vector<Button> g_buttons_drawing, g_buttons;

constexpr uint32_t kFresh = 400;  // ms: a bar or rows drawn this recently are on screen

std::u16string lower(std::u16string s) {
    for (auto& c : s) {
        if (c >= u'A' && c <= u'Z') c = char16_t(c + 32);
        else if (c >= 0x410 && c <= 0x42F) c = char16_t(c + 32);  // А..Я
        else if (c == 0x401) c = 0x451;                            // Ё
    }
    while (!s.empty() && s.back() == u' ') s.pop_back();
    while (!s.empty() && s.front() == u' ') s.erase(s.begin());
    return s;
}

// A label that leaves or declines: the other soft key is the one that confirms.
bool backs(const std::u16string& label) {
    static const char16_t* const words[] = {
        u"back", u"cancel", u"no", u"exit", u"quit", u"resume", u"close", u"return", u"abort",
        u"назад", u"отмена", u"отменить", u"нет", u"выход", u"выйти", u"закрыть", u"продолжить", u"вернуться",
        u"прервать", u"возобновить",
        // Shortened to fit the bar (the port's Russian packs): DEEP's pause "Возобн." / "Продолж.".
        // Unknown, the label went to no button and the pause could not be left.
        u"возобн.", u"продолж.",
    };
    const std::u16string l = lower(label);
    for (const char16_t* w : words) if (l == w) return true;
    return false;
}

// A soft key that only shows details of the selected row (GoF2's shop and hangar lists:
// "Информация" / "Information"; GoF1's hangar lists: "Сведения"): not the screen's confirm action. A there selects the row
// (FIRE: in the shop it starts moving the item, then Left / Right buy or sell); Start opens it.
bool informs(const std::u16string& label) {
    static const char16_t* const words[] = {u"info", u"information", u"details", u"инфо", u"информация", u"подробнее",
                                            u"сведения"};
    const std::u16string l = lower(label);
    for (const char16_t* w : words) if (l == w) return true;
    return false;
}

// A soft key that opens the screen's own menu (GoF1's station: "Меню" | "Дальше"): not the confirm
// action (A takes the other label); the back buttons and Start press it.
bool opens_menu(const std::u16string& label) {
    const std::u16string l = lower(label);
    return l == u"menu" || l == u"меню";
}

// The game's frame interval (menu_frame_done), smoothed: on a slow console (the Vita at 8-15 frames
// per second, 70-125 ms a frame) the fixed windows below ran out between two frames, and roles
// flickered (A pressing the soft key under a box, Start going to the game's own binding).
uint32_t g_last_done = 0;
std::atomic<uint32_t> g_gap{20};
uint32_t window(uint32_t base, uint32_t frames) { return std::max<uint32_t>(base, g_gap.load() * frames + 20); }
bool fresh(uint32_t ms) { return ms && SDL_GetTicks() - ms <= window(kFresh, 4); }
// A box or tabs in one of the last frames: shorter, so a closed box stops counting at once.
bool recent(uint32_t ms) { return ms && SDL_GetTicks() - ms <= window(150, 2); }
uint32_t now_ms() { const uint32_t t = SDL_GetTicks(); return t ? t : 1; }

} // namespace

void menu_soft_keys(const std::u16string& left, const std::u16string& right, int bar_y) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_left = left;
    g_right = right;
    g_bar_y = bar_y;
    g_bar_ms = SDL_GetTicks();
    if (!g_bar_ms) g_bar_ms = 1;
}

void menu_row(int x, int y, int w, int h, bool selected) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_drawing.size() < 64) g_drawing.push_back({x, y, w, h, selected});
}

void menu_soft_key(bool left, const std::u16string& label, int bar_y) {
    std::lock_guard<std::mutex> lock(g_mutex);
    (left ? g_pend_left : g_pend_right) = label;
    g_pend_bar_y = bar_y;
    g_pend = true;
}

void menu_row_selected(int x, int y, int w, int h) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const int cx = x + w / 2, cy = y + h / 2;
    for (auto& r : g_drawing)
        if (cy >= r.y && cy < r.y + r.h && x < r.x + r.w && x + w > r.x) { r.selected = true; (void)cx; return; }
}

void menu_popup() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_popup_drawing = true;
}

void menu_popup_button(int x, int y, int w, int h, int key, int then) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_popup_drawing = true;
    Button b{x, y, w, h, {key}};
    if (then) b.keys.push_back(then);
    if (g_buttons_drawing.size() < 8) g_buttons_drawing.push_back(b);
}

void menu_tabs() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_tabs_drawing = true;
}

void menu_fire_screen() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_fire_drawing = true;
}

void menu_back_left() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_back_left_drawing = true;
}

void menu_step_screen() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_step_drawing = true;
}

void menu_station_screen() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_station_drawing = true;
}

void menu_frame_done() {
    std::lock_guard<std::mutex> lock(g_mutex);
    {
        const uint32_t t = now_ms();
        if (g_last_done) {
            const uint32_t gap = std::min<uint32_t>(t - g_last_done, 500);  // a load is not a frame
            g_gap = (g_gap.load() * 3 + gap) / 4;
        }
        g_last_done = t;
    }
    if (g_popup_drawing) {
        g_popup_ms = now_ms();
        g_buttons.swap(g_buttons_drawing);
    }
    if (g_tabs_drawing) g_tabs_ms = now_ms();
    if (g_fire_drawing) g_fire_ms = now_ms();
    if (g_back_left_drawing) g_back_left_ms = now_ms();
    if (g_step_drawing) g_step_ms = now_ms();
    if (g_station_drawing) g_station_ms = now_ms();
    g_popup_drawing = g_tabs_drawing = g_fire_drawing = g_back_left_drawing = g_step_drawing = g_station_drawing = false;
    g_buttons_drawing.clear();
    if (g_pend) {
        g_left = g_pend_left;
        g_right = g_pend_right;
        g_bar_y = g_pend_bar_y;
        g_bar_ms = SDL_GetTicks();
        if (!g_bar_ms) g_bar_ms = 1;
        g_pend_left.clear();
        g_pend_right.clear();
        g_pend = false;
    }
    // A frame without rows keeps the last ones for a moment: some screens redraw their list only
    // when it changes.
    if (!g_drawing.empty()) {
        g_rows.swap(g_drawing);
        g_rows_ms = SDL_GetTicks();
        if (!g_rows_ms) g_rows_ms = 1;
    }
    g_drawing.clear();
}

bool menu_screen() {
    std::lock_guard<std::mutex> lock(g_mutex);
    // A soft key bar, a list (GoF1's menus have no bar) or a message box (also over flight).
    return fresh(g_bar_ms) || fresh(g_rows_ms) || recent(g_popup_ms);
}

namespace {
// The soft key whose label confirms / goes back (0: none), with the lock held.
int labelled_confirm() {
    if (!fresh(g_bar_ms)) return 0;
    if (!g_left.empty() && !backs(g_left) && !informs(g_left) && !opens_menu(g_left)) return KEY_SOFT_LEFT;
    if (!g_right.empty() && !backs(g_right) && !informs(g_right) && !opens_menu(g_right)) return KEY_SOFT_RIGHT;
    return 0;
}
int labelled_back() {
    if (!fresh(g_bar_ms)) return 0;
    if (!g_right.empty() && backs(g_right)) return KEY_SOFT_RIGHT;
    if (!g_left.empty() && backs(g_left)) return KEY_SOFT_LEFT;
    // No back label: the screen's menu (GoF1's station), not over a message box or DEEP's map
    // (there Start opens its menu, menu_start_key).
    if (recent(g_popup_ms) || recent(g_fire_ms)) return 0;
    if (!g_left.empty() && opens_menu(g_left)) return KEY_SOFT_LEFT;
    if (!g_right.empty() && opens_menu(g_right)) return KEY_SOFT_RIGHT;
    return 0;
}
// A station screen (menu_station_screen) with no message box over it.
bool station() { return recent(g_station_ms) && !recent(g_popup_ms); }
bool list_selected() {
    if (!fresh(g_rows_ms)) return false;
    for (const Row& r : g_rows) if (r.selected) return true;
    return false;
}
} // namespace

int menu_confirm_key() {
    std::lock_guard<std::mutex> lock(g_mutex);
    // A list with a selected row: its selection (FIRE), also over a bar that names the screen's
    // own step (GoF2's "skip the dialogue?" Yes / No over the dialogue's Next).
    // A message box closes with FIRE only, whatever the bar under it says.
    if (recent(g_popup_ms)) return KEY_FIRE;
    if (station()) return KEY_FIRE;
    if (recent(g_fire_ms)) return KEY_FIRE;  // the map: fire on the cursor, not the "Menu" soft key
    if (recent(g_step_ms)) return KEY_FIRE;  // GoF1's station: the selected tab, not "Дальше"
    if (list_selected()) return KEY_FIRE;
    if (const int k = labelled_confirm()) return k;
    return fresh(g_bar_ms) || fresh(g_rows_ms) ? KEY_FIRE : 0;
}

int menu_back_key() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (station()) return KEY_SOFT_LEFT;
    if (const int k = labelled_back()) return k;
    // A list without a back label (GoF1's menus have no bar): the soft key of its back arrow,
    // else the right one.
    if (!fresh(g_rows_ms) || fresh(g_bar_ms)) return 0;
    return recent(g_back_left_ms) ? KEY_SOFT_LEFT : KEY_SOFT_RIGHT;
}

// A station: Select departs (the right soft key), Start opens the menu (the left one). On the
// Switch the two swap, as "-" lies left and "+" right: "-" the menu, "+" departs.
constexpr bool kStationSwap = FL_SWITCH;

int menu_select_key() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return station() ? (kStationSwap ? KEY_SOFT_LEFT : KEY_SOFT_RIGHT) : 0;
}

int menu_start_key() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (station()) return kStationSwap ? KEY_SOFT_RIGHT : KEY_SOFT_LEFT;
    if (recent(g_step_ms) && !recent(g_popup_ms)) {
        if (const int k = labelled_confirm()) return k;  // GoF1's station: "Дальше"
    }
    if (fresh(g_bar_ms) && !recent(g_popup_ms)) {
        if (!g_left.empty() && informs(g_left)) return KEY_SOFT_LEFT;
        if (!g_right.empty() && informs(g_right)) return KEY_SOFT_RIGHT;
    }
    return recent(g_fire_ms) && !recent(g_popup_ms) && fresh(g_bar_ms) && !g_left.empty() ? KEY_SOFT_LEFT : 0;
}

std::u16string menu_bar_labels() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return fresh(g_bar_ms) ? g_left + u'|' + g_right : std::u16string();
}

int menu_soft_role(int phone_key) {
    if (phone_key != KEY_SOFT_LEFT && phone_key != KEY_SOFT_RIGHT) return 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (station()) return (phone_key == KEY_SOFT_RIGHT) != kStationSwap ? 4 : 3;  // 4: Select's cap, 3: Start's
    if (phone_key == KEY_SOFT_LEFT && recent(g_fire_ms) && !recent(g_popup_ms) && !g_left.empty()) return 3;
    if (recent(g_step_ms) && !recent(g_popup_ms) && phone_key == labelled_confirm()) return 3;
    // A details label ("Сведения", "Информация"): Start presses it (menu_start_key), so its cap is Start's.
    if (fresh(g_bar_ms) && !recent(g_popup_ms)) {
        const std::u16string& label = phone_key == KEY_SOFT_LEFT ? g_left : g_right;
        if (!label.empty() && informs(label)) return 3;
    }
    if (phone_key == labelled_confirm()) return recent(g_popup_ms) ? -1 : 1;
    if (phone_key == labelled_back()) return 2;
    return 0;
}

int menu_tab_key(bool right) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!recent(g_tabs_ms) || recent(g_popup_ms)) return 0;
    return right ? KEY_RIGHT : KEY_LEFT;
}

std::vector<int> menu_click(int x, int y, int canvas_w, int canvas_h) {
    std::lock_guard<std::mutex> lock(g_mutex);
    std::vector<int> keys;
    // A message box takes every click: its buttons, nothing else (the screen under it gets none).
    if (recent(g_popup_ms)) {
        for (const Button& b : g_buttons)
            if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return b.keys;
        return keys;
    }
    // The soft key bar: the half of its label.
    if (fresh(g_bar_ms) && y >= g_bar_y && y < canvas_h) {
        if (x < canvas_w / 2 && !g_left.empty()) keys.push_back(KEY_SOFT_LEFT);
        if (x >= canvas_w / 2 && !g_right.empty()) keys.push_back(KEY_SOFT_RIGHT);
        return keys;
    }
    if (!fresh(g_rows_ms) || g_rows.empty()) return keys;
    int sel = -1, hit = -1;
    for (int i = 0; i < int(g_rows.size()); ++i) {
        const Row& r = g_rows[size_t(i)];
        if (r.selected && sel < 0) sel = i;
        if (x >= r.x - 4 && x < r.x + r.w + 4 && y >= r.y && y < r.y + r.h) hit = i;
    }
    if (hit < 0) return keys;
    if (sel < 0) sel = hit;
    for (int i = sel; i < hit; ++i) keys.push_back(KEY_DOWN);
    for (int i = hit; i < sel; ++i) keys.push_back(KEY_UP);
    keys.push_back(KEY_FIRE);
    return keys;
}

} // namespace app
