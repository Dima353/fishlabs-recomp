// PS Vita touch panels -> L2 / R2 / L3 / R3 (touch_vita.hpp).
#include "app/touch_vita.hpp"

#include "app/app.hpp"
#include "app/settings.hpp"

#include <psp2/touch.h>

#include <atomic>

namespace app {
namespace {

std::atomic<int> g_port{SCE_TOUCH_PORT_BACK};  // -1: off
unsigned g_held = 0;                           // zones down, bit per ZONE entry

constexpr int ZONE[4] = {PAD_ZL, PAD_ZR, PAD_L3, PAD_R3};  // top left, top right, bottom left, bottom right

struct Panel { int x0 = 0, y0 = 0, x1 = 1920, y1 = 1088; };
Panel g_panel[SCE_TOUCH_PORT_MAX_NUM];

}  // namespace

void register_touch_option() {
    for (int port = 0; port < SCE_TOUCH_PORT_MAX_NUM; ++port) {
        sceTouchSetSamplingState(SceTouchPortType(port), SCE_TOUCH_SAMPLING_STATE_START);
        SceTouchPanelInfo info{};
        if (sceTouchGetPanelInfo(SceTouchPortType(port), &info) >= 0 && info.maxAaX > info.minAaX && info.maxAaY > info.minAaY)
            g_panel[port] = {info.minAaX, info.minAaY, info.maxAaX, info.maxAaY};
    }
    Option o{"vita_touch", "Touch panel", "Сенсорная панель",
             {{"rear", "Rear", "Задняя", ""}, {"front", "Front", "Передняя", ""}, {"off", "Off", "Выкл", ""}},
             "rear", [](const std::string& v) {
                 g_port.store(v == "rear" ? SCE_TOUCH_PORT_BACK : v == "front" ? SCE_TOUCH_PORT_FRONT : -1);
             }};
    o.section = "controls";
    o.help_en = "Top corners: L2 / R2, bottom corners: L3 / R3";
    o.help_ru = "Верхние углы: L2 / R2, нижние: L3 / R3";
    settings::add(o);
}

bool touch_buttons_on() { return g_port.load() >= 0; }

void touch_poll(void (*event)(void*, int, bool), void* user) {
    const int port = g_port.load();
    unsigned now = 0;
    if (port >= 0) {
        SceTouchData data{};
        if (sceTouchPeek(SceTouchPortType(port), &data, 1) > 0) {
            const Panel& p = g_panel[port];
            const int mx = (p.x0 + p.x1) / 2, my = (p.y0 + p.y1) / 2;
            for (unsigned i = 0; i < data.reportNum && i < SCE_TOUCH_MAX_REPORT; ++i)
                now |= 1u << ((data.report[i].y >= my ? 2 : 0) + (data.report[i].x >= mx ? 1 : 0));
        } else {
            now = g_held;  // no new sample: keep what is held
        }
    }
    const unsigned changed = g_held ^ now;
    g_held = now;
    for (int z = 0; z < 4; ++z)
        if (changed & (1u << z)) event(user, ZONE[z], (now & (1u << z)) != 0);
}

}  // namespace app
