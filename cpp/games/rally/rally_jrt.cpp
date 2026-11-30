// RallyMaster Pro 1.0.1, the full 240x320 release (18 track layouts, Russian text, no "Connected"
// online module): the original classes translated by tools/j2cpp from the player's JAR, on the
// jrt runtime. docs/rally/README.md.
#include "app/lang_packs.hpp"
#include "app/language.hpp"
#include "app/midlet_game.hpp"
#include "classes.hpp"
#if FL_LANG_PACKS
#include "lang_packs.inc"
#endif

namespace jrt { void register_game_classes(); extern const unsigned long long game_class_signature; extern const char game_build_version[]; }
namespace jrt { extern int g_yield_sleeps_upto; }  // lang.cpp: Thread.sleep

namespace {
// cf.a(int) reads /data/<folder>.lang by bg.v: 0 de, 1 gb, 2 es, 3 fr, 4 it, 5 cz, 6 ru, 7 pl, 8 pt.
// The full release sets bg.v = 6; its JAR has ru.lang only. English (gb.lang) is the language
// pack built from the Connected release (CMake, FL_JAR_RALLY_EN).
const char* const LANG_FOLDERS[] = {"de", "gb", "es", "fr", "it", "cz", "ru", "pl", "pt"};
int lang_index(int fallback) {
    const app::Language* l = app::language();
    if (!l) return fallback;
    for (int i = 0; i < int(sizeof LANG_FOLDERS / sizeof LANG_FOLDERS[0]); ++i)
        if (l->folder == LANG_FOLDERS[i]) return i;
    return fallback;
}
} // namespace

// bg.<clinit>: v = 6 (Russian); the chosen language's index before dn.a() loads the texts.
void jhook::j_bg__clinit() { j_bg::f_v__I = lang_index(j_bg::f_v__I); }

namespace app {

extern const Controls RALLY_CONTROLS;      // rally_controls.cpp
void rally_canvas_changed(int w, int h);  // rally_widescreen.cpp
bool rally_resource_override(const std::string& name, std::vector<uint8_t>& out);  // rally_sounds.cpp
void rally_register_options();            // rally_sounds.cpp

// The texts come from the chosen language's JAR (the game's own: ru.lang; the pack: gb.lang). The
// font stays the full release's font_small_ru.png, Latin and Cyrillic.
static const char* const RALLY_LANG_RESOURCES[] = {"data/gb.lang", "data/ru.lang", nullptr};

static void rally_language_packs(std::vector<std::shared_ptr<deep::Jar>>& out) {
#if FL_LANG_PACKS
    add_lang_packs(LANG_PACK_FILES, out);
#else
    (void)out;
#endif
}

// The Language option changed: cf.a(index) reads every text again from the chosen JAR.
void rally_retranslate(const std::vector<std::u16string>& before, const std::vector<std::u16string>& after);  // rally_options.cpp

static std::vector<std::u16string> rally_texts() {
    std::vector<std::u16string> out;
    if (j_cf::f_a__ALString)
        for (const auto& s : jrt::array<jobj>(j_cf::f_a__ALString)->v) out.push_back(s ? jrt::str(s) : std::u16string());
    return out;
}
static void rally_reload_texts() {
    const std::vector<std::u16string> before = rally_texts();
    j_bg::f_v__I = lang_index(j_bg::f_v__I);
    if (auto* text = static_cast<j_cf*>(j_bg::f_a__Lcf.get())) text->m_a__I_V(j_bg::f_v__I);
    rally_retranslate(before, rally_texts());  // the menus already built
}

const GameInfo& game_info() {
    // dn (the GameCanvas) takes its size from getWidth / getHeight; the 2D art is the 240x320 set
    // (data/interface/interface240/). Menus, HUD and camera follow the canvas, so by default it
    // fills a landscape screen (Screen = Portrait or FL_PORTRAIT=1: the phone's 240x320).
    static const GameInfo info = [] {
        GameInfo i{"rally", "Rally Master Pro", "MainMIDlet", 240, 320, &RALLY_CONTROLS, true, RALLY_LANG_RESOURCES, nullptr,
                   &rally_language_packs};
        i.reload_texts = &rally_reload_texts;
        i.resource_override = &rally_resource_override;
        i.register_options = &rally_register_options;
        i.canvas_changed = &rally_canvas_changed;
        i.class_signature = jrt::game_class_signature;
        i.build_version = jrt::game_build_version;
        i.jar_name = "rally_master_pro.jar";
        i.haze_default = false;  // open air: the haze's sky picture cost 40 % of the race's 3D time
        // Two releases look alike (the "Connected" one has 2 of the 18 track layouts) and the 176 /
        // 128 builds have other classes: say which file.
        i.jar_hint_en = "Needed: the full 240x320 release of RallyMaster Pro 1.0.1, Rally240x320.jar "
                        "(1 184 624 bytes, Russian text, 18 tracks), not the \"Connected\" one.";
        i.jar_hint_ru = "Нужна полная версия RallyMaster Pro 1.0.1 для 240x320, Rally240x320.jar "
                        "(1 184 624 байт, русский текст, 18 трасс), не версия \"Connected\".";
        return i;
    }();
    return info;
}

std::unique_ptr<Game> create_game() {
    // The game loop's Thread.sleep(2) takes 0.5 ms (lang.cpp): the race steps by the clock.
    jrt::g_yield_sleeps_upto = 2;
    return create_midlet_game(&jrt::register_game_classes);
}

} // namespace app
