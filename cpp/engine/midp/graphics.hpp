// javax.microedition.lcdui.Graphics, recording into a gfx::DisplayList.
#pragma once
#include "gfx/display_list.hpp"
#include "midp/image.hpp"

#include <memory>
#include <vector>

namespace midp {

enum Anchor { HCENTER = 1, VCENTER = 2, LEFT = 4, RIGHT = 8, TOP = 16, BOTTOM = 32, BASELINE = 64 };

class Graphics {
public:
    // Starts a frame on a logical screen of w x h.
    void begin(gfx::DisplayList* list, int w, int h);
    // GameCanvas off-screen buffer: drawing accumulates across frames; a fill of the whole
    // screen drops what lies under it (keeps the list bounded).
    void attach_persistent(gfx::DisplayList* list, int w, int h);
    // A persistent buffer takes a new size and keeps what it holds (the canvas changed).
    void resize_persistent(int w, int h);
    void drawImage(const ImagePtr& img, int x, int y, int anchor);
    void drawRegion(const ImagePtr& img, int sx, int sy, int w, int h, int transform, int x, int y, int anchor);
    gfx::DisplayList* list() const { return list_; }
    // The GameCanvas buffer (drawing accumulates across frames; Graphics3D::drop_covered).
    bool persistent() const { return persistent_ && list_; }

    void setColor(int rgb) { color_ = uint32_t(rgb) & 0xFFFFFFu; }
    void setColor(int r, int g, int b) { color_ = uint32_t((r & 255) << 16 | (g & 255) << 8 | (b & 255)); }
    int getColor() const { return int(color_); }
    void translate(int x, int y) { tx_ += x; ty_ += y; }
    int getTranslateX() const { return tx_; }
    int getTranslateY() const { return ty_; }
    void setClip(int x, int y, int w, int h);
    void clipRect(int x, int y, int w, int h);
    int getClipX() const { return clip_[0] - tx_; }
    int getClipY() const { return clip_[1] - ty_; }
    int getClipWidth() const { return clip_[2]; }
    int getClipHeight() const { return clip_[3]; }
    const int* clip() const { return clip_; }

    void fillRect(int x, int y, int w, int h);
    void drawRect(int x, int y, int w, int h);
    void drawLine(int x1, int y1, int x2, int y2);
    void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3);
    void fillArc(int x, int y, int w, int h, int start, int arc);
    void drawArc(int x, int y, int w, int h, int start, int arc);
    void drawImage(const Image* img, int x, int y, int anchor);
    void drawRegion(const Image* img, int sx, int sy, int w, int h, int transform, int x, int y, int anchor);
    void drawRGB(const int32_t* rgb, int offset, int scan, int x, int y, int w, int h, bool alpha);

    // Game hooks: an arc with w == h == arc_from is drawn arc_to high, about the same centre
    // (DEEP's range circle on a map stretched to a wide screen). 0: off.
    static int arc_from, arc_to;
    // Game hooks: images drawn at this scale about their anchor point, or about the pivot while
    // image_pivot is set (a Sprite's reference pixel). GoF2's sky keeps its size on a smaller canvas.
    static float image_scale;
    static bool image_pivot;
    static float pivot_x, pivot_y;

    int width() const { return w_; }
    int height() const { return h_; }

private:
    gfx::Cmd state(gfx::Prim p, const gfx::TextureSource* tex, gfx::Blend b) const;
    void cover(float x0, float y0, float x1, float y1);
    void quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3);
    void line_quad(float x1, float y1, float x2, float y2);
    gfx::Vertex vtx(float x, float y, float u, float v, uint32_t rgba) const;

    gfx::DisplayList* list_ = nullptr;
    int w_ = 0, h_ = 0, tx_ = 0, ty_ = 0;
    int clip_[4] = {0, 0, 0, 0};  // absolute (translation applied)
    uint32_t color_ = 0;
    bool persistent_ = false;
};

} // namespace midp
