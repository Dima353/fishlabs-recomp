// 3DS: gfx::DisplayList through citro3d (see console_backend.hpp).
// The list's vertices go to the GPU as they are (x y z w, u v, RGBA bytes); the vertex shader
// (c3d.v.pica) maps the logical viewport onto the rotated 240x400 top-screen framebuffer, and
// the PICA200 clips and divides. No depth buffer: micro3D batches come sorted.
// Textures: RGBA8 in 8x8 Morton tiles, padded to powers of two (8..1024), rows sampled upwards.
#include "gfx/console_backend.hpp"

#include <3ds.h>
#include <citro3d.h>

#include "fl_c3d_shader_shbin.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace gfx {

namespace {
constexpr int SCR_W = 400, SCR_H = 240;
constexpr int MAX_TEX = 1024;
constexpr u32 TRANSFER_FLAGS = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
    GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |
    GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);

DVLB_s* dvlb = nullptr;
shaderProgram_s program;
int u_projection = -1, u_uvscale = -1, u_uvoffset = -1;
C3D_RenderTarget* top = nullptr;
C3D_RenderTarget* bottom = nullptr;
Vertex* vbuf = nullptr;  // linear memory, refilled every frame after the GPU is done with it
size_t vbuf_cap = 0;

int pow2(int v) { int p = 8; while (p < v) p <<= 1; return p; }

u32 morton_offset(u32 x, u32 y) {
    u32 i = (x & 7) | ((y & 7) << 8);
    i = (i ^ (i << 2)) & 0x1313;
    i = (i ^ (i << 1)) & 0x1515;
    i = (i | (i >> 7)) & 0x3F;
    return i + (x & ~7u) * 8;
}

bool reserve(size_t n) {
    if (n <= vbuf_cap) return true;
    size_t cap = std::max<size_t>(n + n / 2, 16384);
    void* p = linearAlloc(cap * sizeof(Vertex));
    if (!p) return false;
    if (vbuf) linearFree(vbuf);
    vbuf = static_cast<Vertex*>(p);
    vbuf_cap = cap;
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, vbuf, sizeof(Vertex), 3, 0x210);
    return true;
}

// A line as two triangles half a logical pixel to each side (the PICA has no line primitive).
void line_quad(const Vertex& a, const Vertex& b, float lw, float lh, Vertex* out) {
    // Direction in logical pixels (y down), from the projected end points.
    const float ax = a.x / a.w * lw, ay = -a.y / a.w * lh, bx = b.x / b.w * lw, by = -b.y / b.w * lh;
    float dx = bx - ax, dy = by - ay;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-4f) { dx = 1; dy = 0; } else { dx /= len; dy /= len; }
    // Normal of half a pixel, back to clip units (per end point's w).
    const float nx = -dy * 0.5f / lw, ny = dx * 0.5f / lh;
    auto shift = [&](const Vertex& v, float s) {
        Vertex o = v;
        o.x += s * nx * v.w;
        o.y -= s * ny * v.w;
        return o;
    };
    out[0] = shift(a, 1); out[1] = shift(a, -1); out[2] = shift(b, 1);
    out[3] = shift(b, 1); out[4] = shift(a, -1); out[5] = shift(b, -1);
}
} // namespace

struct ConsoleBackend::Tex {
    C3D_Tex tex{};
    int w = 0, h = 0, tw = 0, th = 0;
    uint32_t version = 0;
    bool filter = false;
    uint64_t used = 0;
};

const char* ConsoleBackend::name() { return "citro3d"; }
int ConsoleBackend::screen_w() const { return SCR_W; }
int ConsoleBackend::screen_h() const { return SCR_H; }

bool ConsoleBackend::init(void* (*)(const char*)) {
    gfxInitDefault();
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2)) return false;
    C3D_FrameRate(30.0f);
    top = C3D_RenderTargetCreate(SCR_H, SCR_W, GPU_RB_RGBA8, -1);
    bottom = C3D_RenderTargetCreate(240, 320, GPU_RB_RGBA8, -1);
    if (!top || !bottom) return false;
    C3D_RenderTargetSetOutput(top, GFX_TOP, GFX_LEFT, TRANSFER_FLAGS);
    C3D_RenderTargetSetOutput(bottom, GFX_BOTTOM, GFX_LEFT, TRANSFER_FLAGS);

    dvlb = DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<u8*>(fl_c3d_shader_shbin)), fl_c3d_shader_shbin_size);
    shaderProgramInit(&program);
    shaderProgramSetVsh(&program, &dvlb->DVLE[0]);
    C3D_BindProgram(&program);
    u_projection = shaderInstanceGetUniformLocation(program.vertexShader, "projection");
    u_uvscale = shaderInstanceGetUniformLocation(program.vertexShader, "uvscale");
    u_uvoffset = shaderInstanceGetUniformLocation(program.vertexShader, "uvoffset");

    C3D_AttrInfo* ai = C3D_GetAttrInfo();
    AttrInfo_Init(ai);
    AttrInfo_AddLoader(ai, 0, GPU_FLOAT, 4);          // x y z w
    AttrInfo_AddLoader(ai, 1, GPU_FLOAT, 2);          // u v
    AttrInfo_AddLoader(ai, 2, GPU_UNSIGNED_BYTE, 4);  // R G B A
    if (!reserve(16384)) return false;

    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_CullFace(GPU_CULL_NONE);
    return true;
}

ConsoleBackend::Tex* ConsoleBackend::texture(const TextureSource& src) {
    auto it = cache_.find(src.id);
    Tex* t = it != cache_.end() ? it->second : nullptr;
    if (t && t->version == src.version && t->filter == src.filter) { t->used = frame_; return t; }
    if (!src.argb || src.width <= 0 || src.height <= 0) return nullptr;
    // Halve each side on its own until it fits: one step for both would round a narrow side
    // (2048x1) down to nothing. UVs are scaled by w / h per axis.
    int sx = 1, sy = 1;
    while (src.width / sx > MAX_TEX) sx *= 2;
    while (src.height / sy > MAX_TEX) sy *= 2;
    const int w = src.width / sx, h = src.height / sy, tw = pow2(w), th = pow2(h);
    if (!t) { t = new Tex; cache_[src.id] = t; }
    if (!t->tex.data || t->tw != tw || t->th != th) {
        if (t->tex.data) C3D_TexDelete(&t->tex);
        t->tex = C3D_Tex{};
        if (!C3D_TexInit(&t->tex, u16(tw), u16(th), GPU_RGBA8)) { cache_.erase(src.id); delete t; return nullptr; }
        C3D_TexSetWrap(&t->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
    auto* out = static_cast<u32*>(t->tex.data);
    std::memset(out, 0, t->tex.size);
    for (int y = 0; y < h; ++y) {
        const uint32_t* row = src.argb + size_t(y) * size_t(sy) * size_t(src.width);
        for (int x = 0; x < w; ++x) {
            const uint32_t p = row[size_t(x) * size_t(sx)];
            out[(u32(y) & ~7u) * u32(tw) + morton_offset(u32(x), u32(y))] = (p & 0x00FFFFFFu) << 8 | p >> 24;  // 0xRRGGBBAA
        }
    }
    C3D_TexFlush(&t->tex);
    const GPU_TEXTURE_FILTER_PARAM f = src.filter ? GPU_LINEAR : GPU_NEAREST;
    C3D_TexSetFilter(&t->tex, f, f);
    t->w = w; t->h = h; t->tw = tw; t->th = th;
    t->version = src.version;
    t->filter = src.filter;
    t->used = frame_;
    return t;
}

void ConsoleBackend::evict() {
    ++frame_;
    if (frame_ % 30 != 0) return;
    for (auto it = cache_.begin(); it != cache_.end();) {
        if (frame_ - it->second->used > 60) {
            C3D_TexDelete(&it->second->tex);
            delete it->second;
            it = cache_.erase(it);
        } else {
            ++it;
        }
    }
}

void ConsoleBackend::purge() {
    for (auto& kv : cache_) { C3D_TexDelete(&kv.second->tex); delete kv.second; }
    cache_.clear();
}

void ConsoleBackend::clear(float r, float g, float b) {
    auto c = [](float v) { return uint32_t(std::min(1.0f, std::max(0.0f, v)) * 255.0f + 0.5f); };
    clear_ = 0xFF000000u | c(b) << 16 | c(g) << 8 | c(r);
}

void ConsoleBackend::draw(const DisplayList& list, int x, int y, int w, int h, int) {
    // Waits for the previous frame (and paces to 30 per second): the buffers below are free.
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    evict();
    const u32 cl = clear_;
    const u32 rgba = (cl & 0xFF) << 24 | (cl >> 8 & 0xFF) << 16 | (cl >> 16 & 0xFF) << 8 | 0xFF;
    C3D_RenderTargetClear(bottom, C3D_CLEAR_ALL, 0x000000FF, 0);
    C3D_FrameDrawOn(bottom);
    C3D_RenderTargetClear(top, C3D_CLEAR_ALL, rgba, 0);
    C3D_FrameDrawOn(top);
    if (list.width > 0 && list.height > 0 && !list.verts.empty()) {
        size_t extra = 0;
        for (const Cmd& c : list.cmds) if (c.prim == Prim::Lines) extra += size_t(c.count / 2) * 6;
        if (reserve(list.verts.size() + extra)) {
            std::memcpy(vbuf, list.verts.data(), list.verts.size() * sizeof(Vertex));
            size_t tail = list.verts.size();

            // Logical clip space -> screen pixels (homogeneous), then the tilted screen projection.
            C3D_Mtx proj, view, mvp;
            Mtx_OrthoTilt(&proj, 0.0f, float(SCR_W), float(SCR_H), 0.0f, 1.0f, -1.0f, true);
            Mtx_Zeros(&view);
            view.r[0].x = w * 0.5f; view.r[0].w = x + w * 0.5f;
            view.r[1].y = -h * 0.5f; view.r[1].w = y + h * 0.5f;
            view.r[2].z = 1.0f;
            view.r[3].w = 1.0f;
            Mtx_Multiply(&mvp, &proj, &view);
            // Depth: GL's [-w, w] onto the PICA's clip range [-w, 0].
            mvp.r[2].x = 0; mvp.r[2].y = 0; mvp.r[2].z = 0.5f; mvp.r[2].w = -0.5f;
            C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, u_projection, &mvp);

            const float sx = float(w) / float(list.width), sy = float(h) / float(list.height);
            const float lw = list.width * 0.5f, lh = list.height * 0.5f;
            for (const Cmd& c : list.cmds) {
                if (c.count == 0) continue;
                Tex* t = c.tex ? texture(*c.tex) : nullptr;
                if (c.tex && !t) continue;
                int x0 = x + int(c.clip[0] * sx + 0.5f), x1 = x + int((c.clip[0] + c.clip[2]) * sx + 0.5f);
                int y0 = y + int(c.clip[1] * sy + 0.5f), y1 = y + int((c.clip[1] + c.clip[3]) * sy + 0.5f);
                x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(SCR_W, x1); y1 = std::min(SCR_H, y1);
                if (x1 <= x0 || y1 <= y0) continue;
                // The framebuffer is rotated: its x runs down the 240-pixel side.
                C3D_SetScissor(GPU_SCISSOR_NORMAL, u32(SCR_H - y1), u32(SCR_W - x1), u32(SCR_H - y0), u32(SCR_W - x0));
                switch (c.blend) {
                case Blend::None: C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO); break;
                case Blend::Alpha:
                case Blend::Half:
                    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
                    break;
                case Blend::Add: C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_SRC_ALPHA, GPU_ONE); break;
                case Blend::Sub:
                    C3D_AlphaBlend(GPU_BLEND_REVERSE_SUBTRACT, GPU_BLEND_REVERSE_SUBTRACT, GPU_SRC_ALPHA, GPU_ONE, GPU_SRC_ALPHA, GPU_ONE);
                    break;
                }
                C3D_AlphaTest(c.alpha_test, GPU_GREATER, 0x7F);
                C3D_TexEnv* env = C3D_GetTexEnv(0);
                C3D_TexEnvInit(env);
                if (t) {
                    C3D_TexBind(0, &t->tex);
                    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
                    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
                    C3D_FVUnifSet(GPU_VERTEX_SHADER, u_uvscale, float(t->w) / t->tw, -float(t->h) / t->th, 0, 0);
                    C3D_FVUnifSet(GPU_VERTEX_SHADER, u_uvoffset, 0, 1, 0, 0);
                } else {
                    C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
                    C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
                }
                if (c.prim == Prim::Lines) {
                    const size_t first = tail;
                    for (uint32_t i = 0; i + 1 < c.count; i += 2, tail += 6)
                        line_quad(list.verts[c.first + i], list.verts[c.first + i + 1], lw, lh, vbuf + tail);
                    if (tail > first) C3D_DrawArrays(GPU_TRIANGLES, int(first), int(tail - first));
                } else {
                    C3D_DrawArrays(GPU_TRIANGLES, int(c.first), int(c.count - c.count % 3));
                }
            }
            GSPGPU_FlushDataCache(vbuf, tail * sizeof(Vertex));
        }
    }
    C3D_FrameEnd(0);
}

} // namespace gfx
