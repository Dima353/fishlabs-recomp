// Draws a gfx::DisplayList with OpenGL. Two implementations, one interface:
// - fixed function (GL 1.1 + glBlendEquation when present): Windows, Linux, vitaGL;
// - shaders (GLSL 100, every entry point loaded at run time): GLES2 on Switch and PortMaster,
//   also usable on desktop GL 2.0 (FL_GL_SHADERS).
#pragma once
#include "gfx/display_list.hpp"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace gfx {

class GLBackend {
public:
    // `get_proc` loads entry points (SDL_GL_GetProcAddress); may be null on vitaGL.
    bool init(void* (*get_proc)(const char*));
    // Draws into the window rectangle (x, y, w, h), y from the top; window height for GL's flip.
    void draw(const DisplayList& list, int x, int y, int w, int h, int window_h);
    // draw, scaled sharp-bilinear when (w, h) is not a whole multiple of the canvas.
    void present(const DisplayList& list, int x, int y, int w, int h, int window_h);
    // Off: non-whole scales are drawn directly (nearest texels, uneven pixel columns).
    static inline bool sharp_scale = true;
    // Samples of the window's antialiasing while it is on (0: off). The sharp-bilinear frame is
    // then drawn into a multisample buffer of as many samples and resolved into its texture, so
    // the option acts on that path too (audit F17); without the functions it is drawn as before.
    static inline int offscreen_samples = 0;
    void clear(float r, float g, float b);
    void purge();
    static const char* name();

private:
    // An image wider than the GPU allows (GoF2's items.png, 5456x15; vitaGL: 4096) is folded into
    // rows: row k holds the columns from k * step, `rows` rows of `pitch` lines (the row's first
    // and last lines repeated around it, so filtering does not reach the next row). Rows overlap
    // by kFoldOverlap columns, so a region narrower than that lies whole in one row.
    struct Fold { int rows = 1, step = 0, row_w = 0, pitch = 0, w = 0, h = 0; };
    static constexpr int kFoldOverlap = 256;
    unsigned texture(const TextureSource& src, const Fold** fold = nullptr);
    struct Tex { unsigned name; uint32_t version; bool filter; uint64_t used; Fold fold; };
    std::vector<Vertex> folded_;  // a folded texture's vertices with their texture coordinates moved
    std::unordered_map<uint64_t, Tex> cache_;
    uint64_t frame_ = 0;
    void evict();
    void blit(unsigned tex, int x, int y, int w, int h, int window_h);
    unsigned fbo_ = 0, fbo_tex_ = 0, fbo_depth_ = 0;  // sharp-bilinear target: colour + depth
    int fbo_w_ = 0, fbo_h_ = 0;
    bool fbo_ok_ = true;
    // The offscreen depth: 24 bits (GoF2's figures each take a 256th of the range, graphics3d.hpp
    // figure_slices), 16 where a driver refuses it.
    unsigned depth_fmt_ = 0x81A6;
    unsigned ms_fbo_ = 0, ms_color_ = 0, ms_depth_ = 0;  // multisample target, resolved into fbo_tex_
    int ms_w_ = 0, ms_h_ = 0, ms_samples_ = 0;
    bool ms_ok_ = true;
    bool multisample_target(int fw, int fh, int samples);
    void drop_multisample();
    unsigned program_ = 0;
    int u_tex_ = -1, u_use_tex_ = -1, u_alpha_test_ = -1, u_fog_ = -1, u_fog_range_ = -1, u_sky_ = -1, u_view_ = -1;
};

} // namespace gfx
