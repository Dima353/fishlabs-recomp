// One frame of drawing, recorded in order: MIDP 2D calls and micro3D batches share it, so the
// original paint order is kept while the backend draws at any resolution.
// Vertices are clip coordinates for the logical screen (2D: w = 1).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <memory>
#include <vector>

namespace gfx {

// A texture source the backend uploads and caches; `version` changes when pixels change.
struct TextureSource {
    int width = 0, height = 0;
    const uint32_t* argb = nullptr;  // 0xAARRGGBB, width*height
    uint64_t id = 0;
    uint32_t version = 0;
    bool filter = false;             // linear filtering allowed (3D textures, option)
    // Does any texel have an alpha other than 0 and 255? Scanned once, on first use (images
    // are immutable).
    bool partial_alpha() const {
        if (partial_alpha_ < 0) {
            partial_alpha_ = 0;
            for (size_t i = 0, n = size_t(width) * size_t(height); argb && i < n; ++i) {
                const uint32_t a = argb[i] >> 24;
                if (a != 0 && a != 255) { partial_alpha_ = 1; break; }
            }
        }
        return partial_alpha_ != 0;
    }
    // Is every texel's alpha 255 (the image covers what it is drawn over)? Scanned once.
    bool opaque() const {
        if (opaque_ < 0) {
            opaque_ = 1;
            for (size_t i = 0, n = size_t(width) * size_t(height); i < n; ++i)
                if (!argb || (argb[i] >> 24) != 255) { opaque_ = 0; break; }
        }
        return opaque_ != 0;
    }
    mutable int8_t partial_alpha_ = -1;
    mutable int8_t opaque_ = -1;
};

struct Vertex {
    float x, y, z, w;
    float u, v;      // normalized
    uint32_t rgba;   // 0xAABBGGRR (memory order R,G,B,A)
};

enum class Prim : uint8_t { Triangles, Lines };
enum class Blend : uint8_t { None, Alpha, Half, Add, Sub };

struct Cmd {
    Prim prim = Prim::Triangles;
    Blend blend = Blend::None;
    bool alpha_test = false;  // discard texels with alpha < 0.5 (colour key)
    bool depth = false;       // depth test (3D)
    bool depth_write = false;
    bool clear_depth = false; // start of a micro3D batch
    bool depth_always = false; // depth test passes always (painter's order) but the depth is written
    bool depth_bias = false;   // pulled towards the eye a little (a copy over its own triangle)
    bool depth_equal = false;  // passes only on its own triangle's depth (a copy with its very vertices)
    bool fog = false;         // depth haze (DisplayList::fog), 3D in front of a sky only
    const TextureSource* tex = nullptr;
    int clip[4] = {0, 0, 0, 0};  // logical scissor x, y, w, h
    uint32_t first = 0, count = 0;
};

// Depth haze of the frame (port option): fogged commands fade towards the background behind
// them with camera distance. `sky` is a small picture of that background (the water colour and
// the sky dome, top row first, covering the logical screen) for the shader path; `rgb` is its
// mean for glFog.
struct Fog {
    bool on = false;
    float start = 0, end = 1;     // camera depth (vertex w): no haze before start, full at end
    float zstart = 0, zend = 1;   // the same in clip z, for glFog
    uint32_t rgb = 0;             // 0xRRGGBB
    const TextureSource* sky = nullptr;
    // The owner of `sky`, held by the fog itself: the list's holds (keep) are dropped with the
    // drawing a covering frame replaces (drop_before), while the fog stays. Without this the sky
    // picture was freed under it (the game left flight) and the next frame read freed memory
    // (Switch: Data Abort in GLBackend::texture after the graphics options and the menu).
    std::shared_ptr<const void> sky_owner;
};

struct DisplayList {
    int width = 0, height = 0;  // logical screen
    std::vector<Vertex> verts;
    std::vector<Cmd> cmds;
    Fog fog;
    size_t sealed = 0;
    uint32_t frames = 0;  // counts finished frames (flushGraphics)
    uint32_t resets = 0;  // counts reset() calls  // commands before this index take no more vertices (a frame boundary)
    // Owners of the textures the commands point to, kept until the list is reset.
    std::vector<std::shared_ptr<const void>> keep;
    void reset(int w, int h) {
        width = w; height = h;
        // A list that once grew huge (a screen drawn over itself for a long time) gives its
        // memory back instead of keeping it for good.
        if (verts.capacity() > (size_t(1) << 18)) std::vector<Vertex>().swap(verts);
        verts.clear(); cmds.clear(); fog = Fog{}; sealed = 0; ++resets;
        if (keep_pinned < keep.size()) {
            keep.erase(keep.begin(), keep.begin() + std::ptrdiff_t(keep_pinned));
            keep_pinned = 0;
        } else {
            keep.clear();
        }
    }
    // Owners from this index on stay whatever is dropped: the texture owners of a pending 3D
    // batch (Graphics3D::begin_holds), held before its commands exist; until its flush.
    size_t keep_pinned = ~size_t(0);
    void pin_keep(size_t from) { if (from < keep_pinned) keep_pinned = from; }
    void unpin_keep() { keep_pinned = ~size_t(0); }
    // Drops the commands before `cmd` and the vertices before `vert` (what later drawing covers);
    // the owners from keep_from - 1 on stay (hold skips an owner equal to the last one, so the
    // first command kept may use the one before). Counts as a reset for frame bookkeeping.
    void drop_before(size_t cmd, size_t vert, size_t keep_from) {
        cmd = cmd < cmds.size() ? cmd : cmds.size();
        vert = vert < verts.size() ? vert : verts.size();
        cmds.erase(cmds.begin(), cmds.begin() + std::ptrdiff_t(cmd));
        verts.erase(verts.begin(), verts.begin() + std::ptrdiff_t(vert));
        for (Cmd& c : cmds) c.first -= uint32_t(vert);
        size_t first_owner = keep_from > 0 ? (keep_from - 1 < keep.size() ? keep_from - 1 : keep.size()) : 0;
        if (keep_pinned < first_owner) first_owner = keep_pinned;
        keep.erase(keep.begin(), keep.begin() + std::ptrdiff_t(first_owner));
        if (keep_pinned != ~size_t(0)) keep_pinned -= first_owner;
        sealed = sealed > cmd ? sealed - cmd : 0;
        ++resets;
    }
    // What the current frame's opaque drawing covers, pixel by pixel (the GameCanvas buffer is
    // never cleared, so drawing accumulates across frames): a 16-bit mask per 4x4 cell, a bit per
    // pixel, set when that pixel's centre is inside an opaque draw. The first opaque draw of a
    // frame marks the list end; once the frame's opaque draws (3D flushes, fills, images without
    // transparent texels) cover every pixel, everything before that mark goes. Only a proof of
    // cover drops anything (audit F21: points every 4 pixels let a 1-pixel strip go unseen).
    // GoF2's station screens cover the screen only together (the hangar: space behind the window,
    // then the hangar; Status: a background of 20x40 tiles): before, the list grew to 300 000
    // vertices drawn every frame, and the Switch stalled on every such screen.
    struct Cover {
        uint32_t resets = ~0u, frames = ~0u;
        int w = 0, h = 0, gw = 0, gh = 0;
        bool marked = false;
        size_t cmd = 0, vert = 0, keep = 0, left = 0;
        std::vector<uint16_t> hit;  // per cell; kCoverFull = every pixel covered
        bool full(size_t i) const { return hit[i] == 0xFFFF; }
    } cover;
    static constexpr int kCoverStep = 4;
    static constexpr uint16_t kCoverFull = 0xFFFF;
    // The pixels [x0, x1) x [y0, y1) of cell (gx, gy), as its mask (bit 4 * row + column).
    static uint16_t cover_mask(int gx, int gy, int x0, int y0, int x1, int y1) {
        const int cx = gx * kCoverStep, cy = gy * kCoverStep;
        const int a = std::max(x0 - cx, 0), b = std::min(x1 - cx, kCoverStep);
        const int c = std::max(y0 - cy, 0), d = std::min(y1 - cy, kCoverStep);
        if (a >= b || c >= d) return 0;
        const unsigned row = ((1u << b) - 1u) & ~((1u << a) - 1u);
        unsigned m = 0;
        for (int r = c; r < d; ++r) m |= row << (4 * r);
        return uint16_t(m);
    }
    // Starts tracking this frame (when needed) and marks the list end at its first opaque draw.
    // False when the screen is too small to sample.
    bool cover_begin() {
        Cover& c = cover;
        if (c.resets != resets || c.frames != frames || c.w != width || c.h != height) {
            c.resets = resets;
            c.frames = frames;
            c.w = width;
            c.h = height;
            c.gw = width > 0 ? (width + kCoverStep - 1) / kCoverStep : 0;
            c.gh = height > 0 ? (height + kCoverStep - 1) / kCoverStep : 0;
            c.hit.assign(size_t(c.gw) * size_t(c.gh), 0);
            c.left = c.hit.size();
            // Pixels within 2 of the screen's edge need no cover: games leave such a strip
            // unpainted (GoF2's shop: the bottom 2 rows of a 640x360 canvas), and keeping every
            // older frame for it costs far more than the strip. Bits past the edge count as set.
            const int W = width, H = height, B = 1 << 20;
            for (int gy = 0; gy < c.gh; ++gy)
                for (int gx = 0; gx < c.gw; ++gx) {
                    if (gx != 0 && gy != 0 && (gx + 1) * kCoverStep <= W - 2 && (gy + 1) * kCoverStep <= H - 2) continue;
                    const unsigned m = cover_mask(gx, gy, -B, -B, 2, B) | cover_mask(gx, gy, W - 2, -B, B, B) |
                                       cover_mask(gx, gy, -B, -B, B, 2) | cover_mask(gx, gy, -B, H - 2, B, B);
                    cover_hit(size_t(gy) * size_t(c.gw) + size_t(gx), uint16_t(m));
                }
            c.marked = false;
        }
        if (c.hit.empty()) return false;
        if (!c.marked) {
            c.cmd = cmds.size();
            c.vert = verts.size();
            c.keep = keep.size();
            c.marked = true;
        }
        return true;
    }
    void cover_hit(size_t i, uint16_t m) {
        const uint16_t old = cover.hit[i];
        if (old == kCoverFull) return;
        cover.hit[i] = uint16_t(old | m);
        if (cover.hit[i] == kCoverFull) --cover.left;
    }
    // The pixels whose centres lie inside the rectangle [x0, x1) x [y0, y1).
    void cover_rect(float x0, float y0, float x1, float y1) {
        const Cover& c = cover;
        auto px = [](float v, int hi) {
            const float f = std::ceil(v - 0.5f);
            return f < 0 ? 0 : f > float(hi) ? hi : int(f);
        };
        const int ix0 = px(x0, c.w), ix1 = px(x1, c.w), iy0 = px(y0, c.h), iy1 = px(y1, c.h);
        if (ix0 >= ix1 || iy0 >= iy1) return;
        for (int gy = iy0 / kCoverStep; gy <= (iy1 - 1) / kCoverStep; ++gy)
            for (int gx = ix0 / kCoverStep; gx <= (ix1 - 1) / kCoverStep; ++gx)
                cover_hit(size_t(gy) * size_t(c.gw) + size_t(gx), cover_mask(gx, gy, ix0, iy0, ix1, iy1));
    }
    // Every pixel covered: drops what lies under this frame's opaque drawing.
    void cover_done() {
        Cover& c = cover;
        if (c.left != 0 || !c.marked || (c.cmd == 0 && c.vert == 0)) return;
        static const bool off = std::getenv("FL_NO_COVER") != nullptr;  // checks: the old growth
        if (off) return;
        drop_before(c.cmd, c.vert, c.keep);
        c.cmd = c.vert = c.keep = 0;
        c.resets = resets;
    }
    void hold(std::shared_ptr<const void> p) {
        if (p && (keep.empty() || keep.back() != p)) keep.push_back(std::move(p));
    }
    // Starts a command, merging with the previous one when the state matches.
    Cmd& begin(const Cmd& state) {
        if (cmds.size() > sealed) {
            Cmd& c = cmds.back();
            if (c.prim == state.prim && c.blend == state.blend && c.alpha_test == state.alpha_test &&
                c.depth == state.depth && c.depth_write == state.depth_write && !state.clear_depth && c.fog == state.fog && c.depth_always == state.depth_always && c.depth_bias == state.depth_bias && c.depth_equal == state.depth_equal && c.tex == state.tex && c.clip[0] == state.clip[0] &&
                c.clip[1] == state.clip[1] && c.clip[2] == state.clip[2] && c.clip[3] == state.clip[3] &&
                c.first + c.count == verts.size())
                return c;
        }
        cmds.push_back(state);
        cmds.back().first = uint32_t(verts.size());
        cmds.back().count = 0;
        return cmds.back();
    }
};

inline uint32_t rgba_from_argb(uint32_t argb) {
    return (argb & 0xFF00FF00u) | (argb >> 16 & 0xFFu) | (argb & 0xFFu) << 16;
}

} // namespace gfx
