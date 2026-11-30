// RallyMaster Pro: the DiRT 3 HD mod (evrih) in the port: its sounds and its textures.
//
// The mod (DiRT3_HD_240x320noks60.jar, on the Nokia JSR-184 build) replaces all 20 sounds of
// data/sound/fx/wav/: the co-driver's calls in Russian (speech_*), collisions, the motor, thunder;
// 16-bit PCM mono 8 kHz in place of the game's 8-bit ones, under the same names. It also paints the
// track and sky atlases at 512x512; tools/make_rally_hd.py lays them out as the Mascot build's
// (textur01.png, textur02.png, skybox.png). CMake builds the sounds in from the player's JAR
// (FL_JAR_RALLY_HD, rally_hd.inc).
// - Sounds: the Sound section's "Co-driver voice" picks them. The game makes its players once (at
//   start); a switch while it runs gives each player's voice the other clip (Mixer::replace_clip).
// - Textures: not built in (0.9 MB in every program, PSP and 3DS included). They are a texture
//   pack, rally-hd-textures.zip (tools/package_release.py): the player unpacks it into the data
//   folder (<data>/textures/<name>.png, midp.cpp apply_pack); the Graphics option Texture packs
//   switches them on and off at once. A port/textures/<name>.png built in would still be taken.
#include "app/app.hpp"
#include "app/settings.hpp"
#include "audio/mixer.hpp"
#include "jrt/lib.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace {
struct RallyFile { const char* name; const unsigned char* data; size_t size; };
#include "rally_hd.inc"

bool have(const char* prefix) {
    for (const RallyFile* f = RALLY_HD_FILES; f->name; ++f)
        if (std::strncmp(f->name, prefix, std::strlen(prefix)) == 0) return true;
    return false;
}

bool g_bypass = false;   // reading the game's own sound (the switch below)
bool g_running = false;  // the game has read resources: its players may exist
bool mod_sounds() { return !g_bypass && have("data/sound/") && app::settings::get("rally_sounds") == "dirt3"; }

// The Co-driver voice option changed: every sound's clip, the other way round. The players the
// game made keep their voices; the voices play the other clip (decoded once, shared by the bytes).
void switch_sounds(const std::string& to) {
    for (const RallyFile* f = RALLY_HD_FILES; f->name; ++f) {
        if (std::strncmp(f->name, "data/sound/", 11) != 0) continue;
        std::vector<uint8_t> game;
        g_bypass = true;
        const bool ok = g_running && jrt::host().resource(f->name, game);
        g_bypass = false;
        if (!ok) continue;
        const auto original = jrt::media_clip(game);
        const auto mod = jrt::media_clip(std::vector<uint8_t>(f->data, f->data + f->size));
        if (!original || !mod) continue;
        if (to == "dirt3") audio::Mixer::get().replace_clip(original.get(), mod);
        else audio::Mixer::get().replace_clip(mod.get(), original);
    }
}
} // namespace

namespace app {

bool rally_resource_override(const std::string& name, std::vector<uint8_t>& out) {
    g_running = true;
    const bool sound = name.compare(0, 18, "data/sound/fx/wav/") == 0;
    if (sound ? !mod_sounds() : name.compare(0, 14, "port/textures/") != 0) return false;
    for (const RallyFile* f = RALLY_HD_FILES; f->name; ++f)
        if (name == f->name) {
            out.assign(f->data, f->data + f->size);
            return true;
        }
    return false;
}

void rally_register_options() {
    if (!have("data/sound/")) return;
    Option o{"rally_sounds", "Co-driver voice", "Голос штурмана",
             {{"original", "Original (English)", "Оригинал (английский)", ""},
              {"dirt3", "DiRT 3 HD (Russian)", "DiRT 3 HD (русский)", ""}},
             "dirt3", [](const std::string& v) { switch_sounds(v); }};
    o.section = "sound";
    settings::add(o);
}

} // namespace app
