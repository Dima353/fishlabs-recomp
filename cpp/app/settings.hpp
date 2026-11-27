// Port settings: a small versioned text file in the data folder (settings.cfg), one `key=value` per
// line, written at once whenever a value changes. Every option is registered here by the part of the
// port that owns it and shows up in the port menu (port_menu.hpp) in registration order.
//
// The front end's options are registered in port_options.cpp. Adding one:
//     app::settings::add({"rumble", "Vibration", "Вибрация",
//                         {{"on", "On", "Вкл"}, {"off", "Off", "Выкл"}}, "on",
//                         [](const std::string& v) { rumble_enabled = v == "on"; }});
// `apply` runs once at registration with the saved value (or the default) and again on every change.
// Read a value anywhere with app::settings::get("rumble"). Keys never change meaning: when the
// meaning of a value changes, use a new key. Unknown keys in the file are kept.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace app {

struct Choice {
    std::string id;      // stored in the file
    std::string en, ru;  // labels (UTF-8); empty ru: the English one
    std::string lang;    // non-empty: draw the label with this language's font (language names)
};

struct Option {
    std::string key;
    std::string en, ru;  // label
    std::vector<Choice> choices;
    std::string def;     // default choice id
    std::function<void(const std::string&)> apply;
    bool next_launch = false;  // the change takes effect the next time the game starts
    bool todo = false;         // placeholder: shown greyed out, not selectable
    // Null or true: can be changed now. False: shown greyed out (another option overrides it).
    std::function<bool()> enabled;
    // Shown in the menu's note line while the option is selected (the menu's language).
    std::string help_en, help_ru;
    // The menu section (kSections): the port menu groups its options under these headings and the
    // games' own Options pages open one of them.
    std::string section;
    // A game's own option (its Options page, moved into a section): the value is read from the game
    // with `current` and `apply` changes it through the game's own code, which also saves it in the
    // game's record store. Not kept in settings.cfg, not applied at registration.
    std::function<std::string()> current;
};

// The port menu's sections, in order: id, English and Russian heading.
struct Section { const char* id; const char* en; const char* ru; };
constexpr Section kSections[] = {
    {"sound", "Sound", "Звук"},
    {"controls", "Controls", "Управление"},
    {"graphics", "Graphics", "Графика"},
    {"screen", "Screen", "Экран"},
};
constexpr int kSectionCount = int(sizeof kSections / sizeof kSections[0]);

namespace settings {

constexpr int kVersion = 1;

// The folder for saves and settings: <data root>/<game id>/ on consoles, the working folder on PC,
// FL_SAVE_DIR when set. Ends with '/' (or is empty).
std::string data_dir();

void load();                       // reads <data_dir>/settings.cfg (once, before options are added)
void add(Option option);           // registers (a later add with the same key replaces it) and applies
const std::string& get(const std::string& key);  // the current choice id ("" when unknown)
void set(const std::string& key, const std::string& value);  // applies and saves
std::vector<Option>& options();

// The language of the port's own texts: "ru" or "en" (the language the game runs in).
const std::string& ui_lang();
void set_ui_lang(const std::string& code);
inline const std::string& text(const std::string& en, const std::string& ru) {
    return ui_lang() == "ru" && !ru.empty() ? ru : en;
}

} // namespace settings
} // namespace app
