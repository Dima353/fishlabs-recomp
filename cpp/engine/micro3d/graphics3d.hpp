// com.mascotcapsule.micro3d.v3 rendering API (the subset DEEP and Galaxy on Fire 1/2 call),
// recorded into the same gfx::DisplayList as the 2D drawing.
#pragma once
#include "gfx/display_list.hpp"
#include "micro3d/model.hpp"
#include "micro3d/texture.hpp"

#include <memory>
#include <vector>

namespace midp { class Graphics; }

namespace m3d {

struct Vector3D {
    int x = 0, y = 0, z = 0;
    Vector3D() = default;
    Vector3D(int x_, int y_, int z_) : x(x_), y(y_), z(z_) {}
};

// AffineTrans: m00..m23, rotation in 1/4096.
struct AffineTrans {
    int m[12] = {4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096, 0};
    void set(const int* a) { for (int i = 0; i < 12; ++i) m[i] = a[i]; }  // set(int[]) / set(int[], 0)
    void setIdentity() { *this = AffineTrans{}; }
};

// Texture(byte[], boolean isForModel): model texture, or a sphere map when false.
class TextureM {
public:
    bool load(const uint8_t* bmp, size_t n, bool for_model);
    const Texture& data() const { return tex_; }
    bool for_model() const { return for_model_; }
    // A player's own picture in place of the original (any size, 0xAARRGGBB); polygons keep
    // addressing it by the original's texels. Texels with alpha < 128, or of the key colour
    // (palette index 0), are the key.
    void replace(const uint32_t* argb, int w, int h);
    void restore();  // back to the original picture (a texture pack switched off)
    bool replaced() const { return replaced_; }
    // Two uploads: index 0 keyed out (transparent polygons), and fully opaque. In the keyed one
    // the key texels take the colour of the art next to them, so linear filtering does not
    // pull the key colour into the edges.
    const gfx::TextureSource& keyed() const { return keyed_src_; }
    const gfx::TextureSource& opaque() const { return opaque_src_; }
    void set_filter(bool f) const { keyed_src_.filter = f; opaque_src_.filter = f; }
    void dispose() {}

private:
    void build(const std::vector<uint32_t>& argb, const std::vector<uint8_t>& key, int w, int h);
    Texture tex_;
    bool for_model_ = true;
    bool replaced_ = false;
    std::vector<uint32_t> keyed_, opaque_;
    mutable gfx::TextureSource keyed_src_, opaque_src_;
};

class ActionTableM {
public:
    bool load(const uint8_t* data, size_t n);
    int getNumActions() const { return int(table_.actions.size()); }
    // Frames in 1/65536 key frames, as ActionTable.getNumFrames.
    int getNumFrames(int action) const;
    const ActionTable& data() const { return table_; }

private:
    ActionTable table_;
};

class FigureM {
public:
    bool load(const uint8_t* data, size_t n);
    void setTexture(TextureM* t) { textures_.assign(1, t); }
    void setTexture(const std::vector<TextureM*>& t) { textures_ = t; }
    void setPosture(const ActionTableM* table, int action, int frame);
    void setPattern(int p) { pattern_ = p; }
    int getNumPattern() const { return fig_.num_patterns; }
    void dispose() {}
    const Figure& data() const { return fig_; }
    const std::vector<TextureM*>& textures() const { return textures_; }
    int pattern() const { return pattern_; }
    // Posed vertices / normals, recomputed by setPosture.
    const std::vector<float>& xyz() const { return xyz_; }
    const std::vector<float>& normals() const { return nrm_; }
    // The posed vertices' box (min x, y, z, max x, y, z), with them: renderFigure drops a figure
    // wholly beyond one side of the view before posing its vertices into the camera.
    const float* box() const { return box_; }

private:
    void update_box();
    float box_[6] = {0, 0, 0, 0, 0, 0};
    Figure fig_;
    std::vector<TextureM*> textures_;
    int pattern_ = 0;
    std::vector<float> xyz_, nrm_;
};

class FigureLayout {
public:
    void setAffineTrans(const AffineTrans& a) { aff_ = a; }
    const AffineTrans& getAffineTrans() const { return aff_; }
    void setCenter(int cx, int cy) { cx_ = cx; cy_ = cy; }
    void setPerspective(int znear, int zfar, int angle);             // angle: 4096 = 360 degrees
    void setPerspective(int znear, int zfar, int width, int height);  // near-plane size, x4096
    void setParallelSize(int w, int h) { mode_ = Mode::ParallelSize; pw_ = w; ph_ = h; }
    void setScale(int sx, int sy) { mode_ = Mode::ParallelScale; pw_ = sx; ph_ = sy; }
    // Port draw distance for games whose camera cannot be hooked where it sets the far plane
    // (GoF1): every perspective far plane times this, at draw time (the option applies at once).
    // 1 = the original.
    static float far_scale;
    int far_plane() const { return int(float(far_) * far_scale); }
    int getCenterX() const { return cx_; }
    int getCenterY() const { return cy_; }

    enum class Mode { ParallelScale, ParallelSize, PerspectiveFov, PerspectiveWH };
    Mode mode_ = Mode::ParallelScale;
    AffineTrans aff_;
    int cx_ = 0, cy_ = 0, near_ = 1, far_ = 32767, angle_ = 512, pw_ = 4096, ph_ = 4096;
};

class Light {
public:
    Light() = default;
    Light(const Vector3D& dir, int dir_intensity, int ambient) : dir_(dir), dir_i_(dir_intensity), amb_(ambient) {}
    void setDirection(const Vector3D& d) { dir_ = d; }
    void setDirIntensity(int i) { dir_i_ = i; }
    void setAmbientIntensity(int i) { amb_ = i; }
    void setAmbIntensity(int i) { amb_ = i; }  // GoF2 spelling of the same call
    Vector3D dir_;
    int dir_i_ = 4096, amb_ = 0;
};

class Effect3D {
public:
    enum { NORMAL_SHADING = 0, TOON_SHADING = 1 };
    Effect3D() = default;
    Effect3D(Light* light, int shading, bool semi, TextureM* sphere)
        : light_(light), shading_(shading), semi_(semi), sphere_(sphere) {}
    void setLight(Light* l) { light_ = l; }
    Light* getLight() const { return light_; }
    void setSemiTransparentEnabled(bool b) { semi_ = b; }
    void setTransparency(int t) { transparency_ = t; }  // 0..255 (GoF2)
    void setSphereMap(TextureM* t) { sphere_ = t; }
    Light* light_ = nullptr;
    int shading_ = 0;
    bool semi_ = true;
    TextureM* sphere_ = nullptr;
    int transparency_ = 255;
};

// Command words of Graphics3D.renderPrimitives.
enum : int {
    PRIMITVE_POINTS = 0x01000000, PRIMITVE_LINES = 0x02000000, PRIMITVE_TRIANGLES = 0x03000000,
    PRIMITVE_QUADS = 0x04000000, PRIMITVE_POINT_SPRITES = 0x05000000,
    PDATA_NORMAL_PER_FACE = 0x0200, PDATA_NORMAL_PER_VERTEX = 0x0300,
    PDATA_COLOR_PER_COMMAND = 0x0400, PDATA_COLOR_PER_FACE = 0x0800,
    PDATA_TEXURE_COORD = 0x3000, PDATA_POINT_SPRITE_PARAMS_PER_CMD = 0x1000,
    PDATA_POINT_SPRITE_PARAMS_PER_FACE = 0x2000, PDATA_POINT_SPRITE_PARAMS_PER_VERTEX = 0x3000,
    PATTR_LIGHTING = 0x01, PATTR_SPHERE_MAP = 0x02, PATTR_COLORKEY = 0x10,
    PATTR_BLEND_HALF = 0x20, PATTR_BLEND_ADD = 0x40, PATTR_BLEND_SUB = 0x60,
    POINT_SPRITE_PIXEL_SIZE = 1, POINT_SPRITE_NO_PERS = 2,
};

class Graphics3D {
public:
    void bind(midp::Graphics* g);
    void release(midp::Graphics*) { flush(); target_ = nullptr; }
    // Called before the texture owners of a figure or primitives joining the pending batch are
    // held (DisplayList::hold): drop_covered must keep them, since the batch's commands come later.
    void begin_holds() {
        if (pending_.empty() && list_) {
            pending_keep_ = list_->keep.size();
            list_->pin_keep(pending_keep_);
        }
    }
    void flush();
    // Polygons queued from now sort no nearer than this camera-space depth (larger = farther),
    // until reset with -infinity: a game hook can put a primitive behind a figure it overlaps.
    void set_key_floor(float z) { key_floor_ = z; }
    void renderFigure(const FigureM* fig, int x, int y, const FigureLayout& layout, const Effect3D& effect);
    void renderPrimitives(const TextureM* tex, int x, int y, const FigureLayout& layout, const Effect3D& effect,
                          int command, int num, const int32_t* vertices, const int32_t* normals, const int32_t* texcoords,
                          const int32_t* colors);
    // Port options (enhanced graphics). All on by default; set_enhanced(false) gives the
    // original look. FL_ORIGINAL=1 does that at start-up.
    // Linear texture filtering for 3D with clean colour-key edges (off: nearest texels).
    static bool filter_textures;
    // Depth haze: 3D drawn in front of a sky dome fades into the water behind it with distance.
    static bool depth_fog;
    // Player texture packs: <data>/textures/<name>.png in place of data/textures/<name>.bmp.
    // Read when a texture is created.
    static bool hd_textures;
    // Multisampling of the window (samples, 0 = off). Read when the window is created.
    static int msaa_samples;
    // Depth per batch (GoF2): every flush starts with a clear depth and its opaque triangles test
    // it (LEQUAL) instead of covering in painter's order, so a model's overlapping parts (GoF2's
    // wings) no longer swap from frame to frame. Batches still cover one another in their order.
    static bool batch_depth;
    // Depth for the whole frame (DEEP): as batch_depth without the clear, so batches hide one
    // another by depth too (DEEP's stations are many figures, one batch each: a pipe behind a
    // block came through it). The frame's clear is the only one.
    static bool frame_depth;
    // The gloss copies test their depth EQUAL instead of LEQUAL pulled forward (GoF2, flush).
    static bool equal_copies;
    // Depth slices (GoF2): the game sets a station part farther than 20000 at 20000 on a sphere
    // about the eye, its scale cut by the ratio to its true distance (cw.a(long)), so camera depths
    // say nothing about which such part is nearer. Each squeezed draw call gets its own slice of
    // the far half of the depth range, ranked by its true distance; every other call shares the
    // near half with its true depth (graphics3d.cpp slice_groups). No haze then: the fog reads the
    // clip z this reshapes.
    static bool figure_slices;
    static void set_enhanced(bool on) {
        filter_textures = depth_fog = hd_textures = on;
        msaa_samples = on ? 4 : 0;
    }

private:
    struct Proj {
        float sx, sy, ox, oy, a, b;  // clip.x = sx*x + ox*z ... see project()
        bool persp;
    };
    Proj projection(const FigureLayout& l, int x, int y) const;
    gfx::Vertex project(const Proj& p, float x, float y, float z, float u, float v, uint32_t rgba) const;
    // Queues a triangle; `key` = camera-space depth of its polygon (larger = farther).
    void emit_tri(const gfx::Cmd& state, const gfx::Vertex& a, const gfx::Vertex& b, const gfx::Vertex& c, float key, bool spec = false);
    void drop_covered();

    // Mascot Capsule has no depth buffer: renderFigure / renderPrimitives queue polygons and
    // flush() draws them sorted far to near (painter's algorithm). Layers the game flushes
    // separately stay in their drawing order.
    struct Pending {
        gfx::Cmd st;
        gfx::Vertex v[3];
        float key;
        bool sky;  // from a figure drawn at the eye (a sky dome)
        bool spec = false;  // the additive sphere-map copy of the opaque triangle before it
        uint32_t group = 0;  // figure_slices: the draw call of the frame it comes from
    };
    uint32_t group_ = 0, group_frame_ = ~0u;  // figure_slices: this frame's draw calls so far
    std::vector<float> group_dist_;  // figure_slices: each draw call's true distance
    std::vector<uint32_t> rank_;     // figure_slices: this batch's draw calls, farthest first
    static constexpr uint32_t kShared = 0xFFFFFFFFu;  // rank_ of a call drawn in the shared depth
    void next_group(const FigureLayout& layout);
    void rank_groups();
    void slice_groups();
    std::vector<Pending> pending_;
    float key_floor_ = -1e30f;  // set_key_floor
    size_t pending_keep_ = 0;  // the batch's first owner in the list (begin_holds)
    std::vector<uint32_t> order_;

    // Depth haze. A flush made only of eye-centred figures is the sky: its picture becomes the
    // haze colour for the 3D drawn after it until the next bind.
    void make_sky(const std::vector<uint32_t>& order);
    bool emit_sky_ = false;   // renderFigure in progress is eye-centred
    bool fog_active_ = false;
    float far_ = 32767, za_ = 1, zb_ = 0;  // last perspective far plane and clip-z mapping
    uint64_t sky_id_ = 0;
    uint32_t sky_version_ = 0;

    midp::Graphics* target_ = nullptr;
    gfx::DisplayList* list_ = nullptr;
};

} // namespace m3d
