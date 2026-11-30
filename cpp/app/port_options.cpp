// The port menu's options (settings.hpp), by section: Sound, Controls, Graphics, Screen (the games'
// own options come first in their sections: GameInfo::register_options). Every one applies at
// once, while the game runs (the menu pauses the game, so `apply` may touch its objects).
#include "app/port_options.hpp"

#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/platform.hpp"
#include "app/rumble.hpp"
#include "app/settings.hpp"
#include "app/steer.hpp"
#if FL_VITA
#include "app/touch_vita.hpp"
#endif
#include "audio/mixer.hpp"
#include "jrt/lib.hpp"
#include "micro3d/graphics3d.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace app {
namespace {

std::atomic<int> g_fps{0}, g_fps_serial{0}, g_canvas_serial{0};
std::atomic<bool> g_packs_changed{false};
float g_draw = 1.0f;
void (*g_draw_hook)() = nullptr;

std::vector<Choice> on_off() { return {{"on", "On", "Вкл", ""}, {"off", "Off", "Выкл", ""}}; }
bool on(const std::string& key) { return settings::get(key) != "off"; }  // unset: the default (on)

// The haze option's key: a game whose haze is off by default (GameInfo::haze_default) has its own,
// as settings.cfg keeps every value, defaults too: an old file's haze=on would stay.
const char* haze_key() { return game_info().haze_default ? "haze" : "haze_open_air"; }

// Graphics flags from the options: the original look turns every enhancement off.
void apply_graphics() {
    using G = m3d::Graphics3D;
    const bool packs = G::hd_textures;
    if (settings::get("look") == "original") {
        G::set_enhanced(false);
    } else {
        G::filter_textures = on("filter");
        // The PSP and 3DS renderers have no haze (gu_backend / c3d_backend draw no fog): the option is
        // not offered there and the frame carries none.
        G::depth_fog = !FL_OWN_GPU && on(haze_key());
        G::hd_textures = on("textures");
        // The window is made with 4x samples; the option switches them on and off (main.cpp).
        G::msaa_samples = settings::get("msaa") == "off" ? 0 : 4;
    }
    // Textures made so far follow on the main thread, with the game held (main.cpp).
    if (packs != G::hd_textures) g_packs_changed = true;
}
bool enhanced() { return settings::get("look") != "original"; }

Option in(const char* section, Option o) {
    o.section = section;
    return o;
}

} // namespace

int frame_rate() { return g_fps.load(); }
int frame_rate_serial() { return g_fps_serial.load(); }
int canvas_serial() { return g_canvas_serial.load(); }
bool take_texture_packs_change() { return g_packs_changed.exchange(false); }
float draw_distance() { return g_draw; }
void set_draw_distance_hook(void (*hook)()) { g_draw_hook = hook; }

void register_port_options() {
    const GameInfo& info = game_info();
    // ---- sound: the mixer's volumes over the game's own levels
    std::vector<Choice> volume;
    for (int v = 0; v <= 100; v += 10) volume.push_back({std::to_string(v), std::to_string(v) + "%", "", ""});
    settings::add(in("sound", {"music", "Music volume", "Громкость музыки", volume, "100",
                               [](const std::string& v) { audio::Mixer::get().set_music_gain(float(std::atoi(v.c_str())) / 100.0f); }}));
    settings::add(in("sound", {"effects", "Effects volume", "Громкость эффектов", volume, "100",
                               [](const std::string& v) { audio::Mixer::get().set_effects_gain(float(std::atoi(v.c_str())) / 100.0f); }}));
    // Vibration is the game's own option (Controls); the port's switch on top of it stays on, but a
    // settings.cfg of an older port that turned it off is still obeyed.
    set_rumble_enabled(settings::get("rumble") != "off");
    // ---- controls: vibration strength, after the game's Vibration. Changing it, or switching the
    // game's Vibration on, plays a short buzz at the chosen strength (not at start-up).
    {
        static bool ready = false;
        Option o{"rumble_strength", "Vibration strength", "Сила вибрации",
                 {{"off", "Off", "Выкл", ""}, {"1", "Weak", "Слабая", ""}, {"2", "Medium", "Средняя", ""}, {"3", "Strong", "Сильная", ""}},
                 "2", [](const std::string& v) {
                     set_rumble_strength(v == "off" ? 0 : std::atoi(v.c_str()));
                     if (ready) rumble_test();
                 }};
        o.enabled = [] { return settings::get("game_vibration") != "off"; };
        o.help_en = "HD Rumble / pad motors; Strong is the old level";
        o.help_ru = "HD Rumble / моторы геймпада; Сильная - прежний уровень";
        settings::add(in("controls", o));
        ready = true;
        for (auto& g : settings::options())
            if (g.key == "game_vibration" && g.apply) {
                auto game_apply = g.apply;
                g.apply = [game_apply](const std::string& v) {
                    game_apply(v);
                    if (v == "on") rumble_test();
                };
            }
    }
    // Analog steering: stick / mouse sensitivity, or Off for the original on / off feel (steer.cpp).
    register_steer_option();
#if FL_VITA
    register_touch_option();  // the rear / front panel as L2 / R2 / L3 / R3 (touch_vita.cpp)
#endif
    // ---- graphics
    settings::add(in("graphics", {"look", "Graphics", "Графика",
                                  {{"enhanced", "Enhanced", "Улучшенная", ""}, {"original", "Original", "Оригинал", ""}}, "enhanced",
                                  [](const std::string&) { apply_graphics(); }}));
    {
        Option o{"filter", "Texture filtering", "Фильтрация текстур", on_off(), "on", [](const std::string&) { apply_graphics(); }};
        o.enabled = enhanced;
        settings::add(in("graphics", o));
    }
#if !FL_OWN_GPU
    {
        Option o{haze_key(), "Depth haze", "Дымка глубины", on_off(), info.haze_default ? "on" : "off", [](const std::string&) { apply_graphics(); }};
        o.enabled = enhanced;
        o.help_en = "Distant 3D fades into the water / space";
        o.help_ru = "Дальнее 3D тает в воде / космосе";
        settings::add(in("graphics", o));
    }
#endif
    {
        Option o{"textures", "Texture packs", "Пакеты текстур", on_off(), "on", [](const std::string&) { apply_graphics(); }};
        o.enabled = enhanced;
        o.help_en = "Pictures from the textures folder";
        o.help_ru = "Картинки из папки textures";
        settings::add(in("graphics", o));
    }
#if !FL_OWN_GPU
    {
        // On / off only: the window keeps its 4x buffer, so the switch needs no new one.
        Option o{"msaa", "Antialiasing", "Антиалиасинг", {{"off", "Off", "Выкл", ""}, {"4", "4x", "", ""}}, "4",
                 [](const std::string&) { apply_graphics(); }};
        o.enabled = enhanced;
        settings::add(in("graphics", o));
    }
#endif
    // Draw distance: the far plane (and the games' culling by it) times this. The games' camera
    // hooks read it; set_draw_distance_hook re-applies it to the camera already set up.
    {
        Option o{"draw", "Draw distance", "Дальность",
                 {{"1", "Original", "Оригинал", ""}, {"1.5", "x1.5", "", ""}, {"2", "x2", "", ""}, {"3", "x3", "", ""}}, "1",
                 [](const std::string& v) {
                     g_draw = float(std::atof(v.c_str()));
                     if (!(g_draw >= 1.0f)) g_draw = 1.0f;
                     if (g_draw_hook) g_draw_hook();
                 }};
        settings::add(in("graphics", o));
    }
    // ---- screen
    {
        // Widescreen games fill a landscape screen; the others keep the phone's portrait canvas.
        // The canvas follows at once (canvas_serial, main.cpp): the games take every size from it.
        Option o{"widescreen", "Screen", "Экран", {}, "wide", [](const std::string&) { ++g_canvas_serial; }};
        if (info.widescreen) o.choices = {{"wide", "Widescreen", "Широкий", ""}, {"portrait", "Portrait", "Портрет", ""}};
        else o.choices = {{"wide", "Portrait (game)", "Портрет (игра)", ""}};
        settings::add(in("screen", o));
    }
    if (info.widescreen) {
        // Interface size: a smaller landscape canvas (main.cpp landscape_canvas), so menus, HUD and
        // font are drawn 30 / 50 % larger; 3D keeps the screen's resolution.
        Option o{"ui_size", "Interface", "Интерфейс",
                 {{"1", "Normal", "Обычный", ""}, {"1.3", "Medium (+30%)", "Средний (+30%)", ""},
                  {"1.5", "Large (+50%)", "Большой (+50%)", ""}}, "1",
                 [](const std::string&) { ++g_canvas_serial; }};
        o.help_en = "Larger menus and text on big screens";
        o.help_ru = "Крупнее меню и текст на больших экранах";
        settings::add(in("screen", o));
    }
    {
        // Integer scale when at least 2x fits, else the largest fit; "fit" always fills.
        // FL_SCALE=fit gives the default (checks).
        const char* env = std::getenv("FL_SCALE");
        Option o{"scale", "Scale", "Масштаб",
                 {{"integer", "Pixel-exact", "Целый", ""}, {"fit", "Fit screen", "По экрану", ""}},
                 env && std::strcmp(env, "fit") == 0 ? "fit" : "integer", nullptr};
        o.help_en = "Pixel-exact: whole multiples, sharp font";
        o.help_ru = "Целый: кратное увеличение, чёткий шрифт";
        settings::add(in("screen", o));
    }
    {
        // docs/deep/TIMING.md: the screen's rate (60, 72 at 144 Hz); 20 is about a phone's.
        Option o{"fps", "Frame rate", "Частота кадров",
                 {{"screen", "60 (smooth)", "60 (плавно)", ""}, {"30", "30", "", ""}, {"20", "20 (as phone)", "20 (как телефон)", ""}},
                 "screen", [](const std::string& v) {
                     g_fps = v == "screen" ? 0 : std::atoi(v.c_str());
                     ++g_fps_serial;
                 }};
        settings::add(in("screen", o));
    }
    // Button icons follow the device last used (hints.hpp); FL_BUTTONS still fixes them for checks.
}

} // namespace app
