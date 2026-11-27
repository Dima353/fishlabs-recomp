// The port's settings as pages of the games' own Options menu (docs/PORT_MENU.md). Each game's
// Options page lists the sections (settings.hpp kSections); a section opened there is drawn by the
// game itself, in its own window and rows, one "Label: Value" row per option. The game's hooks
// (deep_options.cpp, gof1_options.cpp, gof2_options.cpp) call these on the game thread.
#pragma once
#include <string>

namespace app {

int section_open();               // the open section (index into kSections), -1: the section list
void section_set(int k);          // open section k (-1: back to the list)
int section_rows();               // options of the open section
std::string section_title();      // its name, in the game's language
std::string section_row(int i);   // "Label: Value" of option i of the open section
bool section_row_enabled(int i);  // false: another option overrides it (shown, not changed)
void section_step(int i, int dir);  // the next (dir 1) or previous (-1) value of option i

} // namespace app
