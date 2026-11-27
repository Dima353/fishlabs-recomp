// DEEP: the original classes translated by tools/j2cpp from the player's JAR, on the jrt runtime.
#include "app/lang_packs.hpp"
#include "app/midlet_game.hpp"
#include "micro3d/graphics3d.hpp"
#if FL_LANG_PACKS
#include "lang_packs.inc"
#endif

namespace jrt { void register_game_classes(); extern const unsigned long long game_class_signature; extern const char game_build_version[]; }

namespace app {
extern const Controls DEEP_CONTROLS;  // deep_controls.cpp
extern const char* const DEEP_LANG_RESOURCES[];    // deep_language.cpp
extern const char* const DEEP_SCRIPT_RESOURCES[];  // deep_language.cpp
std::unique_ptr<MenuFont> deep_menu_font(const deep::Jar& jar);
void deep_reload_texts();                  // deep_options.cpp
void deep_canvas_changed(int w, int h);    // deep_options.cpp
void deep_register_options();              // deep_options.cpp
// The Russian fan translation built in (lang_packs.hpp, cpp/lang/deep/).
static void deep_language_packs(std::vector<std::shared_ptr<deep::Jar>>& out) {
#if FL_LANG_PACKS
    add_lang_packs(LANG_PACK_FILES, out);
#else
    (void)out;
#endif
}
const GameInfo& game_info() {
    // The Sony Ericsson K800i screen the 1.0.3 build targets (FL_PORTRAIT=1). The game lays out
    // every screen from getWidth / getHeight, so by default it fills a landscape screen
    // (docs/deep/WIDESCREEN.md).
    static const GameInfo info = [] {
        GameInfo i{"deep", "Deep 3D Submarine Odyssey", "DeepMIDlet", 240, 320, &DEEP_CONTROLS, true, DEEP_LANG_RESOURCES, &deep_menu_font,
                   &deep_language_packs};
        i.script_resources = DEEP_SCRIPT_RESOURCES;
        i.reload_texts = &deep_reload_texts;
        i.canvas_changed = &deep_canvas_changed;
        i.register_options = &deep_register_options;
        i.class_signature = jrt::game_class_signature;
        i.build_version = jrt::game_build_version;
        i.jar_name = "deep_submarine_odyssey.jar";
        return i;
    }();
    return info;
}
std::unique_ptr<Game> create_game() {
    // DEEP's stations are many figures, one batch each: in painter's order alone a part behind
    // another came through it (Vita video 2026-11-27); the frame's depth sorts them (graphics3d.hpp).
    m3d::Graphics3D::frame_depth = true;
    return create_midlet_game(&jrt::register_game_classes);
}
} // namespace app
