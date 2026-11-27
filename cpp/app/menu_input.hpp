// What the game's menus show, for PC input that follows them (menu_input.cpp):
// - Enter confirms on every screen: the soft key whose label confirms (OK, Next, Yes ...) is
//   pressed, whichever side the screen puts it on; with no such label, FIRE (the selection).
//   Space does not confirm in menus (it stays fire in flight, where no soft key bar is drawn).
// - The mouse: a click on a menu row moves the selection there and confirms; a click on the soft
//   key bar presses that soft key; the right button is the right soft key (back); the wheel steps.
// The games' hooks report the soft key bar and each menu row as they draw them (game thread, with
// the lock); the front end reads them on the main thread.
#pragma once
#include <string>
#include <vector>

namespace app {

// The soft key bar as drawn: its labels (empty: none) and the canvas line where the bar starts.
void menu_soft_keys(const std::u16string& left, const std::u16string& right, int bar_y);
// A menu row as drawn: its rectangle on the canvas and whether it is the selected one. Rows are
// taken in drawing order, which is the order up / down step through.
void menu_row(int x, int y, int w, int h, bool selected);
// One soft key label at a time (a game that draws them as plain text): taken when the frame is done.
void menu_soft_key(bool left, const std::u16string& label, int bar_y);
// The selection highlight drawn as a rectangle after its row: that row is the selected one.
void menu_row_selected(int x, int y, int w, int h);
// A message box that the game closes with FIRE only (a tip, "Info", a medal, Yes / No) was drawn:
// while it is on screen the confirm button presses FIRE, not the soft key under it.
void menu_popup();
// A button of that box (counts as menu_popup too): a click inside (x, y, w, h) presses `key`, then
// `then` (0: nothing). The box takes every click while it is up; a click elsewhere does nothing.
void menu_popup_button(int x, int y, int w, int h, int key, int then = 0);
// A row of tabs was drawn (left / right switch them): L / R (Q / E, Page Up / Page Down) press
// left / right while it is on screen.
void menu_tabs();
// A screen where fire acts on the screen itself and the left soft key opens the screen's own menu
// (DEEP's map: fire on the cursor or the Navigate / Species row, "Menu" on the left): while it is
// on screen the confirm button presses FIRE and Start presses the left soft key.
void menu_fire_screen();
// A list without a bar drew its back arrow on the left (GoF1's ba: the station's and the pause's
// menus leave on the left soft key only): while it is on screen the back buttons press the left
// soft key instead of the right one.
void menu_back_left();
// A screen whose selection is taken with fire while the confirm label is the screen's next step
// (GoF1's station: fire opens the selected tab, Hangar; "Дальше" goes on with the story): while it
// is on screen the confirm button presses FIRE and Start presses that label.
void menu_step_screen();
// A station screen (GoF2's Main/p, DEEP's "Меню" | "Отчалить", GoF1's "Меню" | "Дальше" with its
// menu closed): A is fire (the selected row), Select the right soft key (depart / go on), B and
// Start the left one (the station's menu). Before, one button both picked rows and departed, so
// with the menu open the station could not be left, and B departed by mistake.
void menu_station_screen();
// The game handed a frame to the screen (flushGraphics): the rows of that frame are the ones a
// click is matched against.
void menu_frame_done();

// Main thread. A menu (a soft key bar or menu rows) was drawn in the last moments.
bool menu_screen();
// The phone key the confirm button (pad A, Enter) stands for now: FIRE on a list with a selected
// row, else the soft key labelled OK / Next / Yes ...; 0: no menu (the game's own binding).
int menu_confirm_key();
// The phone key the back buttons (pad B, Start, Select; Esc, Backspace) stand for now: the soft key
// labelled Back / No / Cancel ..., on a list without a bar the right soft key; 0: none (the
// game's own binding).
int menu_back_key();
// The phone key Select (Backspace) stands for now: the right soft key on a station screen, 0: its
// usual role.
int menu_select_key();
// The phone key Start stands for on a menu_fire_screen (the left soft key) or a menu_step_screen
// (its confirm label), 0: its usual role.
int menu_start_key();
// The soft key labels on screen now ("left|right"), empty without a bar: tells whether a button
// opened another screen.
std::u16string menu_bar_labels();
// A soft key's role by its label: 1 confirms (shown with the confirm button), 2 goes back (the
// back button), 3 pressed by Start (menu_fire_screen, menu_step_screen), 4 pressed by Select (a
// station's depart), 0 neither (shown with its own binding), -1
// none of the buttons presses it now (the confirm label under a message box: no cap).
int menu_soft_role(int phone_key);
// Main thread. Tabs are on screen: the phone key L (`right` false) or R stands for (KEY_LEFT /
// KEY_RIGHT), 0: none.
int menu_tab_key(bool right);

// A left click at canvas (x, y): the phone keys to press, in order (empty: nothing there).
std::vector<int> menu_click(int x, int y, int canvas_w, int canvas_h);

} // namespace app
