// Text entry the game asks for (DEEP: the player's name, multi-tap on the phone keys in the
// original). Switch: the system keyboard (swkbd). Vita: the IME dialog. PC: typing on the keyboard
// (SDL text input). With a pad on PC, Steam Deck and PortMaster: a built-in keyboard the d-pad
// drives, which the game draws (text_grid).
#pragma once
#include <string>

union SDL_Event;

namespace app {

enum class TextState { idle, editing, done, cancelled };

// ---- game side (any thread)
// `charset`: the characters the game can show, upper case; letters are matched in either case.
// `grid`: the ones the built-in keyboard offers, in its order (empty: all of `charset`).
void text_open(const std::u16string& text, int max_len, const std::u16string& charset, const std::string& title,
               const std::u16string& grid = std::u16string());
void text_close();
// The state; when the text changed since the last poll, `text` gets it and `changed` is set.
TextState text_poll(std::u16string& text, bool& changed);
// Replaces the text being edited (the game cut it to what it can show); no change is reported.
void text_set(const std::u16string& text);

// The built-in keyboard, while it is shown: `cells` row by row, `cols` per row, `cursor` the
// selected cell. Special cells: TEXT_SPACE, TEXT_DELETE, TEXT_DONE.
enum : char16_t { TEXT_SPACE = 1, TEXT_DELETE = 2, TEXT_DONE = 3 };
struct TextGrid { std::u16string cells; int cols = 0, cursor = 0; bool lower = false; };
bool text_grid(TextGrid& out);

// ---- front end (main thread)
void text_frame();                         // opens / polls the system keyboard
bool text_event(const SDL_Event& e);       // keyboard typing; true: consumed
bool text_pad(int input, bool down);       // app::Pad on the built-in keyboard; true: consumed
bool text_system_dialog();                 // Vita: the IME dialog is up (vglSwapBuffers(GL_TRUE))

} // namespace app
