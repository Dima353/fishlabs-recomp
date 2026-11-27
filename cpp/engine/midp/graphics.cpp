#include "midp/graphics.hpp"

#include <algorithm>
#include <cmath>

namespace midp {

void Graphics::begin(gfx::DisplayList* list, int w, int h) {
    list_ = list;
    w_ = w; h_ = h;
    tx_ = ty_ = 0;
    clip_[0] = 0; clip_[1] = 0; clip_[2] = w; clip_[3] = h;
    color_ = 0;
    persistent_ = false;
    list_->reset(w, h);
}

void Graphics::attach_persistent(gfx::DisplayList* list, int w, int h) {
    list_ = list;
    w_ = w; h_ = h;
    tx_ = ty_ = 0;
    clip_[0] = 0; clip_[1] = 0; clip_[2] = w; clip_[3] = h;
    color_ = 0;
    persistent_ = true;
    list_->reset(w, h);
}

void Graphics::resize_persistent(int w, int h) {
    w_ = w; h_ = h;
    clip_[0] = 0; clip_[1] = 0; clip_[2] = w; clip_[3] = h;
    if (list_) { list_->width = w; list_->height = h; }
}

void Graphics::drawImage(const ImagePtr& img, int x, int y, int anchor) {
    if (!img) return;
    if (list_) list_->hold(img);
    drawImage(img.get(), x, y, anchor);
}

void Graphics::drawRegion(const ImagePtr& img, int sx, int sy, int w, int h, int t, int x, int y, int anchor) {
    if (!img) return;
    if (list_) list_->hold(img);
    drawRegion(img.get(), sx, sy, w, h, t, x, y, anchor);
}

void Graphics::setClip(int x, int y, int w, int h) {
    int x0 = std::max(0, x + tx_), y0 = std::max(0, y + ty_);
    int x1 = std::min(w_, x + tx_ + w), y1 = std::min(h_, y + ty_ + h);
    clip_[0] = x0; clip_[1] = y0; clip_[2] = std::max(0, x1 - x0); clip_[3] = std::max(0, y1 - y0);
}

void Graphics::clipRect(int x, int y, int w, int h) {
    int x0 = std::max(clip_[0], x + tx_), y0 = std::max(clip_[1], y + ty_);
    int x1 = std::min(clip_[0] + clip_[2], x + tx_ + w), y1 = std::min(clip_[1] + clip_[3], y + ty_ + h);
    clip_[0] = x0; clip_[1] = y0; clip_[2] = std::max(0, x1 - x0); clip_[3] = std::max(0, y1 - y0);
}

gfx::Cmd Graphics::state(gfx::Prim p, const gfx::TextureSource* tex, gfx::Blend b) const {
    gfx::Cmd c;
    c.prim = p; c.tex = tex; c.blend = b;
    for (int i = 0; i < 4; ++i) c.clip[i] = clip_[i];
    return c;
}

gfx::Vertex Graphics::vtx(float x, float y, float u, float v, uint32_t rgba) const {
    return {x / float(w_) * 2.0f - 1.0f, 1.0f - y / float(h_) * 2.0f, 0.0f, 1.0f, u, v, rgba};
}

void Graphics::quad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
    if (!list_ || clip_[2] <= 0 || clip_[3] <= 0) return;
    uint32_t c = gfx::rgba_from_argb(0xFF000000u | color_);
    gfx::Cmd& cmd = list_->begin(state(gfx::Prim::Triangles, nullptr, gfx::Blend::None));
    gfx::Vertex v[4] = {vtx(x0, y0, 0, 0, c), vtx(x1, y1, 0, 0, c), vtx(x2, y2, 0, 0, c), vtx(x3, y3, 0, 0, c)};
    for (int i : {0, 1, 2, 0, 2, 3}) list_->verts.push_back(v[i]);
    cmd.count += 6;
}

void Graphics::fillRect(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (persistent_ && list_ && x + tx_ <= 0 && y + ty_ <= 0 && x + tx_ + w >= w_ && y + ty_ + h >= h_ &&
        clip_[0] == 0 && clip_[1] == 0 && clip_[2] == w_ && clip_[3] == h_)
        list_->reset(w_, h_);  // everything drawn so far is covered
    float x0 = float(x + tx_), y0 = float(y + ty_), x1 = x0 + float(w), y1 = y0 + float(h);
    cover(x0, y0, x1, y1);
    quad(x0, y0, x1, y0, x1, y1, x0, y1);
}

// An opaque rectangle (inside the clip) about to be drawn on the GameCanvas buffer: what the
// frame's opaque drawing covers goes (DisplayList::cover).
void Graphics::cover(float x0, float y0, float x1, float y1) {
    if (!persistent_ || !list_ || !list_->cover_begin()) return;
    x0 = std::max(x0, float(clip_[0]));
    y0 = std::max(y0, float(clip_[1]));
    x1 = std::min(x1, float(clip_[0] + clip_[2]));
    y1 = std::min(y1, float(clip_[1] + clip_[3]));
    if (x1 <= x0 || y1 <= y0) return;
    list_->cover_rect(x0, y0, x1, y1);
    list_->cover_done();
}

void Graphics::drawRect(int x, int y, int w, int h) {
    if (w < 0 || h < 0) return;
    // The outline covers w + 1 by h + 1 pixels.
    fillRect(x, y, w + 1, 1);
    fillRect(x, y + h, w + 1, 1);
    if (h > 1) { fillRect(x, y + 1, 1, h - 1); fillRect(x + w, y + 1, 1, h - 1); }
}

// A one-pixel line from pixel centre to pixel centre, extended half a pixel at each end.
void Graphics::line_quad(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-4f) {
        quad(x1 - 0.5f, y1 - 0.5f, x1 + 0.5f, y1 - 0.5f, x1 + 0.5f, y1 + 0.5f, x1 - 0.5f, y1 + 0.5f);
        return;
    }
    float ux = dx / len * 0.5f, uy = dy / len * 0.5f;  // along
    float nx = -uy, ny = ux;                           // across
    // Axis-aligned lines cover exactly their pixels (and count as opaque cover: GoF2's shop
    // frames its screen with them); diagonals get a width of one pixel.
    if (dx == 0 || dy == 0)
        cover(std::min(x1, x2) - 0.5f, std::min(y1, y2) - 0.5f, std::max(x1, x2) + 0.5f, std::max(y1, y2) + 0.5f);
    quad(x1 - ux + nx, y1 - uy + ny, x2 + ux + nx, y2 + uy + ny, x2 + ux - nx, y2 + uy - ny, x1 - ux - nx, y1 - uy - ny);
}

void Graphics::drawLine(int x1, int y1, int x2, int y2) {
    line_quad(float(x1 + tx_) + 0.5f, float(y1 + ty_) + 0.5f, float(x2 + tx_) + 0.5f, float(y2 + ty_) + 0.5f);
}

void Graphics::fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3) {
    if (!list_ || clip_[2] <= 0 || clip_[3] <= 0) return;
    uint32_t c = gfx::rgba_from_argb(0xFF000000u | color_);
    gfx::Cmd& cmd = list_->begin(state(gfx::Prim::Triangles, nullptr, gfx::Blend::None));
    list_->verts.push_back(vtx(float(x1 + tx_) + 0.5f, float(y1 + ty_) + 0.5f, 0, 0, c));
    list_->verts.push_back(vtx(float(x2 + tx_) + 0.5f, float(y2 + ty_) + 0.5f, 0, 0, c));
    list_->verts.push_back(vtx(float(x3 + tx_) + 0.5f, float(y3 + ty_) + 0.5f, 0, 0, c));
    cmd.count += 3;
}

static void arc_point(float cx, float cy, float rx, float ry, float deg, float& x, float& y) {
    float a = deg * 3.14159265f / 180.0f;
    x = cx + rx * std::cos(a);
    y = cy - ry * std::sin(a);  // counter-clockwise on screen, 0 = three o'clock
}

int Graphics::arc_from = 0, Graphics::arc_to = 0;

void Graphics::fillArc(int x, int y, int w, int h, int start, int arc) {
    if (arc_from > 0 && w == arc_from && h == arc_from) { y += (h - arc_to) / 2; h = arc_to; }
    if (!list_ || w <= 0 || h <= 0 || arc == 0) return;
    if (arc < 0) { start += arc; arc = -arc; }
    if (arc > 360) arc = 360;
    float cx = float(x + tx_) + w / 2.0f, cy = float(y + ty_) + h / 2.0f, rx = w / 2.0f, ry = h / 2.0f;
    int steps = std::max(4, arc / 6);
    uint32_t c = gfx::rgba_from_argb(0xFF000000u | color_);
    gfx::Cmd& cmd = list_->begin(state(gfx::Prim::Triangles, nullptr, gfx::Blend::None));
    for (int i = 0; i < steps; ++i) {
        float ax, ay, bx, by;
        arc_point(cx, cy, rx, ry, start + float(arc) * i / steps, ax, ay);
        arc_point(cx, cy, rx, ry, start + float(arc) * (i + 1) / steps, bx, by);
        list_->verts.push_back(vtx(cx, cy, 0, 0, c));
        list_->verts.push_back(vtx(ax, ay, 0, 0, c));
        list_->verts.push_back(vtx(bx, by, 0, 0, c));
        cmd.count += 3;
    }
}

void Graphics::drawArc(int x, int y, int w, int h, int start, int arc) {
    if (arc_from > 0 && w == arc_from && h == arc_from) { y += (h - arc_to) / 2; h = arc_to; }
    if (w < 0 || h < 0 || arc == 0) return;
    if (arc < 0) { start += arc; arc = -arc; }
    if (arc > 360) arc = 360;
    // The outline lies on the w + 1 by h + 1 bounding box, as drawRect.
    float cx = float(x + tx_) + w / 2.0f + 0.5f, cy = float(y + ty_) + h / 2.0f + 0.5f, rx = w / 2.0f, ry = h / 2.0f;
    int steps = std::max(4, arc / 6);
    for (int i = 0; i < steps; ++i) {
        float ax, ay, bx, by;
        arc_point(cx, cy, rx, ry, start + float(arc) * i / steps, ax, ay);
        arc_point(cx, cy, rx, ry, start + float(arc) * (i + 1) / steps, bx, by);
        line_quad(ax, ay, bx, by);
    }
}

float Graphics::image_scale = 1.0f;
bool Graphics::image_pivot = false;
float Graphics::pivot_x = 0.0f, Graphics::pivot_y = 0.0f;

void Graphics::drawImage(const Image* img, int x, int y, int anchor) {
    if (!img) return;
    drawRegion(img, 0, 0, img->getWidth(), img->getHeight(), TRANS_NONE, x, y, anchor);
}

void Graphics::drawRegion(const Image* img, int sx, int sy, int w, int h, int t, int x, int y, int anchor) {
    if (!img || !list_ || w <= 0 || h <= 0 || clip_[2] <= 0 || clip_[3] <= 0) return;
    if (anchor == 0) anchor = TOP | LEFT;
    const float ax = float(x + tx_), ay = float(y + ty_);  // the anchor point
    bool swap = t >= 4;
    int dw = swap ? h : w, dh = swap ? w : h;
    if (anchor & HCENTER) x -= dw / 2; else if (anchor & RIGHT) x -= dw;
    if (anchor & VCENTER) y -= dh / 2; else if (anchor & BOTTOM) y -= dh;
    float x0 = float(x + tx_), y0 = float(y + ty_), x1 = x0 + float(dw), y1 = y0 + float(dh);
    if (image_scale != 1.0f) {
        const float px = image_pivot ? pivot_x + float(tx_) : ax, py = image_pivot ? pivot_y + float(ty_) : ay;
        x0 = px + (x0 - px) * image_scale; x1 = px + (x1 - px) * image_scale;
        y0 = py + (y0 - py) * image_scale; y1 = py + (y1 - py) * image_scale;
    }
    float iw = float(img->getWidth()), ih = float(img->getHeight());
    // Source corners of the region, in texture space.
    float u0 = sx / iw, v0 = sy / ih, u1 = (sx + w) / iw, v1 = (sy + h) / ih;
    // Destination corners TL, TR, BR, BL take these source corners per transform.
    float su[4], sv[4];
    auto set = [&](int i, float u, float v) { su[i] = u; sv[i] = v; };
    switch (t) {
    default:
    case TRANS_NONE: set(0, u0, v0); set(1, u1, v0); set(2, u1, v1); set(3, u0, v1); break;
    case TRANS_ROT90: set(0, u0, v1); set(1, u0, v0); set(2, u1, v0); set(3, u1, v1); break;
    case TRANS_ROT180: set(0, u1, v1); set(1, u0, v1); set(2, u0, v0); set(3, u1, v0); break;
    case TRANS_ROT270: set(0, u1, v0); set(1, u1, v1); set(2, u0, v1); set(3, u0, v0); break;
    case TRANS_MIRROR: set(0, u1, v0); set(1, u0, v0); set(2, u0, v1); set(3, u1, v1); break;
    case TRANS_MIRROR_ROT90: set(0, u1, v1); set(1, u1, v0); set(2, u0, v0); set(3, u0, v1); break;
    case TRANS_MIRROR_ROT180: set(0, u0, v1); set(1, u1, v1); set(2, u1, v0); set(3, u0, v0); break;
    case TRANS_MIRROR_ROT270: set(0, u0, v0); set(1, u0, v1); set(2, u1, v1); set(3, u1, v0); break;
    }
    // The picture is cut to the clip here, on the CPU, its texture coordinates with it, and drawn
    // with the screen as its clip: the same pixels, but pictures with one texture join into one
    // command. GoF1's font draws each letter as the whole font sheet under a clip of one cell
    // (av.a), so every letter was a command of its own with its own scissor: ~900 draw calls a
    // frame on the menu, which ran at about 1 frame per second on the Vita.
    {
        const float cx0 = float(clip_[0]), cy0 = float(clip_[1]);
        const float cx1 = float(clip_[0] + clip_[2]), cy1 = float(clip_[1] + clip_[3]);
        const float nx0 = std::max(x0, cx0), ny0 = std::max(y0, cy0), nx1 = std::min(x1, cx1), ny1 = std::min(y1, cy1);
        if (nx0 >= nx1 || ny0 >= ny1) return;
        if (nx0 != x0 || ny0 != y0 || nx1 != x1 || ny1 != y1) {
            // Corner texture coordinates are affine over the rectangle: TL + s (TR - TL) + t (BL - TL).
            const float du_s = su[1] - su[0], dv_s = sv[1] - sv[0], du_t = su[3] - su[0], dv_t = sv[3] - sv[0];
            auto at = [&](float X, float Y, float& u, float& v) {
                const float s = (X - x0) / (x1 - x0), t = (Y - y0) / (y1 - y0);
                u = su[0] + s * du_s + t * du_t;
                v = sv[0] + s * dv_s + t * dv_t;
            };
            float nu[4], nv[4];
            at(nx0, ny0, nu[0], nv[0]); at(nx1, ny0, nu[1], nv[1]); at(nx1, ny1, nu[2], nv[2]); at(nx0, ny1, nu[3], nv[3]);
            for (int k = 0; k < 4; ++k) { su[k] = nu[k]; sv[k] = nv[k]; }
            x0 = nx0; y0 = ny0; x1 = nx1; y1 = ny1;
        }
    }
    if (img->texture().opaque()) cover(x0, y0, x1, y1);
    gfx::Cmd st = state(gfx::Prim::Triangles, &img->texture(), gfx::Blend::Alpha);
    st.clip[0] = 0; st.clip[1] = 0; st.clip[2] = w_; st.clip[3] = h_;
    gfx::Cmd& cmd = list_->begin(st);
    gfx::Vertex v[4] = {vtx(x0, y0, su[0], sv[0], 0xFFFFFFFFu), vtx(x1, y0, su[1], sv[1], 0xFFFFFFFFu),
                        vtx(x1, y1, su[2], sv[2], 0xFFFFFFFFu), vtx(x0, y1, su[3], sv[3], 0xFFFFFFFFu)};
    for (int i : {0, 1, 2, 0, 2, 3}) list_->verts.push_back(v[i]);
    cmd.count += 6;
}

void Graphics::drawRGB(const int32_t* rgb, int offset, int scan, int x, int y, int w, int h, bool alpha) {
    if (w <= 0 || h <= 0) return;
    std::vector<int32_t> px(size_t(w) * size_t(h));
    uint64_t hash = 1469598103934665603ull ^ (uint64_t(w) << 32 | uint64_t(h)) ^ (alpha ? 1 : 0);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            int32_t v = rgb[offset + j * scan + i];
            px[size_t(j) * size_t(w) + size_t(i)] = v;
            hash = (hash ^ uint32_t(v)) * 1099511628211ull;
        }
    // Games call drawRGB every frame with the same pixels (DEEP's bf.c tiles the screen with one
    // 32x32 block): reuse the image, so the GPU sees one texture instead of a new one per call.
    struct Cached { uint64_t hash; int w, h; bool alpha; std::vector<int32_t> px; ImagePtr img; };
    static std::vector<Cached> cache;  // most recent last; small, searched linearly
    ImagePtr img;
    for (size_t k = cache.size(); k-- > 0;) {
        Cached& c = cache[k];
        if (c.hash == hash && c.w == w && c.h == h && c.alpha == alpha && c.px == px) {
            img = c.img;
            if (k + 1 != cache.size()) std::swap(cache[k], cache.back());
            break;
        }
    }
    if (!img) {
        img = Image::createRGBImage(px.data(), w, h, alpha);
        if (cache.size() >= 32) cache.erase(cache.begin());
        cache.push_back({hash, w, h, alpha, std::move(px), img});
    }
    drawImage(img, x, y, TOP | LEFT);
}

} // namespace midp
