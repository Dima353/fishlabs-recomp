#include "app/text_input.hpp"

#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/platform.hpp"

#include <SDL.h>
#if FL_SWITCH
#include <switch.h>
#endif
#if FL_VITA
#include <psp2/ime_dialog.h>
#endif

#include <algorithm>
#include <cstring>
#include <mutex>
#include <set>

namespace app {
namespace {

std::mutex g_mutex;
struct Entry {
    TextState state = TextState::idle;
    std::u16string text, charset, cells;  // cells: the built-in keyboard
    std::string title;
    int max_len = 0;
    bool changed = false;
    bool system_up = false;  // swkbd / IME / SDL text input running
    int cursor = 0;
} g;
std::set<int> g_pad_held;  // pad inputs the built-in keyboard took (their release is ours too)
const int GRID_COLS = 9;

char16_t upper(char16_t c) {
    if (c >= u'a' && c <= u'z') return char16_t(c - 32);
    if (c >= 0x430 && c <= 0x44F) return char16_t(c - 32);
    return c;
}

bool allowed(char16_t c) {
    if (c == u' ') return true;
    return g.charset.find(upper(c)) != std::u16string::npos;
}

// The game's multi-tap writes a capital at the start of a word and small letters after it.
bool next_lower() { return !g.text.empty() && g.text.back() != u' '; }

void insert(char16_t c) {
    if (g.state != TextState::editing || !allowed(c) || int(g.text.size()) >= g.max_len) return;
    if (c == u' ' && (g.text.empty() || g.text.back() == u' ')) return;  // trimmed by the game anyway
    g.text += c;
    g.changed = true;
}

void erase() {
    if (g.state != TextState::editing) return;
    if (g.text.empty()) { g.state = TextState::cancelled; return; }  // as the game's Back on an empty name
    g.text.pop_back();
    g.changed = true;
}

void finish(bool ok) {
    if (g.state != TextState::editing) return;
    g.state = ok ? TextState::done : TextState::cancelled;
}

std::string to_utf8(const std::u16string& s) {
    std::string out;
    for (char16_t c : s) {
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xC0 | (c >> 6)); out += char(0x80 | (c & 63)); }
        else { out += char(0xE0 | (c >> 12)); out += char(0x80 | ((c >> 6) & 63)); out += char(0x80 | (c & 63)); }
    }
    return out;
}

std::u16string from_utf8(const char* s) {
    std::u16string out;
    for (const unsigned char* p = (const unsigned char*)s; *p;) {
        unsigned c = *p++;
        if (c >= 0xF0) { p += 3; continue; }  // outside the BMP: no game font has it
        if (c >= 0xE0 && p[0] && p[1]) { c = ((c & 15) << 12) | ((p[0] & 63) << 6) | (p[1] & 63); p += 2; }
        else if (c >= 0xC0 && p[0]) { c = ((c & 31) << 6) | (p[0] & 63); p += 1; }
        out += char16_t(c);
    }
    return out;
}

// The text a system keyboard returned, kept to what the game can show.
void accept(const std::u16string& typed) {
    g.text.clear();
    for (char16_t c : typed) {
        if (int(g.text.size()) >= g.max_len) break;
        if (allowed(c)) g.text += c;
    }
    while (!g.text.empty() && g.text.back() == u' ') g.text.pop_back();
    g.changed = true;
}

bool grid_shown() {
    return g.state == TextState::editing && !FL_CONSOLE && button_style() != ButtonStyle::keyboard;
}

} // namespace

void text_open(const std::u16string& text, int max_len, const std::u16string& charset, const std::string& title,
               const std::u16string& grid) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g.state = TextState::editing;
    g.text = text;
    g.max_len = max_len > 0 ? max_len : 16;
    g.charset.clear();
    for (char16_t c : charset) {
        const char16_t u = upper(c);
        if (u > u' ' && g.charset.find(u) == std::u16string::npos) g.charset += u;
    }
    g.cells.clear();
    for (char16_t c : grid.empty() ? g.charset : grid) {
        const char16_t u = upper(c);
        if (u > u' ' && g.charset.find(u) != std::u16string::npos && g.cells.find(u) == std::u16string::npos) g.cells += u;
    }
    g.cells += char16_t(TEXT_SPACE);
    g.cells += char16_t(TEXT_DELETE);
    g.cells += char16_t(TEXT_DONE);
    g.title = title;
    g.changed = false;
    g.cursor = 0;
}

void text_close() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g.state = TextState::idle;
}

TextState text_poll(std::u16string& text, bool& changed) {
    std::lock_guard<std::mutex> lock(g_mutex);
    changed = g.changed;
    if (g.changed) { text = g.text; g.changed = false; }
    return g.state;
}

void text_set(const std::u16string& text) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g.text = text;
}

bool text_grid(TextGrid& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!grid_shown()) return false;
    out.cells = g.cells;
    out.cols = GRID_COLS;
    out.cursor = g.cursor;
    out.lower = next_lower();
    return true;
}

void text_frame() {
    std::unique_lock<std::mutex> lock(g_mutex);
    const bool want = g.state == TextState::editing;
#if FL_SWITCH
    if (want && !g.system_up) {
        // swkbd blocks until the player closes it; the game waits in its name screen meanwhile.
        g.system_up = true;
        const std::string initial = to_utf8(g.text), title = g.title;
        const int max_len = g.max_len;
        lock.unlock();
        SwkbdConfig kbd;
        char out[128] = {};
        bool ok = false;
        if (R_SUCCEEDED(swkbdCreate(&kbd, 0))) {
            swkbdConfigMakePresetDefault(&kbd);
            swkbdConfigSetType(&kbd, SwkbdType_Normal);
            swkbdConfigSetStringLenMax(&kbd, u32(max_len));
            swkbdConfigSetStringLenMin(&kbd, 1);
            swkbdConfigSetInitialText(&kbd, initial.c_str());
            swkbdConfigSetGuideText(&kbd, title.c_str());
            ok = R_SUCCEEDED(swkbdShow(&kbd, out, sizeof out));
            swkbdClose(&kbd);
        }
        lock.lock();
        if (g.state == TextState::editing) {
            if (ok) { accept(from_utf8(out)); g.state = g.text.empty() ? TextState::cancelled : TextState::done; }
            else g.state = TextState::cancelled;
        }
    }
    if (!want) g.system_up = false;
#elif FL_VITA
    static SceWChar16 title[64], initial[64], buffer[SCE_IME_DIALOG_MAX_TEXT_LENGTH + 1];
    if (want && !g.system_up) {
        auto copy = [](SceWChar16* dst, const std::u16string& s) {
            size_t n = 0;
            for (; n < s.size() && n < 63; ++n) dst[n] = SceWChar16(s[n]);
            dst[n] = 0;
        };
        std::u16string t;
        for (char c : g.title) t += char16_t((unsigned char)c);
        copy(title, t);
        copy(initial, g.text);
        std::memset(buffer, 0, sizeof buffer);
        SceImeDialogParam p;
        sceImeDialogParamInit(&p);
        p.supportedLanguages = 0;
        p.languagesForced = SCE_FALSE;
        p.type = SCE_IME_TYPE_BASIC_LATIN;
        p.option = SCE_IME_OPTION_NO_ASSISTANCE;
        p.textBoxMode = SCE_IME_DIALOG_TEXTBOX_MODE_WITH_CLEAR;
        p.title = title;
        p.maxTextLength = SceUInt32(g.max_len);
        p.initialText = initial;
        p.inputTextBuffer = buffer;
        if (sceImeDialogInit(&p) >= 0) g.system_up = true;
        else g.state = TextState::cancelled;
    } else if (g.system_up && sceImeDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_FINISHED) {
        SceImeDialogResult r;
        std::memset(&r, 0, sizeof r);
        sceImeDialogGetResult(&r);
        sceImeDialogTerm();
        g.system_up = false;
        if (g.state == TextState::editing) {
            if (r.button == SCE_IME_DIALOG_BUTTON_ENTER) {
                std::u16string s;
                for (const SceWChar16* q = buffer; *q; ++q) s += char16_t(*q);
                accept(s);
                g.state = g.text.empty() ? TextState::cancelled : TextState::done;
            } else {
                g.state = TextState::cancelled;
            }
        }
    } else if (g.system_up && !want) {
        sceImeDialogAbort();
    }
#else
    if (want && !g.system_up) { SDL_StartTextInput(); g.system_up = true; }
    if (!want && g.system_up) { SDL_StopTextInput(); g.system_up = false; g_pad_held.clear(); }
#endif
}

bool text_system_dialog() {
#if FL_VITA
    std::lock_guard<std::mutex> lock(g_mutex);
    return g.system_up;
#else
    return false;
#endif
}

bool text_event(const SDL_Event& e) {
#if FL_CONSOLE
    (void)e;
    return false;
#else
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g.state != TextState::editing) return false;
    if (e.type == SDL_TEXTINPUT) {
        for (char16_t c : from_utf8(e.text.text)) insert(c);
        return true;
    }
    if (e.type != SDL_KEYDOWN) return false;  // releases go on, so no game key stays held
    switch (e.key.keysym.sym) {
    case SDLK_BACKSPACE: case SDLK_DELETE: erase(); break;
    case SDLK_RETURN: case SDLK_KP_ENTER: finish(true); break;
    case SDLK_ESCAPE: g.text.clear(); g.changed = true; finish(false); break;
    default: break;
    }
    return true;
#endif
}

bool text_pad(int input, bool down) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!down) return g_pad_held.erase(input) > 0;
    if (!grid_shown()) return false;
    g_pad_held.insert(input);
    const int n = int(g.cells.size()), rows = (n + GRID_COLS - 1) / GRID_COLS;
    int col = g.cursor % GRID_COLS, row = g.cursor / GRID_COLS;
    auto row_len = [&](int r) { return std::min(GRID_COLS, n - r * GRID_COLS); };
    switch (input) {
    case PAD_LEFT: case PAD_LS_LEFT: col = (col + row_len(row) - 1) % row_len(row); break;
    case PAD_RIGHT: case PAD_LS_RIGHT: col = (col + 1) % row_len(row); break;
    case PAD_UP: case PAD_LS_UP: row = (row + rows - 1) % rows; col = std::min(col, row_len(row) - 1); break;
    case PAD_DOWN: case PAD_LS_DOWN: row = (row + 1) % rows; col = std::min(col, row_len(row) - 1); break;
    case PAD_A: {
        const char16_t c = g.cells[size_t(g.cursor)];
        if (c == TEXT_SPACE) insert(u' ');
        else if (c == TEXT_DELETE) erase();
        else if (c == TEXT_DONE) finish(!g.text.empty());
        else {
            char16_t ch = c;
            if (next_lower() && c >= u'A' && c <= u'Z') ch = char16_t(c + 32);
            else if (next_lower() && c >= 0x410 && c <= 0x42F) ch = char16_t(c + 32);
            insert(ch);
        }
        return true;
    }
    case PAD_B: erase(); return true;
    case PAD_X: insert(u' '); return true;
    case PAD_START: finish(!g.text.empty()); return true;
    default: return true;
    }
    g.cursor = row * GRID_COLS + col;
    return true;
}

} // namespace app
