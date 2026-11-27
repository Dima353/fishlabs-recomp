#include "app/settings.hpp"

#include "app/app.hpp"
#include "app/platform.hpp"
#include "core/file_io.hpp"

#include <cstdio>
#include <cstdlib>
#include <map>

namespace app {
namespace settings {
namespace {

struct State {
    std::map<std::string, std::string> values;  // everything in the file, known or not
    std::vector<Option> options;
    std::string ui_lang = "en";
    bool loaded = false;
};
State& st() { static State s; return s; }

std::string path() { return data_dir() + "settings.cfg"; }

void save() {
    const std::string p = path();
    std::string text = std::string("# ") + game_info().title + " port settings\nversion=" + std::to_string(kVersion) + "\n";
    for (const auto& kv : st().values) text += kv.first + "=" + kv.second + "\n";
    if (!deep::write_file_safely(p, text.data(), text.size())) std::fprintf(stderr, "settings: cannot write %s\n", p.c_str());
}

bool valid(const Option& o, const std::string& v) {
    for (const auto& c : o.choices) if (c.id == v) return true;
    return false;
}

} // namespace

std::string data_dir() {
    if (const char* d = std::getenv("FL_SAVE_DIR")) return std::string(d) + "/";
    return std::string(FL_DATA_ROOT) + (FL_CONSOLE && FL_DATA_SUBDIR ? fl_data_folder(game_info().id) + "/" : std::string());
}

void load() {
    State& s = st();
    if (s.loaded) return;
    s.loaded = true;
    FILE* f = std::fopen(path().c_str(), "rb");
    if (!f) f = std::fopen(deep::backup_path(path()).c_str(), "rb");  // a swap cut between its renames
    if (!f) return;
    char line[512];
    int version = 0;
    while (std::fgets(line, sizeof line, f)) {
        std::string l(line);
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.empty() || l[0] == '#') continue;
        const size_t eq = l.find('=');
        if (eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        if (k == "version") version = std::atoi(v.c_str());
        else s.values[k] = v;
    }
    std::fclose(f);
    if (version > kVersion) std::fprintf(stderr, "settings: file version %d is newer than %d\n", version, kVersion);
}

void add(Option o) {
    load();
    State& s = st();
    if (o.current) {  // a game's own option: the game holds and saves its value
        bool replaced = false;
        for (auto& e : s.options) if (e.key == o.key) { e = o; replaced = true; }
        if (!replaced) s.options.push_back(o);
        s.values.erase(o.key);
        return;
    }
    auto it = s.values.find(o.key);
    std::string v = it != s.values.end() && valid(o, it->second) ? it->second : o.def;
    bool replaced = false;
    for (auto& e : s.options) if (e.key == o.key) { e = o; replaced = true; }
    if (!replaced) s.options.push_back(o);
    if (!o.key.empty() && !o.todo) s.values[o.key] = v;
    if (o.apply) o.apply(v);
}

const std::string& get(const std::string& key) {
    static const std::string none;
    for (const auto& o : st().options)
        if (o.key == key && o.current) {
            static std::string value;  // read now from the game (main thread)
            value = o.current();
            return value;
        }
    auto it = st().values.find(key);
    return it == st().values.end() ? none : it->second;
}

void set(const std::string& key, const std::string& value) {
    State& s = st();
    for (auto& o : s.options)
        if (o.key == key && o.current) {
            if (o.apply && o.current() != value) o.apply(value);
            return;
        }
    if (s.values[key] == value) return;
    s.values[key] = value;
    for (auto& o : s.options) if (o.key == key && o.apply) o.apply(value);
    save();
}

std::vector<Option>& options() { return st().options; }
const std::string& ui_lang() { return st().ui_lang; }
void set_ui_lang(const std::string& code) { st().ui_lang = code; }

} // namespace settings
} // namespace app
