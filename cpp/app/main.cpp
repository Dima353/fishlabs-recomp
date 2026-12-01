// Shared front end: window and GL context, the player's JAR, pad → phone keys, main loop.
// Desktop / Switch / PortMaster: SDL2 window + GL context. Vita: vitaGL directly (its SDL2 has no GL),
// SDL only for the pad.
#include "app/app.hpp"
#include "core/classfile.hpp"
#include "core/prof.hpp"
#include "app/audio_device.hpp"
#include "app/hints.hpp"
#include "app/language.hpp"
#include "app/menu_input.hpp"
#include "app/messages.hpp"
#include "app/platform.hpp"
#include "app/port_menu.hpp"
#include "app/port_options.hpp"
#include "app/rumble.hpp"
#include "app/settings.hpp"
#include "app/steer.hpp"
#include "app/text_input.hpp"
#if FL_VITA
#include "app/touch_vita.hpp"
#endif
#include "audio/mixer.hpp"
#include "jrt/lib.hpp"
#include "micro3d/graphics3d.hpp"
#if FL_OWN_GPU
#include "app/console.hpp"
#include "gfx/console_backend.hpp"
#else
#include "gfx/gl_backend.hpp"
#endif

#include <SDL.h>
#if FL_OWN_GPU
#elif FL_VITA
#include <vitaGL.h>
#include <psp2/power.h>
#elif defined(FL_GLES2)
#include <SDL_opengles2.h>
#else
#include <SDL_opengl.h>
#endif

#if defined(_WIN32)
#include <io.h>
#else
#include <dirent.h>
#endif
#if FL_SWITCH
#include <switch.h>
#endif

#include <cstdio>
#include <exception>
#if FL_CONSOLE
#include <sys/stat.h>
#endif
#include <cstdlib>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

std::vector<std::string> list_jars(const std::string& dir) {
    std::vector<std::string> out;
#if defined(_WIN32)
    _finddata_t fd;
    intptr_t h = _findfirst((dir + "*.jar").c_str(), &fd);
    if (h != -1) {
        do out.push_back(dir + fd.name); while (_findnext(h, &fd) == 0);
        _findclose(h);
    }
#else
    if (DIR* d = opendir(dir.empty() ? "." : dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 4 && (n.compare(n.size() - 4, 4, ".jar") == 0 || n.compare(n.size() - 4, 4, ".JAR") == 0))
                out.push_back(dir + n);
        }
        closedir(d);
    }
#endif
    return out;
}

// What a JAR is to this game: chosen by its manifest (the MIDlet class of MIDlet-1, any package),
// never by the file name or the language. The game's own JAR in any translation is `Game`; the
// JSR-184 (M3G) editions of the same game (GoF 1.2.9, GoF2 for other phones) are told apart by their
// .m3g files: the port draws Mascot Capsule (.mbac) only.
enum class JarKind { Other, Game, M3g, OtherBuild };

std::string manifest_midlet(const std::string& mf) {
    // Attributes may continue on lines starting with a space (JAR manifest rules).
    std::string text;
    for (size_t i = 0; i < mf.size(); ++i) {
        if (mf[i] == '\r') continue;
        if (mf[i] == '\n' && i + 1 < mf.size() && mf[i + 1] == ' ') { ++i; continue; }
        text += mf[i];
    }
    size_t at = text.find("MIDlet-1:");
    if (at == std::string::npos || (at > 0 && text[at - 1] != '\n')) return std::string();
    const size_t end = text.find('\n', at);
    std::string v = text.substr(at + 9, end == std::string::npos ? std::string::npos : end - at - 9);
    v = v.substr(v.rfind(',') == std::string::npos ? 0 : v.rfind(',') + 1);
    while (!v.empty() && v.front() == ' ') v.erase(0, 1);
    while (!v.empty() && v.back() == ' ') v.pop_back();
    const size_t dot = v.find_last_of("./");
    return dot == std::string::npos ? v : v.substr(dot + 1);
}

JarKind jar_kind(const deep::Jar& jar, const char* midlet) {
    deep::Bytes mf;
    if (!jar.read("META-INF/MANIFEST.MF", mf)) return JarKind::Other;
    if (manifest_midlet(std::string(mf.begin(), mf.end())) != midlet) return JarKind::Other;
    bool m3g = false, mbac = false;
    for (const auto& n : jar.names()) {
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".m3g") == 0) m3g = true;
        if (n.size() > 5 && n.compare(n.size() - 5, 5, ".mbac") == 0) mbac = true;
    }
    if (m3g && !mbac) return JarKind::M3g;
    // Same MIDlet, but are these the classes the executable was translated from? Translations of
    // one build share the signature (core/classfile.hpp); another build's logic would not match.
    const unsigned long long sig = app::game_info().class_signature;
    if (sig && deep::class_signature(jar) != sig) return JarKind::OtherBuild;
    return JarKind::Game;
}

// The first JAR in `dir` that is this game's; `m3g` / `other` name an M3G edition / another build
// of the game seen on the way.
bool find_jar(const std::string& dir, const char* midlet, deep::Jar& jar, std::string& path, std::string& m3g,
              std::string& other) {
    for (const auto& p : list_jars(dir)) {
        if (!jar.open(p)) continue;
        const JarKind k = jar_kind(jar, midlet);
        if (k == JarKind::Game) { path = p; return true; }
        if (k == JarKind::M3g && m3g.empty()) m3g = p;
        if (k == JarKind::OtherBuild && other.empty()) other = p;
    }
    return false;
}

}  // namespace
namespace app {
bool embedded_jar(const uint8_t** data, size_t* size);  // <build>/embedded/<id>/embedded_jar.cpp
}  // namespace app
namespace {

// A JAR in `dir` of this game under another name than GameInfo::jar_name (to say what to rename,
// or why it would not do): the right build first, else an M3G edition or another build.
std::string misnamed_jar(const std::string& dir, const char* midlet, JarKind& kind) {
    std::string out;
    kind = JarKind::Other;
    for (const auto& p : list_jars(dir)) {
        deep::Jar jar;
        if (!jar.open(p)) continue;
        const JarKind k = jar_kind(jar, midlet);
        if (k == JarKind::Game) { kind = k; return p; }
        if (k != JarKind::Other && out.empty()) { kind = k; out = p; }
    }
    return out;
}

#if FL_OWN_GPU
using Renderer = gfx::ConsoleBackend;
void save_bmp(const char*, int, int) {}
#else
using Renderer = gfx::GLBackend;
void save_bmp(const char* path, int w, int h) {
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    uint8_t hd[54] = {'B', 'M'};
    auto put = [&](int at, uint32_t v) { for (int i = 0; i < 4; ++i) hd[at + i] = uint8_t(v >> (8 * i)); };
    put(2, 54 + uint32_t(w * h * 4)); put(10, 54); put(14, 40); put(18, uint32_t(w)); put(22, uint32_t(h));
    hd[26] = 1; hd[28] = 32;
    std::fwrite(hd, 1, 54, f);
    for (size_t i = 0; i < px.size(); i += 4) { uint8_t b[4] = {px[i + 2], px[i + 1], px[i], 255}; std::fwrite(b, 1, 4, f); }
    std::fclose(f);
}
#endif

// A plain phone-key layout for games without their own (GameInfo::controls).
const app::Bind PLAIN_PAD[] = {
    {app::PAD_UP, {app::KEY_UP}}, {app::PAD_DOWN, {app::KEY_DOWN}}, {app::PAD_LEFT, {app::KEY_LEFT}}, {app::PAD_RIGHT, {app::KEY_RIGHT}},
    {app::PAD_LS_UP, {app::KEY_UP}}, {app::PAD_LS_DOWN, {app::KEY_DOWN}}, {app::PAD_LS_LEFT, {app::KEY_LEFT}}, {app::PAD_LS_RIGHT, {app::KEY_RIGHT}},
    {app::PAD_A, {app::KEY_FIRE}}, {app::PAD_B, {app::KEY_SOFT_RIGHT}}, {app::PAD_X, {app::KEY_NUM1}}, {app::PAD_Y, {app::KEY_NUM3}},
    {app::PAD_L, {app::KEY_NUM7}}, {app::PAD_R, {app::KEY_NUM9}}, {app::PAD_START, {app::KEY_SOFT_LEFT}}, {app::PAD_SELECT, {app::KEY_STAR}},
};
const app::Bind PLAIN_KEYBOARD[] = {
    {SDLK_UP, {app::KEY_UP}}, {SDLK_DOWN, {app::KEY_DOWN}}, {SDLK_LEFT, {app::KEY_LEFT}}, {SDLK_RIGHT, {app::KEY_RIGHT}},
    {SDLK_RETURN, {app::KEY_FIRE}}, {SDLK_SPACE, {app::KEY_FIRE}}, {SDLK_F1, {app::KEY_SOFT_LEFT}},
    {SDLK_ESCAPE, {app::KEY_SOFT_RIGHT}}, {SDLK_BACKSPACE, {app::KEY_SOFT_RIGHT}},
    {SDLK_KP_MULTIPLY, {app::KEY_STAR}}, {SDLK_HASH, {app::KEY_POUND}},
    {SDLK_0, {app::KEY_NUM0}}, {SDLK_1, {app::KEY_NUM1}}, {SDLK_2, {app::KEY_NUM2}}, {SDLK_3, {app::KEY_NUM3}}, {SDLK_4, {app::KEY_NUM4}},
    {SDLK_5, {app::KEY_NUM5}}, {SDLK_6, {app::KEY_NUM6}}, {SDLK_7, {app::KEY_NUM7}}, {SDLK_8, {app::KEY_NUM8}}, {SDLK_9, {app::KEY_NUM9}},
};
const app::Controls PLAIN_CONTROLS{PLAIN_PAD, int(sizeof PLAIN_PAD / sizeof PLAIN_PAD[0]),
                                   PLAIN_KEYBOARD, int(sizeof PLAIN_KEYBOARD / sizeof PLAIN_KEYBOARD[0])};

// Pads and keyboard -> phone keys through the game's bindings. Several inputs may share a
// phone key (d-pad and stick, R and ZR): the key goes up when the last of them is let go.
class Bindings {
public:
    Bindings(app::Game& game, const app::Controls& c)
        : game_(game), pad_(c.pad, c.pad_count), keyboard_(c.keyboard, c.keyboard_count) {}
    void pad(int input, bool down) { pad_.event(*this, input, down, app::steer_analog_input(input)); }
    void keyboard(int key, bool down) { keyboard_.event(*this, key, down, false); }
    // How far a stick direction is pushed (0..1, app/steer.hpp): the share of the turn rate the
    // phone key it holds gives while no digital input holds the same key.
    void pad_analog(int input, float share) {
        if (app::steer_analog_input(input)) share_[input - app::PAD_LS_UP] = share;
        publish();
    }
    // Scripted presses (FL_KEYS): raw phone keys.
    void phone(int key, bool down) { down ? press(key) : release(key); publish(); }
    // Lets go of every held key (the port menu opens over the game).
    void release_all() {
        for (Table* t : {&pad_, &keyboard_})
            for (int& k : t->held) if (k) { release(k); k = 0; }
        for (int i = 0; i < 128; ++i)
            while (refs_[i] > 0) release(i - 16);
        for (int& a : analog_refs_) a = 0;
        publish();
    }

private:
    struct Table {
        const app::Bind* bind; int count;
        std::vector<int> step, held;  // per binding: next key of a cycle, the key now down
        Table(const app::Bind* b, int n) : bind(b), count(n), step(size_t(n)), held(size_t(n)) {}
        void event(Bindings& out, int input, bool down, bool analog) {
            for (int i = 0; i < count; ++i) {
                if (bind[i].input != input) continue;
                if (down && !held[i]) {
                    int n = 1;
                    while (n < 3 && bind[i].keys[n]) ++n;
                    held[i] = bind[i].keys[step[i] % n];
                    step[i] = (step[i] + 1) % n;
                    if (analog) ++out.analog_refs(held[i]);
                    out.press(held[i]);
                } else if (!down && held[i]) {
                    if (analog && out.analog_refs(held[i]) > 0) --out.analog_refs(held[i]);
                    out.release(held[i]);
                    held[i] = 0;
                }
            }
            out.publish();
        }
    };
    int& refs(int key) { return refs_[size_t(key + 16) % 128]; }
    int& analog_refs(int key) { return analog_refs_[size_t(key + 16) % 128]; }
    void press(int key) { if (refs(key)++ == 0) game_.keyPressed(key); }
    void release(int key) { if (refs(key) > 0 && --refs(key) == 0) game_.keyReleased(key); }
    // The share each phone key gives (steer_set_scale): a key held by stick directions only gives
    // the most pushed one's; any other (keys, d-pad, buttons, scripted) gives 1.
    void publish() {
        float share[128];
        for (float& s : share) s = 0.0f;
        for (int i = 0; i < pad_.count; ++i) {
            const int in = pad_.bind[i].input;
            if (pad_.held[i] && app::steer_analog_input(in)) {
                float& s = share[size_t(pad_.held[i] + 16) % 128];
                s = std::max(s, share_[in - app::PAD_LS_UP]);
            }
        }
        for (int k = 0; k < 128; ++k) {
            // A key let go keeps its last share: the games read a release on their next tick,
            // which then still turns once (a stick let go must not turn that tick at full rate).
            const bool held = refs_[k] > 0;
            if (!held && published_[k] != 0.0f) {
                if (held_[k]) { held_[k] = false; app::steer_set_scale(k - 16, published_[k], false); }
                continue;
            }
            const bool analog_only = held && analog_refs_[k] >= refs_[k];
            const float s = analog_only ? share[k] : 1.0f;
            if (s != published_[k] || held != held_[k]) {
                published_[k] = s;
                held_[k] = held;
                app::steer_set_scale(k - 16, s, held);
            }
        }
    }

    app::Game& game_;
    Table pad_, keyboard_;
    int refs_[128] = {}, analog_refs_[128] = {};
    float share_[8] = {1, 1, 1, 1, 1, 1, 1, 1};  // per stick direction input (PAD_LS_UP ..)
    float published_[128] = {};
    bool held_[128] = {};
};

// SDL button -> app::Pad by label. SDL reports positions (hint below): on Nintendo pads the
// right face button (labelled A) comes as SDL B, the top one (X) as SDL Y.
int pad_input(SDL_JoystickID which, Uint8 button) {
    bool nintendo = FL_SWITCH;
#if !FL_SWITCH && SDL_VERSION_ATLEAST(2, 0, 12)
    if (SDL_GameController* c = SDL_GameControllerFromInstanceID(which)) {
        switch (SDL_GameControllerGetType(c)) {
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
#if SDL_VERSION_ATLEAST(2, 24, 0)
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
#endif
            nintendo = true; break;
        default: break;
        }
    }
#else
    (void)which;
#endif
    if (nintendo) {
        switch (button) {
        case SDL_CONTROLLER_BUTTON_A: return app::PAD_B;
        case SDL_CONTROLLER_BUTTON_B: return app::PAD_A;
        case SDL_CONTROLLER_BUTTON_X: return app::PAD_Y;
        case SDL_CONTROLLER_BUTTON_Y: return app::PAD_X;
        default: break;
        }
    }
    return button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT ? int(button) : -1;
}

void fatal_screen(const std::string& msg) {
    std::fprintf(stderr, "%s\n", msg.c_str());
#if FL_SWITCH
    consoleInit(nullptr);
    std::printf("%s\n\n%s\n", msg.c_str(), app::msg(app::Msg::PressPlusToExit).c_str());
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(nullptr);
    }
    consoleExit(nullptr);
#elif FL_OWN_GPU
    app::console_fatal(msg.c_str());
#elif !FL_VITA
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, app::game_info().title, msg.c_str(), nullptr);
#endif
}

// FL_KEYS="ms:code[:hold],...": scripted presses for headless checks. code: a MIDP key code,
// pN an app::Pad input (by label), kN an SDL keycode, both through the game's bindings; mN a left
// mouse click at window point (N / 10000, N % 10000); xN a stick axis N / 1000 (SDL order: 0 left
// X, 1 left Y) pushed to N % 1000 - 100 percent while held; rN mouse movement every frame while
// held, N / 1000 - 500 and N % 1000 - 500 pixels (steers in flight without taking the mouse).
constexpr Uint32 SDL_MOUSE_SCRIPTED = 0x7ffffff0u;
struct ScriptKey {
    long long at; char kind; int code; long long hold; bool down = false, done = false;
    long long last = -1; double cx = 0, cy = 0;  // rN: the last move and the pixels not sent yet
};
std::vector<ScriptKey> script_keys(const char* s = std::getenv("FL_KEYS")) {
    std::vector<ScriptKey> out;
    while (s && *s) {
        ScriptKey k{};
        char* end = nullptr;
        k.at = std::strtoll(s, &end, 10);
        if (*end != ':') break;
        ++end;
        k.kind = (*end == 'p' || *end == 'k' || *end == 'm' || *end == 'x' || *end == 'r') ? *end++ : 0;
        k.code = int(std::strtol(end, &end, 10));
        k.hold = 150;
        if (*end == ':') k.hold = std::strtoll(end + 1, &end, 10);
        out.push_back(k);
        s = *end == ',' ? end + 1 : end;
        if (!*end) break;
    }
    return out;
}

// FL_CONTROL=<dir> (desktop checks): a hidden window driven from outside while it runs.
// <dir>/keys: FL_KEYS presses, times from now; <dir>/snap: a .bmp path to save the next frame to;
// <dir>/quit: exit. Each file is deleted once taken.
std::string take_file(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return std::string();
    std::string text;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    std::fclose(f);
    std::remove(path.c_str());
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
    return text.empty() ? std::string(" ") : text;
}

} // namespace

namespace jrt { extern std::atomic<uint32_t> g_flushes; }  // midp.cpp: GameCanvas.flushGraphics calls

namespace app {
// Landscape canvas for a screen: the smallest integer scale k that brings the height to 360 or
// less (Switch 720 / 1080: 640x360 at 2x / 3x, Vita 544: 480x272 at 2x, 640x480: 320x240),
// but never under 240 lines while a smaller k fits. Width up to 2:1, the rest is bars.
// Interface size (ui_size: 1, 1.3, 1.5) divides the screen by k * size instead: 492x277 / 427x240
// on the Switch's 720 lines; such a canvas is fitted, not drawn at a whole scale (main loop).
static void landscape_canvas(int sw, int sh, float ui, int& w, int& h) {
    int k = std::max(1, (sh + 359) / 360);
    while (k > 1 && sh / k < 240) --k;
    if (!(ui > 1.0f)) {
        h = sh / k;
        w = std::min(sw / k, h * 2);
        return;
    }
    const float d = float(k) * ui;
    h = std::max(180, int(std::lround(float(sh) / d)));
    w = std::min(int(std::lround(float(sw) / d)), h * 2);
}

static void screen_size(int& sw, int& sh) {
#if FL_VITA
    sw = 960; sh = 544;
#elif FL_SWITCH
    sw = 1280; sh = 720;  // docked 1920x1080 gives the same canvas at 3x
#else
    sw = sh = 0;
#if !FL_PORTMASTER
    // A PC window of a given size (FL_WINDOW=1280x720) stands for that screen.
    if (const char* ws = std::getenv("FL_WINDOW"))
        if (std::sscanf(ws, "%dx%d", &sw, &sh) == 2 && sw > 0 && sh > 0) return;
    sw = sh = 0;
#endif
    SDL_DisplayMode mode;
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) == 0) {
        if (SDL_GetDesktopDisplayMode(0, &mode) == 0) { sw = mode.w; sh = mode.h; }
        // Left open: SDL_Init in main() takes it over.
    }
    if (sw <= 0 || sh <= 0) { sw = 1280; sh = 720; }
#endif
}

// The canvas in use; the main loop takes it again when the Screen option changes (canvas_update).
static std::atomic<int> g_canvas_w{0}, g_canvas_h{0};
static std::atomic<float> g_ui_scale{1.0f};
static void canvas_take() {
    g_ui_scale = 1.0f;
    int w = 0, h = 0;
    {
        w = game_info().canvas_w;
        h = game_info().canvas_h;
        // Widescreen games fill a landscape screen; the port menu's Screen = Portrait or
        // FL_PORTRAIT=1 keeps the original canvas.
        const char* portrait = std::getenv("FL_PORTRAIT");
        const bool keep = portrait ? *portrait && *portrait != '0' : settings::get("widescreen") == "portrait";
        if (game_info().widescreen && !keep) {
            int sw = 0, sh = 0;
            screen_size(sw, sh);
            float ui = float(std::atof(settings::get("ui_size").c_str()));
            if (const char* u = std::getenv("FL_UI_SIZE")) ui = float(std::atof(u));
            if (sw >= sh) {
                int bw = 0, bh = 0;
                landscape_canvas(sw, sh, 1.0f, bw, bh);
                landscape_canvas(sw, sh, ui, w, h);
                g_ui_scale = float(h) / float(bh);
            }
        }
        if (const char* c = std::getenv("FL_CANVAS")) {
            int a = 0, b = 0;
            if (std::sscanf(c, "%dx%d", &a, &b) == 2 && a > 0 && b > 0) { w = a; h = b; }
        }
    }
    g_canvas_h = h;
    g_canvas_w = w;
}
static int canvas_dim(int which) {
    if (!g_canvas_w.load()) canvas_take();  // the first call, before the main loop
    return which ? g_canvas_h.load() : g_canvas_w.load();
}
int canvas_w() { return canvas_dim(0); }
int canvas_h() { return canvas_dim(1); }
float ui_image_scale() { canvas_dim(0); return g_ui_scale.load(); }
// On the main thread, once a frame: a changed Screen option gives the new canvas at once. The
// games take their size from getWidth / getHeight into statics once (docs/deep/WIDESCREEN.md);
// GameInfo::canvas_changed sets those, while the menu has the game paused (`paused`).
static void canvas_update(Game& game) {
    static int serial = canvas_serial();
    if (serial == canvas_serial()) return;
    serial = canvas_serial();
    game.with_lock([] {
        const int w = g_canvas_w, h = g_canvas_h;
        canvas_take();
        if (w == g_canvas_w && h == g_canvas_h) return;
        std::printf("canvas: %dx%d\n", g_canvas_w.load(), g_canvas_h.load());
        if (game_info().canvas_changed) game_info().canvas_changed(g_canvas_w, g_canvas_h);
    });
}
}

int main(int argc, char** argv) {
#if FL_PSP
    app::console_init();  // 333 MHz before the JAR, the languages and the SoundFont load (again below)
#endif
    const app::GameInfo& info = app::game_info();
    std::string dir = argc > 1 ? std::string(argv[1]) : std::string(FL_DATA_ROOT) + (FL_CONSOLE && FL_DATA_SUBDIR ? fl_data_folder(info.id) + "/" : "");
    if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') {
        // A JAR given directly on the command line.
        if (dir.size() > 4 && (dir.compare(dir.size() - 4, 4, ".jar") == 0)) {
        } else {
            dir += '/';
        }
    }
#if FL_CONSOLE
    // The game's data folder (ux0:data/GoF2_j2me/, sdmc:/switch/gof2/ ...) is made on the first
    // start: the JAR is built in, so nothing else has to create it before the saves and the log.
    if (FL_DATA_SUBDIR) mkdir((std::string(FL_DATA_ROOT) + fl_data_folder(info.id)).c_str(), 0777);
    // Consoles: stdout and stderr (game prints, uncaught Java exceptions) go to <data>/log.txt.
    {
        std::string log = std::string(FL_DATA_ROOT) + (FL_DATA_SUBDIR ? fl_data_folder(info.id) + "/" : std::string()) + "log.txt";
        if (std::freopen(log.c_str(), "w", stdout)) {
            std::setvbuf(stdout, nullptr, _IOLBF, 0);
            std::freopen(log.c_str(), "a", stderr);
            std::setvbuf(stderr, nullptr, _IONBF, 0);
        }
        std::set_terminate([] {
            std::fprintf(stderr, "fatal: std::terminate (uncaught C++ exception)\n");
            std::fflush(nullptr);
            std::abort();
        });
    }
#endif
    deep::Jar jar;
    std::string jar_path;
    bool found = false;
    std::string m3g, other, misnamed;
    // The port's own messages before a game language is known: the system's language.
    app::settings::set_ui_lang(app::system_language() == "ru" ? "ru" : "en");
    // One JAR: the one given on the command line, else <dir>/<GameInfo::jar_name> (the same English
    // JAR the port is built from; the Russian texts are built in), else the one built into the
    // executable (cmake fl_embed_jar). A JAR on disk replaces the built-in one, but only the same
    // build passes jar_kind: the translated code and the port's own texts and art come from it.
    auto open_jar = [&](const std::string& p) {
        jar_path = p;
        if (!jar.open(p)) return false;
        const JarKind k = jar_kind(jar, info.midlet);
        if (k == JarKind::M3g) m3g = p;
        if (k == JarKind::OtherBuild) other = p;
        return k == JarKind::Game;
    };
    if (dir.size() > 4 && dir.compare(dir.size() - 4, 4, ".jar") == 0) {
        found = open_jar(dir);
    } else if (info.jar_name) {
        found = open_jar(dir + info.jar_name);
        if (!found && m3g.empty() && other.empty()) {
            JarKind k;
            const std::string p = misnamed_jar(dir, info.midlet, k);
            if (k == JarKind::Game) misnamed = p;
            if (k == JarKind::M3g) m3g = p;
            if (k == JarKind::OtherBuild) other = p;
        }
    } else {
        found = find_jar(dir, info.midlet, jar, jar_path, m3g, other);
    }
    // No JAR on disk for this game (none, or another build / edition / name next to it): the
    // built-in one, read from memory. A JAR given on the command line is not replaced.
    const bool jar_arg = dir.size() > 4 && dir.compare(dir.size() - 4, 4, ".jar") == 0;
    bool built_in = false;
    if (!found && !jar_arg) {
        const uint8_t* data = nullptr;
        size_t size = 0;
        if (app::embedded_jar(&data, &size)) {
            if (jar.open_compressed(data, size) && jar_kind(jar, info.midlet) == JarKind::Game) {
                if (!m3g.empty() || !other.empty() || !misnamed.empty())
                    std::printf("jar: %s not used (another build, edition or name), the built-in JAR instead\n",
                                (!m3g.empty() ? m3g : !other.empty() ? other : misnamed).c_str());
                found = built_in = true;
                jar_path.clear();
            } else {
                std::printf("jar: built-in JAR unusable: %s\n", jar.error().empty() ? "not this build" : jar.error().c_str());
            }
        }
    }
    if (!found) {
        auto file = [](const std::string& p) { return p.substr(p.find_last_of("/\\") + 1); };
        // What the game needs, after the reason (GameInfo::jar_hint_*).
        const char* hint = app::system_language() == "ru" ? info.jar_hint_ru : info.jar_hint_en;
        auto with_hint = [&](std::string m) { return hint ? m + " " + hint : m; };
        if (!m3g.empty()) fatal_screen(with_hint(app::msg(app::Msg::M3gJar, info.title, file(m3g))));
        else if (!other.empty())
            fatal_screen(with_hint(app::msg(app::Msg::OtherBuild, file(other), info.build_version ? info.build_version : "?")));
        else if (!misnamed.empty()) fatal_screen(app::msg(app::Msg::RenameJar, file(misnamed), info.jar_name));
        else fatal_screen(with_hint(app::msg(app::Msg::NoJar, info.title, dir.empty() ? app::msg(app::Msg::ThisFolder) : dir,
                                             info.jar_name ? info.jar_name : "*.jar")));
        return 1;
    }
    // Port settings and the game's languages (its own text and the built-in Russian).
    app::settings::load();
    app::languages_init(built_in ? std::string("(built in)") : jar_path, jar);
    if (info.register_options) info.register_options();  // first in their sections
    app::register_port_options();
    // Sound first: the MIDlet may start its music in startApp.
    {
        std::vector<std::string> dirs;
        // The JAR's folder (a built-in JAR has none: the data folder below).
        const size_t slash = jar_path.find_last_of("/\\");
        if (!built_in) dirs.push_back(slash == std::string::npos ? std::string() : jar_path.substr(0, slash + 1));
        if (const char* d = std::getenv("FL_SAVE_DIR")) dirs.push_back(std::string(d) + "/");
        if (!dir.empty() && (dir.back() == '/' || dir.back() == '\\')) dirs.push_back(dir);
        app::audio_open(dirs);
    }
    std::unique_ptr<app::Game> game = app::create_game();
    std::string err;
    if (!game->init(jar, err)) { fatal_screen(std::string(info.title) + ": " + err); return 1; }

    const char* snapshot = std::getenv("FL_SNAPSHOT");
    // Enhanced graphics are on by default; FL_ORIGINAL=1 gives the original look, FL_MSAA=n the samples.
    if (const char* o = std::getenv("FL_ORIGINAL")) m3d::Graphics3D::set_enhanced(std::atoi(o) == 0);
    if (const char* s = std::getenv("FL_MSAA")) m3d::Graphics3D::msaa_samples = std::atoi(s);
    int win_w = 960, win_h = 544;
    bool msaa_buffer = false;  // the frame buffer has samples to switch on and off
    // Button positions, not labels, on every pad; pad_input() turns them into labels.
    SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0", SDL_HINT_OVERRIDE);
#if FL_OWN_GPU
    // SDL for the clock and the sound only; the GPU, the pad and the screen are the console's own.
    SDL_Init(SDL_INIT_TIMER | SDL_INIT_AUDIO);
    app::console_init();
    Renderer gl;
    if (!gl.init()) { fatal_screen(app::msg(app::Msg::GpuFailed, info.title)); return 1; }
    win_w = gl.screen_w(); win_h = gl.screen_h();
#elif FL_VITA
    // Apps start at 333 MHz CPU and a slow GPU; the system allows 444 / 222 (as other Vita ports
    // set, Heroes Lore among them). GoF1's menu and GoF2's hangar were CPU- and GPU-bound.
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO);
    vglInitExtended(0, 960, 544, 0x1000000, m3d::Graphics3D::msaa_samples >= 4 ? SCE_GXM_MULTISAMPLE_4X : m3d::Graphics3D::msaa_samples >= 2 ? SCE_GXM_MULTISAMPLE_2X : SCE_GXM_MULTISAMPLE_NONE);
    msaa_buffer = m3d::Graphics3D::msaa_samples > 0;
    Renderer gl;
    gl.init(nullptr);
    // Straight at 960x544: a frame drawn larger and scaled down (sharp bilinear) costs the Vita GPU
    // 1.8x the pixels, and the canvas size scaled up looks soft without being faster.
    gfx::GLBackend::sharp_scale = false;
#else
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        fatal_screen(std::string("SDL: ") + SDL_GetError());
        return 1;
    }
#if defined(FL_GLES2)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    Uint32 flags = SDL_WINDOW_OPENGL;
#if FL_SWITCH
    win_w = 1280; win_h = 720;
#elif FL_PORTMASTER
    flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
#else
    const bool hidden = snapshot || std::getenv("FL_CONTROL");
    flags |= hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE;
    if (!hidden) { win_w = app::canvas_w() * 2; win_h = app::canvas_h() * 2; }  // 2x, integer
    if (const char* ws = std::getenv("FL_WINDOW")) std::sscanf(ws, "%dx%d", &win_w, &win_h);  // checks: 1280x720
#endif
    // Multisampling: the window gets 4x samples whatever the option says, so the option can switch
    // them on and off while the game runs (GL_MULTISAMPLE below); without them when the driver
    // refuses the format. FL_MSAA=n: that many, fixed.
    const char* env_msaa = std::getenv("FL_MSAA");
    const int msaa = env_msaa ? std::atoi(env_msaa) : 4;
    msaa_buffer = msaa > 0;
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, msaa > 0 ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, msaa > 0 ? msaa : 0);
    SDL_Window* win = SDL_CreateWindow(info.title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, win_w, win_h, flags);
    SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : nullptr;
    if (msaa > 0 && (!win || !ctx)) {
        std::printf("MSAA %dx unavailable (%s), without it\n", msaa, SDL_GetError());
        if (win) SDL_DestroyWindow(win);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
        m3d::Graphics3D::msaa_samples = 0;
        msaa_buffer = false;
        win = SDL_CreateWindow(info.title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, win_w, win_h, flags);
        ctx = win ? SDL_GL_CreateContext(win) : nullptr;
    }
    if (!win) { fatal_screen(std::string("window: ") + SDL_GetError()); return 1; }
    if (!ctx) { fatal_screen(std::string("OpenGL: ") + SDL_GetError()); return 1; }
    SDL_GL_SetSwapInterval(1);
    Renderer gl;
    if (!gl.init(SDL_GL_GetProcAddress)) { fatal_screen("OpenGL: shader setup failed"); return 1; }
#endif
    for (int i = 0; i < SDL_NumJoysticks(); ++i) if (SDL_IsGameController(i)) SDL_GameControllerOpen(i);
    // Button hints follow the last device used (app/hints.hpp): a pad's family, or the keyboard.
    auto pad_used = [](SDL_JoystickID which) {
        int type = 0;
#if SDL_VERSION_ATLEAST(2, 0, 12)
        if (SDL_GameController* c = SDL_GameControllerFromInstanceID(which)) type = int(SDL_GameControllerGetType(c));
#else
        (void)which;
#endif
        app::set_button_style(app::pad_button_style(type));
    };
#if !FL_CONSOLE && !FL_PORTMASTER
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        if (SDL_IsGameController(i)) { pad_used(SDL_JoystickGetDeviceInstanceID(i)); break; }
#endif
    std::printf("%s: %s, renderer %s, canvas %dx%d\n", info.title, built_in ? "built-in JAR" : jar_path.c_str(), Renderer::name(), app::canvas_w(), app::canvas_h());
    // The game paces its frames to the screen (midlet_game.cpp); the window may change screens.
    int display_hz = 0;
    auto check_display = [&] {
        int hz = 60;  // Vita, PSP, 3DS: 60 Hz panels (PSP and 3DS draw every second one)
#if !FL_VITA && !FL_OWN_GPU
        SDL_DisplayMode mode{};
        if (SDL_GetWindowDisplayMode(win, &mode) == 0 && mode.refresh_rate > 0) hz = mode.refresh_rate;
#endif
        if (hz != display_hz) game->display_hz(display_hz = hz);
    };
    check_display();

    gfx::DisplayList list;
    midp::Graphics g;
    m3d::Graphics3D g3d;
    Bindings bindings(*game, info.controls ? *info.controls : PLAIN_CONTROLS);
    // The port's settings live in the games' own Options pages: their Music / Graphics / Screen
    // rows open that section (take_port_menu_request); fire / A / Enter changes a value, Back / B /
    // Esc returns to the game's page, as the game's own pages do.
    app::PortMenu menu;
    if (info.menu_font) {
        // Russian's font is English's plus Cyrillic (DEEP): the menu can switch language live.
        const app::Language* lang = app::script_language();
        // A built-in language pack holds texts only (GoF2): its font comes from the game's JAR.
        auto font_from = [&](const deep::Jar& j) {
            auto f = info.menu_font(j);
            return f ? std::move(f) : info.menu_font(jar);
        };
        menu.set_font(font_from(lang ? *lang->jar : jar));
        for (const auto& l : app::languages()) menu.set_lang_font(l.code, font_from(*l.jar));
    }
    if (!menu.has_font()) menu.set_font(std::make_unique<app::MicroFont>());  // no font from the game
    // The pause is tracked on its own: Back closes the menu inside PortMenu::key before this runs,
    // so the menu's visibility cannot tell whether the game and audio are still paused.
    bool menu_paused = false;
    auto set_menu = [&](bool open, const std::string& section) {
        if (open == menu_paused) { if (!open) menu.close(); return; }
        menu_paused = open;
        if (open) {
            bindings.release_all();
            // From a game's Options page (a section): the game stays on that page, unnotified.
            game->set_paused(true, !section.empty());
            // Music keeps playing then, so a volume change is heard at once.
            if (section.empty()) app::audio_pause(true);
            menu.open(section);
        } else {
            menu.close();
            app::audio_pause(false);
            game->set_paused(false);
        }
    };
    struct Router {
        Bindings& b;
        app::PortMenu& menu;
        std::function<void(bool, const std::string&)> set_menu;
        // One logic on every device (docs/CONTROLS.md): on a menu the confirm button (pad A, the
        // label's button: Nintendo right, Xbox / PlayStation bottom; Enter) is the screen's confirm
        // key and the back buttons (B, Start, Select; Esc, Backspace) its back key (menu_input.hpp).
        // In flight every input keeps the game's binding. Held: input -> the phone key it pressed.
        std::map<int, int> role_held;
        bool space_held = false;     // Space pressed on a menu: swallowed, so is its release
        // True when the input was taken by its role on a menu.
        bool role(int input, bool confirm, bool down) {
            if (down) {
                if (role_held.count(input)) return true;
                const int k = confirm ? app::menu_confirm_key() : app::menu_back_key();
                if (!k) return false;
                role_held[input] = k;
                b.phone(k, true);
                return true;
            }
            auto it = role_held.find(input);
            if (it == role_held.end()) return false;
            b.phone(it->second, false);
            role_held.erase(it);
            return true;
        }
        // Select (Backspace) on a station screen: the right soft key, depart (menu_select_key).
        bool select(int input, bool down) {
            if (down) {
                if (role_held.count(input)) return true;
                const int k = app::menu_select_key();
                if (!k) return false;
                role_held[input] = k;
                b.phone(k, true);
                return true;
            }
            return role(input, false, false);
        }
        // L / R (Q / E, Page Up / Page Down) on a screen with tabs: left / right switch them.
        bool tab(int input, bool right, bool down) {
            if (down) {
                if (role_held.count(input)) return true;
                const int k = app::menu_tab_key(right);
                if (!k) return false;
                role_held[input] = k;
                b.phone(k, true);
                return true;
            }
            return role(input, false, false);
        }
        // Start (+): the button that opened a screen closes it. On a menu it is the back key; where
        // no label says "back" (DEEP's Russian pause menu: "Возобн.") but Start itself just opened
        // this screen (its soft key bar changed since Start went to the game's binding), it presses
        // the right soft key, which leaves every such screen. On DEEP's map it opens the map's menu.
        std::u16string start_labels;  // the soft key bar when Start last went to the game's binding
        uint32_t start_ms = 0;        // then (0: no screen opened by Start)
        bool start(int input, bool down) {
            if (!down) return role(input, false, false);
            if (role_held.count(input)) return true;
            int k = app::menu_start_key();
            if (!k) k = app::menu_back_key();
            if (!k && start_ms && app::menu_screen()) {
                const std::u16string labels = app::menu_bar_labels();
                if (!labels.empty() && labels != start_labels) k = app::KEY_SOFT_RIGHT;
            }
            if (k) {
                // Still armed: back from a page of that screen (Help) Start closes the screen too.
                role_held[input] = k;
                b.phone(k, true);
                return true;
            }
            start_labels = app::menu_bar_labels();
            start_ms = SDL_GetTicks() | 1;
            return false;
        }
        // Each frame: the screen Start opened is gone: forget it. It is forgotten once a menu was
        // seen and is gone again, or when none came within 5 s. (A fixed second without a menu
        // forgot it on the Vita, where DEEP's pause takes longer to come up: Start then went to
        // the game's own binding, the left soft key, and picked the selected row.)
        bool start_seen = false;
        void frame() {
            if (!start_ms) { start_seen = false; return; }
            if (app::menu_screen()) { start_seen = true; return; }
            if (start_seen || SDL_GetTicks() - start_ms > 5000) { start_ms = 0; start_seen = false; }
        }
        void menu_key(app::MenuKey k) { menu.key(k); if (!menu.is_open()) set_menu(false, std::string()); }
        void mouse_click(int x, int y) { menu.click(x, y); if (!menu.is_open()) set_menu(false, std::string()); }
        void pad(int input, bool down) {
            if (!menu.is_open()) {
                if (app::text_pad(input, down)) return;
                if (input == app::PAD_A && role(input, true, down)) return;
                if (input == app::PAD_START && start(input, down)) return;
                if (input == app::PAD_SELECT && select(input, down)) return;
                if ((input == app::PAD_B || input == app::PAD_SELECT) && role(input, false, down)) return;
                if ((input == app::PAD_L || input == app::PAD_R) && tab(input, input == app::PAD_R, down)) return;
                b.pad(input, down);
                return;
            }
            if (!down) return;
            switch (input) {
            case app::PAD_UP: case app::PAD_LS_UP: menu_key(app::MenuKey::Up); break;
            case app::PAD_DOWN: case app::PAD_LS_DOWN: menu_key(app::MenuKey::Down); break;
            case app::PAD_LEFT: case app::PAD_LS_LEFT: case app::PAD_L: menu_key(app::MenuKey::Left); break;
            case app::PAD_RIGHT: case app::PAD_LS_RIGHT: case app::PAD_R: menu_key(app::MenuKey::Right); break;
            case app::PAD_A: menu_key(app::MenuKey::Ok); break;
            case app::PAD_B: case app::PAD_START: case app::PAD_SELECT: menu_key(app::MenuKey::Back); break;
            default: break;
            }
        }
        void keyboard(int key, bool down) {
            if (!menu.is_open()) {
                // Enter confirms on every screen (the soft key labelled OK / Next / Yes, wherever
                // the screen puts it); Space does not confirm in menus (menu_input.hpp). Without a
                // soft key bar (flight) both keep the game's own binding.
                if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && role(key, true, down)) return;
                if (key == SDLK_BACKSPACE && select(key, down)) return;
                if ((key == SDLK_ESCAPE || key == SDLK_BACKSPACE) && role(key, false, down)) return;
                if ((key == SDLK_q || key == SDLK_PAGEUP) && tab(key, false, down)) return;
                if ((key == SDLK_e || key == SDLK_PAGEDOWN) && tab(key, true, down)) return;
                if (key == SDLK_SPACE) {
                    if (down && app::menu_screen()) { space_held = true; return; }
                    if (!down && space_held) { space_held = false; return; }
                }
                b.keyboard(key, down);
                return;
            }
            if (!down) return;
            switch (key) {
            case SDLK_UP: case SDLK_w: menu_key(app::MenuKey::Up); break;
            case SDLK_DOWN: case SDLK_s: menu_key(app::MenuKey::Down); break;
            case SDLK_LEFT: case SDLK_a: menu_key(app::MenuKey::Left); break;
            case SDLK_RIGHT: case SDLK_d: menu_key(app::MenuKey::Right); break;
            case SDLK_RETURN: case SDLK_KP_ENTER: menu_key(app::MenuKey::Ok); break;
            case SDLK_ESCAPE: case SDLK_BACKSPACE: menu_key(app::MenuKey::Back); break;
            default: break;
            }
        }
        void phone(int key, bool down) { if (!menu.is_open()) b.phone(key, down); }
    } input{bindings, menu, set_menu};
    auto pad = [&](int in, bool down) { input.pad(in, down); };
    // Several pads at once: an input is down while any pad holds it, so one pad letting go does
    // not release what another still holds. Held inputs are kept per SDL instance.
    std::map<SDL_JoystickID, std::set<int>> pad_held;
    std::map<int, int> pad_refs;
    auto pad_from = [&](SDL_JoystickID who, int in, bool down) {
        std::set<int>& mine = pad_held[who];
        if (down) {
            if (!mine.insert(in).second) return;
            if (pad_refs[in]++ == 0) pad(in, true);
        } else {
            if (!mine.erase(in)) return;
            if (--pad_refs[in] == 0) pad(in, false);
        }
    };
    // Sticks (and the mouse in flight) -> stick direction inputs and how far each is pushed
    // (app/steer.hpp): in flight the games' steering hooks scale the turn rate by it.
    app::SteerSticks sticks;
    struct SticksOut : app::SteerSticks::Out {
        std::function<void(int, int, bool)> from;
        Bindings* b = nullptr;
        void press(int who, int in, bool down) override { from(who, in, down); }
        void analog(int in, float share) override { b->pad_analog(in, share); }
    } sticks_out;
    sticks_out.from = [&](int who, int in, bool down) { pad_from(SDL_JoystickID(who), in, down); };
    sticks_out.b = &bindings;
    // Flight on screen with analog steering on (the option): the sticks' dead zone and the mouse.
    auto steer_flight = [&] { return app::steer_mode() != 0 && !menu.is_open() && app::steer_in_flight(); };
    // Flight on screen whatever the option: the right stick turns the camera (orbit_update).
    auto look_flight = [&] { return !menu.is_open() && app::steer_in_flight(); };
    // The mouse steers on PC only; held: taken in relative mode; fire: its left button holds FIRE.
    // Never in the hidden check window (FL_CONTROL): it would take the desktop's mouse.
    const bool mouse_steer_ok = !FL_CONSOLE && !FL_PORTMASTER && !std::getenv("FL_CONTROL");
    bool mouse_held = false, mouse_fire = false;
    // Triggers -> ZL / ZR past half, with hysteresis, per pad.
    struct Axes { int state[SDL_CONTROLLER_AXIS_MAX] = {}; };
    std::map<SDL_JoystickID, Axes> axis_state;
    auto axis = [&](SDL_JoystickID who, int a, int value) {
        static const int NEG[SDL_CONTROLLER_AXIS_MAX] = {app::PAD_LS_LEFT, app::PAD_LS_UP, app::PAD_RS_LEFT, app::PAD_RS_UP, -1, -1};
        static const int POS[SDL_CONTROLLER_AXIS_MAX] = {app::PAD_LS_RIGHT, app::PAD_LS_DOWN, app::PAD_RS_RIGHT, app::PAD_RS_DOWN, app::PAD_ZL, app::PAD_ZR};
        if (a < 0 || a >= SDL_CONTROLLER_AXIS_MAX) return;
        if (a < 4) {
            sticks.axis(int(who), a, value);
            sticks.update((long long)SDL_GetTicks(), steer_flight(), look_flight(), sticks_out);
            return;
        }
        int& state = axis_state[who].state[a];
        int now = value < -16000 ? -1 : value > 16000 ? 1 : (std::abs(value) < 8000 ? 0 : state);
        if (now == state) return;
        if (state) pad_from(who, state < 0 ? NEG[a] : POS[a], false);
        if (now) pad_from(who, now < 0 ? NEG[a] : POS[a], true);
        state = now;
    };
    // A pad that goes: what it still held is let go (SDL normally sends those releases itself) and
    // its handle is closed. Added pads are opened once (SDL also reports the pads open at start).
    auto pad_removed = [&](SDL_JoystickID who) {
        const auto it = pad_held.find(who);
        if (it != pad_held.end()) {
            const std::set<int> held = it->second;
            for (int in : held) pad_from(who, in, false);
            pad_held.erase(who);
        }
        axis_state.erase(who);
        sticks.pad_gone(int(who), sticks_out);
        if (SDL_GameController* c = SDL_GameControllerFromInstanceID(who)) SDL_GameControllerClose(c);
    };

    // Where the canvas is drawn in the window (drawable pixels), for the mouse.
    int view_x = 0, view_y = 0, view_w = 1, view_h = 1;
    // Window point -> canvas; false outside the picture.
    auto to_canvas = [&](int wx, int wy, int& cx, int& cy) {
#if !FL_VITA && !FL_OWN_GPU
        int ww = 1, wh = 1, dw = 1, dh = 1;
        SDL_GetWindowSize(win, &ww, &wh);
        SDL_GL_GetDrawableSize(win, &dw, &dh);
        wx = int((long long)wx * dw / std::max(1, ww));
        wy = int((long long)wy * dh / std::max(1, wh));
#endif
        cx = int((long long)(wx - view_x) * app::canvas_w() / std::max(1, view_w));
        cy = int((long long)(wy - view_y) * app::canvas_h() / std::max(1, view_h));
        return cx >= 0 && cy >= 0 && cx < app::canvas_w() && cy < app::canvas_h();
    };
    bool running = true;
    int frames = 0, frames_series = 0;
    std::vector<ScriptKey> keys = script_keys();
    const long long start_ms = (long long)SDL_GetTicks();
    long long snapshot_at = -1;
    if (const char* t = std::getenv("FL_SNAPSHOT_MS")) snapshot_at = std::atoll(t);
    while (running && !game->wants_quit()) {
#if FL_SWITCH
        if (!appletMainLoop()) break;
#elif FL_OWN_GPU
        if (!app::console_running()) break;
        // Through the router, as SDL pads.
        app::console_poll([](void* r, int pad, bool down) { static_cast<decltype(input)*>(r)->pad(pad, down); }, &input);
#endif
#if FL_VITA
        // The touch panel's corners: a pad of their own (-2), so the buttons and the panel add up.
        app::touch_poll([](void* f, int in, bool down) { (*static_cast<decltype(pad_from)*>(f))(SDL_JoystickID(-2), in, down); }, &pad_from);
#endif
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_KEYDOWN) app::set_button_style(app::ButtonStyle::keyboard);
            if (app::text_event(e)) continue;
            switch (e.type) {
            case SDL_QUIT: running = false; break;
            case SDL_CONTROLLERDEVICEADDED:  // `which`: the device index
                if (!SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(e.cdevice.which)))
                    SDL_GameControllerOpen(e.cdevice.which);
                break;
            case SDL_CONTROLLERDEVICEREMOVED: pad_removed(e.cdevice.which); break;  // the instance ID
            case SDL_CONTROLLERBUTTONDOWN:
            case SDL_CONTROLLERBUTTONUP:
                if (e.type == SDL_CONTROLLERBUTTONDOWN) pad_used(e.cbutton.which);
                pad_from(e.cbutton.which, pad_input(e.cbutton.which, e.cbutton.button), e.type == SDL_CONTROLLERBUTTONDOWN);
                break;
            case SDL_CONTROLLERAXISMOTION:
                if (std::abs(int(e.caxis.value)) > 16000) pad_used(e.caxis.which);
                axis(e.caxis.which, e.caxis.axis, e.caxis.value);
                break;
            case SDL_WINDOWEVENT: check_display(); break;
            case SDL_KEYDOWN: if (!e.key.repeat) input.keyboard(int(e.key.keysym.sym), true); break;
            case SDL_MOUSEMOTION:
                // In flight the mouse steers (app/steer.hpp): the first move takes it (relative
                // mode, the cursor hidden); leaving flight lets it go (below).
                if (e.motion.which == SDL_MOUSE_SCRIPTED) { sticks.mouse_move(e.motion.xrel, e.motion.yrel); break; }
                if (e.motion.which == SDL_TOUCH_MOUSEID || !mouse_steer_ok) break;
                if (!mouse_held && steer_flight()) {
                    mouse_held = SDL_SetRelativeMouseMode(SDL_TRUE) == 0;
                    app::set_button_style(app::ButtonStyle::keyboard);
                }
                if (mouse_held) sticks.mouse_move(e.motion.xrel, e.motion.yrel);
                break;
            case SDL_MOUSEBUTTONUP:
                if (mouse_fire && e.button.button == SDL_BUTTON_LEFT) { mouse_fire = false; input.phone(app::KEY_FIRE, false); }
                break;
            case SDL_MOUSEBUTTONDOWN: {
                // The mouse: menu rows and soft keys (menu_input.hpp), the port menu's rows.
                if (e.button.which == SDL_TOUCH_MOUSEID) break;
                app::set_button_style(app::ButtonStyle::keyboard);
                // Steering with the mouse in flight: the left button fires (held).
                if (mouse_held && e.button.button == SDL_BUTTON_LEFT && !menu.is_open()) {
                    if (!mouse_fire) { mouse_fire = true; input.phone(app::KEY_FIRE, true); }
                    break;
                }
                int cx = 0, cy = 0;
                const bool inside = to_canvas(e.button.x, e.button.y, cx, cy);
                const long long at = (long long)SDL_GetTicks() - start_ms;
                auto press = [&](const std::vector<int>& codes) {
                    long long t = at;
                    for (int code : codes) { keys.push_back(ScriptKey{t, 0, code, 80}); t += 180; }
                };
                if (menu.is_open()) {
                    if (e.button.button == SDL_BUTTON_LEFT) {
                        if (inside) input.mouse_click(cx, cy); else input.menu_key(app::MenuKey::Back);
                    } else if (e.button.button == SDL_BUTTON_RIGHT) {
                        input.menu_key(app::MenuKey::Back);
                    }
                } else if (e.button.button == SDL_BUTTON_LEFT && inside) {
                    press(app::menu_click(cx, cy, app::canvas_w(), app::canvas_h()));
                } else if (e.button.button == SDL_BUTTON_RIGHT && app::menu_screen()) {
                    const int back = app::menu_back_key();
                    press({back ? back : app::KEY_SOFT_RIGHT});
                }
                break;
            }
            case SDL_MOUSEWHEEL:
                if (e.wheel.y == 0) break;
                if (menu.is_open()) input.menu_key(e.wheel.y > 0 ? app::MenuKey::Up : app::MenuKey::Down);
                else if (app::menu_screen())
                    keys.push_back(ScriptKey{(long long)SDL_GetTicks() - start_ms, 0, e.wheel.y > 0 ? app::KEY_UP : app::KEY_DOWN, 50});
                break;
            case SDL_KEYUP: input.keyboard(int(e.key.keysym.sym), false); break;
            default: break;
            }
        }
        // Sticks and mouse once a frame (the mouse's speed, flight starting or ending); the mouse
        // is let go outside flight, and so is its fire.
        {
            const bool flight = steer_flight();
            sticks.update((long long)SDL_GetTicks(), flight, look_flight(), sticks_out);
            if (mouse_held && !flight) {
                SDL_SetRelativeMouseMode(SDL_FALSE);
                mouse_held = false;
            }
            if (mouse_fire && !mouse_held) { mouse_fire = false; input.phone(app::KEY_FIRE, false); }
        }
        // A game's Options page asked for a section (Music, Graphics, Screen).
        {
            std::string section;
            if (app::take_port_menu_request(section)) set_menu(true, section);
        }
        input.frame();
        const long long now = (long long)SDL_GetTicks();
        for (auto& k : keys) {
            const bool press = !k.down && !k.done && now - start_ms >= k.at;
            const bool release = k.down && !k.done && now - start_ms >= k.at + k.hold;
            if (k.kind == 'r' && k.down && !k.done && !release) {
                // Mouse movement while held: (code / 1000 - 500, code % 1000 - 500) px per 1/60 s,
                // whatever the frame rate.
                const long long t = now - start_ms;
                const double f = k.last < 0 ? 1.0 : double(t - k.last) * 60.0 / 1000.0;
                k.last = t;
                k.cx += (k.code / 1000 - 500) * f;
                k.cy += (k.code % 1000 - 500) * f;
                const int ix = int(k.cx), iy = int(k.cy);
                k.cx -= ix;
                k.cy -= iy;
                if (ix || iy) {
                    SDL_Event ev{};
                    ev.type = SDL_MOUSEMOTION;
                    ev.motion.which = SDL_MOUSE_SCRIPTED;
                    ev.motion.xrel = ix;
                    ev.motion.yrel = iy;
                    SDL_PushEvent(&ev);
                }
            }
            if (!press && !release) continue;
            if (k.kind == 'x') {
                // A stick axis of a scripted pad: axis code / 1000 at (code % 1000 - 100) percent.
                const int a = k.code / 1000, pct = k.code % 1000 - 100;
                axis(SDL_JoystickID(1000), a, press ? pct * 32767 / 100 : 0);
            }
            else if (k.kind == 'r') {}
            else if (k.kind == 'p') { if (press) app::set_button_style(app::pad_button_style(0)); pad(k.code, press); }
            else if (k.kind == 'm') {
                // A left click at window point (code / 10000, code % 10000), through the event queue.
                SDL_Event ev{};
                ev.type = press ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
                ev.button.button = SDL_BUTTON_LEFT;
                ev.button.x = k.code / 10000;
                ev.button.y = k.code % 10000;
                SDL_PushEvent(&ev);
            }
            else if (k.kind == 'k') {
                // Through the event queue, as typed: keyboard bindings or the name entry.
                SDL_Event ev{};
                ev.type = press ? SDL_KEYDOWN : SDL_KEYUP;
                ev.key.keysym.sym = SDL_Keycode(k.code);
                SDL_PushEvent(&ev);
                if (press && k.code >= 32 && k.code < 127) {
                    SDL_Event t{};
                    t.type = SDL_TEXTINPUT;
                    t.text.text[0] = char(k.code);
                    SDL_PushEvent(&t);
                }
            }
            else input.phone(k.code, press);
            (press ? k.down : k.done) = true;
        }
        app::text_frame();
        static const char* control = std::getenv("FL_CONTROL");
        std::string control_snap;
        if (control && frames % 8 == 0) {
            const std::string dir = control;
            if (!take_file(dir + "/quit").empty()) running = false;
            std::string more = take_file(dir + "/keys");
            for (auto& k : script_keys(more.c_str())) { k.at += now - start_ms; keys.push_back(k); }
            control_snap = take_file(dir + "/snap");
        }
        // The port menu's frame rate changed: pace the game again.
        static int fps_serial = app::frame_rate_serial();
        if (fps_serial != app::frame_rate_serial()) {
            fps_serial = app::frame_rate_serial();
            game->display_hz(display_hz);
        }
        game->tick(now);
        app::rumble_update(unsigned(now));
        app::audio_pump();

        app::canvas_update(*game);
        // Texture packs switched: every texture made so far, while nothing draws (port_options.cpp).
        if (app::take_texture_packs_change()) game->with_lock([] { jrt::apply_texture_packs(); });
        const int CW = app::canvas_w(), CH = app::canvas_h();
        g.begin(&list, CW, CH);
        const double paint_t0 = deep::prof::now_ms();
        game->paint(g, g3d);
        menu.paint(g);
#if !FL_VITA && !FL_OWN_GPU
        SDL_GL_GetDrawableSize(win, &win_w, &win_h);
#endif
#if !FL_OWN_GPU
        // Antialiasing on / off on the 4x buffer (GL_MULTISAMPLE; GLES: EXT_multisample_compatibility).
        {
            static int multisample = -1;
            const int want = m3d::Graphics3D::msaa_samples > 0 ? 1 : 0;
            if (want != multisample && msaa_buffer) {
                multisample = want;
                if (want) glEnable(0x809D); else glDisable(0x809D);
                while (glGetError() != 0) {}  // a GL without the switch: the buffer's setting stays
            }
            // The sharp-bilinear frame takes the same samples (audit F17).
            gfx::GLBackend::offscreen_samples = msaa_buffer && want ? m3d::Graphics3D::msaa_samples : 0;
        }
#else
        (void)msaa_buffer;  // PSP / 3DS: no multisampling
#endif
        gl.clear(0, 0, 0);
        // Integer scale when at least 2x fits (Switch: 2x handheld, 3x docked): the game's
        // one-pixel font and interface stay whole. Smaller screens (Vita 544 for a 320 canvas)
        // fit the largest rectangle with the canvas aspect. FL_SCALE=fit forces the fit.
        int vw = win_w, vh = int((long long)win_w * CH / CW);
        if (vh > win_h) { vh = win_h; vw = int((long long)win_h * CW / CH); }
        // A larger interface (ui_size) gives a canvas that is no whole fraction of the screen: fit it.
        const bool force_fit = app::settings::get("scale") == "fit" || app::ui_image_scale() < 1.0f;
        const int k = std::min(win_w / CW, win_h / CH);
        if (k >= 2 && !force_fit) { vw = CW * k; vh = CH * k; }
        const double present_t0 = deep::prof::now_ms();
        gl.present(list, (win_w - vw) / 2, (win_h - vh) / 2, vw, vh, win_h);
        view_x = (win_w - vw) / 2; view_y = (win_h - vh) / 2; view_w = vw; view_h = vh;
        ++frames;
        // Every 5 s into log.txt: screen and game frames per second, the time the frame's drawing
        // (game paint: the list built) and its submission to the GPU took, and the list's size.
        // What a slow console spends its frame on, from a player's log. FL_STATS=1: on a PC too.
        static const bool stats_on = FL_CONSOLE || std::getenv("FL_STATS") != nullptr;
        if (stats_on) {
            static double t_start = deep::prof::now_ms(), paint_sum = 0, present_sum = 0;
            static unsigned n = 0, flushes0 = jrt::g_flushes.load();
            static size_t cmds_sum = 0, verts_sum = 0;
            const double t_end = deep::prof::now_ms();
            paint_sum += present_t0 - paint_t0;
            present_sum += t_end - present_t0;
            cmds_sum += list.cmds.size();
            verts_sum += list.verts.size();
            ++n;
            // Also into <data>/stats.txt, opened for each line: log.txt has lost these lines on
            // the Vita (two FILE streams on one file); this file has one writer.
            static const std::string stats_path = std::string(FL_DATA_ROOT) + (FL_DATA_SUBDIR ? fl_data_folder(info.id) + "/" : std::string()) + "stats.txt";
            static const bool stats_started = [] {
                if (FILE* f = std::fopen(stats_path.c_str(), "w")) {
                    std::fputs("stats: started (every 5 s: screen and game fps, paint / present ms, list size)\n", f);
                    std::fclose(f);
                }
                return true;
            }();
            (void)stats_started;
            if (t_end - t_start >= 5000.0) {
                const double s = (t_end - t_start) / 1000.0;
                const unsigned fl = jrt::g_flushes.load();
                // Per game frame: the game thread's micro3D (cover: the cover check within it),
                // Thread.sleep and frame handover; per screen frame: the buffer swap (GPU wait).
                using namespace deep::prof;
                const unsigned taken = g_frames_taken.exchange(0);
                const double gf = std::max(1u, fl - flushes0);
                auto take = [](Kind k) { const double ms = double(g_acc[k].us.exchange(0)) / 1000.0; g_acc[k].n = 0; return ms; };
                const double r3d = take(Kind::Render3D), cov = take(Kind::Cover), slp = take(Kind::Sleep), hand = take(Kind::Handoff), swp = take(Kind::Swap);
                const double srt = take(Kind::Sort3D), emi = take(Kind::Emit3D);  // within 3d
                const unsigned figs = g_figures.exchange(0), culled = g_figures_culled.exchange(0), posed = g_posed.exchange(0), queued = g_queued.exchange(0);
                const double work = take(Kind::FrameWork), publish_copy = take(Kind::PublishCopy);
                const double screen_copy = take(Kind::ScreenCopy), pace_wait = take(Kind::PaceWait);
                const double tick_gil = take(Kind::TickGil), paint_gil = take(Kind::PaintGil);
                char line[700];  // %zu is not in the Vita's printf
                std::snprintf(line, sizeof line, "stats: screen %.1f fps, game %.1f fps, new frames %.1f fps, paint %.1f ms, present %.1f ms, swap %.1f ms, "
                              "screen copy %.2f ms, GIL wait tick %.2f ms / paint %.2f ms; game frame: work %.1f ms, publish copy %.2f ms, pace wait %.1f ms; 3d %.1f ms (cover %.1f, sort %.1f, emit %.1f), sleep %.1f ms, handoff %.1f ms; %lu commands, %lu vertices; "
                              "per game frame %.0f figures (+%.0f culled whole), %.0f vertices posed, %.0f triangles queued\n",
                              double(n) / s, gf / s, taken / s, paint_sum / n, present_sum / n, swp / n, screen_copy / n, tick_gil / n, paint_gil / n, work / gf, publish_copy / gf, pace_wait / gf, r3d / gf, cov / gf, srt / gf, emi / gf, slp / gf, hand / gf,
                              (unsigned long)(cmds_sum / n), (unsigned long)(verts_sum / n), figs / gf, culled / gf, posed / gf, queued / gf);
                std::fputs(line, stdout);
                std::fflush(stdout);
                if (FILE* f = std::fopen(stats_path.c_str(), "a")) { std::fputs(line, f); std::fclose(f); }
                t_start = t_end; paint_sum = present_sum = 0; n = 0; flushes0 = fl; cmds_sum = verts_sum = 0;
            }
        }
        // FL_SNAPSHOT_EVERY=ms: also a numbered series <snapshot>.<n>.bmp, one per period
        // (from FL_SNAPSHOT_FROM ms on: checks of a few frames in a row).
        static const long long every = [] { const char* s = std::getenv("FL_SNAPSHOT_EVERY"); return s ? std::atoll(s) : 0LL; }();
        static const long long from = [] { const char* s = std::getenv("FL_SNAPSHOT_FROM"); return s ? std::atoll(s) : 0LL; }();
        if (snapshot && every > 0 && now - start_ms >= from + every * (frames_series + 1)) {
            const std::string p = std::string(snapshot) + "." + std::to_string(++frames_series) + ".bmp";
            save_bmp(p.c_str(), win_w, win_h);
        }
#if FL_OWN_GPU
        if (frames % 300 == 1) {  // every 10 s at 30 frames per second, into log.txt
            unsigned used = 0, free = 0;
            app::console_memory(used, free);
            std::printf("memory: heap %u KB in use, %u KB free\n", used, free);
        }
#endif
        if (control_snap.size() > 1) {
            save_bmp(control_snap.c_str(), win_w, win_h);
            std::printf("snapshot %s at %lld ms\n", control_snap.c_str(), now - start_ms);
            std::fflush(stdout);
        }
        if (snapshot && (snapshot_at >= 0 ? now - start_ms >= snapshot_at : frames >= 3)) {
            save_bmp(snapshot, win_w, win_h);
            std::printf("snapshot %s (%dx%d)\n", snapshot, win_w, win_h);
            // Checks: the same frame again without filtering and haze (MSAA stays as created).
            if (const char* orig = std::getenv("FL_SNAPSHOT_ORIGINAL")) {
                gfx::DisplayList plain = list;
                plain.fog = gfx::Fog{};
                for (const gfx::Cmd& c : plain.cmds)
                    if (c.tex) const_cast<gfx::TextureSource*>(c.tex)->filter = false;
                gl.clear(0, 0, 0);
                gl.present(plain, (win_w - vw) / 2, (win_h - vh) / 2, vw, vh, win_h);
                save_bmp(orig, win_w, win_h);
                std::printf("snapshot %s (original look)\n", orig);
            }
            break;
        }
#if FL_OWN_GPU
        // gl.draw showed the frame.
#elif FL_VITA
        {
            deep::prof::Scope prof(deep::prof::Swap);
            vglSwapBuffers(app::text_system_dialog() ? GL_TRUE : GL_FALSE);  // the IME dialog draws over the game
        }
#else
        SDL_GL_SwapWindow(win);
#endif
        {
            using namespace deep::prof;
            static double last = now_ms();
            const double t = now_ms();
            report("screen frame", t - last, {Upload});
            last = t;
        }
    }
    std::printf("main loop ended: %s\n", game->wants_quit() ? "the game quit" : "window closed / applet exit");
    app::rumble_stop();
    app::audio_close();
    gl.purge();
#if !FL_VITA && !FL_OWN_GPU
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(win);
#endif
    SDL_Quit();
    // Translated MIDlets may still have Java threads running: end without static destructors.
    std::fflush(nullptr);
    std::_Exit(0);
}
