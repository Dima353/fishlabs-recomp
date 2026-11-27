#include "app/messages.hpp"

#include "app/platform.hpp"
#include "app/settings.hpp"

#include <SDL.h>
#if FL_SWITCH
#include <switch.h>
#endif

#include <cctype>

namespace app {
namespace {

struct Text { const char* en; const char* ru; };

const Text kTexts[] = {
    /* NoJar */ {"%1: put your game JAR into %2 as %3",
                 "%1: положите JAR игры в %2 под именем %3"},
    /* ThisFolder */ {"this folder", "эту папку"},
    /* M3gJar */ {"%1: %2 is the JSR-184 (M3G) edition of the game. The port needs the Mascot Capsule "
                  "(micro3D) edition, for example the 240x320 Sony Ericsson build.",
                  "%1: %2 - версия игры на JSR-184 (M3G). Порту нужна версия на Mascot Capsule "
                  "(micro3D), например сборка 240x320 для Sony Ericsson."},
    /* OtherBuild */ {"%1 is another build of the game than the one this port was translated from "
                      "(version %2): its classes differ, so the game logic would not match. Use the JAR "
                      "the port was built from or rebuild the port from this one.",
                      "%1 - другая сборка игры, не та, из которой переведён этот порт (версия %2): классы "
                      "отличаются, логика игры не совпадёт. Возьмите JAR, из которого собран порт, или "
                      "пересоберите порт из этого."},
    /* RenameJar */ {"%1 is the game's JAR: rename it to %2.", "%1 - это JAR игры: переименуйте его в %2."},
    /* NoMidlet */ {"no MIDlet-1 in the JAR's manifest", "в манифесте JAR нет MIDlet-1"},
    /* GpuFailed */ {"%1: GPU setup failed", "%1: не удалось запустить графику"},
    /* PressPlusToExit */ {"Press + to exit.", "Нажмите +, чтобы выйти."},
};

void replace(std::string& s, const char* key, const std::string& value) {
    for (size_t at = s.find(key); at != std::string::npos; at = s.find(key, at + value.size()))
        s.replace(at, 2, value);
}

} // namespace

std::string msg(Msg id, const std::string& a, const std::string& b, const std::string& c) {
    const Text& t = kTexts[int(id)];
#if FL_SWITCH || FL_OWN_GPU
    // The text consoles of libnx, pspDebugScreen and libctru draw ASCII only.
    std::string s = t.en;
#else
    std::string s = settings::text(t.en, t.ru);
#endif
    replace(s, "%1", a);
    replace(s, "%2", b);
    replace(s, "%3", c);
    return s;
}

std::string system_language() {
    std::string code;
#if FL_SWITCH
    u64 lang = 0;
    SetLanguage sl;
    if (R_SUCCEEDED(setInitialize())) {
        if (R_SUCCEEDED(setGetSystemLanguage(&lang)) && R_SUCCEEDED(setMakeLanguage(lang, &sl)))
            code = sl == SetLanguage_RU ? "ru" : "en";
        setExit();
    }
#else
    if (SDL_Locale* l = SDL_GetPreferredLocales()) {
        if (l[0].language) code = l[0].language;
        SDL_free(l);
    }
#endif
    if (code.size() < 2) return "en";
    code = code.substr(0, 2);
    for (auto& c : code) c = char(std::tolower(static_cast<unsigned char>(c)));
    return code;
}

} // namespace app
