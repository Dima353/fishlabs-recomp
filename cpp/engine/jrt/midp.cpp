// jrt: MIDP (lcdui, game, rms, media, io), Nokia and Mascot Capsule micro3D classes.
#include "jrt/lib.hpp"
#include "core/prof.hpp"

#include "audio/mixer.hpp"
#include "core/file_io.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>

namespace jrt { void note_resource(const std::string& name, const std::vector<uint8_t>& data); }

namespace {
jobj g_display;  // Display.getDisplay: one per MIDlet

std::vector<uint8_t> bytes_of(const jobj& a, int32_t off = 0, int32_t len = -1) {
    auto* arr = jrt::array<int8_t>(a);
    if (len < 0) len = arr->length() - off;
    if (off < 0 || len < 0 || off > arr->length() - len) jrt::throw_index(off, arr->length());
    const uint8_t* p = reinterpret_cast<const uint8_t*>(arr->data()) + off;
    return std::vector<uint8_t>(p, p + len);
}
std::vector<uint8_t> resource_or_throw(const jobj& name) {
    std::string n = jrt::utf8(name);
    if (!n.empty() && n[0] == '/') n.erase(0, 1);
    std::vector<uint8_t> data;
    if (!jrt::host().resource(n, data)) jrt::throw_new("java/io/IOException", n);
    jrt::note_resource(n, data);
    return data;
}
// Texture packs (Graphics3D::hd_textures): DEEP builds textures from byte arrays it read itself
// (cv.a, which only reorders bytes), so the resource name is taken from the latest resource
// with the same bytes in any order (a byte histogram). <data>/textures/<name>.png then stands in for data/textures/<name>.bmp.
uint64_t byte_print(const std::vector<uint8_t>& d) {
    uint32_t count[256] = {};
    for (uint8_t b : d) ++count[b];
    uint64_t h = 1469598103934665603ull ^ d.size();
    for (uint32_t c : count) h = (h ^ c) * 1099511628211ull;
    return h;
}
struct RecentResource { std::string name; uint64_t print; };
std::vector<RecentResource> g_recent;
// Every texture with a resource name, so the option can switch packs while the game runs.
struct PackTexture { std::weak_ptr<m3d::TextureM> tex; std::string base; };
std::vector<PackTexture> g_pack_textures;
void apply_pack(m3d::TextureM& tex, const std::string& base) {
    if (!m3d::Graphics3D::hd_textures) { tex.restore(); return; }
    if (tex.replaced()) return;
    std::string path = jrt::host().save_dir() + "textures/" + base + ".png";
    std::vector<uint8_t> png;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        uint8_t buf[65536];
        for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) png.insert(png.end(), buf, buf + n);
        std::fclose(f);
    } else {
        // A pack the game builds in (GameInfo::resource_override, RallyMaster Pro's DiRT 3 HD
        // textures); the player's own file above wins.
        path = "port/textures/" + base + ".png";
        if (!jrt::host().resource(path, png)) return;
    }
    midp::ImagePtr img = midp::Image::createImage(png.data(), png.size());
    if (!img) { std::fprintf(stderr, "texture pack: cannot read %s\n", path.c_str()); return; }
    tex.replace(img->pixels().data(), img->getWidth(), img->getHeight());
    std::printf("texture pack: %s (%dx%d)\n", path.c_str(), img->getWidth(), img->getHeight());
}
void hd_texture(const std::shared_ptr<m3d::TextureM>& tex, const std::string& resource) {
    if (resource.empty()) return;
    std::string base = resource.substr(resource.find_last_of('/') + 1);
    base = base.substr(0, base.find_last_of('.'));
    // Expired entries are dropped as new textures come.
    g_pack_textures.erase(std::remove_if(g_pack_textures.begin(), g_pack_textures.end(),
                                         [](const PackTexture& t) { return t.tex.expired(); }),
                          g_pack_textures.end());
    g_pack_textures.push_back({tex, base});
    if (m3d::Graphics3D::hd_textures) apply_pack(*tex, base);
}
std::string recent_resource(const std::vector<uint8_t>& data) {
    const uint64_t p = byte_print(data);
    for (auto it = g_recent.rbegin(); it != g_recent.rend(); ++it)
        if (it->print == p) return it->name;
    return std::string();
}
} // namespace

namespace jrt {
void note_resource(const std::string& name, const std::vector<uint8_t>& data) {
    // Kept with packs off too: the option may switch them on later.
    g_recent.push_back({name, byte_print(data)});
    if (g_recent.size() > 16) g_recent.erase(g_recent.begin());
}
void apply_texture_packs() {
    for (const auto& t : g_pack_textures)
        if (auto tex = t.tex.lock()) apply_pack(*tex, t.base);
}
} // namespace jrt
namespace {
} // namespace

namespace jrt {
jobj current_displayable() {
    return g_display ? static_cast<j_javax_microedition_lcdui_Display*>(g_display.get())->current : jobj();
}
}

// ======================================================================= MIDlet, Display
jobj j_javax_microedition_midlet_MIDlet::m_getAppProperty__LString_LString(jobj key) {
    std::string v = jrt::host().app_property(jrt::utf8(key));
    return v.empty() ? jobj() : jrt::string(v.c_str());
}
void j_javax_microedition_midlet_MIDlet::m_notifyDestroyed___V() { jrt::host().quit(); }

jobj j_javax_microedition_lcdui_Display::m_getDisplay__LMIDlet_LDisplay(jobj) {
    if (!g_display) g_display = jrt::make<j_javax_microedition_lcdui_Display>();
    return g_display;
}
int32_t j_javax_microedition_lcdui_Display::m_vibrate__I_Z(int32_t ms) { jrt::host().vibrate(ms); return 1; }
void j_javax_microedition_lcdui_Display::m_setCurrent__LDisplayable_V(jobj d) {
    if (d.get() == current.get()) return;
    jobj old = current;
    current = d;
    if (old) jrt::field<j_javax_microedition_lcdui_Displayable>(old)->shown(false);
    if (d) jrt::field<j_javax_microedition_lcdui_Displayable>(d)->shown(true);
}
int32_t j_javax_microedition_lcdui_Displayable::m_getWidth___I() { return jrt::host().canvas_width(); }
int32_t j_javax_microedition_lcdui_Displayable::m_getHeight___I() { return jrt::host().canvas_height(); }

jobj j_javax_microedition_lcdui_Font::m_getFont__III_LFont(int32_t, int32_t, int32_t) {
    static jobj font = jrt::make<j_javax_microedition_lcdui_Font>();
    return font;
}
jobj j_javax_microedition_lcdui_AlertType::f_ERROR__LAlertType = jrt::make<j_javax_microedition_lcdui_AlertType>();

int32_t j_javax_microedition_lcdui_Form::m_append__LString_I(jobj) {
    items.push_back(jrt::make<j_javax_microedition_lcdui_Item>());
    return int32_t(items.size()) - 1;
}
jobj j_javax_microedition_lcdui_Form::m_get__I_LItem(int32_t i) {
    if (uint32_t(i) >= items.size()) jrt::throw_index(i, int32_t(items.size()));
    return items[size_t(i)];
}
void j_javax_microedition_lcdui_Form::m_set__ILItem_V(int32_t i, jobj it) {
    if (uint32_t(i) >= items.size()) jrt::throw_index(i, int32_t(items.size()));
    items[size_t(i)] = it;
}

// ======================================================================= Canvas, GameCanvas
void j_javax_microedition_lcdui_Canvas::shown(bool on) {
    if (on) { m_showNotify___V(); repaint_pending = true; }
    else m_hideNotify___V();
}
void j_javax_microedition_lcdui_Canvas::m_serviceRepaints___V() {
    if (!repaint_pending) return;
    repaint_pending = false;
    // Canvas.paint gets a fresh screen Graphics; its frame goes straight to the display.
    gfx::DisplayList list;
    auto* gp = new j_javax_microedition_lcdui_Graphics();
    jobj g(gp);
    gp->g.begin(&list, jrt::host().canvas_width(), jrt::host().canvas_height());
    m_paint__LGraphics_V(g);
    jrt::host().present(list);
}

void j_javax_microedition_lcdui_game_GameCanvas::m_init__Z_V(int32_t) {
    auto* gp = new j_javax_microedition_lcdui_Graphics();
    graphics = jobj(gp);
    gp->g.attach_persistent(&back, jrt::host().canvas_width(), jrt::host().canvas_height());
}
int32_t j_javax_microedition_lcdui_game_GameCanvas::m_getWidth___I() { return jrt::host().canvas_width(); }
int32_t j_javax_microedition_lcdui_game_GameCanvas::m_getHeight___I() { return jrt::host().canvas_height(); }
int32_t j_javax_microedition_lcdui_game_GameCanvas::m_getKeyStates___I() {
    int32_t s = key_states | latched;
    latched = 0;
    return s;
}
jobj j_javax_microedition_lcdui_game_GameCanvas::m_getGraphics___LGraphics() { return graphics; }
namespace jrt { std::atomic<uint32_t> g_flushes{0}; }  // game frames handed over (the console stats, main.cpp)
void j_javax_microedition_lcdui_game_GameCanvas::m_flushGraphics___V() {
    ++jrt::g_flushes;
    static const bool debug = std::getenv("FL_DEBUG_LIST") != nullptr;
    static int n = 0;
    if (debug && ++n % 30 == 0)
        std::printf("flush %d: %zu commands, %zu vertices\n", n, back.cmds.size(), back.verts.size());
    if (debug && n % 300 == 0) {  // what the commands are: prim / blend / textured / depth / fog, and their vertices
        std::map<std::string, std::pair<int, size_t>> kinds;
        for (const auto& c : back.cmds) {
            char k[64];
            std::snprintf(k, sizeof k, "p%d b%d t%d d%d f%d", int(c.prim), int(c.blend), c.tex ? 1 : 0, int(c.depth), int(c.fog));
            auto& e = kinds[k]; ++e.first; e.second += c.count;
        }
        for (const auto& [k, e] : kinds) std::printf("  %s: %d commands, %zu vertices\n", k.c_str(), e.first, e.second);
    }
    // FL_DEBUG_FPS: game frames per second and the frame interval the game's
    // currentTimeMillis deltas see (min / average / max, ms).
    static const bool fps = std::getenv("FL_DEBUG_FPS") != nullptr;
    if (fps) {
        static int64_t t0 = 0, last = 0;
        static int frames = 0, lo = 1 << 30, hi = 0;
        const int64_t t = jrt::current_time_millis();
        if (!t0) t0 = last = t;
        const int d = int(t - last);
        last = t;
        if (frames) { lo = d < lo ? d : lo; hi = d > hi ? d : hi; }
        if (++frames, t - t0 >= 1000) {
            std::printf("fps %d (dt min %d avg %.1f max %d ms)\n", frames, lo, double(t - t0) / frames, hi);
            std::fflush(stdout);
            t0 = t; frames = 0; lo = 1 << 30; hi = 0;
        }
    }
    drop_repeated_frame();
    {
        deep::prof::Scope prof(deep::prof::Handoff);
        jrt::host().present(back);
    }
    // The canvas changed (the port's Screen option): the buffer takes the new size for the next
    // frame; the games take every size from getWidth / getHeight.
    const int w = jrt::host().canvas_width(), h = jrt::host().canvas_height();
    if (back.width != w || back.height != h)
        jrt::field<j_javax_microedition_lcdui_Graphics>(graphics)->g.resize_persistent(w, h);
}

// The GameCanvas buffer is never cleared by MIDP; what a frame covers is dropped where we can
// tell (a full-screen fill, a full-screen 3D draw). A screen that repaints the same drawing
// every frame without covering the screen (GoF2's loading screen: ~800 vertices a frame for
// 12 s, 0.5 M vertices) would grow without end. When a frame repeats the previous one exactly
// and only overwrites (no blending, or images whose alpha is only 0 or 255), every pixel of
// the previous copy is painted again with the same value: it is dropped, which draws the same.
// Identical consecutive copies are interchangeable, so dropping the previous one is the same
// as dropping the oldest.
void j_javax_microedition_lcdui_game_GameCanvas::drop_repeated_frame() {
    if (back.resets != frame_resets || back.cmds.size() < frame_cmd || back.verts.size() < frame_vert) {
        frame_cmd = frame_vert = prev_cmd = prev_vert = frame_keep = 0;  // the list was reset meanwhile
        copies = 0;
    }
    // Last guard: a screen that keeps drawing changing frames without covering the screen would
    // still grow until memory runs out (GoF2 on the Switch: bad_alloc in drawRegion). Past
    // kMaxVerts only this frame's drawing is kept; the size goes to the log to find the screen.
    // The image owners go with it (audit F18): every draw holds its image before its command, so
    // this frame's commands are held by the owners added since frame_keep, and by the one before
    // (hold skips an owner equal to the last one). Done before the repeated-frame check below,
    // whose sort would mix the owners of the frames.
    constexpr size_t kMaxVerts = 300000;
    // A list that keeps growing means this screen's opaque drawing never covers it all
    // (DisplayList::cover): the log says where the gap is, once per growth.
    static bool told = false;
    if (back.verts.size() < 20000) told = false;
    if (!told && back.verts.size() > 40000) {
        told = true;
        const gfx::DisplayList::Cover& c = back.cover;
        if (c.frames != back.frames || c.hit.empty()) {
            std::printf("GameCanvas list: %zu vertices, this screen draws nothing opaque\n", back.verts.size());
        } else {
            int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
            for (size_t i = 0; i < c.hit.size(); ++i) {
                if (c.full(i)) continue;
                const int x = int(i % size_t(c.gw)) * gfx::DisplayList::kCoverStep, y = int(i / size_t(c.gw)) * gfx::DisplayList::kCoverStep;
                x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
            }
            std::printf("GameCanvas list: %zu vertices, %zu of %zu 4x4 cells uncovered in %d,%d-%d,%d of %dx%d\n",
                        back.verts.size(), c.left, c.hit.size(), x0, y0, x1, y1, back.width, back.height);
            if (std::getenv("FL_DEBUG_COVER"))  // the 4x4 cells, '#' not fully covered
                for (int gy = 0; gy < c.gh; ++gy) {
                    std::string row;
                    for (int gx = 0; gx < c.gw; ++gx) row += c.full(size_t(gy) * size_t(c.gw) + size_t(gx)) ? '.' : '#';
                    std::printf("%s\n", row.c_str());
                }
            if (std::getenv("FL_DEBUG_COVER"))  // this frame's commands reaching the bottom rows
                for (size_t i = frame_cmd; i < back.cmds.size(); ++i) {
                    const gfx::Cmd& cm = back.cmds[i];
                    float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
                    for (uint32_t k = cm.first; k < cm.first + cm.count; ++k) {
                        const gfx::Vertex& v = back.verts[k];
                        const float x = (v.x / v.w + 1) * 0.5f * float(back.width), y = (1 - v.y / v.w) * 0.5f * float(back.height);
                        bx0 = std::min(bx0, x); by0 = std::min(by0, y); bx1 = std::max(bx1, x); by1 = std::max(by1, y);
                    }
                    if (by1 >= float(back.height) - 6)
                        std::printf("  cmd %zu: blend %d tex %dx%d opaque %d n %u box %.1f,%.1f-%.1f,%.1f clip %d,%d %dx%d\n", i,
                                    int(cm.blend), cm.tex ? cm.tex->width : 0, cm.tex ? cm.tex->height : 0,
                                    cm.tex ? int(cm.tex->opaque()) : -1, cm.count, bx0, by0, bx1, by1, cm.clip[0], cm.clip[1], cm.clip[2], cm.clip[3]);
                }
        }
        std::fflush(stdout);
    }
    if (back.verts.size() > kMaxVerts && frame_cmd > 0) {
        std::printf("GameCanvas list: %zu vertices in %zu commands, older frames dropped\n", back.verts.size(),
                    back.cmds.size());
        std::fflush(stdout);
        back.cmds.erase(back.cmds.begin(), back.cmds.begin() + std::ptrdiff_t(frame_cmd));
        back.verts.erase(back.verts.begin(), back.verts.begin() + std::ptrdiff_t(frame_vert));
        for (gfx::Cmd& c : back.cmds) c.first -= uint32_t(frame_vert);
        const size_t first_owner = std::min({back.keep.size(), frame_keep > 0 ? frame_keep - 1 : 0, back.keep_pinned});
        back.keep.erase(back.keep.begin(), back.keep.begin() + std::ptrdiff_t(first_owner));
        if (back.keep_pinned != ~size_t(0)) back.keep_pinned -= first_owner;
        frame_cmd = frame_vert = prev_cmd = prev_vert = 0;
        copies = 0;
    }
    const size_t pc = prev_cmd, pv = prev_vert, fc = frame_cmd, fv = frame_vert;
    const size_t nc = back.cmds.size(), nv = back.verts.size();
    bool same = fc > pc && nc - fc == fc - pc && nv - fv == fv - pv, overwrite = true;
    for (size_t i = 0; same && i < fc - pc; ++i) {
        const gfx::Cmd& a = back.cmds[pc + i];
        const gfx::Cmd& b = back.cmds[fc + i];
        if (!(a.blend == gfx::Blend::None || (a.blend == gfx::Blend::Alpha && a.tex && !a.tex->partial_alpha()))) overwrite = false;
        same = (a.blend == gfx::Blend::None || a.blend == gfx::Blend::Alpha) && a.prim == b.prim && a.blend == b.blend && a.alpha_test == b.alpha_test && a.depth == b.depth &&
               a.depth_write == b.depth_write && a.clear_depth == b.clear_depth && a.fog == b.fog && a.tex == b.tex &&
               a.count == b.count && a.first - pv == b.first - fv && std::memcmp(a.clip, b.clip, sizeof a.clip) == 0;
    }
    same = same && fv > pv && std::memcmp(&back.verts[pv], &back.verts[fv], (fv - pv) * sizeof(gfx::Vertex)) == 0;
    // Soft alpha (GoF2's loading box) blends each copy over the last: up to 32 copies are kept,
    // after which one more changes a pixel by under 1/256 for any alpha from 0.16 up.
    copies = same ? copies + 1 : 1;
    static const bool keep_all = std::getenv("FL_KEEP_FRAMES") != nullptr;  // checks: the old growth
    if (same && !keep_all && (overwrite || copies > 32)) {
        --copies;
        const size_t dc = fc - pc, dv = fv - pv;
        back.cmds.erase(back.cmds.begin() + std::ptrdiff_t(pc), back.cmds.begin() + std::ptrdiff_t(fc));
        back.verts.erase(back.verts.begin() + std::ptrdiff_t(pv), back.verts.begin() + std::ptrdiff_t(fv));
        for (size_t i = pc; i < back.cmds.size(); ++i) back.cmds[i].first -= uint32_t(dv);
        frame_cmd -= dc;
        frame_vert -= dv;
        // The images the dropped copy held are held again by the new one.
        // (Not while a 3D batch has its owners pinned: sorting would move them.)
        if (back.keep.size() > 2 * back.cmds.size() + 64 && back.keep_pinned == ~size_t(0)) {
            std::sort(back.keep.begin(), back.keep.end());
            back.keep.erase(std::unique(back.keep.begin(), back.keep.end()), back.keep.end());
        }
    }
    prev_cmd = frame_cmd;
    prev_vert = frame_vert;
    frame_cmd = back.cmds.size();
    frame_vert = back.verts.size();
    back.sealed = back.cmds.size();
    ++back.frames;
    frame_resets = back.resets;
    frame_keep = back.keep.size();
}

// ======================================================================= Image, Graphics
jobj j_javax_microedition_lcdui_Image::wrap(midp::ImagePtr p) {
    auto* i = new j_javax_microedition_lcdui_Image();
    jobj o(i);
    i->img = std::move(p);
    return o;
}
jobj j_javax_microedition_lcdui_Image::m_createImage__ABII_LImage(jobj data, int32_t off, int32_t len) {
    std::vector<uint8_t> b = bytes_of(data, off, len);
    midp::ImagePtr p = midp::Image::createImage(b.data(), b.size());
    if (!p) jrt::throw_new("java/lang/IllegalArgumentException", "image data");
    return wrap(p);
}
jobj j_javax_microedition_lcdui_Image::m_createImage__LString_LImage(jobj name) {
    std::vector<uint8_t> b = resource_or_throw(name);
    midp::ImagePtr p = midp::Image::createImage(b.data(), b.size());
    if (!p) jrt::throw_new("java/io/IOException", jrt::utf8(name));
    return wrap(p);
}
jobj j_javax_microedition_lcdui_Image::m_createImage__LImageIIIII_LImage(jobj src, int32_t x, int32_t y, int32_t w, int32_t h, int32_t t) {
    auto* s = jrt::field<j_javax_microedition_lcdui_Image>(src);
    midp::ImagePtr p = midp::Image::createImage(*s->img, x, y, w, h, t);
    if (!p) jrt::throw_new("java/lang/IllegalArgumentException", "region");
    return wrap(p);
}
namespace {
// getRGB / drawRGB with w, h > 0: rows start at off + j * scan (scan may be negative); the first
// and the last row both have to lie inside the array.
bool rgb_rows_fit(int32_t off, int32_t scan, int32_t w, int32_t h, int32_t length) {
    const int64_t first = off, last = int64_t(off) + int64_t(h - 1) * scan;
    return std::min(first, last) >= 0 && std::max(first, last) + w <= length;
}
}
jobj j_javax_microedition_lcdui_Image::m_createRGBImage__AIIIZ_LImage(jobj rgb, int32_t w, int32_t h, int32_t alpha) {
    auto* a = jrt::array<int32_t>(rgb);
    if (w <= 0 || h <= 0 || int64_t(w) * h > a->length()) jrt::throw_new("java/lang/IllegalArgumentException", "rgb");
    return wrap(midp::Image::createRGBImage(a->data(), w, h, alpha != 0));
}
void j_javax_microedition_lcdui_Image::m_getRGB__AIIIIIII_V(jobj out, int32_t off, int32_t scan, int32_t x, int32_t y, int32_t w, int32_t h) {
    auto* a = jrt::array<int32_t>(out);
    if (w <= 0 || h <= 0) return;
    if (!rgb_rows_fit(off, scan, w, h, a->length())) jrt::throw_index(off, a->length());
    img->getRGB(a->data(), off, scan, x, y, w, h);
}

// MIDP: the corners are quarter ellipses aw x ah (at most the rectangle's size).
void j_javax_microedition_lcdui_Graphics::m_fillRoundRect__IIIIII_V(int32_t x, int32_t y, int32_t w, int32_t h, int32_t aw, int32_t ah) {
    if (w <= 0 || h <= 0) return;
    aw = std::max<int32_t>(0, std::min(aw, w));  // int32_t is long on PSP / 3DS
    ah = std::max<int32_t>(0, std::min(ah, h));
    if (aw == 0 || ah == 0) { g.fillRect(x, y, w, h); return; }
    const int rx = aw / 2, ry = ah / 2;
    g.fillRect(x + rx, y, w - 2 * rx, h);
    g.fillRect(x, y + ry, rx, h - 2 * ry);
    g.fillRect(x + w - rx, y + ry, rx, h - 2 * ry);
    g.fillArc(x, y, aw, ah, 90, 90);
    g.fillArc(x + w - aw, y, aw, ah, 0, 90);
    g.fillArc(x, y + h - ah, aw, ah, 180, 90);
    g.fillArc(x + w - aw, y + h - ah, aw, ah, 270, 90);
}
// No system font in the port. RallyMaster Pro draws its texts with its own bitmap font and
// drawString only for "RESUME" (gc, the screen after an interruption), which the port never shows.
void j_javax_microedition_lcdui_Graphics::m_drawString__LStringIII_V(jobj s, int32_t, int32_t, int32_t) {
    jrt::chk(s);
}
void j_javax_microedition_lcdui_Graphics::m_drawImage__LImageIII_V(jobj img, int32_t x, int32_t y, int32_t anchor) {
    g.drawImage(jrt::field<j_javax_microedition_lcdui_Image>(img)->img, x, y, anchor);
}
void j_javax_microedition_lcdui_Graphics::m_drawRegion__LImageIIIIIIII_V(jobj img, int32_t sx, int32_t sy, int32_t w, int32_t h, int32_t t,
                                                                       int32_t x, int32_t y, int32_t anchor) {
    g.drawRegion(jrt::field<j_javax_microedition_lcdui_Image>(img)->img, sx, sy, w, h, t, x, y, anchor);
}
void j_javax_microedition_lcdui_Graphics::m_drawRGB__AIIIIIIIZ_V(jobj rgb, int32_t off, int32_t scan, int32_t x, int32_t y, int32_t w,
                                                               int32_t h, int32_t alpha) {
    auto* a = jrt::array<int32_t>(rgb);
    if (w <= 0 || h <= 0) return;
    if (!rgb_rows_fit(off, scan, w, h, a->length())) jrt::throw_index(off, a->length());
    g.drawRGB(a->data(), off, scan, x, y, w, h, alpha != 0);
}

// ======================================================================= Sprite, TiledLayer
void j_javax_microedition_lcdui_game_Sprite::m_init__LImageII_V(jobj img, int32_t fw, int32_t fh) {
    image = img;
    auto* i = jrt::field<j_javax_microedition_lcdui_Image>(img);
    w = fw; h = fh;
    this->fw = fw; this->fh = fh;
    if (fw <= 0 || fh <= 0 || i->m_getWidth___I() % fw || i->m_getHeight___I() % fh)
        jrt::throw_new("java/lang/IllegalArgumentException", "frame size");
    cols = i->m_getWidth___I() / fw;
    count = cols * (i->m_getHeight___I() / fh);
}
void j_javax_microedition_lcdui_game_Sprite::m_init__LImage_V(jobj img) {
    auto* i = jrt::field<j_javax_microedition_lcdui_Image>(img);
    m_init__LImageII_V(img, i->m_getWidth___I(), i->m_getHeight___I());
}
void j_javax_microedition_lcdui_game_Sprite::m_setFrame__I_V(int32_t f) {
    if (f < 0 || f >= count) jrt::throw_index(f, count);
    frame = f;
}
void j_javax_microedition_lcdui_game_Sprite::m_paint__LGraphics_V(jobj go) {
    if (!visible) return;
    auto* g = jrt::field<j_javax_microedition_lcdui_Graphics>(go);
    auto* i = jrt::field<j_javax_microedition_lcdui_Image>(image);
    // A scaled sprite (midp::Graphics::image_scale) keeps its reference pixel in place.
    const bool pivot = midp::Graphics::image_scale != 1.0f;
    if (pivot) {
        int32_t rx, ry;
        transformed_ref(transform, rx, ry);
        midp::Graphics::image_pivot = true;
        midp::Graphics::pivot_x = float(x + rx);
        midp::Graphics::pivot_y = float(y + ry);
    }
    g->g.drawRegion(i->img, (frame % cols) * fw, (frame / cols) * fh, fw, fh, transform, x, y, midp::TOP | midp::LEFT);
    if (pivot) midp::Graphics::image_pivot = false;
}
void j_javax_microedition_lcdui_game_Sprite::transformed_ref(int32_t t, int32_t& rx, int32_t& ry) const {
    switch (t) {  // TRANS_* codes; the "- 1" as in the reference implementation
    default: rx = ref_x; ry = ref_y; break;                         // NONE
    case 1: rx = ref_x; ry = fh - ref_y - 1; break;                 // MIRROR_ROT180
    case 2: rx = fw - ref_x - 1; ry = ref_y; break;                 // MIRROR
    case 3: rx = fw - ref_x - 1; ry = fh - ref_y - 1; break;        // ROT180
    case 4: rx = ref_y; ry = ref_x; break;                          // MIRROR_ROT270
    case 5: rx = fh - ref_y - 1; ry = ref_x; break;                 // ROT90
    case 6: rx = ref_y; ry = fw - ref_x - 1; break;                 // ROT270
    case 7: rx = fh - ref_y - 1; ry = fw - ref_x - 1; break;        // MIRROR_ROT90
    }
}
void j_javax_microedition_lcdui_game_Sprite::m_setRefPixelPosition__II_V(int32_t px, int32_t py) {
    int32_t rx, ry;
    transformed_ref(transform, rx, ry);
    x = px - rx; y = py - ry;
}
// The reference pixel keeps its place on screen; 90 / 270 degree turns swap the bounds.
void j_javax_microedition_lcdui_game_Sprite::m_setTransform__I_V(int32_t t) {
    if (t < 0 || t > 7) jrt::throw_new("java/lang/IllegalArgumentException", "transform");
    int32_t ox, oy, nx, ny;
    transformed_ref(transform, ox, oy);
    transformed_ref(t, nx, ny);
    x += ox - nx; y += oy - ny;
    transform = t;
    const bool turned = t >= 4;
    w = turned ? fh : fw; h = turned ? fw : fh;
}
void j_javax_microedition_lcdui_game_TiledLayer::m_init__IILImageII_V(int32_t c, int32_t r, jobj img, int32_t tw, int32_t th) {
    cols = c; rows = r; image = img; cw = tw; ch = th;
    w = c * tw; h = r * th;
    cells.assign(size_t(std::max<int32_t>(0, c * r)), 0);
}
void j_javax_microedition_lcdui_game_TiledLayer::m_fillCells__IIIII_V(int32_t c, int32_t r, int32_t nc, int32_t nr, int32_t tile) {
    for (int32_t y = r; y < r + nr; ++y)
        for (int32_t x = c; x < c + nc; ++x) m_setCell__III_V(x, y, tile);
}
void j_javax_microedition_lcdui_game_TiledLayer::m_setCell__III_V(int32_t c, int32_t r, int32_t tile) {
    if (c < 0 || r < 0 || c >= cols || r >= rows) jrt::throw_index(c, cols);
    cells[size_t(r * cols + c)] = tile;
}
void j_javax_microedition_lcdui_game_TiledLayer::m_paint__LGraphics_V(jobj go) {
    if (!visible) return;
    auto* g = jrt::field<j_javax_microedition_lcdui_Graphics>(go);
    auto* i = jrt::field<j_javax_microedition_lcdui_Image>(image);
    int tc = std::max<int32_t>(1, i->m_getWidth___I() / std::max<int32_t>(1, cw));
    for (int32_t r = 0; r < rows; ++r)
        for (int32_t c = 0; c < cols; ++c) {
            int32_t t = cells[size_t(r * cols + c)];
            if (t <= 0) continue;  // animated tiles (negative) are not used by the games
            int32_t k = t - 1;
            g->g.drawRegion(i->img, (k % tc) * cw, (k / tc) * ch, cw, ch, 0, x + c * cw, y + r * ch, midp::TOP | midp::LEFT);
        }
}

// ======================================================================= RecordStore (one file per store)
namespace {
std::string rms_path(const std::string& name) {
    std::string safe;
    for (char c : name) safe.push_back((std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-') ? c : '_');
    return jrt::host().save_dir() + safe + ".rms";
}
std::map<std::string, jobj>& open_stores() { static std::map<std::string, jobj> m; return m; }
}
// File: "RMS1", record count, then per record its length and bytes (big-endian u32).
bool j_javax_microedition_rms_RecordStore::save() const {
    deep::prof::Scope prof(deep::prof::Save);
    std::vector<uint8_t> out;
    auto put32 = [&](uint32_t v) { out.push_back(uint8_t(v >> 24)); out.push_back(uint8_t(v >> 16)); out.push_back(uint8_t(v >> 8)); out.push_back(uint8_t(v)); };
    out.insert(out.end(), {'R', 'M', 'S', '1'});
    put32(uint32_t(records.size()));
    for (const auto& r : records) {
        put32(uint32_t(r.size()));
        out.insert(out.end(), r.begin(), r.end());
    }
    return deep::write_file_safely(rms_path(name), out.data(), out.size());
}
namespace {
// The whole file must parse: a short or damaged store is never taken for a valid one.
bool parse_rms(const std::vector<uint8_t>& d, std::vector<std::vector<uint8_t>>& records) {
    constexpr uint32_t kMaxRecords = 65536, kMaxRecord = 16u * 1024 * 1024;
    size_t at = 0;
    auto get32 = [&](uint32_t& v) {
        if (d.size() - at < 4) return false;
        v = uint32_t(d[at]) << 24 | uint32_t(d[at + 1]) << 16 | uint32_t(d[at + 2]) << 8 | d[at + 3];
        at += 4;
        return true;
    };
    uint32_t count = 0;
    if (d.size() < 4 || std::memcmp(d.data(), "RMS1", 4) != 0) return false;
    at = 4;
    if (!get32(count) || count > kMaxRecords) return false;
    std::vector<std::vector<uint8_t>> rs;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t len = 0;
        if (!get32(len) || len > kMaxRecord || d.size() - at < len) return false;
        rs.emplace_back(d.begin() + std::ptrdiff_t(at), d.begin() + std::ptrdiff_t(at + len));
        at += len;
    }
    if (at != d.size()) return false;
    records = std::move(rs);
    return true;
}
}
jobj j_javax_microedition_rms_RecordStore::m_openRecordStore__LStringZ_LRecordStore(jobj n, int32_t create) {
    std::string name = jrt::utf8(n);
    auto& stores = open_stores();
    auto it = stores.find(name);
    if (it != stores.end()) {
        static_cast<j_javax_microedition_rms_RecordStore*>(it->second.get())->open = true;
        return it->second;
    }
    auto* rs = new j_javax_microedition_rms_RecordStore();
    jobj o(rs);
    rs->name = name;
    const std::string path = rms_path(name), bak = deep::backup_path(path);
    std::vector<uint8_t> data;
    const bool have = deep::read_file(path, data);
    if (have && parse_rms(data, rs->records)) {
        // the store as saved
    } else if (deep::read_file(bak, data) && parse_rms(data, rs->records)) {
        // a save interrupted between its renames left the previous store as .bak
        std::fprintf(stderr, "RecordStore %s: restored from %s\n", name.c_str(), bak.c_str());
        if (!rs->save()) jrt::throw_new("javax/microedition/rms/RecordStoreException", name);
        std::remove(bak.c_str());
    } else if (have) {
        // Damaged: keep the file for recovery and start empty rather than overwrite it later.
        const std::string bad = path + ".bad";
        std::remove(bad.c_str());
        if (std::rename(path.c_str(), bad.c_str()) != 0) jrt::throw_new("javax/microedition/rms/RecordStoreException", name);
        std::fprintf(stderr, "RecordStore %s: damaged, moved to %s\n", name.c_str(), bad.c_str());
        rs->records.clear();
        if (!create) jrt::throw_new("javax/microedition/rms/RecordStoreNotFoundException", name);
    } else if (!create) {
        jrt::throw_new("javax/microedition/rms/RecordStoreNotFoundException", name);
    }
    rs->open = true;
    stores[name] = o;
    return o;
}
void j_javax_microedition_rms_RecordStore::m_deleteRecordStore__LString_V(jobj n) {
    std::string name = jrt::utf8(n);
    open_stores().erase(name);
    std::remove(deep::backup_path(rms_path(name)).c_str());  // never restored into the new store
    if (std::remove(rms_path(name).c_str()) != 0) jrt::throw_new("javax/microedition/rms/RecordStoreNotFoundException", name);
}
int32_t j_javax_microedition_rms_RecordStore::m_addRecord__ABII_I(jobj data, int32_t off, int32_t len) {
    records.push_back(data ? bytes_of(data, off, len) : std::vector<uint8_t>());
    if (!save()) {  // the record exists only once it is on disk
        records.pop_back();
        jrt::throw_new("javax/microedition/rms/RecordStoreFullException", name);
    }
    return int32_t(records.size());
}
jobj j_javax_microedition_rms_RecordStore::m_getRecord__I_AB(int32_t id) {
    if (id < 1 || size_t(id) > records.size()) jrt::throw_new("javax/microedition/rms/InvalidRecordIDException", std::to_string(id));
    const auto& r = records[size_t(id - 1)];
    if (r.empty()) return jobj();
    jobj a = jrt::Array<int8_t>::make(int32_t(r.size()));
    std::memcpy(jrt::array<int8_t>(a)->data(), r.data(), r.size());
    return a;
}

// ======================================================================= media, io
// MMAPI players over audio::Mixer: MIDI (TinySoundFont), AMR-NB and WAV clips. MIDP 2.0 states:
// UNREALIZED 100, REALIZED 200, PREFETCHED 300, STARTED 400, CLOSED 0. Listener events are queued
// and delivered by jrt::media_pump on the main thread under the jrt lock, never from the audio thread.
namespace {
enum : int32_t { CLOSED = 0, UNREALIZED = 100, REALIZED = 200, PREFETCHED = 300, STARTED = 400 };

struct MediaEvent { jobj player; const char* name; jobj data; };
std::vector<MediaEvent>& media_events() { static std::vector<MediaEvent> v; return v; }

jobj boxed_long(int64_t v) {
    auto* l = new j_java_lang_Long();
    l->value = v;
    return jobj(l);
}

struct AudioPlayer;
std::map<int, AudioPlayer*>& audio_players() { static std::map<int, AudioPlayer*> m; return m; }  // mixer voice -> player

struct AudioPlayer : j_java_lang_Object, j_javax_microedition_media_Player, j_javax_microedition_media_control_VolumeControl {
    const char* java_class_name() const override { return "javax/microedition/media/Player"; }
    int32_t state = UNREALIZED, level = 100;
    bool muted = false;
    int voice = 0;
    std::vector<jobj> listeners;

    ~AudioPlayer() override { drop_voice(); }
    void drop_voice() {
        if (!voice) return;
        audio_players().erase(voice);
        audio::Mixer::get().remove(voice);
        voice = 0;
    }
    void post(const char* name, jobj data) {
        if (!listeners.empty()) media_events().push_back({jobj(this), name, data});
    }
    void post_time(const char* name) { post(name, boxed_long(audio::Mixer::get().media_time(voice))); }
    void check_open() {
        if (state == CLOSED) jrt::throw_new("java/lang/IllegalStateException", "Player is closed");
    }
    void check_realized() {
        check_open();
        if (state == UNREALIZED) jrt::throw_new("java/lang/IllegalStateException", "Player is unrealized");
    }
    void apply_gain() { audio::Mixer::get().set_gain(voice, muted ? 0.0f : float(level) / 100.0f); }

    jobj m_getControl__LString_LControl(jobj type) override {
        check_realized();
        std::string t = jrt::utf8(type);
        if (t.find("VolumeControl") != std::string::npos) return jobj(this);
        return jobj();
    }
    int32_t m_getState___I() override { return state; }
    int64_t m_setMediaTime__J_J(int64_t t) override {
        check_realized();
        return audio::Mixer::get().set_media_time(voice, std::max<int64_t>(0, t));
    }
    void m_addPlayerListener__LPlayerListener_V(jobj l) override {
        check_open();
        if (l) listeners.push_back(l);
    }
    void m_realize___V() override {
        check_open();
        if (state < REALIZED) state = REALIZED;
    }
    void m_prefetch___V() override {
        m_realize___V();
        if (state < PREFETCHED) state = PREFETCHED;
    }
    void m_start___V() override {
        m_prefetch___V();
        if (state == STARTED) return;
        audio::Mixer::get().start(voice);
        state = STARTED;
        post_time("started");
    }
    void m_stop___V() override {
        check_open();
        if (state != STARTED) return;
        audio::Mixer::get().stop(voice);
        state = PREFETCHED;
        post_time("stopped");
    }
    void m_deallocate___V() override {
        check_open();
        if (state == STARTED) m_stop___V();
        if (state == PREFETCHED) { audio::Mixer::get().release(voice); state = REALIZED; }
    }
    void m_close___V() override {
        if (state == CLOSED) return;
        if (voice) audio::Mixer::get().stop(voice);
        state = CLOSED;
        post("closed", jobj());
        drop_voice();
    }
    void m_setLoopCount__I_V(int32_t n) override {
        check_open();
        if (state == STARTED) jrt::throw_new("java/lang/IllegalStateException", "Player is started");
        if (n == 0) jrt::throw_new("java/lang/IllegalArgumentException", "loop count 0");
        audio::Mixer::get().set_loops(voice, n < 0 ? -1 : n);
    }
    // VolumeControl: the level is kept while muted.
    int32_t m_getLevel___I() override { return level; }
    int32_t m_setLevel__I_I(int32_t l) override {
        l = std::max<int32_t>(0, std::min<int32_t>(100, l));
        if (l != level) {
            level = l;
            apply_gain();
            post("volumeChanged", jobj(this));
        }
        return level;
    }
    void m_setMute__Z_V(int32_t m) override {
        if ((m != 0) == muted) return;
        muted = m != 0;
        apply_gain();
        post("volumeChanged", jobj(this));
    }
};

// Locators (capture://video, device://tone...): accepted, never sound.
struct SilentPlayer : j_java_lang_Object, j_javax_microedition_media_Player, j_javax_microedition_media_control_VolumeControl {
    const char* java_class_name() const override { return "javax/microedition/media/Player"; }
    int32_t state = UNREALIZED, level = 100;
    jobj m_getControl__LString_LControl(jobj type) override {
        std::string t = jrt::utf8(type);
        if (t.find("VolumeControl") != std::string::npos) return jobj(this);
        return jobj();
    }
    int32_t m_getState___I() override { return state; }
    int64_t m_setMediaTime__J_J(int64_t t) override { return t; }
    void m_addPlayerListener__LPlayerListener_V(jobj) override {}
    void m_close___V() override { state = CLOSED; }
    void m_deallocate___V() override { if (state > REALIZED) state = REALIZED; }
    void m_prefetch___V() override { if (state < PREFETCHED) state = PREFETCHED; }
    void m_realize___V() override { if (state < REALIZED) state = REALIZED; }
    void m_setLoopCount__I_V(int32_t) override {}
    void m_start___V() override { state = STARTED; }
    void m_stop___V() override { if (state == STARTED) state = PREFETCHED; }
    int32_t m_getLevel___I() override { return level; }
    int32_t m_setLevel__I_I(int32_t l) override { level = std::max<int32_t>(0, std::min<int32_t>(100, l)); return level; }
    void m_setMute__Z_V(int32_t) override {}
};

// Decoded effects by their bytes. The games make an effect's player on its first play (DEEP
// ak.a(II) @46..92), and decoding the AMR on that frame delayed the sound on the Vita, so
// jrt::media_preload decodes the JAR's clips while the game loads.
std::map<std::vector<uint8_t>, std::shared_ptr<const audio::Clip>>& clip_cache() {
    static auto* m = new std::map<std::vector<uint8_t>, std::shared_ptr<const audio::Clip>>();
    return *m;
}
bool is_amr(const std::vector<uint8_t>& d) { return d.size() >= 6 && std::memcmp(d.data(), "#!AMR\n", 6) == 0; }
bool is_wav(const std::vector<uint8_t>& d) { return d.size() >= 12 && std::memcmp(d.data(), "RIFF", 4) == 0; }

std::shared_ptr<const audio::Clip> decode_clip(const std::vector<uint8_t>& data, std::string& error) {
    auto& cache = clip_cache();
    auto it = cache.find(data);
    if (it != cache.end()) return it->second;
    auto clip = std::make_shared<audio::Clip>();
    const bool ok = is_amr(data) ? audio::decode_amr(data.data(), data.size(), *clip, error) && clip->frames() > 0
                                 : audio::decode_wav(data.data(), data.size(), *clip, error);
    if (!ok) return nullptr;
    cache.emplace(data, clip);
    return clip;
}

std::vector<uint8_t> read_all(jobj stream) {
    if (auto* b = dynamic_cast<j_java_io_ByteArrayInputStream*>(stream.get()))
        return std::vector<uint8_t>(b->data.begin() + std::ptrdiff_t(std::min(b->pos, b->data.size())), b->data.end());
    auto* in = jrt::field<j_java_io_InputStream>(stream);
    std::vector<uint8_t> out;
    jobj buf = jrt::Array<int8_t>::make(4096);
    for (;;) {
        const int32_t n = in->m_read__ABII_I(buf, 0, 4096);
        if (n < 0) break;
        const auto* p = reinterpret_cast<const uint8_t*>(jrt::array<int8_t>(buf)->data());
        out.insert(out.end(), p, p + n);
    }
    return out;
}
}  // namespace

jobj j_javax_microedition_media_Manager::m_createPlayer__LInputStreamLString_LPlayer(jobj stream, jobj type) {
    if (!stream) jrt::throw_new("java/lang/IllegalArgumentException", "null stream");
    deep::prof::Scope prof(deep::prof::Audio);
    const std::vector<uint8_t> data = read_all(stream);
    const std::string mime = type ? jrt::utf8(type) : std::string();
    std::string error;
    int voice = 0;
    auto& mixer = audio::Mixer::get();
    // The content decides, as on the phones; the MIME type only names it in errors.
    if (data.size() >= 4 && std::memcmp(data.data(), "MThd", 4) == 0) {
        auto song = std::make_shared<audio::MidiSong>();
        if (audio::parse_midi(data.data(), data.size(), *song, error)) voice = mixer.add_midi(song);
    } else if (is_amr(data) || is_wav(data)) {
        if (auto clip = decode_clip(data, error)) voice = mixer.add_clip(clip);
    } else {
        error = "unsupported content";
    }
    if (!voice) jrt::throw_new("javax/microedition/media/MediaException", mime + ": " + (error.empty() ? "empty" : error));
    std::printf("media: %s, %u bytes, %lld ms\n", mime.c_str(), unsigned(data.size()), (long long)(mixer.duration(voice) / 1000));
    auto* p = new AudioPlayer();
    p->voice = voice;
    audio_players()[voice] = p;
    return jobj(p);
}
jobj j_javax_microedition_media_Manager::m_createPlayer__LString_LPlayer(jobj) { return jobj(new SilentPlayer()); }

std::shared_ptr<const audio::Clip> jrt::media_clip(const std::vector<uint8_t>& data) {
    if (!is_amr(data) && !is_wav(data)) return nullptr;
    std::string error;
    return decode_clip(data, error);
}
bool jrt::media_preload(const std::vector<uint8_t>& data) {
    if (!is_amr(data) && !is_wav(data)) return false;
    std::string error;
    return decode_clip(data, error) != nullptr;
}

void jrt::media_pump() {
    for (const audio::Ended& e : audio::Mixer::get().take_ended()) {
        auto it = audio_players().find(e.id);
        if (it == audio_players().end()) continue;
        AudioPlayer* p = it->second;
        if (e.final && p->state == STARTED) p->state = PREFETCHED;
        p->post("endOfMedia", boxed_long(e.media_us));
    }
    std::vector<MediaEvent> events;
    events.swap(media_events());
    for (auto& ev : events) {
        auto* p = dynamic_cast<AudioPlayer*>(ev.player.get());
        if (!p) continue;
        const std::vector<jobj> listeners = p->listeners;
        jobj name = jrt::string(ev.name);
        for (const jobj& l : listeners) {
            try {
                jrt::iface<j_javax_microedition_media_PlayerListener>(l)->m_playerUpdate__LPlayerLStringLObject_V(ev.player, name, ev.data);
            } catch (jrt::Throw& t) {
                std::fprintf(stderr, "playerUpdate: %s\n", jrt::utf8(t.obj->m_toString___LString()).c_str());
            }
        }
    }
}

jobj j_javax_microedition_io_Connector::m_open__LStringI_LConnection(jobj name, int32_t) {
    jrt::throw_new("javax/microedition/io/ConnectionNotFoundException", jrt::utf8(name));
}
jobj j_javax_microedition_io_Connector::m_open__LString_LConnection(jobj name) { return m_open__LStringI_LConnection(name, 3); }

// ======================================================================= micro3D
void j_com_mascotcapsule_micro3d_v3_Vector3D::m_set__LVector3D_V(jobj v) {
    auto* o = jrt::field<j_com_mascotcapsule_micro3d_v3_Vector3D>(v);
    f_x__I = o->f_x__I; f_y__I = o->f_y__I; f_z__I = o->f_z__I;
}
void j_com_mascotcapsule_micro3d_v3_Vector3D::m_unit___V() {
    double l = std::sqrt(double(f_x__I) * f_x__I + double(f_y__I) * f_y__I + double(f_z__I) * f_z__I);
    if (l <= 0) return;
    f_x__I = int32_t(std::lround(f_x__I * 4096.0 / l));
    f_y__I = int32_t(std::lround(f_y__I * 4096.0 / l));
    f_z__I = int32_t(std::lround(f_z__I * 4096.0 / l));
}

using AT = j_com_mascotcapsule_micro3d_v3_AffineTrans;
m3d::AffineTrans AT::value() const {
    m3d::AffineTrans a;
    int m[12] = {f_m00__I, f_m01__I, f_m02__I, f_m03__I, f_m10__I, f_m11__I, f_m12__I, f_m13__I, f_m20__I, f_m21__I, f_m22__I, f_m23__I};
    a.set(m);
    return a;
}
void AT::assign(const int32_t* m) {
    f_m00__I = m[0]; f_m01__I = m[1]; f_m02__I = m[2]; f_m03__I = m[3];
    f_m10__I = m[4]; f_m11__I = m[5]; f_m12__I = m[6]; f_m13__I = m[7];
    f_m20__I = m[8]; f_m21__I = m[9]; f_m22__I = m[10]; f_m23__I = m[11];
}
static void at_get(const AT* a, int32_t* m) {
    int32_t v[12] = {a->f_m00__I, a->f_m01__I, a->f_m02__I, a->f_m03__I, a->f_m10__I, a->f_m11__I, a->f_m12__I, a->f_m13__I,
                     a->f_m20__I, a->f_m21__I, a->f_m22__I, a->f_m23__I};
    std::memcpy(m, v, sizeof v);
}
// Fixed point 1.0 = 4096: rotation products >> 12, translations added.
static void at_mul(const int32_t* a, const int32_t* b, int32_t* o) {
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c)
            o[r * 4 + c] = int32_t((int64_t(a[r * 4]) * b[c] + int64_t(a[r * 4 + 1]) * b[4 + c] + int64_t(a[r * 4 + 2]) * b[8 + c]) >> 12);
        o[r * 4 + 3] = int32_t((int64_t(a[r * 4]) * b[3] + int64_t(a[r * 4 + 1]) * b[7] + int64_t(a[r * 4 + 2]) * b[11]) >> 12) + a[r * 4 + 3];
    }
}
void AT::m_mul__LAffineTrans_V(jobj b) {
    int32_t x[12], y[12], o[12];
    at_get(this, x);
    at_get(jrt::field<AT>(b), y);
    at_mul(x, y, o);
    assign(o);
}
void AT::m_mul__LAffineTransLAffineTrans_V(jobj a, jobj b) {
    int32_t x[12], y[12], o[12];
    at_get(jrt::field<AT>(a), x);
    at_get(jrt::field<AT>(b), y);
    at_mul(x, y, o);
    assign(o);
}
void AT::m_setIdentity___V() {
    static const int32_t id[12] = {4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096, 0};
    assign(id);
}
void AT::m_set__AI_V(jobj a) {
    auto* arr = jrt::array<int32_t>(a);
    if (arr->length() < 12) jrt::throw_index(11, arr->length());
    assign(arr->data());
}
void AT::m_set__LAffineTrans_V(jobj a) {
    int32_t m[12];
    at_get(jrt::field<AT>(a), m);
    assign(m);
}
static int32_t usin(int32_t a) { return j_com_mascotcapsule_micro3d_v3_Util3D::m_sin__I_I(a); }
static int32_t ucos(int32_t a) { return j_com_mascotcapsule_micro3d_v3_Util3D::m_cos__I_I(a); }
void AT::m_rotationX__I_V(int32_t a) {
    int32_t s = usin(a), c = ucos(a);
    int32_t m[12] = {4096, 0, 0, 0, 0, c, -s, 0, 0, s, c, 0};
    assign(m);
}
void AT::m_rotationY__I_V(int32_t a) {
    int32_t s = usin(a), c = ucos(a);
    int32_t m[12] = {c, 0, s, 0, 0, 4096, 0, 0, -s, 0, c, 0};
    assign(m);
}
void AT::m_rotationZ__I_V(int32_t a) {
    int32_t s = usin(a), c = ucos(a);
    int32_t m[12] = {c, -s, 0, 0, s, c, 0, 0, 0, 0, 4096, 0};
    assign(m);
}
// setRotationZ: rotationZ that keeps the translation (as J2ME-Loader's, where it is a deprecated
// alias of rotationZ, which sets only the 3x3 part).
void AT::m_setRotationZ__I_V(int32_t a) {
    int32_t t[3] = {f_m03__I, f_m13__I, f_m23__I};
    m_rotationZ__I_V(a);
    f_m03__I = t[0]; f_m13__I = t[1]; f_m23__I = t[2];
}
namespace {
struct IV { int32_t x, y, z; };
// Java int arithmetic: products and sums wrap.
int32_t wmul(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }
int32_t wsub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
IV icross(IV a, IV b) { return {wsub(wmul(a.y, b.z), wmul(a.z, b.y)), wsub(wmul(a.z, b.x), wmul(a.x, b.z)), wsub(wmul(a.x, b.y), wmul(a.y, b.x))}; }
// Vector3D.unit in 12-bit fixed point; a zero vector becomes (0, 0, 4096).
IV iunit(IV v) {
    uint32_t m = uint32_t(std::abs(v.x)) | uint32_t(std::abs(v.y)) | uint32_t(std::abs(v.z));
    int lz = 0;
    for (uint32_t b = 0x80000000u; b && !(m & b); b >>= 1) ++lz;
    int shift = lz - 17;
    if (shift > 0) { v.x <<= shift; v.y <<= shift; v.z <<= shift; }
    else if (shift < 0) { v.x >>= -shift; v.y >>= -shift; v.z >>= -shift; }
    int32_t i = int32_t(std::sqrt(double(int64_t(v.x) * v.x + int64_t(v.y) * v.y + int64_t(v.z) * v.z)));
    if (i == 0) return {0, 0, 4096};
    return {(v.x << 12) / i, (v.y << 12) / i, (v.z << 12) / i};
}
} // namespace
// lookAt(position, look direction, up), in fixed point as J2ME-Loader's micro3D: rows
// x = unit(look x up), y = unit(look x x), z = unit(look); translation = -row . position.
void AT::m_lookAt__LVector3DLVector3DLVector3D_V(jobj pos, jobj look, jobj up) {
    using V = j_com_mascotcapsule_micro3d_v3_Vector3D;
    if (!pos || !look || !up) jrt::throw_npe();
    auto* p = jrt::field<V>(pos);
    auto* l = jrt::field<V>(look);
    auto* u = jrt::field<V>(up);
    const IV lk{l->f_x__I, l->f_y__I, l->f_z__I}, upv{u->f_x__I, u->f_y__I, u->f_z__I};
    const int32_t mx = wsub(0, p->f_x__I), my = wsub(0, p->f_y__I), mz = wsub(0, p->f_z__I);
    auto tr = [&](IV r) { return int32_t(uint32_t(wmul(mx, r.x)) + uint32_t(wmul(my, r.y)) + uint32_t(wmul(mz, r.z)) + 2048u) >> 12; };
    IV r0 = iunit(icross(lk, upv));
    IV r1 = iunit(icross(lk, r0));
    IV r2 = iunit(lk);
    int32_t m[12] = {r0.x, r0.y, r0.z, tr(r0), r1.x, r1.y, r1.z, tr(r1), r2.x, r2.y, r2.z, tr(r2)};
    assign(m);
}

int32_t j_com_mascotcapsule_micro3d_v3_Util3D::m_sin__I_I(int32_t a) {
    return int32_t(std::lround(std::sin(double(a & 4095) * 6.283185307179586 / 4096.0) * 4096.0));
}

void j_com_mascotcapsule_micro3d_v3_Light::m_init__LVector3DII_V(jobj dir, int32_t di, int32_t amb) {
    m_setDirection__LVector3D_V(dir);
    light.dir_i_ = di;
    light.amb_ = amb;
}
void j_com_mascotcapsule_micro3d_v3_Light::m_setDirection__LVector3D_V(jobj d) {
    auto* v = jrt::field<j_com_mascotcapsule_micro3d_v3_Vector3D>(d);
    light.dir_ = m3d::Vector3D(v->f_x__I, v->f_y__I, v->f_z__I);
}
m3d::Effect3D j_com_mascotcapsule_micro3d_v3_Effect3D::value() const {
    m3d::Light* l = light ? &static_cast<j_com_mascotcapsule_micro3d_v3_Light*>(light.get())->light : nullptr;
    m3d::TextureM* t = sphere ? static_cast<j_com_mascotcapsule_micro3d_v3_Texture*>(sphere.get())->tex.get() : nullptr;
    return m3d::Effect3D(l, shading, semi, t);
}

void j_com_mascotcapsule_micro3d_v3_Texture::m_init__ABZ_V(jobj data, int32_t for_model) {
    std::vector<uint8_t> b = bytes_of(data);
    tex = std::make_shared<m3d::TextureM>();
    if (!tex->load(b.data(), b.size(), for_model != 0)) jrt::throw_new("java/lang/IllegalArgumentException", "texture");
    hd_texture(tex, recent_resource(b));
}
void j_com_mascotcapsule_micro3d_v3_Texture::m_init__LStringZ_V(jobj name, int32_t for_model) {
    std::vector<uint8_t> b = resource_or_throw(name);
    tex = std::make_shared<m3d::TextureM>();
    if (!tex->load(b.data(), b.size(), for_model != 0)) jrt::throw_new("java/io/IOException", jrt::utf8(name));
    hd_texture(tex, jrt::utf8(name));
}
void j_com_mascotcapsule_micro3d_v3_ActionTable::m_init__AB_V(jobj data) {
    std::vector<uint8_t> b = bytes_of(data);
    table = std::make_shared<m3d::ActionTableM>();
    if (!table->load(b.data(), b.size())) jrt::throw_new("java/lang/IllegalArgumentException", "action table");
}
void j_com_mascotcapsule_micro3d_v3_ActionTable::m_init__LString_V(jobj name) {
    std::vector<uint8_t> b = resource_or_throw(name);
    table = std::make_shared<m3d::ActionTableM>();
    if (!table->load(b.data(), b.size())) jrt::throw_new("java/io/IOException", jrt::utf8(name));
}
void j_com_mascotcapsule_micro3d_v3_Figure::m_init__AB_V(jobj data) {
    std::vector<uint8_t> b = bytes_of(data);
    fig = std::make_shared<m3d::FigureM>();
    if (!fig->load(b.data(), b.size())) jrt::throw_new("java/lang/IllegalArgumentException", "figure");
}
void j_com_mascotcapsule_micro3d_v3_Figure::m_init__LString_V(jobj name) {
    std::vector<uint8_t> b = resource_or_throw(name);
    fig = std::make_shared<m3d::FigureM>();
    if (!fig->load(b.data(), b.size())) jrt::throw_new("java/io/IOException", jrt::utf8(name));
}
void j_com_mascotcapsule_micro3d_v3_Figure::m_setPosture__LActionTableII_V(jobj t, int32_t a, int32_t f) {
    fig->setPosture(jrt::field<j_com_mascotcapsule_micro3d_v3_ActionTable>(t)->table.get(), a, f);
}
void j_com_mascotcapsule_micro3d_v3_Figure::m_setTexture__ALTexture_V(jobj arr) {
    auto* a = jrt::array<jobj>(arr);
    std::vector<m3d::TextureM*> ts;
    textures.clear();
    for (int32_t i = 0; i < a->length(); ++i) {
        jobj t = a->at(i);
        textures.push_back(t);
        ts.push_back(t ? static_cast<j_com_mascotcapsule_micro3d_v3_Texture*>(t.get())->tex.get() : nullptr);
    }
    fig->setTexture(ts);
}
void j_com_mascotcapsule_micro3d_v3_Figure::m_setTexture__LTexture_V(jobj t) {
    textures.assign(1, t);
    fig->setTexture(jrt::field<j_com_mascotcapsule_micro3d_v3_Texture>(t)->tex.get());
}
void j_com_mascotcapsule_micro3d_v3_FigureLayout::m_setAffineTrans__LAffineTrans_V(jobj a) {
    layout.setAffineTrans(jrt::field<AT>(a)->value());
}

using G3D = j_com_mascotcapsule_micro3d_v3_Graphics3D;
void G3D::m_bind__LGraphics_V(jobj g) {
    target = g;
    g3d.bind(&jrt::field<j_javax_microedition_lcdui_Graphics>(g)->g);
}
void G3D::m_release__LGraphics_V(jobj g) {
    g3d.release(g ? &jrt::field<j_javax_microedition_lcdui_Graphics>(g)->g : nullptr);
    target = jobj();
}
void G3D::m_renderFigure__LFigureIILFigureLayoutLEffect3D_V(jobj fo, int32_t x, int32_t y, jobj lo, jobj eo) {
    auto* f = jrt::field<j_com_mascotcapsule_micro3d_v3_Figure>(fo);
    auto* l = jrt::field<j_com_mascotcapsule_micro3d_v3_FigureLayout>(lo);
    auto* e = jrt::field<j_com_mascotcapsule_micro3d_v3_Effect3D>(eo);
    if (!target) jrt::throw_new("java/lang/IllegalStateException", "Graphics3D not bound");
    gfx::DisplayList* list = jrt::field<j_javax_microedition_lcdui_Graphics>(target)->g.list();
    g3d.begin_holds();
    if (list) {
        for (auto& t : f->textures)
            if (t) list->hold(static_cast<j_com_mascotcapsule_micro3d_v3_Texture*>(t.get())->tex);
    }
    g3d.renderFigure(f->fig.get(), x, y, l->layout, e->value());
}
void G3D::m_drawFigure__LFigureIILFigureLayoutLEffect3D_V(jobj f, int32_t x, int32_t y, jobj l, jobj e) {
    m_renderFigure__LFigureIILFigureLayoutLEffect3D_V(f, x, y, l, e);
    g3d.flush();
}
void G3D::m_renderPrimitives__LTextureIILFigureLayoutLEffect3DIIAIAIAIAI_V(jobj to, int32_t x, int32_t y, jobj lo, jobj eo,
                                                                         int32_t cmd, int32_t num, jobj v, jobj n, jobj t, jobj c) {
    if (!target) jrt::throw_new("java/lang/IllegalStateException", "Graphics3D not bound");
    auto* tex = to ? jrt::field<j_com_mascotcapsule_micro3d_v3_Texture>(to) : nullptr;
    gfx::DisplayList* list = jrt::field<j_javax_microedition_lcdui_Graphics>(target)->g.list();
    g3d.begin_holds();
    if (tex && list) list->hold(tex->tex);
    auto ptr = [](const jobj& a) -> const int32_t* { return a ? jrt::array<int32_t>(a)->data() : nullptr; };
    g3d.renderPrimitives(tex ? tex->tex.get() : nullptr, x, y, jrt::field<j_com_mascotcapsule_micro3d_v3_FigureLayout>(lo)->layout,
                         jrt::field<j_com_mascotcapsule_micro3d_v3_Effect3D>(eo)->value(), cmd, num, ptr(v), ptr(n), ptr(t), ptr(c));
}
// Mascot v3 command list (format as J2ME-Loader's Render.drawCommandList; GoF1 t builds
// VERSION_1_0, LINES | COLOR_PER_FACE | n << 16, vertices, colours, END). Layout and effect are
// copies: CENTER / projection / ATTRIBUTE commands only last for the list.
void G3D::m_drawCommandList__ALTextureIILFigureLayoutLEffect3DAI_V(jobj texs, int32_t x, int32_t y, jobj lo, jobj eo, jobj cmdso) {
    if (!target) jrt::throw_new("java/lang/IllegalStateException", "Graphics3D not bound");
    if (!cmdso || !lo || !eo) jrt::throw_npe();
    auto* arr = jrt::array<int32_t>(cmdso);
    const int32_t* c = arr->data();
    const int len = arr->length();
    if (len < 1) jrt::throw_index(0, 0);
    if (uint32_t(c[0]) != 0xFE000001u) jrt::throw_new("java/lang/IllegalArgumentException", "command list version");
    m3d::FigureLayout layout = jrt::field<j_com_mascotcapsule_micro3d_v3_FigureLayout>(lo)->layout;
    m3d::Effect3D effect = jrt::field<j_com_mascotcapsule_micro3d_v3_Effect3D>(eo)->value();
    int tex_index = 0;
    auto texture = [&]() -> jobj {
        if (!texs) return jobj();
        auto* t = jrt::array<jobj>(texs);
        return tex_index < t->length() ? t->data()[tex_index] : jobj();
    };
    auto need = [&](int i, int n) { if (i + n > len) jrt::throw_new("java/lang/IllegalArgumentException", "command list"); };
    static const int SIZES[8] = {0, 1, 2, 3, 4, 1, 0, 0};
    for (int i = 1; i < len;) {
        const int32_t cmd = c[i++];
        switch (uint32_t(cmd) & 0xFF000000u) {
        case 0x80000000u: return;                                   // END
        case 0x81000000u: i += cmd & 0xFFFFFF; break;               // NOP
        case 0x82000000u: g3d.flush(); break;                       // FLUSH
        case 0x83000000u: effect.setSemiTransparentEnabled((cmd & 8) != 0); break;  // ATTRIBUTE
        case 0x84000000u: need(i, 4); i += 4; break;                // CLIP: TODO when a game uses it
        case 0x85000000u: need(i, 2); layout.setCenter(c[i], c[i + 1]); i += 2; break;
        case 0x86000000u: { int t = cmd & 0xFFFFFF; if (t > 0 && t < 16) tex_index = t; break; }
        case 0x87000000u: break;                                    // AFFINE_INDEX: one matrix here
        case 0x90000000u: need(i, 2); layout.setScale(c[i], c[i + 1]); i += 2; break;
        case 0x91000000u: need(i, 2); layout.setParallelSize(c[i], c[i + 1]); i += 2; break;
        case 0x92000000u: need(i, 3); layout.setPerspective(c[i], c[i + 1], c[i + 2]); i += 3; break;
        case 0x93000000u: need(i, 4); layout.setPerspective(c[i], c[i + 1], c[i + 2], c[i + 3]); i += 4; break;
        case 0xA0000000u: need(i, 1); i += 1; break;                // AMBIENT_LIGHT, DIRECTION_LIGHT,
        case 0xA1000000u: need(i, 4); i += 4; break;                // THRESHOLD: primitives are not
        case 0xAF000000u: need(i, 3); i += 3; break;                // lit here yet
        default: {
            const int type = cmd & 0x07000000;
            if (type == 0 || cmd < 0) jrt::throw_new("java/lang/IllegalArgumentException", "command list");
            const int num = cmd >> 16 & 0xFF, size = SIZES[type >> 24];
            const int nv = num * 3 * size;
            const int vo = i;
            i += nv;
            const int no = i;
            if ((cmd & 0x300) == 0x200) i += num * 3;
            else if ((cmd & 0x300) == 0x300) i += nv;
            const int to = i;
            if (type == 0x05000000) i += (cmd & 0x3000) == 0x1000 ? 8 : (cmd & 0x3000) ? num * 8 : 0;
            else if ((cmd & 0x3000) == 0x3000) i += num * 2 * size;
            const int co = i;
            if ((cmd & 0xC00) == 0x400) i += 1;
            else if ((cmd & 0xC00) == 0x800) i += num;
            else if ((cmd & 0xC00) == 0xC00) i += num * size;
            if (i > len) jrt::throw_new("java/lang/IllegalArgumentException", "command list");
            jobj to_ = texture();
            auto* tex = to_ ? jrt::field<j_com_mascotcapsule_micro3d_v3_Texture>(to_) : nullptr;
            gfx::DisplayList* list = jrt::field<j_javax_microedition_lcdui_Graphics>(target)->g.list();
            g3d.begin_holds();
            if (tex && list) list->hold(tex->tex);
            g3d.renderPrimitives(tex ? tex->tex.get() : nullptr, x, y, layout, effect, cmd & ~0x00FF0000, num, c + vo,
                                 no < to ? c + no : nullptr, to < co ? c + to : nullptr, co < i ? c + co : nullptr);
        }
        }
    }
}
