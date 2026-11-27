// The front end's options in the port menu (port_options.cpp) and the values other parts read.
// Every option applies at once, while the game runs.
#pragma once

namespace app {

// Registers every option of the port, by section (the language comes first, from languages_init).
// Call once after settings::load() and languages_init(), before the game starts.
void register_port_options();

// Frame rate the game is paced to: 0 = the screen's (about 60), else that many frames per second.
// FL_FPS overrides it (midlet_game.cpp). frame_rate_serial() changes whenever the option does.
int frame_rate();
int frame_rate_serial();

// Changes whenever the Screen option does: the front end then takes the canvas size again.
int canvas_serial();
// The Texture packs option changed (once per change): the front end applies it to the textures made
// so far, with the game held.
bool take_texture_packs_change();

// Draw distance factor over the original far plane (1 = original). Each game applies it where its
// camera sets the far plane and culls (j2cpp hooks: DEEP ag.g, GoF2 o.a, GoF1 bz.a).
float draw_distance();
// A game's function that applies a changed draw distance to the camera it has already set up.
// Called with the game paused (the main thread holds the lock).
void set_draw_distance_hook(void (*hook)());

} // namespace app
