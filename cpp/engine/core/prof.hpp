// Where a slow frame went: time and count per kind of loading work, summed between frames and
// printed with any frame over 100 ms (FL_PROF_MS) (MidletGame::present, the main loop). Cheap enough to stay on.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace deep::prof {

// Render3D .. Swap: where a frame's time goes, summed for the console stats (main.cpp): the game
// thread's micro3D work (Cover: its share in the cover check), Thread.sleep, handing the frame
// to the main thread, and the main thread's buffer swap (waiting for the GPU). Sort3D / Emit3D:
// the painter's sort and the display list building of Graphics3D::flush, within Render3D.
enum Kind { Resource, Image, Texture, Model, Upload, Audio, Save, Render3D, Cover, Sleep, Handoff, Swap, Sort3D, Emit3D, FrameWork, PublishCopy, ScreenCopy, PaceWait, TickGil, PaintGil, Count };

// micro3D work counts for the console stats: renderFigure calls, those dropped whole by their
// box, vertices posed (transformed), triangles queued.
inline std::atomic<uint32_t> g_figures{0}, g_figures_culled{0}, g_posed{0}, g_queued{0};
inline std::atomic<uint32_t> g_frames_taken{0};

struct Acc {
    std::atomic<uint64_t> us{0};
    std::atomic<uint32_t> n{0};
};
inline Acc g_acc[Count];

inline double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

inline void add_ms(Kind kind, double ms) {
    g_acc[kind].us += uint64_t(ms * 1000.0);
    ++g_acc[kind].n;
}

struct Scope {
    Kind kind;
    double start = now_ms();
    explicit Scope(Kind k) : kind(k) {}
    ~Scope() {
        add_ms(kind, now_ms() - start);
    }
};

// Prints "<what> N ms: resources a ms (n), ..." when ms > 100, then clears the kinds given.
inline void report(const char* what, double ms, std::initializer_list<Kind> kinds) {
    static const char* const names[Count] = {"resources", "images", "textures", "models", "uploads", "audio", "saves", "3d", "cover", "sleep", "handoff", "swap", "sort", "emit", "work", "publish copy", "screen copy", "pace wait", "tick gil", "paint gil"};
    // FL_PROF_MS: the threshold (default 100 ms).
    static const double limit = [] { const char* s = std::getenv("FL_PROF_MS"); return s ? std::atof(s) : 100.0; }();
    if (ms > limit) {
        std::printf("slow %s: %.0f ms:", what, ms);
        for (Kind k : kinds) std::printf(" %s %.0f ms (%u)", names[k], double(g_acc[k].us.load()) / 1000.0, g_acc[k].n.load());
        std::printf("\n");
    }
    for (Kind k : kinds) { g_acc[k].us = 0; g_acc[k].n = 0; }
}

} // namespace deep::prof
