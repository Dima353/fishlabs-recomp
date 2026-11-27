#include "midp/image.hpp"
#include "core/prof.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG  // GoF1: the character portraits (data/interface/char/*.jpg)
#define STBI_NO_STDIO
#include "stb_image.h"

#include <atomic>

namespace midp {

static uint64_t next_id() {
    static std::atomic<uint64_t> id{1};
    return id++;
}

Image::Image(int w, int h) : w_(w), h_(h), px_(size_t(w) * size_t(h), 0) {
    tex_.width = w;
    tex_.height = h;
    tex_.argb = px_.data();
    tex_.id = next_id();
}

std::shared_ptr<Image> Image::createImage(const uint8_t* png, size_t size) {
    deep::prof::Scope prof(deep::prof::Image);
    int w = 0, h = 0, n = 0;
    stbi_uc* rgba = stbi_load_from_memory(png, int(size), &w, &h, &n, 4);
    if (!rgba) return nullptr;
    std::shared_ptr<Image> img(new Image(w, h));
    for (size_t i = 0; i < img->px_.size(); ++i) {
        const stbi_uc* p = rgba + i * 4;
        img->px_[i] = uint32_t(p[3]) << 24 | uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
    }
    stbi_image_free(rgba);
    return img;
}

std::shared_ptr<Image> Image::createRGBImage(const int32_t* argb, int w, int h, bool alpha) {
    if (w <= 0 || h <= 0) return nullptr;
    std::shared_ptr<Image> img(new Image(w, h));
    for (size_t i = 0; i < img->px_.size(); ++i)
        img->px_[i] = alpha ? uint32_t(argb[i]) : (uint32_t(argb[i]) | 0xFF000000u);
    return img;
}

// Maps a destination pixel (dx, dy) of a transformed w x h region back to the source region.
static void source_xy(int t, int w, int h, int dx, int dy, int& sx, int& sy) {
    switch (t) {
    default:
    case TRANS_NONE: sx = dx; sy = dy; break;
    case TRANS_ROT90: sx = dy; sy = h - 1 - dx; break;
    case TRANS_ROT180: sx = w - 1 - dx; sy = h - 1 - dy; break;
    case TRANS_ROT270: sx = w - 1 - dy; sy = dx; break;
    case TRANS_MIRROR: sx = w - 1 - dx; sy = dy; break;
    case TRANS_MIRROR_ROT90: sx = w - 1 - dy; sy = h - 1 - dx; break;
    case TRANS_MIRROR_ROT180: sx = dx; sy = h - 1 - dy; break;
    case TRANS_MIRROR_ROT270: sx = dy; sy = dx; break;
    }
}

std::shared_ptr<Image> Image::createImage(const Image& src, int x, int y, int w, int h, int t) {
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > src.w_ || y + h > src.h_) return nullptr;
    bool swap = t >= 4;
    int ow = swap ? h : w, oh = swap ? w : h;
    std::shared_ptr<Image> img(new Image(ow, oh));
    for (int dy = 0; dy < oh; ++dy)
        for (int dx = 0; dx < ow; ++dx) {
            int sx, sy;
            source_xy(t, w, h, dx, dy, sx, sy);
            img->px_[size_t(dy) * size_t(ow) + size_t(dx)] = src.px_[size_t(y + sy) * size_t(src.w_) + size_t(x + sx)];
        }
    return img;
}

void Image::getRGB(int32_t* out, int offset, int scan, int x, int y, int w, int h) const {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            int sx = x + i, sy = y + j;
            uint32_t v = (sx >= 0 && sy >= 0 && sx < w_ && sy < h_) ? px_[size_t(sy) * size_t(w_) + size_t(sx)] : 0;
            out[offset + j * scan + i] = int32_t(v);
        }
}

} // namespace midp
