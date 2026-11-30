// RallyMaster Pro's pipe mini-game (class i: "connect the two green sections"), with a cursor
// (hooks.txt).
//
// p.a(key, released) turns a key into one of the 3x3 blocks, the phone's keypad: 1..9 (bits 2, 4,
// 8, 16, 4096 for 5, 64, 128, 256, 512), and up / left / right / down / fire into 2 / 4 / 6 / 8 / 5.
// The block turns a quarter (a[2 n + 1] + 1 mod 4) and is shown pressed (a`Z, e`I = the block)
// until the key is let go. On a pad only 2, 4, 5, 6, 8 could be reached. Port deviation, asked for
// by the player: the arrows (d-pad, stick) move a cursor over the blocks (the pressed look, kept
// on: a`Z with e`I the cursor), fire (A / Cross) turns the block under it, the right soft key
// (B / Circle) pauses as before (ao.b(int)); every other key does nothing here.
// The screen's bar reads "OK" (left) and "Pause": p.b() marks it a fire screen (menu_input.hpp),
// so the confirm button sends fire and not the left soft key the original ignores here.
#include "app/menu_input.hpp"
#include "classes.hpp"

namespace {
constexpr int32_t UP = 32768, DOWN = 65536, LEFT = 8192, RIGHT = 16384, FIRE = 4096;
// The phone key of block n (1..9), as p.a(int, boolean) reads them.
constexpr int32_t BLOCK_KEY[10] = {0, 2, 4, 8, 16, 4096, 64, 128, 256, 512};
}

// p.a(): a new puzzle; e`I = 1. The cursor starts in the middle, shown.
void jhook::j_p__m_a___V(j_p* self) {
    self->m_a___V_orig();
    self->f_e__I = 5;
    self->f_a__Z = 1;
}

void jhook::j_p__m_a__IZ_V(j_p* self, int32_t key, int32_t released) {
    if (released) return;  // the cursor stays shown (the original lets the block go here)
    int cur = self->f_e__I >= 1 && self->f_e__I <= 9 ? self->f_e__I - 1 : 4;
    int row = cur / 3, col = cur % 3;
    switch (key) {
    case UP: row = (row + 2) % 3; break;
    case DOWN: row = (row + 1) % 3; break;
    case LEFT: col = (col + 2) % 3; break;
    case RIGHT: col = (col + 1) % 3; break;
    case FIRE:
        self->m_a__IZ_V_orig(BLOCK_KEY[cur + 1], 0);  // turns the block under the cursor
        self->f_a__Z = 1;
        return;
    default:
        return;  // digits, the triggers (2 / 7), the left soft key: nothing
    }
    self->f_e__I = row * 3 + col + 1;
    self->f_a__Z = 1;
}

// p.b(): draws the puzzle each frame.
void jhook::j_p__m_b___V(j_p* self) {
    self->m_b___V_orig();
    app::menu_fire_screen();
}
