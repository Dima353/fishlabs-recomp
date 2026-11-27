#include "app/language.hpp"
#include "app/app.hpp"

#include "app/messages.hpp"
#include "core/classfile.hpp"
#include "app/settings.hpp"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <set>

namespace app {
namespace {

std::vector<Language> g_langs;
const Language* g_current = nullptr;

// A JAR's languages: its data/lang/<folder>/ folders (DEEP, GoF2) or data/<name>.lang files (GoF1),
// each named by what its text is written in, not by the folder: GoF2's English text sits in
// data/lang/ru. Returns (folder or file stem, language code) pairs.
std::vector<std::pair<std::string, std::string>> codes_of(const deep::Jar& jar) {
    std::map<std::string, std::vector<std::string>> files;  // folder -> its .lang files
    for (const auto& n : jar.names()) {
        if (n.size() < 6 || n.compare(n.size() - 5, 5, ".lang") != 0 || n.compare(0, 5, "data/") != 0) continue;
        if (n.compare(0, 10, "data/lang/") == 0) {
            const size_t slash = n.find('/', 10);
            if (slash != std::string::npos && slash > 10) files[n.substr(10, slash - 10)].push_back(n);
        } else if (n.find('/', 5) == std::string::npos) {
            files[n.substr(5, n.size() - 10)].push_back(n);
        }
    }
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& f : files) {
        std::string text;
        for (const auto& n : f.second) {
            deep::Bytes b;
            if (jar.read(n, b)) text.append(b.begin(), b.end());
        }
        out.emplace_back(f.first, detect_language(text, f.first));
    }
    return out;
}

uint32_t u2(const uint8_t* p) { return uint32_t(p[0]) << 8 | p[1]; }
uint32_t u4(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

} // namespace

std::string detect_language(const std::string& text, const std::string& folder) {
    // Letters by script: Cyrillic from UTF-8 lead bytes D0 / D1, Latin from ASCII.
    size_t cyr = 0, lat = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if ((c == 0xD0 || c == 0xD1) && i + 1 < text.size() && (static_cast<unsigned char>(text[i + 1]) & 0xC0) == 0x80) ++cyr;
        else if ((c | 0x20) >= 'a' && (c | 0x20) <= 'z') ++lat;
    }
    if (cyr * 4 > lat) return folder == "uk" || folder == "be" || folder == "bg" || folder == "sr" ? folder : "ru";
    // Latin text: the folder when it names a Latin-script language, else by its accented letters.
    if (folder == "gb" || folder == "us") return "en";  // GoF1: data/gb.lang
    static const char* const latin[] = {"en", "de", "es", "fr", "it", "cz", "cs", "pl", "pt", "nl", "sv", "da", "no", "fi", "tr", "hu"};
    for (const char* l : latin) if (folder == l) return folder;
    // A language's own letters, counted: a few names or a language menu ("Deutsch", "Español") in
    // English text must not decide, so they have to make up a share of the letters.
    auto count = [&](std::initializer_list<const char*> letters) {
        size_t n = 0;
        for (const char* l : letters)
            for (size_t at = text.find(l); at != std::string::npos; at = text.find(l, at + 1)) ++n;
        return n;
    };
    const struct { const char* code; size_t n; } scores[] = {
        {"de", count({"ß", "ä", "ö", "ü"})}, {"pl", count({"ł", "ą", "ę", "ś", "ż"})},
        {"cz", count({"ř", "ě", "ů", "š", "č"})}, {"es", count({"ñ", "¿", "¡", "ó", "í"})},
        {"pt", count({"ã", "õ", "ç"})}, {"fr", count({"é", "è", "ê", "à"})}, {"it", count({"ò", "ì", "à", "è"})},
    };
    const char* best = "en";  // GoF2's English data/lang/ru
    size_t best_n = lat / 200;  // at least 0.5 % of the letters
    for (const auto& s : scores) if (s.n > best_n) { best = s.code; best_n = s.n; }
    return best;
}

void languages_init(const std::string& primary_path, const deep::Jar& primary) {
    g_langs.clear();
    const auto own = codes_of(primary);
    for (const auto& c : own) if (!language(c.second)) g_langs.push_back({c.second, c.first, primary_path, &primary, nullptr});
    if (const auto packs = game_info().language_packs) {
        std::vector<std::shared_ptr<deep::Jar>> jars;
        packs(jars);
        for (const auto& jar : jars)
            for (const auto& c : codes_of(*jar))
                if (!language(c.second)) g_langs.push_back({c.second, c.first, "(built in)", jar.get(), jar});
    }
    // English first, then the others by code.
    std::stable_sort(g_langs.begin(), g_langs.end(), [](const Language& a, const Language& b) {
        return (a.code == "en") != (b.code == "en") ? a.code == "en" : a.code < b.code;
    });
    // The option always offers English and Russian, whatever the JARs hold: a language without
    // the game's text there still switches the port's own (the game keeps the text it has).
    Option o;
    o.key = "language";
    o.en = "Language";
    o.ru = "Язык";
    o.section = "screen";
    for (const char* code : {"en", "ru"}) o.choices.push_back({code, language_name(code), "", code});
    for (const auto& l : g_langs)
        if (l.code != "en" && l.code != "ru") o.choices.push_back({l.code, language_name(l.code), "", l.code});
    // Default: the system's language when the game has its text, else the language of the JAR the
    // game runs from.
    o.def = !own.empty() ? own[0].second : g_langs.empty() ? "en" : g_langs[0].code;
    if (o.def != "en" && o.def != "ru" && !language(o.def)) o.def = "en";
    if (language(system_language())) o.def = system_language();
    else if (g_langs.empty() && system_language() == "ru") o.def = "ru";
    // Applies at once: the game reads its texts again from the chosen language's JAR.
    o.apply = [](const std::string& code) {
        const Language* before = g_current;
        g_current = language(code);
        if (!g_current) g_current = language("en");
        if (!g_current && !g_langs.empty()) g_current = &g_langs[0];
        settings::set_ui_lang(code == "ru" ? "ru" : "en");
        if (g_current) std::printf("language: %s (game text %s from %s)\n", code.c_str(), g_current->code.c_str(), g_current->path.c_str());
        if (g_current != before && before && game_info().reload_texts) game_info().reload_texts();
    };
    settings::add(o);
    std::printf("language: %d with the game's text\n", int(g_langs.size()));
}

const std::vector<Language>& languages() { return g_langs; }
const Language* language() { return g_current; }
const Language* script_language() {
    const Language* ru = language("ru");
    return ru ? ru : g_current;
}
const Language* language(const std::string& code) {
    for (const auto& l : g_langs) if (l.code == code) return &l;
    return nullptr;
}

std::string language_name(const std::string& code) {
    static const char* const names[][2] = {
        {"en", "English"}, {"ru", "Русский"}, {"de", "Deutsch"}, {"es", "Español"}, {"fr", "Français"},
        {"it", "Italiano"}, {"cz", "Čeština"}, {"pl", "Polski"}, {"pt", "Português"},
    };
    for (const auto& n : names) if (code == n[0]) return n[1];
    return code;
}

bool switch_constants(const deep::Jar& jar, const std::string& cls, const std::string& name, const std::string& desc,
                      std::map<int, int>& out, int& def) {
    deep::Bytes b;
    std::vector<deep::ClassMember> members;
    if (!jar.read(cls + ".class", b) || !deep::parse_class(b, members)) return false;  // bounds-checked reader
    const uint8_t* code = nullptr;
    uint32_t code_len = 0;
    for (const auto& m : members)
        if (m.method && m.code && m.name == name && m.desc == desc) { code = m.code; code_len = m.code_len; break; }
    if (!code) return false;
    // The first switch, found by walking the leading loads (iload / aload forms).
    uint32_t pc = 0;
    while (pc < code_len && ((code[pc] >= 0x1a && code[pc] <= 0x2d) || code[pc] == 0x15)) pc += code[pc] == 0x15 ? 2 : 1;
    if (pc >= code_len || (code[pc] != 0xab && code[pc] != 0xaa)) return false;
    const uint32_t sw = pc;
    uint32_t q = (pc + 4) & ~3u;
    // Every operand word and branch target is checked against the method's code.
    auto word = [&](uint32_t at, uint32_t& v) {
        if (at > code_len || code_len - at < 4) return false;
        v = u4(code + at);
        return true;
    };
    auto value_at = [&](uint32_t t, int& v) {
        if (t >= code_len) return false;
        const uint8_t op = code[t];
        if (op >= 0x02 && op <= 0x08) { v = int(op) - 3; return true; }
        if (op == 0x10 && t + 1 < code_len) { v = int8_t(code[t + 1]); return true; }
        if (op == 0x11 && t + 2 < code_len) { v = int16_t(u2(code + t + 1)); return true; }
        return false;
    };
    uint32_t dflt;
    if (!word(q, dflt)) return false;
    if (!value_at(sw + dflt, def)) def = 0;
    if (code[sw] == 0xab) {
        uint32_t n;
        if (!word(q + 4, n)) return false;
        q += 8;
        uint32_t key, off;
        for (uint32_t i = 0; i < n && word(q, key) && word(q + 4, off); ++i, q += 8) {
            int v;
            if (value_at(sw + off, v)) out[int(int32_t(key))] = v;
        }
    } else {
        uint32_t lo, hi;
        if (!word(q + 4, lo) || !word(q + 8, hi)) return false;
        q += 12;
        uint32_t off;
        for (int64_t k = int32_t(lo); k <= int32_t(hi) && word(q, off); ++k, q += 4) {
            int v;
            if (value_at(sw + off, v)) out[int(k)] = v;
        }
    }
    return !out.empty();
}

} // namespace app
