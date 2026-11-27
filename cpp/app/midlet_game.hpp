// app::Game for a MIDlet translated by tools/j2cpp: runs the original classes on the jrt runtime.
#pragma once
#include "app/app.hpp"

#include <memory>

namespace app {
// `register_classes` is the generated jrt::register_game_classes of the executable's game.
std::unique_ptr<Game> create_midlet_game(void (*register_classes)());
}
