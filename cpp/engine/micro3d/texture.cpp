#include "micro3d/texture.hpp"

namespace m3d {

static uint32_t le32(const uint8_t* p) { return uint32_t(p[0] | p[1] << 8 | p[2] << 16) | uint32_t(p[3]) << 24; }
static uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }

bool load_bmp(const uint8_t* d, size_t n, Texture& t, std::string& err) {
    t = Texture{};
    if (n < 54 || d[0] != 'B' || d[1] != 'M') { err = "not a BMP"; return false; }
    uint32_t off = le32(d + 10), hsize = le32(d + 14);
    int w = int32_t(le32(d + 18)), h = int32_t(le32(d + 22));
    int bpp = le16(d + 28);
    uint32_t comp = le32(d + 30);
    if (bpp != 8 || comp != 0 || w <= 0 || h == 0 || w > 1024 || h > 1024 || h < -1024) {
        err = "unsupported BMP (need 8-bit uncompressed)"; return false;
    }
    bool bottom_up = h > 0;
    if (h < 0) h = -h;
    uint32_t colors = n >= 50 ? le32(d + 46) : 0;
    if (colors == 0 || colors > 256) colors = 256;
    size_t pal_at = 14 + hsize;
    t.palette.assign(256, 0xFF000000u);
    for (uint32_t i = 0; i < colors && pal_at + i * 4 + 3 < n && pal_at + i * 4 < off; ++i) {
        const uint8_t* p = d + pal_at + i * 4;
        t.palette[i] = 0xFF000000u | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0];
    }
    size_t stride = (size_t(w) + 3) & ~size_t(3);
    if (off + stride * size_t(h) > n) { err = "BMP pixels truncated"; return false; }
    t.width = w; t.height = h;
    t.index.resize(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = d + off + stride * size_t(bottom_up ? h - 1 - y : y);
        for (int x = 0; x < w; ++x) t.index[size_t(y) * size_t(w) + size_t(x)] = row[x];
    }
    return true;
}

uint32_t Texture::texel(int u, int v) const {
    if (width == 0) return 0xFFFF00FFu;
    u %= width; if (u < 0) u += width;
    v %= height; if (v < 0) v += height;
    return palette[index[size_t(v) * size_t(width) + size_t(u)]];
}

} // namespace m3d
