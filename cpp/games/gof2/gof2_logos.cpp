// Galaxy on Fire 2: the start logos (Main/f, games/gof2/hooks.txt).
// Main/f.a(I) shows fishlabs.png (0-3 s), abyss.png (3-6 s, the engine) and ocean.png (6-9 s),
// then opens the menu. The 1.0.3 JARs going around carry a cracker's abyss.png ("ABYSS CRACKED")
// and ocean.png ("Non connected Game"), both dated 1 May 2009, or 67-byte blanks in their place.
// Those logos are skipped: after the Fishlabs logo the menu comes at once. Untouched ones are shown.
#include "classes.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace {
bool replaced_logo(const char* name) {
    std::vector<uint8_t> b;
    if (!jrt::host().resource(name, b)) return true;  // missing: nothing to show either
    if (b.size() < 100) return true;                  // a blank in place of the logo
    uint64_t h = 0xcbf29ce484222325ULL;               // FNV-1a of the stored (scrambled) bytes
    for (uint8_t x : b) h = (h ^ x) * 0x100000001b3ULL;
    return h == 0x76d4ca85b0d0c6d6ULL    // abyss.png, 2521 bytes, "ABYSS CRACKED"
        || h == 0x1d2bce98a4f8f9afULL;   // ocean.png, 1740 bytes, "Non connected Game"
}
} // namespace

void jhook::j_Main_f__m_a__I_V(j_Main_f* self, int32_t p1) {
    static const bool skip_abyss = replaced_logo("data/interface/abyss.png");
    static const bool skip_ocean = replaced_logo("data/interface/ocean.png");
    if (self->f_a__I == 2 && skip_abyss) self->f_a__I = 3;
    if (self->f_a__I == 3 && skip_ocean) self->f_a__I = 4;  // 4: the menu
    self->m_a__I_V_orig(p1);
}
