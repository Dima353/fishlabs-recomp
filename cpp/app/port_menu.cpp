#include "app/port_menu.hpp"

#include "app/app.hpp"
#include "app/hints.hpp"
#include "app/settings.hpp"

#include <algorithm>
#include <mutex>

namespace app {

// ---------------------------------------------------------------- text
std::u32string utf8_decode(const std::string& s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = uint8_t(s[i]);
        int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
        char32_t cp = n == 0 ? c : n == 1 ? (c & 0x1F) : n == 2 ? (c & 0x0F) : (c & 0x07);
        ++i;
        for (; n > 0 && i < s.size(); --n, ++i) cp = (cp << 6) | (uint8_t(s[i]) & 0x3F);
        out.push_back(cp);
    }
    return out;
}

GridFont::GridFont(midp::ImagePtr image, int cols, int rows, std::map<int, int> map, int fallback, int space, int spacing,
                   bool skip_white)
    : image_(std::move(image)), cols_(cols), fallback_(fallback), spacing_(spacing), map_(std::move(map)) {
    const int w = image_->getWidth(), h = image_->getHeight();
    cell_w_ = w / cols;
    cell_h_ = h / rows;
    std::vector<int32_t> px(size_t(w) * size_t(h));
    image_->getRGB(px.data(), 0, w, 0, 0, w, h);
    widths_.assign(size_t(cols * rows), cell_w_);
    for (int i = 0; i < cols * rows; ++i) {
        const int x0 = (i % cols) * cell_w_, y0 = (i / cols) * cell_h_;
        int last = cell_w_ - 1;
        for (int x = 0; x < cell_w_; ++x)
            for (int y = 0; y < cell_h_; ++y) {
                const int32_t p = px[size_t(x0 + x) + size_t(y0 + y) * size_t(w)];
                if (((p >> 24) & 255) > 0 && (!skip_white || p != -1)) { last = x; break; }
            }
        widths_[size_t(i)] = last + 1;
    }
    widths_[0] = space;
    // Disabled items: every colour at half brightness (white -> grey, a black outline stays).
    for (auto& p : px) p = int32_t((uint32_t(p) & 0xFF000000u) | ((uint32_t(p) >> 1) & 0x7F7F7Fu));
    grey_ = midp::Image::createRGBImage(px.data(), w, h, true);
}

int GridFont::glyph(char32_t c) const {
    auto it = map_.find(int(c));
    const int g = it == map_.end() ? fallback_ : it->second;
    return g >= 0 && g < int(widths_.size()) ? g : 0;
}

int GridFont::width(const std::string& utf8) const {
    int w = 0;
    for (char32_t c : utf8_decode(utf8)) w += widths_[size_t(glyph(c))] + spacing_;
    return w;
}

void GridFont::draw(midp::Graphics& g, const std::string& utf8, int x, int y, bool grey) const {
    const midp::ImagePtr& img = grey ? grey_ : image_;
    for (char32_t c : utf8_decode(utf8)) {
        const int k = glyph(c);
        const int w = widths_[size_t(k)];
        g.drawRegion(img, (k % cols_) * cell_w_, (k / cols_) * cell_h_, w, cell_h_, 0, x, y, midp::TOP | midp::LEFT);
        x += w + spacing_;
    }
}

int MicroFont::width(const std::string& utf8) const {
    std::string a;
    for (char32_t c : utf8_decode(utf8)) a.push_back(c < 128 ? char(c) : '?');
    return micro_text_width(a);
}

void MicroFont::draw(midp::Graphics& g, const std::string& utf8, int x, int y, bool grey) const {
    std::string a;
    for (char32_t c : utf8_decode(utf8)) a.push_back(c < 128 ? char(c) : '?');
    g.setColor(grey ? 0x808080 : 0xFFFFFF);
    micro_text(g, a, x, y + 1);
}

// ---------------------------------------------------------------- requests
namespace {
std::mutex g_request_mutex;
std::string g_request;
bool g_requested = false;
} // namespace

void request_port_menu(const std::string& section) {
    std::lock_guard<std::mutex> lock(g_request_mutex);
    g_request = section;
    g_requested = true;
}

bool take_port_menu_request(std::string& section) {
    std::lock_guard<std::mutex> lock(g_request_mutex);
    if (!g_requested) return false;
    g_requested = false;
    section = g_request;
    return true;
}

// ---------------------------------------------------------------- menu
namespace {
// DEEP's window colours (menu frame, fill, title bar), sampled from its menus.
constexpr int kBorder = 0x4993B8, kFill = 0x1E3B4A, kDark = 0x0B1A22;
}

const MenuFont* PortMenu::font_for(const std::string& lang) const {
    if (!lang.empty()) {
        auto it = lang_fonts_.find(lang);
        if (it != lang_fonts_.end() && it->second) return it->second.get();
    }
    return font_.get();
}

std::vector<int> PortMenu::rows() const {
    const auto& opts = settings::options();
    std::vector<int> out;
    for (int k = 0; k < kSectionCount; ++k) {
        if (!section_.empty() && section_ != kSections[k].id) continue;
        bool any = false;
        for (int i = 0; i < int(opts.size()); ++i) {
            if (opts[size_t(i)].section != kSections[k].id) continue;
            if (!any && section_.empty()) out.push_back(-1 - k);  // the heading
            any = true;
            out.push_back(i);
        }
    }
    // Options of no known section (none in the port today) close the full list.
    if (section_.empty())
        for (int i = 0; i < int(opts.size()); ++i) {
            bool known = false;
            for (const auto& sec : kSections) known = known || opts[size_t(i)].section == sec.id;
            if (!known) out.push_back(i);
        }
    return out;
}

bool PortMenu::selectable(int r) const {
    const auto rs = rows();
    if (r < 0 || r >= int(rs.size()) || rs[size_t(r)] < 0) return false;
    const Option& e = settings::options()[size_t(rs[size_t(r)])];
    return !e.todo && e.choices.size() > 1 && (!e.enabled || e.enabled());
}

void PortMenu::open(const std::string& section) {
    if (at_start_.empty())
        for (const auto& o : settings::options())
            if (o.next_launch) at_start_[o.key] = settings::get(o.key);
    if (section != section_) { sel_ = 0; top_ = 0; }
    section_ = section;
    open_ = true;
    if (!selectable(sel_)) {
        sel_ = 0;
        const int n = int(rows().size());
        while (sel_ < n && !selectable(sel_)) ++sel_;
    }
}

void PortMenu::step(int dir) {
    if (!selectable(sel_)) return;
    const Option& o = settings::options()[size_t(rows()[size_t(sel_)])];
    const std::string& cur = settings::get(o.key);
    int i = 0;
    for (int k = 0; k < int(o.choices.size()); ++k) if (o.choices[size_t(k)].id == cur) i = k;
    const int n = int(o.choices.size());
    i = (i + dir + n) % n;
    settings::set(o.key, o.choices[size_t(i)].id);
}

void PortMenu::key(MenuKey k) {
    const int n = int(rows().size());
    switch (k) {
    case MenuKey::Up:
    case MenuKey::Down: {
        const int d = k == MenuKey::Up ? -1 : 1;
        for (int i = 1; i <= n; ++i) {
            const int s = ((sel_ + d * i) % n + n) % n;
            if (selectable(s)) { sel_ = s; break; }
        }
        break;
    }
    case MenuKey::Left: step(-1); break;
    case MenuKey::Right:
    case MenuKey::Ok: step(1); break;
    case MenuKey::Back: close(); break;
    }
}

void PortMenu::click(int x, int y) {
    if (!open_) return;
    if (x < box_x_ || x >= box_x_ + box_w_ || y < box_y_ || y >= box_y_ + box_h_) { close(); return; }
    for (const HitRow& r : hit_rows_) {
        if (y < r.y || y >= r.y + r.h || !selectable(r.row)) continue;
        if (r.row != sel_) { sel_ = r.row; return; }
        step(x < box_x_ + box_w_ / 2 ? -1 : 1);
        return;
    }
}

void PortMenu::paint(midp::Graphics& g) {
    if (!open_ || !font_) return;
    const int W = g.width(), H = g.height();
    g.setClip(0, 0, W, H);
    if (!shade_ || shade_->getWidth() != W || shade_->getHeight() != H) {
        std::vector<int32_t> px(size_t(W) * size_t(H), int32_t(0xA0000000u));
        shade_ = midp::Image::createRGBImage(px.data(), W, H, true);
    }
    g.drawImage(shade_, 0, 0, midp::TOP | midp::LEFT);

    const auto& opts = settings::options();
    const std::vector<int> list = rows();
    const int count = int(list.size());
    const MenuFont& f = *font_;
    const int fh = f.height(), row = fh + 3;
    // The title: the section opened from a game's Options page, else the port's settings.
    std::string title = settings::text("Port settings", "Настройки порта");
    for (const auto& sec : kSections)
        if (section_ == sec.id) title = settings::text(sec.en, sec.ru);
    // As wide as the longest label + value (with the arrows) needs, at least 232.
    int need = std::max(232, f.width(title) + 24);
    for (int r : list) {
        if (r < 0) continue;
        const Option& o = opts[size_t(r)];
        int vw = 0;
        for (const auto& c : o.choices) {
            const MenuFont& vf = *font_for(c.lang);
            vw = std::max(vw, vf.width("< " + settings::text(c.en, c.ru) + " >"));
        }
        need = std::max(need, 6 + f.width(settings::text(o.en, o.ru)) + 12 + vw + 6);
        if (!o.help_en.empty()) need = std::max(need, f.width(settings::text(o.help_en, o.help_ru)) + 12);
    }
    const int bw = std::min(W - 8, need), bx = (W - bw) / 2;
    const int title_h = fh + 2;
    const int note_h = fh + 4;
    const int max_rows = std::max(1, (H - 16 - title_h - note_h - 6) / row);
    const int shown = std::min(count, max_rows);
    if (sel_ < top_) top_ = sel_;
    if (sel_ >= top_ + shown) top_ = sel_ - shown + 1;
    // The heading right above the selection stays in view.
    if (top_ > 0 && top_ == sel_ && list[size_t(top_ - 1)] < 0) --top_;
    const int bh = title_h + 4 + shown * row + 2 + note_h;
    const int by = std::max(4, (H - bh) / 2);

    g.setColor(kFill);
    g.fillRect(bx, by, bw, bh);
    g.setColor(kBorder);
    g.drawRect(bx, by, bw - 1, bh - 1);
    // Title bar: frame colour with a hatch to the right of the title, as DEEP's windows.
    g.fillRect(bx, by, bw, title_h);
    const int tw = f.width(title);
    g.setColor(kFill);
    for (int x = bx + tw + 8; x + 2 < bx + bw - 3; x += 3) g.drawLine(x, by + title_h - 3, x + 2, by + 2);
    f.draw(g, title, bx + 3, by + 1, false);

    box_x_ = bx; box_y_ = by; box_w_ = bw; box_h_ = bh;
    hit_rows_.clear();
    int y = by + title_h + 4;
    for (int r = 0; r < shown; ++r) {
        hit_rows_.push_back({y - 1, row, top_ + r});
        const int i = top_ + r;
        const int idx = list[size_t(i)];
        if (idx < 0) {
            // A section heading: a dark band with the name centred.
            const Section& sec = kSections[-1 - idx];
            const std::string name = settings::text(sec.en, sec.ru);
            g.setColor(kDark);
            g.fillRect(bx + 2, y - 1, bw - 4, fh + 2);
            f.draw(g, name, bx + (bw - f.width(name)) / 2, y, false);
            y += row;
            continue;
        }
        const Option& o = opts[size_t(idx)];
        const bool on = i == sel_;
        if (on) {
            // DEEP's selection: alternating frame-coloured lines.
            for (int ly = y - 1; ly < y + fh + 1; ly += 2) {
                g.setColor(kBorder);
                g.drawLine(bx + 2, ly, bx + bw - 3, ly);
            }
        }
        const bool grey = !selectable(i);
        f.draw(g, settings::text(o.en, o.ru), bx + 6, y, grey);
        std::string value;
        std::string lang;
        if (o.todo) value = "-";
        else
            for (const auto& c : o.choices)
                if (c.id == settings::get(o.key)) { value = settings::text(c.en, c.ru); lang = c.lang; }
        const MenuFont& vf = *font_for(lang);
        if (on && !grey) value = "< " + value + " >";
        vf.draw(g, value, bx + bw - 6 - vf.width(value), y + (fh - vf.height()), grey);
        y += row;
    }
    if (top_ > 0 || top_ + shown < count) {  // more items than fit: a scroll mark
        g.setColor(kBorder);
        const int sy = by + title_h + 4, sh = shown * row;
        const int th = std::max(4, sh * shown / std::max(1, count));
        g.fillRect(bx + bw - 3, sy + (sh - th) * top_ / std::max(1, count - shown), 2, th);
    }
    // Note line: a change that waits for the next start.
    g.setColor(kDark);
    g.fillRect(bx + 1, by + bh - note_h - 1, bw - 2, note_h);
    g.setColor(kBorder);
    g.drawLine(bx, by + bh - note_h - 2, bx + bw - 1, by + bh - note_h - 2);
    // The selected option's note: a restart it waits for, else its help, else the keys.
    std::string note;
    if (selectable(sel_)) {
        const Option& o = opts[size_t(list[size_t(sel_)])];
        auto it = at_start_.find(o.key);
        if (o.next_launch && it != at_start_.end() && it->second != settings::get(o.key))
            note = settings::text("Applies after a restart", "После перезапуска");
        else if (o.next_launch)
            note = settings::text("Takes effect on the next start", "Со следующего запуска");
        else if (!o.help_en.empty())
            note = settings::text(o.help_en, o.help_ru);
    }
    const int ny = by + bh - note_h + 1;
    if (!note.empty()) {
        f.draw(g, note, bx + (bw - f.width(note)) / 2, ny, false);
        return;
    }
    // Keys: [<][>] change, [B] back (the pad family or the keyboard last used).
    const bool kb = button_style() == ButtonStyle::keyboard;
    const std::string change = settings::text(" change", " изменить"), back = settings::text(" back", " назад");
    auto keys = [&](int x, bool draw) {
        const int cy = ny + (fh - 9) / 2;
        int w = kb ? text_cap(g, "<", x, cy, kBorder, draw) : pad_cap(g, PAD_LEFT, x, cy, kBorder, draw);
        w += 1;
        w += kb ? text_cap(g, ">", x + w, cy, kBorder, draw) : pad_cap(g, PAD_RIGHT, x + w, cy, kBorder, draw);
        w += cap_text(g, -1, nullptr, change, x + w, ny, draw) + 8;
        w += cap_text(g, kb ? -1 : PAD_B, kb ? "ESC" : nullptr, back, x + w, ny, draw);
        return w;
    };
    keys(bx + (bw - keys(0, false)) / 2, true);
}

int PortMenu::cap_text(midp::Graphics& g, int pad_input, const char* key, const std::string& text, int x, int y, bool draw) {
    const MenuFont& f = *font_;
    const int cy = y + (f.height() - 9) / 2;
    int w = 0;
    if (key) w = text_cap(g, key, x, cy, kBorder, draw);
    else if (pad_input >= 0) w = pad_cap(g, pad_input, x, cy, kBorder, draw);
    if (draw) f.draw(g, text, x + w, y, false);
    return w + f.width(text);
}

} // namespace app
