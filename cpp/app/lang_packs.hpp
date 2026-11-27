// Language packs built into a game's executable (cpp/CMakeLists.txt, fl_lang_packs): the Russian
// texts kept in cpp/lang/<id>/ at their paths inside the JAR. No Russian J2ME edition was released
// officially: all three are fan translations (GoF1's re-indexed from the fan translation of a later
// Symbian build, tools/make_gof1_ru.py). The game itself runs from the player's English JAR.
#pragma once
#include "core/jar.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace app {

struct LangPackFile {
    int pack;  // the source JAR (one in-memory JAR per source); -1 ends the table
    const char* name;
    const unsigned char* data;
    size_t size;
};

// One in-memory JAR per source (GameInfo::language_packs).
inline void add_lang_packs(const LangPackFile* files, std::vector<std::shared_ptr<deep::Jar>>& out) {
    std::vector<std::shared_ptr<deep::Jar>> jars;
    for (const LangPackFile* f = files; f->pack >= 0; ++f) {
        while (int(jars.size()) <= f->pack) jars.push_back(std::make_shared<deep::Jar>());
        jars[size_t(f->pack)]->add(f->name, f->data, f->size);
    }
    for (auto& j : jars) out.push_back(j);
}

} // namespace app
