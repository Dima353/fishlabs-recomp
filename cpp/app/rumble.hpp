// Pad rumble for Display.vibrate (docs/deep/RUMBLE.md).
#pragma once

namespace app {

// On by default. A front-end switch on top of the game's own Vibration option.
void set_rumble_enabled(bool on);
bool rumble_enabled();
// Strength 0 (off) .. 3 (strong): scales both motors (port menu, Controls). Default 2 (medium).
void set_rumble_strength(int level);
// A short buzz at the current strength (the menu's preview), sent even while one runs.
void rumble_test();

// Display.vibrate(ms), from any thread: ms > 0 runs the motors until now + ms (a new
// request extends the running one, never stacks), ms == 0 stops them.
void rumble_request(int ms);
// Main thread, every frame: sends pending requests to the pads and ends expired ones.
void rumble_update(unsigned now_ms);
void rumble_stop();

} // namespace app
