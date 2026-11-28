#include "app/hints.hpp"
#include "app/menu_input.hpp"

#include "app/app.hpp"
#include "app/platform.hpp"
#if FL_VITA
#include "app/touch_vita.hpp"
#endif

#include <SDL.h>

#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace app {
namespace {

std::atomic<int> g_style{-1};
std::atomic<int> g_fixed{-1};

ButtonStyle initial_style() {
    if (const char* f = std::getenv("FL_BUTTONS")) {
        if (!std::strcmp(f, "xbox")) return ButtonStyle::xbox;
        if (!std::strcmp(f, "nintendo")) return ButtonStyle::nintendo;
        if (!std::strcmp(f, "playstation")) return ButtonStyle::playstation;
        return ButtonStyle::keyboard;
    }
#if FL_SWITCH
    return ButtonStyle::nintendo;
#elif FL_VITA
    return ButtonStyle::playstation;
#elif FL_PORTMASTER
    return ButtonStyle::xbox;
#else
    return ButtonStyle::keyboard;
#endif
}

bool pad_input_exists(int input) {
#if FL_VITA
    // No triggers or stick clicks on the Vita: only the touch panel's corners, when one is chosen.
    if ((input == PAD_ZL || input == PAD_ZR || input == PAD_L3 || input == PAD_R3) && !touch_buttons_on()) return false;
#endif
    return input != PAD_GUIDE && input < PAD_LS_UP;
}

const char* pad_name(int input, ButtonStyle s, bool words) {
    const bool ps = s == ButtonStyle::playstation, xb = s == ButtonStyle::xbox;
    switch (input) {
    case PAD_A: return ps ? (words ? "CROSS" : "X") : "A";
    case PAD_B: return ps ? (words ? "CIRCLE" : "O") : "B";
    case PAD_X: return ps ? (words ? "SQUARE" : "#") : "X";
    case PAD_Y: return ps ? (words ? "TRIANGLE" : "^") : "Y";
    case PAD_SELECT: return xb ? "VIEW" : ps ? "SELECT" : words ? "MINUS" : "-";
    case PAD_START: return xb ? "MENU" : ps ? "START" : words ? "PLUS" : "+";
    case PAD_L3: return ps ? "L3" : "LS";
    case PAD_R3: return ps ? "R3" : "RS";
    case PAD_L: return xb ? "LB" : ps ? (FL_VITA ? "L" : "L1") : "L";
    case PAD_R: return xb ? "RB" : ps ? (FL_VITA ? "R" : "R1") : "R";
    case PAD_ZL: return xb ? "LT" : ps ? "L2" : "ZL";
    case PAD_ZR: return xb ? "RT" : ps ? "R2" : "ZR";
    case PAD_UP: return "UP";
    case PAD_DOWN: return "DOWN";
    case PAD_LEFT: return "LEFT";
    case PAD_RIGHT: return "RIGHT";
    default: return "";
    }
}

std::string key_name(int sym) {
    switch (sym) {
    case SDLK_SPACE: return "SPACE";
    case SDLK_RETURN: case SDLK_KP_ENTER: return "ENTER";
    case SDLK_ESCAPE: return "ESC";
    case SDLK_BACKSPACE: return "BKSP";
    case SDLK_DELETE: return "DEL";
    case SDLK_TAB: return "TAB";
    case SDLK_LSHIFT: case SDLK_RSHIFT: return "SHIFT";
    case SDLK_UP: return "UP";
    case SDLK_DOWN: return "DOWN";
    case SDLK_LEFT: return "LEFT";
    case SDLK_RIGHT: return "RIGHT";
    case SDLK_KP_MULTIPLY: return "*";
    case SDLK_KP_DIVIDE: return "/";
    default: break;
    }
    if (sym >= SDLK_F1 && sym <= SDLK_F12) return "F" + std::to_string(sym - SDLK_F1 + 1);
    if (sym >= SDLK_KP_1 && sym <= SDLK_KP_9) return std::string(1, char('1' + sym - SDLK_KP_1));
    if (sym == SDLK_KP_0) return "0";
    if (sym > 32 && sym < 127) return std::string(1, char(std::toupper(sym)));
    return "?";
}

bool sends(const Bind& b, int phone_key) {
    for (int k : b.keys) if (k && k == phone_key) return true;
    return false;
}

// 3x5 letters: five rows of three bits, the top row in the high bits.
struct Glyph { char c; unsigned short rows; };
#define G(c, a, b, d, e, f) {c, (unsigned short)((0##a << 12) | (0##b << 9) | (0##d << 6) | (0##e << 3) | 0##f)}
// Each row is an octal digit read as three bits: 7 = ###, 5 = #.#, 2 = .#. and so on.
const Glyph GLYPHS[] = {
    G('A', 2, 5, 7, 5, 5), G('B', 6, 5, 6, 5, 6), G('C', 3, 4, 4, 4, 3), G('D', 6, 5, 5, 5, 6),
    G('E', 7, 4, 6, 4, 7), G('F', 7, 4, 6, 4, 4), G('G', 3, 4, 5, 5, 3), G('H', 5, 5, 7, 5, 5),
    G('I', 7, 2, 2, 2, 7), G('J', 1, 1, 1, 5, 2), G('K', 5, 5, 6, 5, 5), G('L', 4, 4, 4, 4, 7),
    G('M', 5, 7, 7, 5, 5), G('N', 6, 5, 5, 5, 5), G('O', 2, 5, 5, 5, 2), G('P', 6, 5, 6, 4, 4),
    G('Q', 2, 5, 5, 6, 3), G('R', 6, 5, 6, 5, 5), G('S', 3, 4, 2, 1, 6), G('T', 7, 2, 2, 2, 2),
    G('U', 5, 5, 5, 5, 7), G('V', 5, 5, 5, 5, 2), G('W', 5, 5, 7, 7, 5), G('X', 5, 5, 2, 5, 5),
    G('Y', 5, 5, 2, 2, 2), G('Z', 7, 1, 2, 4, 7),
    G('0', 7, 5, 5, 5, 7), G('1', 2, 6, 2, 2, 7), G('2', 6, 1, 2, 4, 7), G('3', 6, 1, 2, 1, 6),
    G('4', 5, 5, 7, 1, 1), G('5', 7, 4, 6, 1, 6), G('6', 3, 4, 7, 5, 7), G('7', 7, 1, 2, 2, 2),
    G('8', 7, 5, 7, 5, 7), G('9', 7, 5, 7, 1, 6),
    G('+', 0, 2, 7, 2, 0), G('-', 0, 0, 7, 0, 0), G('/', 1, 1, 2, 4, 4), G('*', 0, 5, 2, 5, 0),
    G('#', 5, 7, 5, 7, 5), G('<', 1, 2, 4, 2, 1), G('>', 4, 2, 1, 2, 4), G('_', 0, 0, 0, 0, 7),
    G('.', 0, 0, 0, 0, 2), G(' ', 0, 0, 0, 0, 0),
};
#undef G

unsigned short glyph(char c) {
    c = char(std::toupper((unsigned char)c));
    for (const Glyph& g : GLYPHS) if (g.c == c) return g.rows;
    return 0;
}

// PlayStation face buttons, 7x7: cross, circle, square, triangle, and their colours.
const char* const SHAPES[4] = {
    "1000001" "0100010" "0010100" "0001000" "0010100" "0100010" "1000001",
    "0011100" "0100010" "1000001" "1000001" "1000001" "0100010" "0011100",
    "1111111" "1000001" "1000001" "1000001" "1000001" "1000001" "1111111",
    "0001000" "0001000" "0010100" "0010100" "0100010" "0100010" "1111111",
};
const int SHAPE_COLOURS[4] = {0x7CB2E8, 0xFF6666, 0xF07CE8, 0x40E2A0};

const int CAP_FILL = 0x0C1A24;

} // namespace

ButtonStyle button_style() {
    if (const int f = g_fixed.load(); f >= 0 && !std::getenv("FL_BUTTONS")) return ButtonStyle(f);
    int s = g_style.load();
    if (s < 0) { s = int(initial_style()); g_style.store(s); }
    return ButtonStyle(s);
}

void set_button_style_fixed(int style) { g_fixed.store(style); }

void set_button_style(ButtonStyle s) {
    static const bool fixed = std::getenv("FL_BUTTONS") != nullptr;
#if FL_SWITCH || FL_VITA || FL_PSP || FL_3DS
    // Consoles: the pad's own icons always. SDL reports touch and system input there as mouse /
    // key events too, which turned the caps into ENTER / ESC for a frame (Vita, flipping dialogues).
    if (s == ButtonStyle::keyboard) return;
#endif
    if (!fixed) g_style.store(int(s));
}

ButtonStyle pad_button_style(int type) {
#if FL_SWITCH
    (void)type;
    return ButtonStyle::nintendo;
#elif FL_VITA
    (void)type;
    return ButtonStyle::playstation;
#elif SDL_VERSION_ATLEAST(2, 0, 12)
    switch (type) {
    case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4:
#if SDL_VERSION_ATLEAST(2, 0, 14)
    case SDL_CONTROLLER_TYPE_PS5:
#endif
        return ButtonStyle::playstation;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
        return ButtonStyle::nintendo;
    default: return ButtonStyle::xbox;
    }
#else
    (void)type;
    return ButtonStyle::xbox;
#endif
}

// The bound input for `phone_key`: a pad input (>= 0) or keyboard key, by the current style.
static int bound_input(int phone_key, bool& pad) {
    const Controls* c = game_info().controls;
    pad = button_style() != ButtonStyle::keyboard;
    if (!c) return -1;
    if (pad) {
        for (int i = 0; i < c->pad_count; ++i)
            if (sends(c->pad[i], phone_key) && pad_input_exists(c->pad[i].input)) return c->pad[i].input;
    } else {
        for (int i = 0; i < c->keyboard_count; ++i)
            if (sends(c->keyboard[i], phone_key)) return c->keyboard[i].input;
    }
    return -1;
}

std::string key_label(int phone_key, bool words) {
    bool pad;
    const int in = bound_input(phone_key, pad);
    if (in < 0) return std::string();
    return pad ? std::string(pad_name(in, button_style(), words)) : key_name(in);
}

int micro_text_width(const std::string& text) {
    return text.empty() ? 0 : int(text.size()) * 4 - 1;
}

void micro_text(midp::Graphics& g, const std::string& text, int x, int y) {
    for (char c : text) {
        const unsigned short rows = glyph(c);
        for (int r = 0; r < 5; ++r) {
            const int bits = (rows >> (3 * (4 - r))) & 7;
            for (int b = 0; b < 3; ++b)
                if (bits & (4 >> b)) g.fillRect(x + b, y + r, 1, 1);
        }
        x += 4;
    }
}

int text_cap(midp::Graphics& g, const std::string& text, int x, int y, int color, bool draw) {
    const int w = micro_text_width(text) + 4;
    if (draw) {
        const int old = g.getColor();
        g.setColor(CAP_FILL);
        g.fillRect(x, y, w, 9);
        g.setColor(color);
        g.drawRect(x, y, w - 1, 8);
        micro_text(g, text, x + 2, y + 2);
        g.setColor(old);
    }
    return w;
}

int key_cap(midp::Graphics& g, int phone_key, int x, int y, int color, bool draw) {
    // The soft keys follow their labels (menu_input.hpp): the confirm button (A / Enter) beside the
    // one that confirms, the back button (B / Esc) beside the one that goes back.
    if (const int role = menu_soft_role(phone_key)) {
        if (role < 0) return 0;  // under a message box: no button presses it now
        if (role == 4) {  // a station's depart: Select, Backspace on the keyboard
            if (button_style() == ButtonStyle::keyboard) return text_cap(g, key_name(SDLK_BACKSPACE), x, y, color, draw);
            return pad_cap(g, PAD_SELECT, x, y, color, draw);
        }
        if (role == 3) {  // pressed by Start; on the keyboard the soft key's own key but Enter / Esc
            if (button_style() != ButtonStyle::keyboard) return pad_cap(g, PAD_START, x, y, color, draw);
            const Controls* c = game_info().controls;
            for (int i = 0; c && i < c->keyboard_count; ++i)
                if (sends(c->keyboard[i], phone_key) && c->keyboard[i].input != SDLK_RETURN && c->keyboard[i].input != SDLK_KP_ENTER &&
                    c->keyboard[i].input != SDLK_ESCAPE && c->keyboard[i].input != SDLK_BACKSPACE)
                    return text_cap(g, key_name(c->keyboard[i].input), x, y, color, draw);
            return 0;
        }
        if (button_style() == ButtonStyle::keyboard) return text_cap(g, role == 1 ? "ENTER" : "ESC", x, y, color, draw);
        return pad_cap(g, role == 1 ? PAD_A : PAD_B, x, y, color, draw);
    }
    bool pad;
    const int in = bound_input(phone_key, pad);
    if (in < 0) return 0;
    return pad ? pad_cap(g, in, x, y, color, draw) : text_cap(g, key_name(in), x, y, color, draw);
}

int confirm_cap(midp::Graphics& g, int x, int y, int color, bool draw) {
    if (button_style() == ButtonStyle::keyboard) return text_cap(g, "ENTER", x, y, color, draw);
    return pad_cap(g, PAD_A, x, y, color, draw);
}

int tab_cap(midp::Graphics& g, bool right, int x, int y, int color, bool draw) {
    if (button_style() == ButtonStyle::keyboard) return text_cap(g, right ? "E" : "Q", x, y, color, draw);
    return pad_cap(g, right ? PAD_R : PAD_L, x, y, color, draw);
}

// A 9x9 disc (face buttons are round): rows 5, 7, 9 x 5, 7, 9 pixels wide.
static void disc(midp::Graphics& g, int x, int y) {
    static const int inset[9] = {2, 1, 0, 0, 0, 0, 0, 1, 2};
    for (int r = 0; r < 9; ++r) g.fillRect(x + inset[r], y + r, 9 - 2 * inset[r], 1);
}
// Its outline.
static void ring(midp::Graphics& g, int x, int y) {
    g.fillRect(x + 2, y, 5, 1); g.fillRect(x + 2, y + 8, 5, 1);
    g.fillRect(x, y + 2, 1, 5); g.fillRect(x + 8, y + 2, 1, 5);
    g.fillRect(x + 1, y + 1, 1, 1); g.fillRect(x + 7, y + 1, 1, 1);
    g.fillRect(x + 1, y + 7, 1, 1); g.fillRect(x + 7, y + 7, 1, 1);
}

int pad_cap(midp::Graphics& g, int in, int x, int y, int color, bool draw) {
    if (button_style() == ButtonStyle::playstation && in <= PAD_Y) {
        if (draw) {
            const int old = g.getColor();
            g.setColor(CAP_FILL);
            disc(g, x, y);
            g.setColor(SHAPE_COLOURS[in]);
            for (int i = 0; i < 49; ++i)
                if (SHAPES[in][i] == '1') g.fillRect(x + 1 + i % 7, y + 1 + i / 7, 1, 1);
            g.setColor(old);
        }
        return 9;
    }
    if (button_style() != ButtonStyle::keyboard && in <= PAD_Y) {
        // A / B / X / Y: the letter in a ring.
        if (draw) {
            const int old = g.getColor();
            g.setColor(CAP_FILL);
            disc(g, x, y);
            g.setColor(color);
            ring(g, x, y);
            micro_text(g, pad_name(in, button_style(), false), x + 3, y + 2);
            g.setColor(old);
        }
        return 9;
    }
    return text_cap(g, pad_name(in, button_style() == ButtonStyle::keyboard ? ButtonStyle::xbox : button_style(), false),
                    x, y, color, draw);
}

} // namespace app
