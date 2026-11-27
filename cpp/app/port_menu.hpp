// The port's own settings menu, drawn over the game (the game is paused while it is open) with the
// game's font where the game provides one (GameInfo::menu_font). Lists app::settings::options().
#pragma once
#include "midp/graphics.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace app {

class MenuFont {
public:
    virtual ~MenuFont() = default;
    virtual int height() const = 0;
    virtual int width(const std::string& utf8) const = 0;
    virtual bool has(char32_t c) const = 0;
    // Top-left at x, y. grey: the dimmed variant (disabled items).
    virtual void draw(midp::Graphics& g, const std::string& utf8, int x, int y, bool grey) const = 0;
};

// A font image of cols x rows equal cells, as DEEP's ba and GoF2's cz: a glyph's width is its
// rightmost column holding a visible pixel (DEEP, `skip_white`: one that is not pure white, the
// outline), `space` for glyph 0, and `spacing` pixels between glyphs. `map`: character -> cell;
// characters not in it draw `fallback`.
class GridFont : public MenuFont {
public:
    GridFont(midp::ImagePtr image, int cols, int rows, std::map<int, int> map, int fallback, int space, int spacing,
             bool skip_white = true);
    int height() const override { return cell_h_; }
    int width(const std::string& utf8) const override;
    bool has(char32_t c) const override { return map_.count(int(c)) != 0; }
    void draw(midp::Graphics& g, const std::string& utf8, int x, int y, bool grey) const override;

private:
    int glyph(char32_t c) const;
    midp::ImagePtr image_, grey_;
    int cols_, cell_w_, cell_h_, fallback_, spacing_;
    std::map<int, int> map_;
    std::vector<int> widths_;
};

// The port's own 3x5 capitals (hints.hpp), for games that give no font: Latin only.
class MicroFont : public MenuFont {
public:
    int height() const override { return 7; }
    int width(const std::string& utf8) const override;
    bool has(char32_t c) const override { return c < 128; }
    void draw(midp::Graphics& g, const std::string& utf8, int x, int y, bool grey) const override;
};

std::u32string utf8_decode(const std::string& s);

// A game's Options page asks for a section of the port menu (settings.hpp kSections); any thread.
// The front end opens it before its next frame (take_port_menu_request, main thread).
void request_port_menu(const std::string& section);
bool take_port_menu_request(std::string& section);

// Menu input, after the front end's own mapping (pad, keyboard).
enum class MenuKey { Up, Down, Left, Right, Ok, Back };

class PortMenu {
public:
    void set_font(std::unique_ptr<MenuFont> font) { font_ = std::move(font); }
    // A font for labels in another language (language names drawn in their own script).
    void set_lang_font(const std::string& code, std::unique_ptr<MenuFont> font) { lang_fonts_[code] = std::move(font); }
    bool has_font() const { return font_ != nullptr; }
    bool is_open() const { return open_; }
    // `section` (settings.hpp kSections): only that section's options, as the games' Options pages
    // open it; empty: every section under its heading.
    void open(const std::string& section = std::string());
    void close() { open_ = false; }
    void key(MenuKey k);
    // The mouse, in canvas coordinates: a click on a row selects it, on the selected row changes
    // its value (the left half back, the right half on); outside the box closes the menu.
    void click(int x, int y);
    void paint(midp::Graphics& g);

private:
    // A pad / keyboard cap and a text after it; returns the width. draw=false: measure only.
    int cap_text(midp::Graphics& g, int pad_input, const char* key, const std::string& text, int x, int y, bool draw);
    const MenuFont* font_for(const std::string& lang) const;
    void step(int dir);
    bool selectable(int i) const;
    // The menu's rows: an option (index into settings::options()) or a section heading (-1 - its
    // index in kSections).
    std::vector<int> rows() const;

    std::unique_ptr<MenuFont> font_;
    std::map<std::string, std::unique_ptr<MenuFont>> lang_fonts_;
    std::map<std::string, std::string> at_start_;  // next-launch options: the value this run uses
    midp::ImagePtr shade_;
    std::string section_;  // empty: every section
    struct HitRow { int y, h, row; };
    std::vector<HitRow> hit_rows_;  // the rows as last painted
    int box_x_ = 0, box_y_ = 0, box_w_ = 0, box_h_ = 0;
    bool open_ = false;
    int sel_ = 0, top_ = 0;
};

} // namespace app
