// micro3D Texture(byte[], boolean): an uncompressed 8-bit indexed Windows BMP.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace m3d {

struct Texture {
    int width = 0, height = 0;
    std::vector<uint8_t> index;     // top-down rows
    std::vector<uint32_t> palette;  // 0xAARRGGBB, 256 entries
    // Colour index 0 is the key for MAT_TRANSPARENT polygons.
    uint32_t texel(int u, int v) const;
};

bool load_bmp(const uint8_t* data, size_t size, Texture& out, std::string& err);

} // namespace m3d
