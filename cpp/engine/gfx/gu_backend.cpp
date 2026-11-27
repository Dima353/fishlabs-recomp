// PSP: gfx::DisplayList through sceGu (see console_backend.hpp).
// The GE gets screen-space vertices (GU_TRANSFORM_2D): every triangle is clipped on the CPU at
// the near plane and at a guard band around the screen (2D coordinates are 12.4 fixed point in
// a 4096-pixel space), then divided by w. No depth buffer: micro3D batches come sorted.
// Textures live in main RAM, swizzled, 16 bits a texel (5551 for colour-keyed images, 4444 when
// the alpha has steps), padded to powers of two up to 512.
#include "gfx/console_backend.hpp"

#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>

#include <malloc.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace gfx {

namespace {
constexpr int SCR_W = 480, SCR_H = 272, BUF_W = 512;
constexpr int FB_BYTES = BUF_W * SCR_H * 4;
constexpr int MAX_TEX = 512;
constexpr float GUARD = 2.0f;  // clip to +-2 screens: inside the GE's 4096-pixel space

unsigned int __attribute__((aligned(64))) gu_list[128 * 1024];  // 512 KB of GE commands

struct GuVert { float u, v; uint32_t color; float x, y, z; };
constexpr int VTYPE = GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D;

// Clip-space vertex with float colour, for the clipper.
struct CV { float x, y, z, w, u, v, c[4]; };

CV to_cv(const Vertex& s) {
    CV o{s.x, s.y, s.z, s.w, s.u, s.v, {}};
    for (int i = 0; i < 4; ++i) o.c[i] = float(s.rgba >> (8 * i) & 0xFFu);
    return o;
}
float plane(const CV& p, int i) {
    switch (i) {
    case 0: return p.z + p.w;          // near
    case 1: return GUARD * p.w - p.x;
    case 2: return GUARD * p.w + p.x;
    case 3: return GUARD * p.w - p.y;
    default: return GUARD * p.w + p.y;
    }
}
constexpr int PLANES = 5;
bool inside_all(const Vertex& v) {
    return v.w > 1e-5f && v.z + v.w >= 0 && std::fabs(v.x) <= GUARD * v.w && std::fabs(v.y) <= GUARD * v.w;
}
CV lerp(const CV& a, const CV& b, float t) {
    CV o;
    o.x = a.x + (b.x - a.x) * t; o.y = a.y + (b.y - a.y) * t; o.z = a.z + (b.z - a.z) * t; o.w = a.w + (b.w - a.w) * t;
    o.u = a.u + (b.u - a.u) * t; o.v = a.v + (b.v - a.v) * t;
    for (int i = 0; i < 4; ++i) o.c[i] = a.c[i] + (b.c[i] - a.c[i]) * t;
    return o;
}

struct Viewport { float x, y, hw, hh, tu, tv; };  // screen origin, half size; texel scale

GuVert screen(const Vertex& s, const Viewport& vp) {
    const float iw = 1.0f / s.w;
    return {s.u * vp.tu, s.v * vp.tv, s.rgba, vp.x + (s.x * iw + 1.0f) * vp.hw, vp.y + (1.0f - s.y * iw) * vp.hh, 0.0f};
}
GuVert screen(const CV& s, const Viewport& vp) {
    const float iw = 1.0f / s.w;
    uint32_t c = 0;
    for (int i = 0; i < 4; ++i) c |= uint32_t(std::min(255.0f, std::max(0.0f, s.c[i] + 0.5f))) << (8 * i);
    return {s.u * vp.tu, s.v * vp.tv, c, vp.x + (s.x * iw + 1.0f) * vp.hw, vp.y + (1.0f - s.y * iw) * vp.hh, 0.0f};
}

// Sutherland-Hodgman against the five planes, fan out as triangles.
void clip_triangle(const Vertex* t, const Viewport& vp, std::vector<GuVert>& out) {
    CV a[12], b[12];
    int n = 3;
    for (int i = 0; i < 3; ++i) a[i] = to_cv(t[i]);
    CV* in = a; CV* res = b;
    for (int p = 0; p < PLANES && n >= 3; ++p) {
        int m = 0;
        for (int i = 0; i < n; ++i) {
            const CV& c0 = in[i]; const CV& c1 = in[(i + 1) % n];
            const float d0 = plane(c0, p), d1 = plane(c1, p);
            if (d0 >= 0) res[m++] = c0;
            if ((d0 >= 0) != (d1 >= 0)) res[m++] = lerp(c0, c1, d0 / (d0 - d1));
        }
        n = m;
        std::swap(in, res);
    }
    if (n < 3) return;
    for (int i = 0; i < n; ++i) if (in[i].w < 1e-5f) return;
    const GuVert v0 = screen(in[0], vp);
    for (int i = 1; i + 1 < n; ++i) {
        out.push_back(v0);
        out.push_back(screen(in[i], vp));
        out.push_back(screen(in[i + 1], vp));
    }
}

void clip_line(const Vertex* l, const Viewport& vp, std::vector<GuVert>& out) {
    CV p0 = to_cv(l[0]), p1 = to_cv(l[1]);
    for (int p = 0; p < PLANES; ++p) {
        const float d0 = plane(p0, p), d1 = plane(p1, p);
        if (d0 < 0 && d1 < 0) return;
        if (d0 < 0) p0 = lerp(p0, p1, d0 / (d0 - d1));
        else if (d1 < 0) p1 = lerp(p0, p1, d0 / (d0 - d1));
    }
    if (p0.w < 1e-5f || p1.w < 1e-5f) return;
    out.push_back(screen(p0, vp));
    out.push_back(screen(p1, vp));
}

int pow2(int v) { int p = 8; while (p < v) p <<= 1; return p; }

// 16-byte x 8-row blocks, the GE's fast texture layout.
void swizzle(uint8_t* out, const uint8_t* in, unsigned width_bytes, unsigned height) {
    const unsigned row_blocks = width_bytes / 16;
    for (unsigned y = 0; y < height; ++y) {
        const uint32_t* src = reinterpret_cast<const uint32_t*>(in + y * width_bytes);
        for (unsigned bx = 0; bx < row_blocks; ++bx) {
            uint32_t* dst = reinterpret_cast<uint32_t*>(out + ((y / 8) * row_blocks + bx) * 128 + (y % 8) * 16);
            dst[0] = src[bx * 4]; dst[1] = src[bx * 4 + 1]; dst[2] = src[bx * 4 + 2]; dst[3] = src[bx * 4 + 3];
        }
    }
}

unsigned vcount_deadline = 0;
void pace_30fps() {
    unsigned now = sceDisplayGetVcount();
    if (!vcount_deadline) vcount_deadline = now + 1;
    while (int(vcount_deadline - sceDisplayGetVcount()) > 0) sceDisplayWaitVblankStart();
    now = sceDisplayGetVcount();
    vcount_deadline += 2;
    if (int(now - vcount_deadline) >= 0) vcount_deadline = now + 2;
}

std::vector<GuVert> verts;
struct Draw { const Cmd* cmd; ConsoleBackend::Tex* tex; uint32_t first, count; };
std::vector<Draw> draws;
} // namespace

struct ConsoleBackend::Tex {
    void* data = nullptr;
    int w = 0, h = 0, tw = 0, th = 0, psm = GU_PSM_5551;
    uint32_t version = 0;
    bool filter = false;
    uint64_t used = 0;
};

const char* ConsoleBackend::name() { return "sceGu"; }
int ConsoleBackend::screen_w() const { return SCR_W; }
int ConsoleBackend::screen_h() const { return SCR_H; }

bool ConsoleBackend::init(void* (*)(const char*)) {
    sceGuInit();
    sceGuStart(GU_DIRECT, gu_list);
    sceGuDrawBuffer(GU_PSM_8888, reinterpret_cast<void*>(0), BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, reinterpret_cast<void*>(FB_BYTES), BUF_W);
    sceGuDepthBuffer(reinterpret_cast<void*>(2 * FB_BYTES), BUF_W);  // set, never tested or written
    sceGuOffset(2048 - SCR_W / 2, 2048 - SCR_H / 2);
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDepthMask(GU_TRUE);  // GU_TRUE: no depth writes
    sceGuDisable(GU_CULL_FACE);
    sceGuShadeModel(GU_SMOOTH);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    return true;
}

ConsoleBackend::Tex* ConsoleBackend::texture(const TextureSource& src) {
    auto it = cache_.find(src.id);
    Tex* t = it != cache_.end() ? it->second : nullptr;
    if (t && t->version == src.version && t->filter == src.filter) { t->used = frame_; return t; }
    if (!src.argb || src.width <= 0 || src.height <= 0) return nullptr;
    // Halve each side until it fits 512 (the GE's limit); the game's images are smaller.
    // A step per side: one for both would round a narrow side (2048x1) down to an empty texture;
    // UVs are scaled by w / h per axis.
    int sx = 1, sy = 1;
    while (src.width / sx > MAX_TEX) sx *= 2;
    while (src.height / sy > MAX_TEX) sy *= 2;
    const int w = src.width / sx, h = src.height / sy, tw = pow2(w), th = pow2(h);
    bool steps = false;
    for (int i = 0, n = src.width * src.height; i < n && !steps; ++i) {
        const uint32_t a = src.argb[i] >> 24;
        steps = a != 0 && a != 255;
    }
    if (!t) { t = new Tex; cache_[src.id] = t; }
    if (!t->data || t->tw != tw || t->th != th) {
        std::free(t->data);
        t->data = memalign(16, size_t(tw) * size_t(th) * 2);
        if (!t->data) { cache_.erase(src.id); delete t; return nullptr; }
    }
    static std::vector<uint16_t> linear;
    linear.assign(size_t(tw) * size_t(th), 0);
    for (int y = 0; y < h; ++y) {
        const uint32_t* row = src.argb + size_t(y) * size_t(sy) * size_t(src.width);
        uint16_t* o = linear.data() + size_t(y) * size_t(tw);
        for (int x = 0; x < w; ++x) {
            const uint32_t c = row[size_t(x) * size_t(sx)];
            const uint32_t a = c >> 24, r = c >> 16 & 0xFF, g = c >> 8 & 0xFF, b = c & 0xFF;
            o[x] = steps ? uint16_t(r >> 4 | (g >> 4) << 4 | (b >> 4) << 8 | (a >> 4) << 12)
                         : uint16_t(r >> 3 | (g >> 3) << 5 | (b >> 3) << 10 | (a >= 128 ? 0x8000 : 0));
        }
    }
    swizzle(static_cast<uint8_t*>(t->data), reinterpret_cast<const uint8_t*>(linear.data()), unsigned(tw) * 2, unsigned(th));
    t->w = w; t->h = h; t->tw = tw; t->th = th;
    t->psm = steps ? GU_PSM_4444 : GU_PSM_5551;
    t->version = src.version;
    t->filter = src.filter;
    t->used = frame_;
    return t;
}

// Images the game dropped are never drawn again (ids are not reused): free what was not used
// for two seconds. Called before the GE reads this frame's textures.
void ConsoleBackend::evict() {
    ++frame_;
    if (frame_ % 30 != 0) return;
    for (auto it = cache_.begin(); it != cache_.end();) {
        if (frame_ - it->second->used > 60) {
            std::free(it->second->data);
            delete it->second;
            it = cache_.erase(it);
        } else {
            ++it;
        }
    }
}

void ConsoleBackend::purge() {
    for (auto& kv : cache_) { std::free(kv.second->data); delete kv.second; }
    cache_.clear();
}

void ConsoleBackend::clear(float r, float g, float b) {
    auto c = [](float v) { return uint32_t(std::min(1.0f, std::max(0.0f, v)) * 255.0f + 0.5f); };
    clear_ = 0xFF000000u | c(b) << 16 | c(g) << 8 | c(r);
}

void ConsoleBackend::draw(const DisplayList& list, int x, int y, int w, int h, int) {
    evict();
    // Pass 1: textures and screen-space vertices for the whole frame (the GE reads them after
    // the data cache is written back).
    verts.clear();
    draws.clear();
    if (list.width > 0 && list.height > 0) {
        for (const Cmd& c : list.cmds) {
            if (c.count == 0) continue;
            Tex* t = c.tex ? texture(*c.tex) : nullptr;
            if (c.tex && !t) continue;
            Viewport vp{float(x), float(y), w * 0.5f, h * 0.5f, t ? float(t->w) : 0.0f, t ? float(t->h) : 0.0f};
            const uint32_t first = uint32_t(verts.size());
            const Vertex* v = list.verts.data() + c.first;
            if (c.prim == Prim::Lines) {
                for (uint32_t i = 0; i + 1 < c.count; i += 2) {
                    if (inside_all(v[i]) && inside_all(v[i + 1])) { verts.push_back(screen(v[i], vp)); verts.push_back(screen(v[i + 1], vp)); }
                    else clip_line(v + i, vp, verts);
                }
            } else {
                for (uint32_t i = 0; i + 2 < c.count; i += 3) {
                    if (inside_all(v[i]) && inside_all(v[i + 1]) && inside_all(v[i + 2]))
                        for (int k = 0; k < 3; ++k) verts.push_back(screen(v[i + k], vp));
                    else clip_triangle(v + i, vp, verts);
                }
            }
            if (verts.size() > first) draws.push_back({&c, t, first, uint32_t(verts.size()) - first});
        }
    }
    sceKernelDcacheWritebackAll();

    // Pass 2: GE commands.
    sceGuStart(GU_DIRECT, gu_list);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuClearColor(clear_);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    const float sx = list.width > 0 ? float(w) / float(list.width) : 1.0f, sy = list.height > 0 ? float(h) / float(list.height) : 1.0f;
    Tex* bound = nullptr;
    for (const Draw& d : draws) {
        const Cmd& c = *d.cmd;
        int x0 = x + int(c.clip[0] * sx + 0.5f), x1 = x + int((c.clip[0] + c.clip[2]) * sx + 0.5f);
        int y0 = y + int(c.clip[1] * sy + 0.5f), y1 = y + int((c.clip[1] + c.clip[3]) * sy + 0.5f);
        x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(SCR_W, x1); y1 = std::min(SCR_H, y1);
        if (x1 <= x0 || y1 <= y0) continue;
        sceGuScissor(x0, y0, x1 - x0, y1 - y0);
        switch (c.blend) {
        case Blend::None: sceGuDisable(GU_BLEND); break;
        case Blend::Alpha:
        case Blend::Half: sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0); break;
        case Blend::Add: sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFF); break;
        case Blend::Sub: sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_REVERSE_SUBTRACT, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFF); break;
        }
        if (c.alpha_test) { sceGuEnable(GU_ALPHA_TEST); sceGuAlphaFunc(GU_GREATER, 0x7F, 0xFF); }
        else sceGuDisable(GU_ALPHA_TEST);
        if (d.tex) {
            sceGuEnable(GU_TEXTURE_2D);
            if (d.tex != bound) {
                sceGuTexMode(d.tex->psm, 0, 0, GU_TRUE);
                sceGuTexImage(0, d.tex->tw, d.tex->th, d.tex->tw, d.tex->data);
                const int f = d.tex->filter ? GU_LINEAR : GU_NEAREST;
                sceGuTexFilter(f, f);
                bound = d.tex;
            }
        } else {
            sceGuDisable(GU_TEXTURE_2D);
        }
        const int prim = c.prim == Prim::Lines ? GU_LINES : GU_TRIANGLES;
        for (uint32_t done = 0; done < d.count;) {
            const uint32_t n = std::min<uint32_t>(d.count - done, prim == GU_LINES ? 65534 : 65535 - 65535 % 3);
            sceGuDrawArray(prim, VTYPE, int(n), nullptr, verts.data() + d.first + done);
            done += n;
        }
    }
    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_ALPHA_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    pace_30fps();
    sceGuSwapBuffers();
}

} // namespace gfx
