#include "app/rumble.hpp"

#include "app/platform.hpp"

#include <SDL.h>
#if FL_SWITCH
#include <switch.h>
#endif

#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>

namespace app {
namespace {

// A phone's motor has one strength; on a pad: low (heavy) and high (light) motors. Strong is the
// old fixed ~0.6 / ~0.9 (the Godot port's buzz), far too hard on the Switch's HD Rumble; medium
// (the default) is half of it, weak a quarter.
constexpr float LEVEL_LOW[4] = {0.0f, 0.15f, 0.3f, 0.6f};
constexpr float LEVEL_HIGH[4] = {0.0f, 0.22f, 0.45f, 0.9f};

std::atomic<bool> g_enabled{true};
std::atomic<int> g_level{2};
std::atomic<bool> g_force{false};  // rumble_test: send even while a buzz runs (new strength)
std::mutex g_mutex;
int g_pending = -1;  // ms of the latest request since the last update; 0: stop; -1: none
unsigned g_until = 0;
bool g_active = false;
int g_logged = 0;

void log(const std::string& s) {
    if (g_logged >= 8) return;  // the first few, to diagnose pads that stay silent
    ++g_logged;
    std::printf("rumble %s\n", s.c_str());
    std::fflush(stdout);
}

#if FL_SWITCH
// devkitPro SDL2 2.28.5 reports no rumble and its calls do nothing: libnx vibration devices.
class SwitchRumble {
public:
    std::string send(float low, float high) {
        std::string info;
        const HidVibrationValue value{low, 160.0f, high, 320.0f};
        for (auto& pad : pads_) {
            if (!prepare(pad)) continue;
            HidVibrationValue values[2]{value, value};
            const Result rc = hidSendVibrationValues(pad.handles, values, pad.count);
            info += std::string(info.empty() ? "" : ", ") + pad.name + (R_SUCCEEDED(rc) ? " ok" : " rc=" + std::to_string(rc));
        }
        return info.empty() ? std::string("no pad") : info;
    }

private:
    struct Pad {
        HidNpadIdType id;
        const char* name;
        u32 style{};
        s32 count{};
        HidVibrationDeviceHandle handles[2]{};
    };
    Pad pads_[2]{{HidNpadIdType_Handheld, "handheld"}, {HidNpadIdType_No1, "player1"}};

    static bool prepare(Pad& pad) {
        const u32 styles = hidGetNpadStyleSet(pad.id);
        HidNpadStyleTag style{};
        s32 count = 1;
        if (styles & HidNpadStyleTag_NpadHandheld) { style = HidNpadStyleTag_NpadHandheld; count = 2; }
        else if (styles & HidNpadStyleTag_NpadJoyDual) { style = HidNpadStyleTag_NpadJoyDual; count = 2; }
        else if (styles & HidNpadStyleTag_NpadFullKey) style = HidNpadStyleTag_NpadFullKey;
        else if (styles & HidNpadStyleTag_NpadJoyLeft) style = HidNpadStyleTag_NpadJoyLeft;
        else if (styles & HidNpadStyleTag_NpadJoyRight) style = HidNpadStyleTag_NpadJoyRight;
        else { pad.count = 0; pad.style = 0; return false; }
        if (pad.style != u32(style) || !pad.count) {
            if (R_FAILED(hidInitializeVibrationDevices(pad.handles, count, pad.id, style))) { pad.count = 0; return false; }
            pad.style = u32(style);
            pad.count = count;
        }
        return true;
    }
};
SwitchRumble g_switch;
#endif

// Motors on for `ms` (0: off) on every pad; returns a log line.
std::string send(unsigned ms) {
#if FL_SWITCH
    const int l = g_level;
    return g_switch.send(ms ? LEVEL_LOW[l] : 0.0f, ms ? LEVEL_HIGH[l] : 0.0f);
#else
    const int l = g_level;
    const Uint16 LOW = Uint16(LEVEL_LOW[l] * 65535.0f), HIGH = Uint16(LEVEL_HIGH[l] * 65535.0f);
    std::string info;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        SDL_GameController* c = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
        if (!c) continue;
        const int rc = SDL_GameControllerRumble(c, ms ? LOW : 0, ms ? HIGH : 0, ms);
        const char* name = SDL_GameControllerName(c);
        info += std::string(info.empty() ? "" : ", ") + (name ? name : "pad") + (rc == 0 ? " ok" : " unsupported");
    }
    return info.empty() ? std::string("no pad") : info;
#endif
}

} // namespace

void set_rumble_enabled(bool on) {
    g_enabled = on;
    if (!on) rumble_request(0);
}
bool rumble_enabled() { return g_enabled; }

void set_rumble_strength(int level) {
    g_level = level < 0 ? 0 : level > 3 ? 3 : level;
    if (!g_level) rumble_request(0);
}

void rumble_test() {
    if (!g_level) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_pending < 200) g_pending = 200;
    g_force = true;
}

void rumble_request(int ms) {
    if (ms > 0 && (!g_enabled || !g_level)) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (ms <= 0) g_pending = 0;
    else if (ms > g_pending) g_pending = ms;
}

void rumble_update(unsigned now) {
    int ms;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        ms = g_pending;
        g_pending = -1;
    }
    if (ms > 0) {
        // Extend, not stack: a burst of hits keeps the motors on until the last one's end.
        const unsigned until = now + unsigned(ms);
        const bool force = g_force.exchange(false);
        if (force || !g_active || int(until - g_until) > 0) {
            if (!g_active || int(until - g_until) > 0) g_until = until;
            g_active = true;
            log(std::to_string(ms) + " ms: " + send(g_until - now));
        }
    } else if (ms == 0 || (g_active && int(now - g_until) >= 0)) {
        if (g_active) {
            g_active = false;
            send(0);
            if (ms == 0) log("stop");
        }
    }
}

void rumble_stop() {
    if (g_active) send(0);
    g_active = false;
}

} // namespace app
