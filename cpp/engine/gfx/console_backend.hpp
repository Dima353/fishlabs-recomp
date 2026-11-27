// Draws a gfx::DisplayList with a console's own GPU API, for targets without OpenGL:
// - PSP: sceGu (gu_backend.cpp). Near-plane and guard-band clipping and the divide by w on the
//   CPU, then GU_TRANSFORM_2D; textures affine, as on the phones.
// - 3DS: citro3d (c3d_backend.cpp). One vertex shader maps clip space to the top screen; the
//   PICA200 clips in hardware. Lines become thin quads (the PICA draws only triangles).
// Same calls as GLBackend, so the front end stays one loop; draw() also presents the frame
// (rendering at 30 FPS: the logic runs in the game's own thread at the original rate).
#pragma once
#include "gfx/display_list.hpp"

#include <cstdint>
#include <unordered_map>

namespace gfx {

class ConsoleBackend {
public:
    bool init(void* (*unused)(const char*) = nullptr);
    int screen_w() const;
    int screen_h() const;
    void clear(float r, float g, float b);
    // Draws into the screen rectangle (x, y, w, h), y from the top, and shows the frame.
    void draw(const DisplayList& list, int x, int y, int w, int h, int screen_h);
    // Scaled straight (no offscreen pass on PSP / 3DS: their canvases are drawn below 1x or at it).
    void present(const DisplayList& list, int x, int y, int w, int h, int screen_h) { draw(list, x, y, w, h, screen_h); }
    void purge();
    static const char* name();

    struct Tex;

private:
    Tex* texture(const TextureSource& src);
    void evict();
    std::unordered_map<uint64_t, Tex*> cache_;
    uint64_t frame_ = 0;
    uint32_t clear_ = 0xFF000000u;  // 0xAABBGGRR
};

} // namespace gfx
