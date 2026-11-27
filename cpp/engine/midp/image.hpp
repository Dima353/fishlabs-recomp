// javax.microedition.lcdui.Image (immutable images only: the games never draw into an Image).
#pragma once
#include "gfx/display_list.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace midp {

class Image {
public:
    static std::shared_ptr<Image> createImage(const uint8_t* png, size_t size);              // createImage(byte[],int,int)
    static std::shared_ptr<Image> createRGBImage(const int32_t* argb, int w, int h, bool alpha);
    // createImage(Image, x, y, w, h, transform)
    static std::shared_ptr<Image> createImage(const Image& src, int x, int y, int w, int h, int transform);

    int getWidth() const { return w_; }
    int getHeight() const { return h_; }
    // getRGB(int[] rgbData, offset, scanlength, x, y, width, height)
    void getRGB(int32_t* out, int offset, int scanlength, int x, int y, int w, int h) const;

    const gfx::TextureSource& texture() const { return tex_; }
    const std::vector<uint32_t>& pixels() const { return px_; }

private:
    Image(int w, int h);
    int w_, h_;
    std::vector<uint32_t> px_;
    gfx::TextureSource tex_;
};
using ImagePtr = std::shared_ptr<Image>;

// Sprite transforms (javax.microedition.lcdui.game.Sprite.TRANS_*), used by drawRegion.
enum Transform { TRANS_NONE = 0, TRANS_MIRROR_ROT180 = 1, TRANS_MIRROR = 2, TRANS_ROT180 = 3,
                 TRANS_MIRROR_ROT270 = 4, TRANS_ROT90 = 5, TRANS_ROT270 = 6, TRANS_MIRROR_ROT90 = 7 };

} // namespace midp
