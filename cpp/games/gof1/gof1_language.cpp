// Galaxy on Fire 1: the Russian language pack and the Cyrillic letters of the game's font
// (docs/gof1/LANGUAGE.md).
//
// Every GoF1 build is English (data/gb.lang). The Russian text is the fan translation (ru.lang) of a
// later Symbian build, re-indexed to this build's gb.lang by tools/make_gof1_ru.py into cpp/lang/gof1/data/gb.lang
// (kept in the source tree); CMake builds it in when the file exists (lang_packs.hpp).
//
// The font (av): 16 x 10 cells of 16 pixels in font700_eu.png (blue) and font700_eu_1.png
// (yellow), glyph = character - 32, widths in the static byte[160] av.a. av.a(String) maps the
// accented letters it knows to 128..191 and drops every other character above 127, so Cyrillic
// text came out empty. Hooks:
//   av.a()V                  after the original loads the font: both images get five more rows of
//                            cells with the 66 Cyrillic letters, the width table 66 more entries;
//   av.a(String)String       Cyrillic letters become characters 192..257 (glyphs 160..225), the
//                            rest goes through the original; dashes become '-', '…' "...".
// The letters are drawn in the font's own style: 5 x 7 capitals on cell rows 3..9, lower case on
// rows 5..9, a descender on row 10, accents on row 1, each row in the colour the original glyphs
// use on it (taken from the image). Letters that look like Latin ones copy those cells.
#include "app/app.hpp"
#include "app/lang_packs.hpp"
#include "app/port_menu.hpp"
#include "classes.hpp"

#include <map>
#include <memory>
#include <vector>

#if FL_LANG_PACKS
#include "lang_packs.inc"
#endif

namespace {

constexpr int FIRST = 160;    // glyph index of the first Cyrillic letter
constexpr int COUNT = 66;     // А..я, Ё, ё
constexpr int CODE0 = 192;    // its character after av.a(String): glyph + 32

// Glyph of a Cyrillic character: 0..63 for А..я, 64 Ё, 65 ё; -1 otherwise.
int cyr_index(char16_t c) {
    if (c >= 0x410 && c <= 0x44F) return c - 0x410;
    if (c == 0x401) return 64;
    if (c == 0x451) return 65;
    return -1;
}

// A letter: a Latin glyph to copy (its character), or rows of pixels from cell row `top`.
struct Glyph {
    char copy;
    int top;
    const char* rows[10];
};

// А..Я, а..я, Ё, ё (cyr_index order).
const Glyph GLYPHS[COUNT] = {
    {'A'}, {0, 3, {"#####", "#....", "#....", "####.", "#...#", "#...#", "####."}}, {'B'},
    {0, 3, {"#####", "#....", "#....", "#....", "#....", "#....", "#...."}},
    {0, 3, {".###.", ".#.#.", ".#.#.", ".#.#.", ".#.#.", ".#.#.", "#####", "#...#"}},
    {'E'}, {0, 3, {"#.#.#", "#.#.#", ".###.", "..#..", ".###.", "#.#.#", "#.#.#"}},
    {0, 3, {".###.", "#...#", "....#", "..##.", "....#", "#...#", ".###."}},
    {0, 3, {"#...#", "#...#", "#..##", "#.#.#", "##..#", "#...#", "#...#"}},
    {0, 1, {".###.", ".....", "#...#", "#...#", "#...#", "#..##", "#.#.#", "##..#", "#...#"}},  // Й: accent on row 1
    {'K'}, {0, 3, {"..###", ".#..#", ".#..#", ".#..#", ".#..#", ".#..#", "#...#"}}, {'M'}, {'H'}, {'O'},
    {0, 3, {"#####", "#...#", "#...#", "#...#", "#...#", "#...#", "#...#"}}, {'P'}, {'C'}, {'T'},
    {0, 3, {"#...#", "#...#", "#...#", ".####", "....#", "#...#", ".###."}},
    {0, 3, {"..#..", ".###.", "#.#.#", "#.#.#", "#.#.#", ".###.", "..#.."}}, {'X'},
    {0, 3, {"#..#.", "#..#.", "#..#.", "#..#.", "#..#.", "#..#.", "#####", "....#"}},
    {0, 3, {"#...#", "#...#", "#...#", ".####", "....#", "....#", "....#"}},
    {0, 3, {"#.#.#", "#.#.#", "#.#.#", "#.#.#", "#.#.#", "#.#.#", "#####"}},
    {0, 3, {"#.#.#.", "#.#.#.", "#.#.#.", "#.#.#.", "#.#.#.", "#.#.#.", "######", ".....#"}},
    {0, 3, {"##...", ".#...", ".#...", ".###.", ".#..#", ".#..#", ".###."}},
    {0, 3, {"#...#", "#...#", "#...#", "###.#", "#.#.#", "#.#.#", "###.#"}},
    {0, 3, {"#....", "#....", "#....", "####.", "#...#", "#...#", "####."}},
    {0, 3, {".###.", "#...#", "....#", ".####", "....#", "#...#", ".###."}},
    {0, 3, {"#..#.", "#.#.#", "#.#.#", "###.#", "#.#.#", "#.#.#", "#..#."}},
    {0, 3, {".####", "#...#", "#...#", ".####", "..#.#", ".#..#", "#...#"}},
    // а..я
    {'a'}, {0, 3, {".###.", "#....", "####.", "#...#", "#...#", "#...#", ".###."}},
    {0, 5, {"####.", "#...#", "####.", "#...#", "####."}},
    {0, 5, {"#####", "#....", "#....", "#....", "#...."}},
    {0, 5, {"..##.", ".#.#.", ".#.#.", ".#.#.", "#####", "#...#"}},
    {'e'}, {0, 5, {"#.#.#", "#.#.#", ".###.", "#.#.#", "#.#.#"}},
    {0, 5, {".###.", "#...#", "..##.", "#...#", ".###."}},
    {0, 5, {"#...#", "#..##", "#.#.#", "##..#", "#...#"}},
    {0, 3, {".###.", ".....", "#...#", "#..##", "#.#.#", "##..#", "#...#"}},
    {0, 5, {"#..#", "#.#.", "##..", "#.#.", "#..#"}},
    {0, 5, {"..###", ".#..#", ".#..#", ".#..#", "#...#"}},
    {0, 5, {"#...#", "##.##", "#.#.#", "#...#", "#...#"}},
    {0, 5, {"#...#", "#...#", "#####", "#...#", "#...#"}}, {'o'},
    {0, 5, {"#####", "#...#", "#...#", "#...#", "#...#"}}, {'p'}, {'c'},
    {0, 5, {"#####", "..#..", "..#..", "..#..", "..#.."}}, {'y'},
    {0, 4, {"..#..", ".###.", "#.#.#", "#.#.#", "#.#.#", ".###.", "..#.."}}, {'x'},
    {0, 5, {"#..#.", "#..#.", "#..#.", "#..#.", "#####", "....#"}},
    {0, 5, {"#...#", "#...#", ".####", "....#", "....#"}},
    {0, 5, {"#.#.#", "#.#.#", "#.#.#", "#.#.#", "#####"}},
    {0, 5, {"#.#.#.", "#.#.#.", "#.#.#.", "#.#.#.", "######", ".....#"}},
    {0, 5, {"##...", ".#...", ".###.", ".#..#", ".###."}},
    {0, 5, {"#...#", "#...#", "###.#", "#.#.#", "###.#"}},
    {0, 5, {"#....", "#....", "####.", "#...#", "####."}},
    {0, 5, {".###.", "#...#", "..###", "#...#", ".###."}},
    {0, 5, {"#..#.", "#.#.#", "###.#", "#.#.#", "#..#."}},
    {0, 5, {".####", "#...#", ".####", ".#..#", "#...#"}},
    // Ё, ё: the font's Ë and ë (characters 203 and 235, glyphs 108 and 131 after av.a(String))
    {char(0), -108}, {char(0), -131},
};

// Glyph index of a Latin letter (characters 32..127 keep their code).
int latin_glyph(char c) { return int(static_cast<unsigned char>(c)) - 32; }

// The font image with the Cyrillic cells below the original 10 rows. Cells are 16 pixels: the
// small font500 (8-pixel cells, 128-wide screens only) is left alone.
midp::ImagePtr extend(const midp::ImagePtr& src) {
    if (!src) return src;
    const int W = src->getWidth(), H = src->getHeight(), cell = W / 16;
    if (cell != 16 || H < 10 * cell) return src;
    const int rows = (FIRST + COUNT + 15) / 16, NH = rows * cell;
    std::vector<int32_t> px(size_t(W) * NH, 0);
    src->getRGB(px.data(), 0, W, 0, 0, W, H);
    // The colour of each pixel row of a cell: the most common one of the original glyphs.
    int32_t color[16] = {};
    for (int y = 0; y < cell; ++y) {
        std::map<int32_t, int> n;
        for (int cy = 0; cy < 10; ++cy)
            for (int x = 0; x < W; ++x) {
                const int32_t c = px[size_t(cy * cell + y) * W + x];
                if (uint32_t(c) >> 24) ++n[c];
            }
        int best = 0;
        for (const auto& e : n) if (e.second > best) { best = e.second; color[y] = e.first; }
    }
    for (int y = 0; y < cell; ++y)  // rows no glyph uses (row 0 of the descenders): the next one up
        if (!color[y]) color[y] = y > 0 ? color[y - 1] : int32_t(0xFF79BADE);
    for (int i = 0; i < COUNT; ++i) {
        const Glyph& g = GLYPHS[i];
        const int dst = FIRST + i, dx = (dst % 16) * cell, dy = (dst / 16) * cell;
        if (g.copy || g.top < 0) {
            const int from = g.copy ? latin_glyph(g.copy) : -g.top;
            const int sx = (from % 16) * cell, sy = (from / 16) * cell;
            for (int y = 0; y < cell; ++y)
                for (int x = 0; x < cell; ++x) px[size_t(dy + y) * W + dx + x] = px[size_t(sy + y) * W + sx + x];
            continue;
        }
        for (int r = 0; r < 10 && g.rows[r]; ++r)
            for (int x = 0; g.rows[r][x]; ++x)
                if (g.rows[r][x] == '#') px[size_t(dy + g.top + r) * W + dx + x] = color[g.top + r];
    }
    return midp::Image::createRGBImage(px.data(), W, NH, true);
}

// Advance of a Cyrillic glyph: its width plus one pixel, as the original table (A: 5 + 1).
int advance(int i, const int8_t* widths) {
    const Glyph& g = GLYPHS[i];
    if (g.copy) return widths[latin_glyph(g.copy)];
    if (g.top < 0) return widths[-g.top];
    int w = 0;
    for (int r = 0; r < 10 && g.rows[r]; ++r) {
        int n = 0;
        while (g.rows[r][n]) ++n;
        if (n > w) w = n;
    }
    return w + 1;
}

midp::ImagePtr& image_of(jobj o) { return jrt::field<j_javax_microedition_lcdui_Image>(o)->img; }

} // namespace

namespace jhook {

void j_av__m_a___V() {
    j_av::m_a___V_orig();
    if (!j_av::f_a__LImage || !j_av::f_a__AB) return;
    auto* old = jrt::array<int8_t>(j_av::f_a__AB);
    if (old->length() != FIRST) return;  // already extended
    const midp::ImagePtr a = extend(image_of(j_av::f_a__LImage));
    if (a == image_of(j_av::f_a__LImage)) return;  // the small font: no Cyrillic cells
    j_av::f_a__LImage = j_javax_microedition_lcdui_Image::wrap(a);
    if (j_av::f_b__LImage) j_av::f_b__LImage = j_javax_microedition_lcdui_Image::wrap(extend(image_of(j_av::f_b__LImage)));
    jobj w = jrt::Array<int8_t>::make(FIRST + COUNT);
    auto* nw = jrt::array<int8_t>(w);
    for (int i = 0; i < FIRST; ++i) nw->at(i) = old->at(i);
    for (int i = 0; i < COUNT; ++i) nw->at(FIRST + i) = int8_t(advance(i, old->data()));
    j_av::f_a__AB = w;
}

jobj j_av__m_a__LString_LString(j_av* self, jobj s) {
    if (!s) return self->m_a__LString_LString_orig(s);
    const std::u16string& in = jrt::str(s);
    bool special = false;
    for (char16_t c : in) if (cyr_index(c) >= 0 || c == 0x2013 || c == 0x2014 || c == 0x2026) { special = true; break; }
    const bool extended = j_av::f_a__AB && jrt::array<int8_t>(j_av::f_a__AB)->length() > FIRST;
    if (!special) return self->m_a__LString_LString_orig(s);
    std::u16string out, seg;
    auto flush = [&] {
        if (seg.empty()) return;
        out += jrt::str(self->m_a__LString_LString_orig(jrt::string(seg)));
        seg.clear();
    };
    for (char16_t c : in) {
        const int k = cyr_index(c);
        if (k >= 0) {
            if (!extended) continue;  // no Cyrillic cells (small font): dropped as the original does
            flush();
            out.push_back(char16_t(CODE0 + k));
        } else if (c == 0x2013 || c == 0x2014) {
            seg.push_back(u'-');
        } else if (c == 0x2026) {
            seg += u"...";
        } else {
            seg.push_back(c);
        }
    }
    flush();
    return jrt::string(out);
}

} // namespace jhook

namespace app {

// The built-in Russian text: an in-memory JAR holding data/gb.lang (language.hpp).
void gof1_language_packs(std::vector<std::shared_ptr<deep::Jar>>& out) {
#if FL_LANG_PACKS
    add_lang_packs(LANG_PACK_FILES, out);
#else
    (void)out;
#endif
}

// av's font for the port menu: font700_eu.png (stored with its first and last bytes swapped, as
// cc.a(String) undoes) with the Cyrillic cells; glyph = character - 32, Cyrillic as above.
std::unique_ptr<MenuFont> gof1_menu_font(const deep::Jar& jar) {
    deep::Bytes b;
    if (!deep::read_resource(jar, "data/interface/fonts/font700_eu.png", b)) return nullptr;
    midp::ImagePtr img = midp::Image::createImage(b.data(), b.size());
    if (!img) return nullptr;
    img = extend(img);
    std::map<int, int> map;
    for (int c = 32; c < 128; ++c) map[c] = c - 32;
    for (int c = 0x410; c <= 0x44F; ++c) map[c] = FIRST + cyr_index(char16_t(c));
    map[0x401] = FIRST + 64;
    map[0x451] = FIRST + 65;
    return std::make_unique<GridFont>(img, 16, img->getHeight() / 16, std::move(map), '?' - 32, 3, 1, false);
}

} // namespace app
