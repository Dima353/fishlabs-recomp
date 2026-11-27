// The port's own messages (not the game's texts) in every language the port speaks: English and
// Russian. The language is the game's (app::settings::ui_lang, set from the chosen game language),
// before a JAR is found the system's (system_language()). Option labels in the port menu carry their
// own en / ru pairs (settings.hpp). Adding a language: a column here and in settings::text.
#pragma once
#include <string>

namespace app {

enum class Msg {
    NoJar,          // %1: game title, %2: folder, %3: the JAR's file name
    ThisFolder,     // the folder when the working folder is meant
    M3gJar,         // %1: game title, %2: JAR file
    OtherBuild,     // %1: JAR file, %2: the MIDlet-Version the port was built from
    RenameJar,      // %1: the game's JAR under another name, %2: the name the port looks for
    NoMidlet,       // the manifest names no MIDlet
    GpuFailed,      // %1: game title
    PressPlusToExit,
};

// The message in the current language with %1 / %2 / %3 replaced. Consoles whose text screen has no
// Cyrillic (Switch, PSP, 3DS) always get English.
std::string msg(Msg id, const std::string& a = std::string(), const std::string& b = std::string(),
                const std::string& c = std::string());

// The system's language as a two-letter code ("ru", "en", ...), "en" when unknown.
std::string system_language();

} // namespace app
