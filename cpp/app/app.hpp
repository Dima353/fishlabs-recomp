// What every game port provides to the shared front end (app/main.cpp).
#pragma once
#include "core/jar.hpp"
#include "micro3d/graphics3d.hpp"
#include "midp/graphics.hpp"

#include <functional>
#include <vector>
#include <memory>
#include <string>

namespace app {

class MenuFont;  // port_menu.hpp

// MIDP key codes as the phones deliver them (Sony Ericsson / Nokia layout).
enum Key {
    KEY_NUM0 = 48, KEY_NUM1, KEY_NUM2, KEY_NUM3, KEY_NUM4, KEY_NUM5, KEY_NUM6, KEY_NUM7, KEY_NUM8, KEY_NUM9,
    KEY_STAR = 42, KEY_POUND = 35,
    KEY_UP = -1, KEY_DOWN = -2, KEY_LEFT = -3, KEY_RIGHT = -4, KEY_FIRE = -5,
    KEY_SOFT_LEFT = -6, KEY_SOFT_RIGHT = -7, KEY_CLEAR = -8,
};

// Pad inputs, named by the label on the button: on Nintendo pads A is the right face button,
// on Xbox / PlayStation pads A (cross) is the bottom one. The front end swaps per pad type.
enum Pad {
    PAD_A, PAD_B, PAD_X, PAD_Y, PAD_SELECT, PAD_GUIDE, PAD_START, PAD_L3, PAD_R3, PAD_L, PAD_R,
    PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT,  // SDL_GameControllerButton order up to here
    PAD_ZL = 32, PAD_ZR,                    // triggers, pressed past half
    PAD_LS_UP, PAD_LS_DOWN, PAD_LS_LEFT, PAD_LS_RIGHT, PAD_RS_UP, PAD_RS_DOWN, PAD_RS_LEFT, PAD_RS_RIGHT,
};

// One pad input or keyboard key (SDL_Keycode) -> a phone key. With more than one key the
// input steps through them, one per press (a cycle, e.g. the camera views).
struct Bind { int input; int keys[3]; };
struct Controls {
    const Bind* pad; int pad_count;
    const Bind* keyboard; int keyboard_count;
};

struct GameInfo {
    const char* id;          // data folder and file names: "deep"
    const char* title;       // window title
    const char* midlet;      // MIDlet class in the manifest, to pick the right JAR
    int canvas_w, canvas_h;  // logical canvas the game sees (getWidth / getHeight)
    const Controls* controls = nullptr;  // the game's layout; null: a plain phone-key layout
    bool widescreen = false;  // the game lays itself out from getWidth / getHeight: fill the screen
    // Language switch (language.hpp): resources taken from the chosen language's JAR, by name
    // prefix; null-terminated. Null: everything from the JAR the game runs from.
    const char* const* lang_resources = nullptr;
    // The game's font for the port menu, from a given JAR (the chosen language's). Null: none yet.
    std::unique_ptr<MenuFont> (*menu_font)(const deep::Jar& jar) = nullptr;
    // Language packs built into the port (the Russian texts, cpp/lang/<id>/): each an in-memory JAR
    // holding the language's resources; a language the game's own JAR has wins. Null: none.
    void (*language_packs)(std::vector<std::shared_ptr<deep::Jar>>& out) = nullptr;
    // The phone keys of getKeyStates' GAME_A..GAME_D. Null: 1, 3, 7, 9 (Sony Ericsson). GoF1's own
    // help names 7, 9, *, # (the Nokia layout): 7 fires, * and # turn the camera.
    const int* game_keys = nullptr;
    // The build the executable's logic was translated from (tools/j2cpp/gen.py, registry.cpp): a
    // JAR whose deep::class_signature differs is refused. 0: no check (the engine preview).
    unsigned long long class_signature = 0;
    const char* build_version = nullptr;  // its MIDlet-Version, for the message
    // Resources taken from the Russian language's JAR whenever there is one, whatever the chosen
    // language: a font whose Russian edition is the English one plus Cyrillic (DEEP), so the
    // language can change while the game runs. Null-terminated; null: none.
    const char* const* script_resources = nullptr;
    // Reads the game's texts again after the Language option changed (from the newly chosen JAR):
    // called with the game paused, the main thread holding the lock. Null: the language is only
    // the port's own.
    void (*reload_texts)() = nullptr;
    // The canvas changed (the Screen option): the game's statics that hold its size (taken once
    // at start) get the new one. Called with the game paused, the main thread holding the lock.
    void (*canvas_changed)(int w, int h) = nullptr;
    // Registers the game's own options (its Options page: music, vibration, inverted controls ...)
    // into the port menu's sections (settings::Option::current): called before the port's own.
    void (*register_options)() = nullptr;
    // The file name of the game's JAR in the data folder ("deep_submarine_odyssey.jar"): the same
    // English JAR the port is built from. Null: the first JAR of the game in the folder.
    const char* jar_name = nullptr;
    // A resource the game reads, from somewhere else than its JARs (a sound pack built in, chosen
    // in the port menu): true with `out` filled, false to read it as usual. Null: none.
    bool (*resource_override)(const std::string& name, std::vector<uint8_t>& out) = nullptr;
    // Which JAR the game needs, added to the "no JAR" / "another build" messages (several
    // releases of the game look alike): English and Russian. Null: nothing added.
    const char* jar_hint_en = nullptr;
    const char* jar_hint_ru = nullptr;
    // Depth haze (the Graphics option) is on by default. False: off by default. The haze needs
    // make_sky, a CPU picture of the sky dome made every frame a sky is drawn: DEEP's water, GoF's
    // space. RallyMaster Pro's sky is open air; there the haze barely shows and cost 40 % of the
    // race's micro3D time.
    bool haze_default = true;
};

class Game {
public:
    virtual ~Game() = default;
    virtual bool init(const deep::Jar& jar, std::string& error) = 0;
    // Called at the original logic period; `now_ms` as System.currentTimeMillis.
    virtual void tick(long long now_ms) = 0;
    virtual void paint(midp::Graphics& g, m3d::Graphics3D& g3d) = 0;
    virtual void keyPressed(int key) = 0;
    virtual void keyReleased(int key) = 0;
    virtual bool wants_quit() const { return false; }
    // The port menu is open: the game is frozen (no logic, no keys) until set_paused(false).
    // quiet: the game asked for the menu from its own Options page; it is not told it went to
    // the background (no hideNotify / showNotify), so it comes back to that page as it was.
    virtual void set_paused(bool, bool quiet = false) { (void)quiet; }
    // Runs `fn` on this (the main) thread while the game's threads are held (the jrt lock): for
    // changes that touch the game's objects and what the renderer reads (canvas, texture packs).
    virtual void with_lock(const std::function<void()>& fn) { fn(); }
    // The screen's refresh rate (0 when unknown), for the game's frame pacing.
    virtual void display_hz(int) {}
};

// The canvas size in use: GameInfo's, a landscape one from the screen for widescreen games
// (FL_PORTRAIT=1: GameInfo's), or FL_CANVAS=WxH for experiments.
int canvas_w();
int canvas_h();
// Interface size: the canvas height over the one at Normal (1 / 1.3, 1 / 1.5; else 1). Games draw
// 2D pictures of the 3D scene (GoF2's sky) at this scale, so they keep their size on screen.
float ui_image_scale();

// Implemented once per game executable.
const GameInfo& game_info();
std::unique_ptr<Game> create_game();

} // namespace app
