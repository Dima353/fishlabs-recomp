// PSP: memory layout, clocks, the pad (sceCtrl), the error screen.
#include "app/console.hpp"
#include "app/app.hpp"

#include <pspctrl.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspkernel.h>
#include <psppower.h>
#include <pspsdk.h>

#include <malloc.h>

// The heap takes all user memory but 8 MB: Java thread stacks (FL_THREAD_STACK_DEFAULT_KB each)
// and SDL's threads come from the kernel's partition, not from the heap. With 4 MB the second
// Java thread of GoF2 and DEEP found no contiguous 512 KB and the game hung on a black screen
// (the heap itself stays under 12 MB in use). pspsdk now reads a negative heap size as "all but
// the threshold" and takes the threshold from its own macro (about 1 MB when not given).
PSP_HEAP_SIZE_KB(-1);
PSP_HEAP_THRESHOLD_SIZE_KB(8192);
PSP_MAIN_THREAD_STACK_SIZE_KB(512);

namespace app {
namespace {
unsigned held = 0;
struct Map { unsigned mask; int pad; };
// By label: on the PSP the face buttons have no letters; cross (bottom) acts as A, circle as B.
constexpr Map MAP[] = {
    {PSP_CTRL_CROSS, PAD_A}, {PSP_CTRL_CIRCLE, PAD_B}, {PSP_CTRL_SQUARE, PAD_X}, {PSP_CTRL_TRIANGLE, PAD_Y},
    {PSP_CTRL_LTRIGGER, PAD_L}, {PSP_CTRL_RTRIGGER, PAD_R}, {PSP_CTRL_START, PAD_START}, {PSP_CTRL_SELECT, PAD_SELECT},
    {PSP_CTRL_UP, PAD_UP}, {PSP_CTRL_DOWN, PAD_DOWN}, {PSP_CTRL_LEFT, PAD_LEFT}, {PSP_CTRL_RIGHT, PAD_RIGHT},
};
// The analog nub, kept apart from the d-pad bits (high bits sceCtrl never sets).
constexpr unsigned NUB_UP = 1u << 28, NUB_DOWN = 1u << 29, NUB_LEFT = 1u << 30, NUB_RIGHT = 1u << 31;
constexpr Map NUB[] = {{NUB_UP, PAD_LS_UP}, {NUB_DOWN, PAD_LS_DOWN}, {NUB_LEFT, PAD_LS_LEFT}, {NUB_RIGHT, PAD_LS_RIGHT}};
}  // namespace

void console_init() {
    scePowerSetClockFrequency(333, 333, 166);
    pspSdkDisableFPUExceptions();  // Java float semantics: 1/0 is infinity, not a trap
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}

bool console_running() { return true; }  // HOME -> Quit ends the program in the kernel

void console_poll(void (*event)(void*, int, bool), void* user) {
    SceCtrlData pad{};
    if (sceCtrlPeekBufferPositive(&pad, 1) <= 0) return;
    unsigned now = pad.Buttons & 0x0FFFFFFFu;
    // Hysteresis around the centre (128): on past 64 from it, off inside 32.
    auto nub = [&](int v, unsigned neg, unsigned pos) {
        const int d = v - 128;
        if (d < -64 || (d < -32 && (held & neg))) now |= neg;
        if (d > 64 || (d > 32 && (held & pos))) now |= pos;
    };
    nub(pad.Lx, NUB_LEFT, NUB_RIGHT);
    nub(pad.Ly, NUB_UP, NUB_DOWN);
    const unsigned changed = held ^ now;
    held = now;
    for (const Map& m : MAP) if (changed & m.mask) event(user, m.pad, (now & m.mask) != 0);
    for (const Map& m : NUB) if (changed & m.mask) event(user, m.pad, (now & m.mask) != 0);
}

void console_fatal(const char* message) {
    pspDebugScreenInit();
    pspDebugScreenPrintf("%s\n\nPress X to exit.\n", message);
    SceCtrlData pad{};
    do { sceDisplayWaitVblankStart(); sceCtrlReadBufferPositive(&pad, 1); } while (!(pad.Buttons & PSP_CTRL_CROSS));
    sceKernelExitGame();
}

void console_memory(unsigned& used_kb, unsigned& free_kb) {
    const struct mallinfo m = mallinfo();
    used_kb = unsigned(m.uordblks) / 1024;
    free_kb = unsigned(sceKernelTotalFreeMemSize()) / 1024;
}
}  // namespace app
