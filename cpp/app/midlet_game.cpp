#include "app/midlet_game.hpp"
#include "core/prof.hpp"

#include "app/language.hpp"
#include "app/menu_input.hpp"
#include "app/messages.hpp"
#include "app/platform.hpp"
#include "app/port_options.hpp"
#include "app/rumble.hpp"
#include "app/settings.hpp"
#include "jrt/lib.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <map>
#include <mutex>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#endif

namespace app {
namespace {

// GameCanvas.getKeyStates bits for a phone key code (game actions; digits as on the keypad).
int32_t key_bit(int code) {
    switch (code) {
    case KEY_UP: case KEY_NUM2: return 1 << 1;
    case KEY_LEFT: case KEY_NUM4: return 1 << 2;
    case KEY_RIGHT: case KEY_NUM6: return 1 << 5;
    case KEY_DOWN: case KEY_NUM8: return 1 << 6;
    case KEY_FIRE: case KEY_NUM5: return 1 << 8;
    default: break;
    }
    static const int SE[4] = {KEY_NUM1, KEY_NUM3, KEY_NUM7, KEY_NUM9};
    const int* game = game_info().game_keys ? game_info().game_keys : SE;
    for (int i = 0; i < 4; ++i) if (code == game[i]) return 1 << (9 + i);  // GAME_A..GAME_D
    return 0;
}

// Game frame rate (docs/deep/TIMING.md). DEEP scales its logic by currentTimeMillis deltas but
// truncates some of them (dt / 5 for the pitch return, dt * input / 3 for turning, dt / 10 ...),
// so a free-running loop (DeepMIDlet.run sleeps 2 ms: ~375 frames per second on a PC, dt 2-3)
// loses those terms. The game therefore runs at about 60 frames per second in step with the
// screen: flushGraphics waits until the front end takes the frame, and the front end takes a
// new one every k-th vsync, k = round(refresh / 60) when that lands within 50-75 frames per
// second (60 Hz and 120 Hz: 60, 144 Hz: 72, 75 Hz: 75), else on a 60 Hz clock.
// FL_FPS=N fixes the rate, FL_FPS=0 is the original free-running loop.
int env_fps() {
    const char* s = std::getenv("FL_FPS");
    return s ? std::max(0, std::atoi(s)) : -1;
}

double frame_ms_for(int hz) {
    const int fixed = env_fps();
    if (fixed >= 0) return fixed > 0 ? 1000.0 / fixed : 0.0;
    // The port menu's frame rate (port_options.hpp): 30 / 20, or 0 for the screen's.
    if (const int chosen = frame_rate(); chosen > 0) return 1000.0 / chosen;
    if (hz > 0) {
        const int k = std::max(1, (hz + 30) / 60);
        if (hz >= 50 * k && hz <= 75 * k) return 1000.0 * k / hz;
    }
    return 1000.0 / 60;
}

double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

class MidletGame : public Game, public jrt::Host {
public:
    explicit MidletGame(void (*reg)()) : register_(reg), frame_ms_(frame_ms_for(0)) {}

    void display_hz(int hz) override {
        std::lock_guard<std::mutex> lock(pace_mutex_);
        frame_ms_ = frame_ms_for(hz);
        // Up to half a vsync early still counts as on time.
        early_ms_ = hz > 0 ? std::min(4.0, 500.0 / hz) : 4.0;
        if (frame_ms_ > 0) std::printf("frame pacing: %d Hz screen, game at %.1f frames per second\n", hz, 1000.0 / frame_ms_);
        else std::printf("frame pacing: off (FL_FPS=0, the original free-running loop)\n");
    }

    bool init(const deep::Jar& jar, std::string& error) override {
        jar_ = &jar;
        deep::Bytes mf;
        if (jar.read("META-INF/MANIFEST.MF", mf)) parse_manifest(std::string(mf.begin(), mf.end()));
        std::string midlet = manifest_["MIDlet-1"];
        size_t c = midlet.rfind(',');
        std::string cls = c == std::string::npos ? midlet : midlet.substr(c + 1);
        while (!cls.empty() && (cls.front() == ' ')) cls.erase(0, 1);
        while (!cls.empty() && (cls.back() == ' ' || cls.back() == '\r')) cls.pop_back();
        for (auto& ch : cls) if (ch == '.') ch = '/';
        if (cls.empty()) { error = msg(Msg::NoMidlet); return false; }
        save_dir_ = settings::data_dir();
        if (!save_dir_.empty()) {
#if defined(_WIN32)
            _mkdir(save_dir_.c_str());
#else
            mkdir(save_dir_.c_str(), 0777);
#endif
        }
        jrt::set_host(this);
        register_();
        preload_clips(jar);
        jrt::GilHold hold;
        try {
            midlet_ = jrt::new_instance(cls.c_str());
            jrt::field<j_javax_microedition_midlet_MIDlet>(midlet_)->m_startApp___V();
        } catch (jrt::Throw& t) {
            error = "MIDlet start: " + jrt::utf8(t.obj->m_toString___LString());
            return false;
        }
        return true;
    }

    void tick(long long) override {
        if (paused_) return;
        const double lock_start = deep::prof::now_ms();
        jrt::GilHold hold(!nonblocking_display_);
        deep::prof::add_ms(deep::prof::TickGil, deep::prof::now_ms() - lock_start);
        if (!hold) return;
        try {
            jrt::media_pump();
            jobj cur = jrt::current_displayable();
            if (auto* canvas = dynamic_cast<j_javax_microedition_lcdui_Canvas*>(cur.get()))
                if (!dynamic_cast<j_javax_microedition_lcdui_game_GameCanvas*>(canvas)) canvas->m_serviceRepaints___V();
        } catch (jrt::Throw& t) {
            std::fprintf(stderr, "paint: %s\n", jrt::utf8(t.obj->m_toString___LString()).c_str());
        }
    }

    void paint(midp::Graphics& g, m3d::Graphics3D&) override {
        gfx::DisplayList* out = g.list();
        if (!out) return;
        // Paused (this thread holds the lock): the last frame, unless the canvas changed under it
        // (the Screen option): then black until the game draws at the new size.
        if (paused_) {
            if (have_frame_ && shown_.width == out->width && shown_.height == out->height) *out = shown_;
            return;
        }
        const double lock_start = deep::prof::now_ms();
        jrt::GilHold hold(!nonblocking_display_);
        const double t = now_ms();
        deep::prof::add_ms(deep::prof::PaintGil, t - lock_start);
        // A new game frame on every k-th vsync; the ones between repeat it.
        bool take = false;
        if (hold) {
            std::lock_guard<std::mutex> lock(pace_mutex_);
            if (produced_ != consumed_ && (frame_ms_ <= 0 || t + early_ms_ >= next_take_)) {
                take = true;
                consumed_ = produced_;
                if (frame_ms_ > 0) next_take_ = std::max(next_take_ + frame_ms_, t + frame_ms_ / 2);
            }
        }
        if (take) {
            std::swap(shown_, front_);
            have_frame_ = true;
            ++deep::prof::g_frames_taken;
            pace_cv_.notify_all();
        }
        // shown_ belongs to the main thread. Its texture owners stay alive through the copy.
        if (have_frame_ && (!nonblocking_display_ || (shown_.width == out->width && shown_.height == out->height))) {
            deep::prof::Scope prof(deep::prof::ScreenCopy);
            *out = shown_;
        }
    }

    // The port menu: the game's threads stop at their next lock (sleeps release it), after the
    // canvas got hideNotify as when a phone call comes in (DEEP pauses its game there).
    void with_lock(const std::function<void()>& fn) override {
        if (paused_) { fn(); return; }  // this thread holds the lock already
        jrt::GilHold hold;
        fn();
    }

    void set_paused(bool on, bool quiet = false) override {
        if (on == paused_) return;
        if (on) {
            jrt::gil_lock();
            quiet_ = quiet;
            if (!quiet_) notify(false);
            paused_ = true;
        } else {
            if (!quiet_) notify(true);
            paused_ = false;
            jrt::gil_unlock();
        }
    }

    void keyPressed(int key) override { key_event(key, true); }
    void keyReleased(int key) override { key_event(key, false); }
    bool wants_quit() const override { return quit_; }

    // ---- jrt::Host
    bool resource(const std::string& name, std::vector<uint8_t>& out) override {
        deep::prof::Scope prof(deep::prof::Resource);
        if (game_info().resource_override && game_info().resource_override(name, out)) return true;
        const Language* script = script_language();
        if (script && script->jar != jar_ && game_info().script_resources)
            for (const char* const* p = game_info().script_resources; *p; ++p)
                if (name == *p && script->jar->read(name, out)) return true;
        const Language* lang = language();
        if (lang && lang->jar != jar_ && game_info().lang_resources)
            for (const char* const* p = game_info().lang_resources; *p; ++p)
                if (name.compare(0, std::strlen(*p), *p) == 0 && lang->jar->read(name, out)) return true;
        return jar_->read(name, out);
    }
    std::string app_property(const std::string& key) override {
        auto it = manifest_.find(key);
        return it == manifest_.end() ? std::string() : it->second;
    }
    std::string save_dir() override { return save_dir_; }
    int canvas_width() override { return canvas_w(); }
    int canvas_height() override { return canvas_h(); }
    // flushGraphics, on a game thread with the lock held.
    void present(const gfx::DisplayList& frame) override {
        // Work since the preceding handoff returned, excluding the previous frame wait.
        const double work_ms = deep::prof::now_ms() - work_start_;
        deep::prof::add_ms(deep::prof::FrameWork, work_ms);
        deep::prof::report("game frame", work_ms,
                           {deep::prof::Resource, deep::prof::Image, deep::prof::Texture, deep::prof::Model,
                            deep::prof::Audio, deep::prof::Save});
        struct Restart { double& t; ~Restart() { t = deep::prof::now_ms(); } } restart{work_start_};
        menu_frame_done();
        {
            deep::prof::Scope prof(deep::prof::PublishCopy);
            front_ = frame;
        }
        std::unique_lock<std::mutex> lock(pace_mutex_);
        const uint64_t mine = ++produced_;
        lock.unlock();
        if (!late_releases_.empty()) deliver_late_releases(mine);
        if (env_fps_ != 0) wait_for_frame(mine);
    }
    void vibrate(int ms) override { rumble_request(ms); }
    void quit() override { quit_ = true; }

private:
    void wait_for_frame(uint64_t frame) {
        jrt::GilRelease release;
        std::unique_lock<std::mutex> lock(pace_mutex_);
        // The timeout keeps the game going (10 frames per second) when the front end stops
        // drawing: a minimised window, a suspended console applet, the quit path.
        {
            deep::prof::Scope prof(deep::prof::PaceWait);
            pace_cv_.wait_for(lock, std::chrono::milliseconds(100), [&] { return consumed_ >= frame; });
        }
        // Drop pace_mutex_ before ~GilRelease re-takes the GIL: paint() takes the GIL first,
        // then pace_mutex_, so holding it here while waiting for the GIL deadlocks.
    }
    // The JAR's sound effects decoded before the game starts (jrt::media_preload): stored as they
    // are, or wrapped as the game's other resources (deep::unwrap_resource).
    static void preload_clips(const deep::Jar& jar) {
        const double t0 = now_ms();
        int n = 0;
        for (const std::string& name : jar.names()) {
            const size_t dot = name.rfind('.');
            if (dot == std::string::npos) continue;
            const std::string ext = name.substr(dot);
            if (ext != ".amr" && ext != ".wav") continue;
            deep::Bytes b;
            if (!jar.read(name, b)) continue;
            if (jrt::media_preload(b)) { ++n; continue; }
            deep::unwrap_resource(b);
            if (jrt::media_preload(b)) ++n;
        }
        if (n) std::printf("media: %d clips decoded ahead in %.0f ms\n", n, now_ms() - t0);
    }

    void parse_manifest(const std::string& text) {
        size_t p = 0;
        std::string last;
        while (p < text.size()) {
            size_t e = text.find('\n', p);
            if (e == std::string::npos) e = text.size();
            std::string line = text.substr(p, e - p);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty() && line[0] == ' ' && !last.empty()) manifest_[last] += line.substr(1);
            else {
                size_t c = line.find(':');
                if (c != std::string::npos) {
                    last = line.substr(0, c);
                    std::string v = line.substr(c + 1);
                    while (!v.empty() && v[0] == ' ') v.erase(0, 1);
                    manifest_[last] = v;
                }
            }
            p = e + 1;
        }
    }

    void notify(bool shown) {
        try {
            jobj cur = jrt::current_displayable();
            if (auto* canvas = dynamic_cast<j_javax_microedition_lcdui_Canvas*>(cur.get())) {
                if (shown) canvas->m_showNotify___V();
                else canvas->m_hideNotify___V();
            }
        } catch (jrt::Throw& t) {
            std::fprintf(stderr, "notify: %s\n", jrt::utf8(t.obj->m_toString___LString()).c_str());
        }
    }

    // A key event reaches the game when the game thread lets go of the lock: while it waits for
    // the screen in flushGraphics, or in its loop's sleep. On a frame longer than a tap (GoF1's
    // story screens over a 3D scene on Switch), the press and the release then arrive in the same
    // gap, and a game that polls its own key bits once per frame (GoF1 ap: the soft keys set and
    // cleared by keyPressed / keyReleased, read by ap.d()) never sees the press. A release that
    // comes before the game finished a frame after its press waits for the next flushGraphics.
    void key_event(int key, bool down) {
        if (paused_) return;
        jrt::GilHold hold;
        uint64_t frame;
        {
            std::lock_guard<std::mutex> lock(pace_mutex_);
            frame = produced_;
        }
        if (down) {
            held_since_[key] = frame;
            for (size_t i = 0; i < late_releases_.size(); ++i)
                if (late_releases_[i] == key) { late_releases_.erase(late_releases_.begin() + long(i)); break; }
        } else {
            auto it = held_since_.find(key);
            if (it != held_since_.end() && frame <= it->second) {
                late_releases_.push_back(key);
                return;
            }
            held_since_.erase(key);
        }
        deliver_key(key, down);
    }
    // In flushGraphics (frame `frame` made, the lock held): the releases that waited for it.
    void deliver_late_releases(uint64_t frame) {
        for (size_t i = 0; i < late_releases_.size();) {
            const int key = late_releases_[i];
            auto it = held_since_.find(key);
            if (it != held_since_.end() && frame <= it->second) { ++i; continue; }
            late_releases_.erase(late_releases_.begin() + long(i));
            held_since_.erase(key);
            deliver_key(key, false);
        }
    }
    void deliver_key(int key, bool down) {
        try {
            jobj cur = jrt::current_displayable();
            if (auto* gc = dynamic_cast<j_javax_microedition_lcdui_game_GameCanvas*>(cur.get())) {
                int32_t bit = key_bit(key);
                if (down) { gc->key_states |= bit; gc->latched |= bit; }
                else gc->key_states &= ~bit;
            }
            if (auto* canvas = dynamic_cast<j_javax_microedition_lcdui_Canvas*>(cur.get())) {
                if (down) canvas->m_keyPressed__I_V(key);
                else canvas->m_keyReleased__I_V(key);
            }
        } catch (jrt::Throw& t) {
            std::fprintf(stderr, "key: %s\n", jrt::utf8(t.obj->m_toString___LString()).c_str());
        }
    }

    void (*register_)();
    const deep::Jar* jar_ = nullptr;
    std::map<std::string, std::string> manifest_;
    std::string save_dir_;
    jobj midlet_;
    gfx::DisplayList front_;  // the game's latest frame
    gfx::DisplayList shown_;  // the frame on screen
    bool have_frame_ = false;
    const int env_fps_ = env_fps();
    // A busy Rally game thread must not delay the Vita display deadline.
    const bool nonblocking_display_ = FL_VITA && std::strcmp(game_info().id, "rally") == 0;
    double frame_ms_;
    double early_ms_ = 4.0;
    std::mutex pace_mutex_;
    std::condition_variable pace_cv_;
    uint64_t produced_ = 0, consumed_ = 0;
    // key_event: with the game's lock held. The frame count at each held key's press, and the
    // releases that wait for the game's next frame.
    std::map<int, uint64_t> held_since_;
    std::vector<int> late_releases_;
    double work_start_ = deep::prof::now_ms();
    double next_take_ = 0;
    std::atomic<bool> quit_{false};  // set on the Java thread, read by the main loop without the GIL
    bool paused_ = false;
    bool quiet_ = false;  // paused from the game's Options page: no hide / show notifications
};

} // namespace

std::unique_ptr<Game> create_midlet_game(void (*register_classes)()) {
    return std::make_unique<MidletGame>(register_classes);
}

} // namespace app
