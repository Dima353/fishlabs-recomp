// 3DS: stack and heap sizes, clocks, the pad (hid), the error screen.
#include "app/console.hpp"
#include "app/app.hpp"

#include <3ds.h>

#include <malloc.h>

#include <cstdio>

// The main thread runs the front end and the game's paint calls: libctru's default is 32 KB.
extern "C" {
u32 __stacksize__ = 512 * 1024;
// Linear memory holds the GPU's textures, vertices and framebuffers; the rest is the heap.
u32 __ctru_linear_heap_size = 12 * 1024 * 1024;
}

namespace app {
namespace {
struct Map { u32 mask; int pad; };
// Pads are bound by label: the 3DS's A is the right face button, as on the Switch.
constexpr Map MAP[] = {
    {KEY_A, PAD_A}, {KEY_B, PAD_B}, {KEY_X, PAD_X}, {KEY_Y, PAD_Y}, {KEY_L, PAD_L}, {KEY_R, PAD_R},
    {KEY_ZL, PAD_ZL}, {KEY_ZR, PAD_ZR}, {KEY_START, PAD_START}, {KEY_SELECT, PAD_SELECT},
    {KEY_DUP, PAD_UP}, {KEY_DDOWN, PAD_DOWN}, {KEY_DLEFT, PAD_LEFT}, {KEY_DRIGHT, PAD_RIGHT},
    {KEY_CPAD_UP, PAD_LS_UP}, {KEY_CPAD_DOWN, PAD_LS_DOWN}, {KEY_CPAD_LEFT, PAD_LS_LEFT}, {KEY_CPAD_RIGHT, PAD_LS_RIGHT},
    {KEY_CSTICK_UP, PAD_RS_UP}, {KEY_CSTICK_DOWN, PAD_RS_DOWN}, {KEY_CSTICK_LEFT, PAD_RS_LEFT}, {KEY_CSTICK_RIGHT, PAD_RS_RIGHT},
};
u32 held = 0;
}  // namespace

void console_init() {
    osSetSpeedupEnable(true);  // New 3DS: 804 MHz and the L2 cache
    // SDL's audio thread runs on the system core, limited to 30 % by default.
    APT_SetAppCpuTimeLimit(80);
}

bool console_running() { return aptMainLoop(); }

void console_poll(void (*event)(void*, int, bool), void* user) {
    hidScanInput();
    const u32 now = hidKeysHeld();
    const u32 changed = held ^ now;
    held = now;
    for (const Map& m : MAP) if (changed & m.mask) event(user, m.pad, (now & m.mask) != 0);
}

void console_fatal(const char* message) {
    gfxInitDefault();
    consoleInit(GFX_TOP, nullptr);
    std::printf("%s\n\nPress START to exit.\n", message);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    gfxExit();
}

void console_memory(unsigned& used_kb, unsigned& free_kb) {
    const struct mallinfo m = mallinfo();
    used_kb = unsigned(m.uordblks) / 1024;
    free_kb = unsigned(envGetHeapSize() - m.arena + m.fordblks) / 1024;
}
}  // namespace app
