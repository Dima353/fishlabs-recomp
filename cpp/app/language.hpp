// Game languages: the texts of the game's JAR (English) and of the packs built into the port (the
// Russian translations, lang_packs.hpp). A JAR's languages are its data/lang/<folder>/ folders (or
// data/<name>.lang files), named by their content. The choice is a port setting ("language", always English and Russian); it applies
// at once (GameInfo::reload_texts).
#pragma once
#include "core/jar.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace app {

struct Language {
    std::string code;    // what the text is written in ("en", "ru"), detected from the text
    std::string folder;  // data/lang/<folder> or data/<folder>.lang in the JAR (GoF2: English in "ru")
    std::string path;    // the JAR
    const deep::Jar* jar = nullptr;
    std::shared_ptr<deep::Jar> owned;
};

// `primary`: the JAR the game runs from.
void languages_init(const std::string& primary_path, const deep::Jar& primary);
const std::vector<Language>& languages();
const Language* language();  // the chosen language's text; null when the game has no data/lang
// Where GameInfo::script_resources come from: Russian when there is one, else language().
const Language* script_language();
const Language* language(const std::string& code);
std::string language_name(const std::string& code);  // its own name, UTF-8 ("Русский")
// The language of a JAR's text (all its .lang files of one folder, concatenated) by script and
// accented letters; `folder` decides between Latin languages when it names one.
std::string detect_language(const std::string& text, const std::string& folder);

// Reads the first lookupswitch / tableswitch of method cls.name(desc) in a JAR's class file and
// resolves each case to the int constant its target pushes (bipush / sipush / iconst then return):
// small tables such as DEEP's character -> glyph map in ba.a(char). False if the shape differs.
bool switch_constants(const deep::Jar& jar, const std::string& cls, const std::string& name, const std::string& desc,
                      std::map<int, int>& out, int& def);

} // namespace app
