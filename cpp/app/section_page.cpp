#include "app/section_page.hpp"

#include "app/settings.hpp"

#include <vector>

namespace app {
namespace {

int g_open = -1;

// The options of the open section, in registration order (the game's own first).
std::vector<Option*> rows() {
    std::vector<Option*> out;
    if (g_open < 0 || g_open >= kSectionCount) return out;
    for (auto& o : settings::options())
        if (o.section == kSections[g_open].id && !o.todo && !o.choices.empty()) out.push_back(&o);
    return out;
}

} // namespace

int section_open() { return g_open; }
void section_set(int k) { g_open = k >= 0 && k < kSectionCount ? k : -1; }
int section_rows() { return int(rows().size()); }

std::string section_title() {
    return g_open < 0 ? std::string() : settings::text(kSections[g_open].en, kSections[g_open].ru);
}

std::string section_row(int i) {
    const auto r = rows();
    if (i < 0 || i >= int(r.size())) return std::string();
    const Option& o = *r[size_t(i)];
    std::string value;
    const std::string& cur = settings::get(o.key);
    for (const auto& c : o.choices)
        if (c.id == cur) value = settings::text(c.en, c.ru);
    return settings::text(o.en, o.ru) + ": " + value;
}

bool section_row_enabled(int i) {
    const auto r = rows();
    if (i < 0 || i >= int(r.size())) return false;
    const Option& o = *r[size_t(i)];
    return o.choices.size() > 1 && (!o.enabled || o.enabled());
}

void section_step(int i, int dir) {
    if (!section_row_enabled(i)) return;
    const Option& o = *rows()[size_t(i)];
    const std::string cur = settings::get(o.key);
    const int n = int(o.choices.size());
    int at = 0;
    for (int k = 0; k < n; ++k) if (o.choices[size_t(k)].id == cur) at = k;
    at = ((at + dir) % n + n) % n;
    settings::set(o.key, o.choices[size_t(at)].id);
}

} // namespace app
