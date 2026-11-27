// Button hints: the pad button or PC key bound to a phone key, named for the last device used,
// and small key caps drawn into the game's canvas (a 3x5 letter set of the port's own, no assets).
#pragma once
#include "midp/graphics.hpp"

#include <string>

namespace app {

enum class ButtonStyle { keyboard, xbox, nintendo, playstation };

// The last device used: a key press picks the keyboard, a pad press that pad's family.
// FL_BUTTONS=keyboard|xbox|nintendo|playstation fixes it (snapshots).
ButtonStyle button_style();
void set_button_style(ButtonStyle s);
// The port menu's "Button icons": a fixed style (int(ButtonStyle)), or -1 to follow the device.
void set_button_style_fixed(int style);
ButtonStyle pad_button_style(int sdl_controller_type);

// The first pad input (game layout order) or keyboard key that sends `phone_key`, by name in the
// current style: "A", "ZR", "LB", "SPACE", "ENTER". `words`: names that read in a sentence
// (PlayStation shapes become "CROSS", "SQUARE"...). Empty when nothing on this device sends it.
std::string key_label(int phone_key, bool words = false);

// A key cap for `phone_key` (a PlayStation face button as its shape): drawn when `draw`, the
// top left at x, y, 9 pixels high. Returns its width, 0 when nothing sends the key.
int key_cap(midp::Graphics& g, int phone_key, int x, int y, int color, bool draw = true);
// A cap for a pad input (app::Pad) in the current pad family.
int pad_cap(midp::Graphics& g, int pad_input, int x, int y, int color, bool draw = true);
// The confirm button's cap (A / ENTER), for a message box's OK.
int confirm_cap(midp::Graphics& g, int x, int y, int color, bool draw = true);
// The cap of the button that switches tabs: L / R on a pad, Q / E on the keyboard.
int tab_cap(midp::Graphics& g, bool right, int x, int y, int color, bool draw = true);
// A cap with a fixed text ("OK", "DEL").
int text_cap(midp::Graphics& g, const std::string& text, int x, int y, int color, bool draw = true);
// The port's 3x5 letters (A-Z, 0-9, + - / * # < > _ .), one pixel apart.
int micro_text_width(const std::string& text);
void micro_text(midp::Graphics& g, const std::string& text, int x, int y);

} // namespace app
