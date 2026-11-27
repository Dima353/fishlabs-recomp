// PSP and 3DS: what the front end needs besides the GPU backend (gfx::ConsoleBackend).
// app/console_psp.cpp, app/console_3ds.cpp.
#pragma once

namespace app {
void console_init();     // clocks, FPU mode; before the game starts
bool console_running();  // false once the system asks the program to close (3DS HOME -> Close)
// Pad changes since the last call, as app::Pad inputs by label (d-pad, stick, triggers included).
void console_poll(void (*event)(void* user, int pad, bool down), void* user);
// A message on screen until a button is pressed (missing JAR and other fatal errors).
void console_fatal(const char* message);
// Heap in use and free, for log.txt.
void console_memory(unsigned& used_kb, unsigned& free_kb);
}  // namespace app
