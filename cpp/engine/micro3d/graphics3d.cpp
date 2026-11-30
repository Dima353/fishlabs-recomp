#include "micro3d/graphics3d.hpp"
#include "core/prof.hpp"
#include <cstdlib>

#include "midp/graphics.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace m3d {

bool Graphics3D::filter_textures = true;
bool Graphics3D::depth_fog = true;
bool Graphics3D::batch_depth = false;
bool Graphics3D::frame_depth = false;
bool Graphics3D::equal_copies = false;
bool Graphics3D::figure_slices = false;
} // namespace m3d
namespace jrt { extern std::atomic<uint32_t> g_flushes; }  // game frames handed over (midp.cpp)
namespace m3d {

// figure_slices: a new draw call; the first of a game frame starts the count again. GoF2's cw.a(long)
// sets a station part farther than 20000 at exactly 20000 with its scale cut to 20000 / its true
// distance (scale 4096 = 1), nearer parts at their place with scale 1. Such a squeezed call keeps
// its true distance, |t| over its scale; every other call has -1 (true depth, shared).
void Graphics3D::next_group(const FigureLayout& layout) {
    if (!figure_slices) return;
    const uint32_t f = jrt::g_flushes.load();
    if (f != group_frame_) { group_frame_ = f; group_ = 0; group_dist_.clear(); }
    else ++group_;
    const int* m = layout.aff_.m;
    const double t = std::sqrt(double(m[3]) * m[3] + double(m[7]) * m[7] + double(m[11]) * m[11]);
    const double s = std::sqrt(double(m[0]) * m[0] + double(m[1]) * m[1] + double(m[2]) * m[2]) / 4096.0;
    group_dist_.resize(size_t(group_) + 1, -1.0f);
    const bool squeezed = layout.mode_ != FigureLayout::Mode::ParallelSize && layout.mode_ != FigureLayout::Mode::ParallelScale &&
                          t > 19800.0 && t < 20200.0 && s < 0.98;
    group_dist_[group_] = squeezed ? float(t / std::max(s, 1e-4)) : -1.0f;
}

// figure_slices: this batch's squeezed draw calls ranked by their true distance, the farthest
// first (rank 0, 1, ...); the other calls share rank kShared, nearest of all. The batch is drawn
// in rank order (far to near), by polygon depth inside a rank.
void Graphics3D::rank_groups() {
    static thread_local std::vector<uint32_t> ids;
    ids.clear();
    rank_.assign(group_dist_.size() + 1, kShared);
    std::vector<char> seen(rank_.size(), 0);
    auto dist = [&](uint32_t g) { return g < group_dist_.size() ? group_dist_[g] : -1.0f; };
    for (const Pending& p : pending_)
        if (p.group < seen.size() && !seen[p.group] && dist(p.group) > 0) { seen[p.group] = 1; ids.push_back(p.group); }
    std::stable_sort(ids.begin(), ids.end(), [&](uint32_t a, uint32_t b) { return dist(a) > dist(b); });
    for (size_t i = 0; i < ids.size(); ++i) rank_[ids[i]] = uint32_t(i);
}

// figure_slices: the NDC depth split in two. [-1, 0): the shared calls with their own depth
// squeezed linearly into it (z' = lo w + (z + w) (hi - lo) / 2, still linear in clip space).
// [0, 1]: a slice per squeezed call, rank k at [1 - (k+1)h, 1 - k h] (h = 1/256), inside it its
// own depth from its nearest to its farthest vertex (z / w = A + B / w, so z = A w + B). Copies keep
// their triangle's very values (EQUAL). Ranks past 256 share the nearest slice.
void Graphics3D::slice_groups() {
    constexpr int kSlices = 256;
    constexpr float h = 1.0f / float(kSlices);
    struct Range { float lo = 1e30f, hi = -1e30f; };
    static thread_local std::vector<Range> r;
    r.assign(rank_.size(), Range{});
    for (const Pending& p : pending_) {
        if (p.group >= r.size()) r.resize(size_t(p.group) + 1);
        Range& g = r[p.group];
        for (const gfx::Vertex& q : p.v) { g.lo = std::min(g.lo, q.w); g.hi = std::max(g.hi, q.w); }
    }
    constexpr float shared_lo = -1.0f + 1e-4f, shared_hi = -1e-4f;
    for (Pending& p : pending_) {
        const uint32_t rk = p.group < rank_.size() ? rank_[p.group] : kShared;
        if (rk == kShared) {
            for (gfx::Vertex& q : p.v) q.z = shared_lo * q.w + (q.z + q.w) * 0.5f * (shared_hi - shared_lo);
            continue;
        }
        const Range& g = r[p.group];
        const int k = std::min(int(rk), kSlices - 1);
        const float far_end = 1.0f - float(k) * h - 0.02f * h, near_end = 1.0f - float(k + 1) * h + 0.02f * h;
        const float n = std::max(g.lo, 1.0f), f = std::max(g.hi, n * 1.0001f + 1.0f);
        const float B = (near_end - far_end) / (1.0f / n - 1.0f / f), A = near_end - B / n;
        for (gfx::Vertex& q : p.v) q.z = A * q.w + B;
    }
}
bool Graphics3D::hd_textures = true;
int Graphics3D::msaa_samples = 4;

static uint64_t next_tex_id() {
    static std::atomic<uint64_t> id{1ull << 40};
    return id++;
}

bool TextureM::load(const uint8_t* bmp, size_t n, bool for_model) {
    deep::prof::Scope prof(deep::prof::Texture);
    std::string err;
    if (!load_bmp(bmp, n, tex_, err)) return false;
    for_model_ = for_model;
    size_t count = tex_.index.size();
    std::vector<uint32_t> argb(count);
    std::vector<uint8_t> key(count);
    for (size_t i = 0; i < count; ++i) {
        argb[i] = tex_.palette[tex_.index[i]];
        key[i] = tex_.index[i] == 0;
    }
    build(argb, key, tex_.width, tex_.height);
    for (auto* s : {&keyed_src_, &opaque_src_}) s->id = next_tex_id();
    return true;
}

void TextureM::replace(const uint32_t* argb, int w, int h) {
    if (!argb || w <= 0 || h <= 0) return;
    const size_t count = size_t(w) * size_t(h);
    const uint32_t key_rgb = tex_.palette.empty() ? 0xFFFFFFFFu : tex_.palette[0] & 0xFFFFFFu;
    std::vector<uint32_t> px(argb, argb + count);
    std::vector<uint8_t> key(count);
    for (size_t i = 0; i < count; ++i) key[i] = (px[i] >> 24) < 128 || (px[i] & 0xFFFFFFu) == key_rgb;
    build(px, key, w, h);
    for (auto* s : {&keyed_src_, &opaque_src_}) { ++s->version; s->partial_alpha_ = -1; }
    replaced_ = true;
}

void TextureM::restore() {
    if (!replaced_) return;
    const size_t count = tex_.index.size();
    std::vector<uint32_t> argb(count);
    std::vector<uint8_t> key(count);
    for (size_t i = 0; i < count; ++i) {
        argb[i] = tex_.palette[tex_.index[i]];
        key[i] = tex_.index[i] == 0;
    }
    build(argb, key, tex_.width, tex_.height);
    for (auto* s : {&keyed_src_, &opaque_src_}) { ++s->version; s->partial_alpha_ = -1; }
    replaced_ = false;
}

// Opaque copy as it is; keyed copy with alpha 0 on the key and, under it, the colour of the
// nearest art (grown outwards a texel per pass, as Abyssal's keyed_image / fix_alpha_edges).
void TextureM::build(const std::vector<uint32_t>& argb, const std::vector<uint8_t>& key, int w, int h) {
    const size_t count = size_t(w) * size_t(h);
    opaque_.resize(count);
    keyed_.resize(count);
    std::vector<uint8_t> known(count);
    for (size_t i = 0; i < count; ++i) {
        opaque_[i] = argb[i] | 0xFF000000u;
        keyed_[i] = key[i] ? 0u : (argb[i] | 0xFF000000u);
        known[i] = !key[i];
    }
    std::vector<uint8_t> next;
    for (int pass = 0; pass < 16; ++pass) {
        next = known;
        bool grew = false, left = false;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t i = size_t(y) * size_t(w) + size_t(x);
                if (known[i]) continue;
                unsigned r = 0, g = 0, b = 0, n = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                        size_t j = size_t(yy) * size_t(w) + size_t(xx);
                        if (!known[j]) continue;
                        uint32_t c = keyed_[j];
                        r += c >> 16 & 255; g += c >> 8 & 255; b += c & 255; ++n;
                    }
                }
                if (n == 0) { left = true; continue; }
                keyed_[i] = (r / n) << 16 | (g / n) << 8 | (b / n);  // alpha stays 0
                next[i] = 1;
                grew = true;
            }
        }
        known.swap(next);
        if (!grew || !left) break;
    }
    for (auto* s : {&keyed_src_, &opaque_src_}) {
        s->width = w;
        s->height = h;
    }
    keyed_src_.argb = keyed_.data();
    opaque_src_.argb = opaque_.data();
}

bool ActionTableM::load(const uint8_t* data, size_t n) {
    std::string err;
    return load_mtra(data, n, table_, err);
}

int ActionTableM::getNumFrames(int action) const {
    if (action < 0 || action >= int(table_.actions.size())) return 0;
    return table_.actions[size_t(action)].keyframes << 16;
}

bool FigureM::load(const uint8_t* data, size_t n) {
    deep::prof::Scope prof(deep::prof::Model);
    std::string err;
    if (!load_mbac(data, n, fig_, err)) return false;
    pose_vertices(fig_, nullptr, xyz_, &nrm_);
    update_box();
    return true;
}

void FigureM::update_box() {
    if (xyz_.size() < 3) { std::fill(box_, box_ + 6, 0.0f); return; }
    for (int k = 0; k < 3; ++k) box_[k] = box_[k + 3] = xyz_[size_t(k)];
    for (size_t i = 3; i + 2 < xyz_.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            box_[k] = std::min(box_[k], xyz_[i + size_t(k)]);
            box_[k + 3] = std::max(box_[k + 3], xyz_[i + size_t(k)]);
        }
}

void FigureM::setPosture(const ActionTableM* table, int action, int frame) {
    if (!table) return;
    std::vector<Affine> pose = action_pose(fig_, table->data(), action, frame);
    pose_vertices(fig_, &pose, xyz_, &nrm_);
    update_box();
    // Version 5 action tables switch polygon patterns by frame (the latest key at or before it).
    const auto& acts = table->data().actions;
    if (action >= 0 && action < int(acts.size()) && !acts[size_t(action)].dynamic.empty()) {
        const auto& dyn = acts[size_t(action)].dynamic;
        int key = frame >> 16;
        auto it = dyn.upper_bound(key);
        if (it != dyn.begin()) pattern_ = std::prev(it)->second;
    }
}

float FigureLayout::far_scale = 1.0f;

void FigureLayout::setPerspective(int znear, int zfar, int angle) {
    mode_ = Mode::PerspectiveFov;
    near_ = znear; far_ = zfar; angle_ = angle;
}

void FigureLayout::setPerspective(int znear, int zfar, int width, int height) {
    mode_ = Mode::PerspectiveWH;
    near_ = znear; far_ = zfar; pw_ = width; ph_ = height;
}

void Graphics3D::bind(midp::Graphics* g) {
    if (!pending_.empty()) flush();
    target_ = g;
    list_ = g ? g->list() : nullptr;
    fog_active_ = false;
}

// The opaque, unclipped triangles of this flush cover pixels of the GameCanvas buffer
// (DisplayList::cover): GoF1 never clears it, its skybox figure covers it; GoF2's hangar covers it
// in two flushes.
void Graphics3D::drop_covered() {
    if (!target_ || !target_->persistent() || !list_->cover_begin()) return;
    deep::prof::Scope prof(deep::prof::Cover);
    gfx::DisplayList& l = *list_;
    // The owners of this batch's textures were held before its commands exist: they stay.
    if (pending_keep_ < l.cover.keep) l.cover.keep = pending_keep_;
    const int W = l.width, H = l.height, S = gfx::DisplayList::kCoverStep;
    const int gw = l.cover.gw, gh = l.cover.gh;
    // The opaque triangles in screen pixels, with their clip.
    struct CTri { float sx[3], sy[3], area, cx0, cy0, cx1, cy1; };
    static thread_local std::vector<CTri> tris;
    tris.clear();
    for (const Pending& p : pending_) {
        if (l.cover.left == 0) break;
        const gfx::Cmd& st = p.st;
        if (st.blend != gfx::Blend::None || st.alpha_test) continue;
        // A clipped figure (GoF2's ship preview in the hangar and shop) covers only inside its clip.
        const float cx0 = float(st.clip[0]), cy0 = float(st.clip[1]);
        const float cx1 = float(st.clip[0] + st.clip[2]), cy1 = float(st.clip[1] + st.clip[3]);
        // A triangle reaching past the near or far plane (GoF1's skybox at the edges of a wide
        // view, the intro) is cut where the GPU cuts it (clip space: -w <= z <= w) first:
        // skipping it left the edges uncovered, the list grew to 300 000 vertices and the Switch
        // drew the intro at a frame per many seconds.
        struct C { float x, y, z, w; };
        C poly[8], tmp[8];
        int n = 3;
        for (int k = 0; k < 3; ++k) poly[k] = {p.v[k].x, p.v[k].y, p.v[k].z, p.v[k].w};
        auto cut = [&](float sz) {  // keeps w + sz * z >= 0 (sz = 1: near, -1: far)
            int m = 0;
            for (int k = 0; k < n; ++k) {
                const C& a = poly[k];
                const C& c = poly[(k + 1) % n];
                const float da = a.w + sz * a.z, dc = c.w + sz * c.z;
                if (da >= 0) tmp[m++] = a;
                if ((da >= 0) != (dc >= 0)) {
                    const float u = da / (da - dc);
                    tmp[m++] = {a.x + (c.x - a.x) * u, a.y + (c.y - a.y) * u, a.z + (c.z - a.z) * u, a.w + (c.w - a.w) * u};
                }
            }
            n = m;
            for (int k = 0; k < n; ++k) poly[k] = tmp[k];
        };
        cut(1.0f);
        if (n >= 3) cut(-1.0f);
        if (n < 3) continue;
        float px_[8], py_[8];
        bool ok = true;
        for (int k = 0; k < n; ++k) {
            if (poly[k].w <= 1e-6f) { ok = false; break; }
            px_[k] = (poly[k].x / poly[k].w + 1.0f) * 0.5f * float(W);
            py_[k] = (1.0f - poly[k].y / poly[k].w) * 0.5f * float(H);
        }
        if (!ok) continue;
        // FL_COVER_JITTER (checks): moves every point by up to 0.05 pixel, as other rounding would.
        static const bool jitter = std::getenv("FL_COVER_JITTER") != nullptr;
        if (jitter) {
            static uint32_t seed = 12345;
            for (int k = 0; k < n; ++k) {
                seed = seed * 1664525u + 1013904223u; px_[k] += (float(seed >> 8) / 16777216.0f - 0.5f) * 0.1f;
                seed = seed * 1664525u + 1013904223u; py_[k] += (float(seed >> 8) / 16777216.0f - 0.5f) * 0.1f;
            }
        }
        for (int f = 1; f + 1 < n; ++f) {
            CTri T{{px_[0], px_[f], px_[f + 1]}, {py_[0], py_[f], py_[f + 1]}, 0, cx0, cy0, cx1, cy1};
            T.area = (T.sx[1] - T.sx[0]) * (T.sy[2] - T.sy[0]) - (T.sy[1] - T.sy[0]) * (T.sx[2] - T.sx[0]);
            if (std::fabs(T.area) < 1e-3f) continue;  // degenerate; small ones still cover points
            tris.push_back(T);
        }
    }
    // Largest first: big triangles (the sky) fill the screen block by block, and the small ones
    // after them mostly meet cells already full (GoF1's menu: the ship's and the planet's small
    // triangles came first, every cell they touched tested pixel by pixel). The union of what
    // they cover does not depend on the order.
    std::stable_sort(tris.begin(), tris.end(), [](const CTri& a, const CTri& b) { return std::fabs(a.area) > std::fabs(b.area); });
    for (const CTri& T : tris) {
        if (l.cover.left == 0) break;
        {
            const float* sx = T.sx;
            const float* sy = T.sy;
            const float area = T.area, cx0 = T.cx0, cy0 = T.cy0, cx1 = T.cx1, cy1 = T.cy1;
            // Far-off corners of a cut triangle: keep the box in a range int can hold.
            auto lim = [](float v) { return std::max(-1e6f, std::min(1e6f, v)); };
            const float sgn = area > 0 ? 1.0f : -1.0f;
            // Pixel centres are tested (as the GPU fills them), with no slack: a centre outside
            // the triangle by any amount is not covered (audit F21). A centre on an edge two
            // triangles share must fall into exactly one: each edge is evaluated from its lower
            // end (x, then y) in both triangles, so both get the same value, and a centre right
            // on it goes to the triangle on the positive side.
            int ep[3], eq[3];
            float es[3];
            for (int e = 0; e < 3; ++e) {
                const int a = e, b = (e + 1) % 3;
                const bool lo = sx[a] < sx[b] || (sx[a] == sx[b] && sy[a] < sy[b]);
                ep[e] = lo ? a : b;
                eq[e] = lo ? b : a;
                es[e] = lo ? sgn : -sgn;
            }
            const int x0 = std::max(0, int(std::floor(lim(std::max(std::min({sx[0], sx[1], sx[2]}), cx0)))) / S);
            const int x1 = std::min(gw - 1, int(std::ceil(lim(std::min(std::max({sx[0], sx[1], sx[2]}), cx1)))) / S);
            const int y0 = std::max(0, int(std::floor(lim(std::max(std::min({sy[0], sy[1], sy[2]}), cy0)))) / S);
            const int y1 = std::min(gh - 1, int(std::ceil(lim(std::min(std::max({sy[0], sy[1], sy[2]}), cy1)))) / S);
            // Edge e at a point, from its canonical end; > 0, or == 0 on the positive side, is
            // inside. The same float operations in every triangle sharing the edge.
            float ex[3], ey[3], ax[3], ay[3];
            for (int e = 0; e < 3; ++e) {
                ex[e] = sx[eq[e]] - sx[ep[e]]; ey[e] = sy[eq[e]] - sy[ep[e]];
                ax[e] = sx[ep[e]]; ay[e] = sy[ep[e]];
            }
            auto edge = [&](int e, float px, float py) { return es[e] * (ex[e] * (py - ay[e]) - ey[e] * (px - ax[e])); };
            auto in_edge = [&](int e, float px, float py) { const float v = edge(e, px, py); return v > 0 || (v == 0 && es[e] > 0); };
            // A rectangle of pixel centres (x0..x1, y0..y1): the edges are linear, so all four
            // corners outside one edge = none inside (returns false); `partial` gets a bit per
            // edge some corner is not strictly inside of (0: all inside).
            auto rect = [&](float qx0, float qy0, float qx1, float qy1, unsigned& partial) {
                partial = 0;
                for (int e = 0; e < 3; ++e) {
                    const float a = edge(e, qx0, qy0), b = edge(e, qx1, qy0), c = edge(e, qx0, qy1), d = edge(e, qx1, qy1);
                    if (a < 0 && b < 0 && c < 0 && d < 0) return false;
                    if (!(a > 0 && b > 0 && c > 0 && d > 0)) partial |= 1u << e;
                }
                return true;
            };
            auto clip_in = [&](float qx0, float qy0, float qx1, float qy1) { return qx0 >= cx0 && qx1 < cx1 && qy0 >= cy0 && qy1 < cy1; };
            auto clip_out = [&](float qx0, float qy0, float qx1, float qy1) { return qx1 < cx0 || qx0 >= cx1 || qy1 < cy0 || qy0 >= cy1; };
            // One cell: its 16 pixel centres against the edges its corners left partial.
            auto cell = [&](int gx, int gy) {
                const size_t i = size_t(gy) * size_t(gw) + size_t(gx);
                if (l.cover.full(i)) return;
                const float px0 = float(gx * S) + 0.5f, py0 = float(gy * S) + 0.5f, px1 = px0 + float(S - 1), py1 = py0 + float(S - 1);
                if (clip_out(px0, py0, px1, py1)) return;
                unsigned partial;
                if (!rect(px0, py0, px1, py1, partial)) return;
                const bool clip_all = clip_in(px0, py0, px1, py1);
                if (!partial && clip_all) {
                    l.cover_hit(i, gfx::DisplayList::kCoverFull);
                    return;
                }
                unsigned m = 0;
                for (int r = 0; r < S; ++r) {
                    const float py = py0 + float(r);
                    for (int k = 0; k < S; ++k) {
                        const float px = px0 + float(k);
                        if (!clip_all && !(px >= cx0 && px < cx1 && py >= cy0 && py < cy1)) continue;
                        bool in = true;
                        for (int e = 0; e < 3 && in; ++e)
                            if (partial >> e & 1u) in = in_edge(e, px, py);
                        if (in) m |= 1u << (4 * r + k);
                    }
                }
                if (m) l.cover_hit(i, uint16_t(m));
            };
            // Blocks of B x B cells first (Vita: GoF1 tested ~6000 cells a frame one by one, 30 ms):
            // a block wholly inside fills its cells at once, one wholly outside is skipped. Per
            // block row, only the blocks the triangle reaches: its x extent over the row's pixel
            // centres, from the vertices in the band and the edges crossing its lines.
            constexpr int B = 4;
            for (int by = y0 / B; by <= y1 / B; ++by) {
                const int ry0 = std::max(y0, by * B), ry1 = std::min(y1, by * B + B - 1);
                const float py0 = float(ry0 * S) + 0.5f, py1 = float(ry1 * S + S - 1) + 0.5f;
                float rx0 = 1e30f, rx1 = -1e30f;
                for (int k = 0; k < 3; ++k) {
                    if (sy[k] >= py0 && sy[k] <= py1) { rx0 = std::min(rx0, sx[k]); rx1 = std::max(rx1, sx[k]); }
                    const int k2 = (k + 1) % 3;
                    const float ya = sy[k], yb = sy[k2];
                    if (ya == yb) continue;
                    for (float yy : {py0, py1})
                        if (yy >= std::min(ya, yb) && yy <= std::max(ya, yb)) {
                            const float xx = sx[k] + (sx[k2] - sx[k]) * ((yy - ya) / (yb - ya));
                            rx0 = std::min(rx0, xx); rx1 = std::max(rx1, xx);
                        }
                }
                if (rx0 > rx1) continue;
                const int gx0 = std::max(x0, int(std::floor(lim(rx0) - 1.0f)) / S);
                const int gx1 = std::min(x1, (int(std::ceil(lim(rx1) + 1.0f)) + S - 1) / S);
                for (int bx = std::max(gx0, 0) / B; bx <= gx1 / B; ++bx) {
                    const int cx0_ = std::max(std::max(gx0, 0), bx * B), cx1_ = std::min(gx1, bx * B + B - 1);
                    if (cx0_ > cx1_) continue;
                    const float qx0 = float(cx0_ * S) + 0.5f, qx1 = float(cx1_ * S + S - 1) + 0.5f;
                    if (clip_out(qx0, py0, qx1, py1)) continue;
                    unsigned partial;
                    if (!rect(qx0, py0, qx1, py1, partial)) continue;
                    if (!partial && clip_in(qx0, py0, qx1, py1)) {
                        for (int gy = ry0; gy <= ry1; ++gy)
                            for (int gx = cx0_; gx <= cx1_; ++gx) {
                                const size_t i = size_t(gy) * size_t(gw) + size_t(gx);
                                if (!l.cover.full(i)) l.cover_hit(i, gfx::DisplayList::kCoverFull);
                            }
                        continue;
                    }
                    for (int gy = ry0; gy <= ry1; ++gy)
                        for (int gx = cx0_; gx <= cx1_; ++gx) cell(gx, gy);
                }
            }
        }
    }
    l.cover_done();
}

void Graphics3D::flush() {
    deep::prof::Scope prof(deep::prof::Render3D);
    if (pending_.empty() || !list_) {
        pending_.clear();
        if (list_) list_->unpin_keep();
        return;
    }
    drop_covered();
    // The sort's and the emitting's share of Render3D (the console stats).
    auto add_ms = [](deep::prof::Kind k, double since) {
        deep::prof::g_acc[k].us += uint64_t((deep::prof::now_ms() - since) * 1000.0);
        ++deep::prof::g_acc[k].n;
    };
    const double t_sort = deep::prof::now_ms();
    order_.resize(pending_.size());
    for (uint32_t i = 0; i < order_.size(); ++i) order_[i] = i;
    // Far to near; equal depths keep their submission order.
    // figure_slices: the draw calls by their true distance first, far to near (rank_groups).
    if (figure_slices) {
        rank_groups();
        auto rk = [&](const Pending& p) { return p.group < rank_.size() ? rank_[p.group] : 0u; };
        std::stable_sort(order_.begin(), order_.end(), [&](uint32_t a, uint32_t b) {
            const Pending &pa = pending_[a], &pb = pending_[b];
            return rk(pa) != rk(pb) ? rk(pa) < rk(pb) : pa.key > pb.key;
        });
    } else {
        // By (key, index) pairs, 8 bytes each, not through the whole queued triangles: the same
        // stable order (far to near, equal keys in submission order), far fewer cache misses.
        static std::vector<std::pair<float, uint32_t>> keyed;
        keyed.resize(pending_.size());
        for (uint32_t i = 0; i < keyed.size(); ++i) keyed[i] = {pending_[i].key, i};
        std::stable_sort(keyed.begin(), keyed.end(), [](const std::pair<float, uint32_t>& a, const std::pair<float, uint32_t>& b) { return a.first > b.first; });
        for (uint32_t i = 0; i < keyed.size(); ++i) order_[i] = keyed[i].second;
    }
    add_ms(deep::prof::Sort3D, t_sort);
    const double t_emit = deep::prof::now_ms();
    bool sky = true;
    for (const Pending& p : pending_) sky = sky && p.sky;
    if (figure_slices && !sky) slice_groups();
    const bool fog = depth_fog && fog_active_ && !sky && !figure_slices;
    bool clear_first = false;  // batch_depth: the first command drawn clears the depth
    auto emit = [&](Pending& p) {
        p.st.fog = fog;
        p.st.clear_depth = clear_first;
        clear_first = false;
        gfx::Cmd& cmd = list_->begin(p.st);
        list_->verts.push_back(p.v[0]);
        list_->verts.push_back(p.v[1]);
        list_->verts.push_back(p.v[2]);
        cmd.count += 3;
    };
#if defined(__psp__) || defined(__3DS__)
    // No depth buffer: every triangle in painter's order.
    for (uint32_t i : order_) emit(pending_[i]);
#else
    // A lit, sphere-mapped polygon is its opaque triangle and an additive copy right after it, so
    // in painter's order the two alternate and every triangle was a draw call of its own (GoF1's
    // menu: ~1200 a frame, about 1 frame per second on the Vita). With a depth buffer the copies
    // need not follow their triangles: the opaque ones are drawn in the same order, always passing
    // (painter's order, as before) and writing depth, and the copies after the batch, all together,
    // testing depth (LEQUAL, pulled a little towards the eye) without writing. A copy has its
    // triangle's very vertices, so it lands where that triangle is still seen. No clear between
    // batches: a copy only covers pixels its own triangle wrote in this batch (a clear per flush,
    // and DEEP flushes per object, cost the Vita a third of its frame rate).
    // A blended (Half, Add, ...) triangle that is not a copy closes the group: the copies waiting
    // are drawn before it, so a nearer translucent surface still blends over the gloss behind it
    // as in painter's order (audit F22). Copies of triangles after it form the next group.
    bool any_spec = false;
    for (const Pending& p : pending_) any_spec = any_spec || p.spec;
    // batch_depth (GoF2): the batch's own depth, cleared at its first command; frame_depth (DEEP):
    // the frame's, never cleared here. Opaque triangles test and write it, blended ones test it,
    // copies as below; the order stays far to near.
    const bool own_depth = (batch_depth || frame_depth) && !sky;
    clear_first = own_depth && !frame_depth;
    if (!any_spec && !own_depth) {
        for (uint32_t i : order_) emit(pending_[i]);
    } else {
        size_t from = 0;  // the first triangle (in order_) whose copy is not drawn yet
        auto copies_up_to = [&](size_t end) {
            for (; from < end; ++from) {
                Pending& p = pending_[order_[from]];
                if (!p.spec) continue;
                p.st.depth = true;
                p.st.depth_write = false;
                // equal_copies (GoF2): the copy passes only where its own triangle is the one seen
                // (EQUAL on its very vertices, as multi-pass Quake 3 draws its stages). The pull of
                // glPolygonOffset, whose slope term grows on faces seen nearly edge-on, let such
                // copies come through the nearer parts of GoF2's stations.
                if (equal_copies) p.st.depth_equal = true;
                else p.st.depth_bias = true;
                emit(p);
            }
        };
        for (size_t k = 0; k < order_.size(); ++k) {
            Pending& p = pending_[order_[k]];
            if (p.spec) continue;
            if (p.st.blend == gfx::Blend::None) {
                p.st.depth = true; p.st.depth_write = true; p.st.depth_always = !own_depth;
            } else {
                copies_up_to(k);
                // Hidden by nearer opaque parts, pulled a little forward: a glow lying on a surface
                // (GoF2's hangar pad) would otherwise fight it pixel by pixel.
                if (own_depth) { p.st.depth = true; p.st.depth_bias = true; }
            }
            emit(p);
        }
        copies_up_to(order_.size());
    }
#endif
    add_ms(deep::prof::Emit3D, t_emit);
    if (sky && depth_fog) make_sky(order_);
    pending_.clear();
    list_->unpin_keep();  // the batch's commands now follow their owners
}

namespace {
struct SkyImage {
    std::vector<uint32_t> px;
    gfx::TextureSource src;
};

inline void unpack(uint32_t rgba, float out[4]) {
    out[0] = float(rgba & 255); out[1] = float(rgba >> 8 & 255); out[2] = float(rgba >> 16 & 255); out[3] = float(rgba >> 24);
}
} // namespace

// The background behind the scene: the water colour the game filled the screen with (the
// last full-screen 2D fill before the sky; DEEP's cy.a: region colour times the depth factor)
// and the sky dome drawn over it (DEEP: skybox.mbac, subtractive and additive polygons).
// Rendered on the CPU at a few dozen cells by casting each cell's ray through the dome's
// triangles in clip space, where the barycentrics are perspective-correct.
void Graphics3D::make_sky(const std::vector<uint32_t>& order) {
    float base[3] = {0, 0, 0};
    for (size_t k = list_->cmds.size(); k-- > 0;) {
        const gfx::Cmd& c = list_->cmds[k];
        if (c.tex || c.blend != gfx::Blend::None || c.prim != gfx::Prim::Triangles || c.count < 6 || list_->verts[c.first].w != 1.0f) continue;
        float x0 = 2, x1 = -2, y0 = 2, y1 = -2;
        for (uint32_t i = c.first; i < c.first + c.count; ++i) {
            const gfx::Vertex& v = list_->verts[i];
            x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y);
        }
        if (x0 > -0.99f || x1 < 0.99f || y0 > -0.99f || y1 < 0.99f) continue;
        float col[4];
        unpack(list_->verts[c.first].rgba, col);
        base[0] = col[0]; base[1] = col[1]; base[2] = col[2];
        break;
    }
    const int gw = 24, gh = std::max(8, std::min(64, int(std::lround(24.0f * float(list_->height) / float(std::max(1, list_->width))))));
    auto img = std::make_shared<SkyImage>();
    img->px.resize(size_t(gw) * size_t(gh));
    double sum[3] = {0, 0, 0};
    // Each triangle only for the cells whose centre its screen box holds (a ray through a centre
    // outside the projected triangle misses it): GoF2's space dome, every triangle for every cell,
    // took 3.5 ms a flush on a PC and about 70 ms a frame on the Vita. A triangle reaching behind
    // the eye goes to every cell. Cell lists keep the painter's order.
    std::vector<uint32_t> cell_at(size_t(gw) * size_t(gh) + 1, 0), cell_tri;
    std::vector<int> boxes(order.size() * 4);
    for (size_t j = 0; j < order.size(); ++j) {
        const Pending& p = pending_[order[j]];
        int bx0 = 0, bx1 = gw - 1, by0 = 0, by1 = gh - 1;
        if (p.v[0].w <= 0 && p.v[1].w <= 0 && p.v[2].w <= 0) {
            bx1 = by1 = -1;  // wholly behind the eye: the ray (w = t > 0) never meets it
        } else if (p.v[0].w > 1e-6f && p.v[1].w > 1e-6f && p.v[2].w > 1e-6f) {
            float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
            for (const gfx::Vertex& q : p.v) {
                const float X = std::max(-4.0f, std::min(4.0f, q.x / q.w)), Y = std::max(-4.0f, std::min(4.0f, q.y / q.w));
                x0 = std::min(x0, X); x1 = std::max(x1, X); y0 = std::min(y0, Y); y1 = std::max(y1, Y);
            }
            const float e = 1e-3f;  // centre nx = (gx + 0.5) / gw * 2 - 1, ny = 1 - (gy + 0.5) / gh * 2
            bx0 = std::max(bx0, int(std::ceil((x0 - e + 1.0f) * 0.5f * float(gw) - 0.5f)));
            bx1 = std::min(bx1, int(std::floor((x1 + e + 1.0f) * 0.5f * float(gw) - 0.5f)));
            by0 = std::max(by0, int(std::ceil((1.0f - y1 - e) * 0.5f * float(gh) - 0.5f)));
            by1 = std::min(by1, int(std::floor((1.0f - y0 + e) * 0.5f * float(gh) - 0.5f)));
        }
        boxes[j * 4] = bx0; boxes[j * 4 + 1] = bx1; boxes[j * 4 + 2] = by0; boxes[j * 4 + 3] = by1;
        for (int gy = by0; gy <= by1; ++gy)
            for (int gx = bx0; gx <= bx1; ++gx) ++cell_at[size_t(gy) * size_t(gw) + size_t(gx) + 1];
    }
    for (size_t c = 1; c < cell_at.size(); ++c) cell_at[c] += cell_at[c - 1];
    cell_tri.resize(cell_at.back());
    {
        std::vector<uint32_t> fill(cell_at.begin(), cell_at.end() - 1);
        for (size_t j = 0; j < order.size(); ++j)
            for (int gy = boxes[j * 4 + 2]; gy <= boxes[j * 4 + 3]; ++gy)
                for (int gx = boxes[j * 4]; gx <= boxes[j * 4 + 1]; ++gx)
                    cell_tri[fill[size_t(gy) * size_t(gw) + size_t(gx)]++] = order[j];
    }
    for (int gy = 0; gy < gh; ++gy) {
        for (int gx = 0; gx < gw; ++gx) {
            const float nx = (float(gx) + 0.5f) / float(gw) * 2.0f - 1.0f;
            const float ny = 1.0f - (float(gy) + 0.5f) / float(gh) * 2.0f;
            float dst[3] = {base[0], base[1], base[2]};
            const size_t cell = size_t(gy) * size_t(gw) + size_t(gx);
            for (uint32_t ct = cell_at[cell]; ct < cell_at[cell + 1]; ++ct) {
                const Pending& p = pending_[cell_tri[ct]];
                // Ray (nx t, ny t, t) against the triangle in (x, y, w).
                const gfx::Vertex& A = p.v[0];
                const gfx::Vertex& B = p.v[1];
                const gfx::Vertex& C = p.v[2];
                float e1[3] = {B.x - A.x, B.y - A.y, B.w - A.w}, e2[3] = {C.x - A.x, C.y - A.y, C.w - A.w};
                float d[3] = {nx, ny, 1.0f};
                float q[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
                float det = e1[0] * q[0] + e1[1] * q[1] + e1[2] * q[2];
                if (std::fabs(det) < 1e-9f) continue;
                float inv = 1.0f / det;
                float s[3] = {-A.x, -A.y, -A.w};
                float u = (s[0] * q[0] + s[1] * q[1] + s[2] * q[2]) * inv;
                if (u < 0 || u > 1) continue;
                float r[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
                float v = (d[0] * r[0] + d[1] * r[1] + d[2] * r[2]) * inv;
                if (v < 0 || u + v > 1) continue;
                float t = (e2[0] * r[0] + e2[1] * r[1] + e2[2] * r[2]) * inv;
                if (t <= 0) continue;
                const float b0 = 1 - u - v;
                float ca[4], cb[4], cc[4], col[4];
                unpack(A.rgba, ca); unpack(B.rgba, cb); unpack(C.rgba, cc);
                for (int k = 0; k < 4; ++k) col[k] = (b0 * ca[k] + u * cb[k] + v * cc[k]) / 255.0f;
                float tex[3] = {255, 255, 255};
                if (const gfx::TextureSource* ts = p.st.tex) {
                    float tu = b0 * A.u + u * B.u + v * C.u, tv = b0 * A.v + u * B.v + v * C.v;
                    int ix = std::min(ts->width - 1, std::max(0, int(tu * float(ts->width))));
                    int iy = std::min(ts->height - 1, std::max(0, int(tv * float(ts->height))));
                    uint32_t c = ts->argb[size_t(iy) * size_t(ts->width) + size_t(ix)];
                    if (p.st.alpha_test && (c >> 24) < 128) continue;
                    tex[0] = float(c >> 16 & 255); tex[1] = float(c >> 8 & 255); tex[2] = float(c & 255);
                }
                const float a = col[3];
                for (int k = 0; k < 3; ++k) {
                    float src = tex[k] * col[k];
                    switch (p.st.blend) {
                    case gfx::Blend::None: dst[k] = src; break;
                    case gfx::Blend::Alpha:
                    case gfx::Blend::Half: dst[k] = dst[k] * (1 - a) + src * a; break;
                    case gfx::Blend::Add: dst[k] = std::min(255.0f, dst[k] + src * a); break;
                    case gfx::Blend::Sub: dst[k] = std::max(0.0f, dst[k] - src * a); break;
                    }
                }
            }
            uint32_t rgb = 0;
            for (int k = 0; k < 3; ++k) {
                int c = std::min(255, std::max(0, int(std::lround(dst[k]))));
                sum[k] += c;
                rgb |= uint32_t(c) << (16 - 8 * k);
            }
            img->px[cell] = 0xFF000000u | rgb;
        }
    }
    if (sky_id_ == 0) sky_id_ = next_tex_id();
    img->src.width = gw;
    img->src.height = gh;
    img->src.argb = img->px.data();
    img->src.id = sky_id_;
    img->src.version = ++sky_version_;
    img->src.filter = true;
    const double n = double(gw) * double(gh);
    gfx::Fog& f = list_->fog;
    f.on = true;
    f.rgb = uint32_t(sum[0] / n) << 16 | uint32_t(sum[1] / n) << 8 | uint32_t(sum[2] / n);
    // Haze from a fifth of the far plane, reaching 3/4 at the far plane (where the original
    // stops drawing). No haze value comes from the game; the water colour does.
    f.start = 0.2f * far_;
    f.end = f.start + (far_ - f.start) / 0.75f;
    f.zstart = za_ * f.start + zb_;
    f.zend = za_ * f.end + zb_;
    f.sky = &img->src;
    f.sky_owner = std::shared_ptr<const void>(img, img.get());
    fog_active_ = true;
}

// Camera space (after the layout's AffineTrans) → clip space of the logical screen.
// Perspective: screen = centre + S * X / Z, with S from the near-plane size; y grows downwards.
Graphics3D::Proj Graphics3D::projection(const FigureLayout& l, int x, int y) const {
    Proj p{};
    const float W = float(list_->width), H = float(list_->height);
    const float cx = float(l.cx_ + x), cy = float(l.cy_ + y);
    p.ox = 2.0f * cx / W - 1.0f;
    p.oy = 1.0f - 2.0f * cy / H;
    float n = float(std::max(1, l.near_)), f = float(std::max(l.near_ + 1, l.far_plane()));
    switch (l.mode_) {
    case FigureLayout::Mode::PerspectiveWH:
        p.persp = true;
        p.sx = 2.0f * n * 4096.0f / float(std::max(1, l.pw_));
        p.sy = 2.0f * n * 4096.0f / float(std::max(1, l.ph_));
        break;
    case FigureLayout::Mode::PerspectiveFov: {
        // Horizontal: tan of half the angle (4096 = 360 degrees) over half the screen width,
        // the height by the aspect ratio (as J2ME-Loader's setPerspectiveFov).
        p.persp = true;
        float half = float(l.angle_) * 3.14159265f / 4096.0f;  // (angle / 4096 * 2pi) / 2
        float t = std::tan(std::max(0.001f, std::min(1.55f, half)));
        p.sx = 1.0f / t;
        p.sy = p.sx * W / H;
        break;
    }
    case FigureLayout::Mode::ParallelSize:
        p.persp = false;
        p.sx = 2.0f / float(std::max(1, l.pw_));
        p.sy = 2.0f / float(std::max(1, l.ph_));
        break;
    case FigureLayout::Mode::ParallelScale:
        p.persp = false;
        p.sx = 2.0f * float(l.pw_) / 4096.0f / W;
        p.sy = 2.0f * float(l.ph_) / 4096.0f / H;
        break;
    }
    if (p.persp) {
        p.a = (f + n) / (f - n);
        p.b = -2.0f * f * n / (f - n);
    } else {
        p.a = 2.0f / 32768.0f;
        p.b = -1.0f + 1e-4f;
    }
    return p;
}

gfx::Vertex Graphics3D::project(const Proj& p, float X, float Y, float Z, float u, float v, uint32_t rgba) const {
    if (p.persp) return {p.ox * Z + p.sx * X, p.oy * Z - p.sy * Y, p.a * Z + p.b, Z, u, v, rgba};
    return {p.ox + p.sx * X, p.oy - p.sy * Y, p.a * Z + p.b, 1.0f, u, v, rgba};
}

void Graphics3D::emit_tri(const gfx::Cmd& st, const gfx::Vertex& a, const gfx::Vertex& b, const gfx::Vertex& c, float key, bool spec) {
    // Built in place: a Pending is about 150 bytes, copied once less per triangle.
    pending_.emplace_back();
    Pending& p = pending_.back();
    p.st = st;
    p.st.depth = false;
    p.st.depth_write = false;
    p.st.clear_depth = false;
    p.v[0] = a; p.v[1] = b; p.v[2] = c;
    p.key = std::max(key, key_floor_);
    p.sky = emit_sky_;
    p.spec = spec;
    p.group = group_;
    ++deep::prof::g_queued;
}

static inline uint32_t grey_rgba(float l, uint8_t alpha) {
    // + 0.5 and truncation: lround for these non-negative values, without a libm call per vertex.
    int v = int(std::min(1.0f, std::max(0.0f, l)) * 255.0f + 0.5f);
    return uint32_t(v) | uint32_t(v) << 8 | uint32_t(v) << 16 | uint32_t(alpha) << 24;
}

static inline uint32_t tint_rgba(const uint8_t rgb[3], float l, uint8_t alpha) {
    l = std::min(1.0f, std::max(0.0f, l));
    return uint32_t(int(rgb[0] * l + 0.5f)) | uint32_t(int(rgb[1] * l + 0.5f)) << 8 |
           uint32_t(int(rgb[2] * l + 0.5f)) << 16 | uint32_t(alpha) << 24;
}

void Graphics3D::renderFigure(const FigureM* fm, int x, int y, const FigureLayout& layout, const Effect3D& effect) {
    if (!fm || !list_ || !target_) return;
    deep::prof::Scope prof(deep::prof::Render3D);
    next_group(layout);
    const Figure& fig = fm->data();
    const Proj pr = projection(layout, x, y);
    const int* m = layout.aff_.m;
    if (pr.persp) { far_ = float(std::max(layout.near_ + 1, layout.far_plane())); za_ = pr.a; zb_ = pr.b; }
    // A figure placed at the eye is a sky dome (DEEP: skybox.mbac, its own flush).
    emit_sky_ = pr.persp && m[3] == 0 && m[7] == 0 && m[11] == 0;
    const auto& xyz = fm->xyz();
    const auto& nrm = fm->normals();
    const size_t nv = xyz.size() / 3;

    // The whole figure beyond one side of the view volume (its box's eight corners past the same
    // clip plane; the box is convex, so every vertex is too): none of its triangles could pass
    // off_view below, so none is posed, lit or tested. RallyMaster Pro draws the track tiles all
    // round the car; on the Vita most of the race's micro3D time was spent on vertices of tiles
    // behind and beside the camera. Not for a sky dome (make_sky reads every triangle of it).
    if (!emit_sky_ && nv) {
        const float* bx = fm->box();
        gfx::Vertex corner[8];
        for (int c = 0; c < 8; ++c) {
            const float vx = bx[c & 1 ? 3 : 0], vy = bx[c & 2 ? 4 : 1], vz = bx[c & 4 ? 5 : 2];
            corner[c] = project(pr, (m[0] * vx + m[1] * vy + m[2] * vz) / 4096.0f + float(m[3]),
                                (m[4] * vx + m[5] * vy + m[6] * vz) / 4096.0f + float(m[7]),
                                (m[8] * vx + m[9] * vy + m[10] * vz) / 4096.0f + float(m[11]), 0, 0, 0);
        }
        auto all_past = [&](auto d) {
            for (const gfx::Vertex& v : corner) if (!(d(v) > 0)) return false;
            return true;
        };
        if (all_past([](const gfx::Vertex& v) { return v.x - v.w; }) || all_past([](const gfx::Vertex& v) { return -v.x - v.w; }) ||
            all_past([](const gfx::Vertex& v) { return v.y - v.w; }) || all_past([](const gfx::Vertex& v) { return -v.y - v.w; }) ||
            (!figure_slices && (all_past([](const gfx::Vertex& v) { return v.z - v.w; }) || all_past([](const gfx::Vertex& v) { return -v.z - v.w; })))) {
            ++deep::prof::g_figures_culled;
            return;
        }
    }
    ++deep::prof::g_figures;
    deep::prof::g_posed += uint32_t(nv);

    // Camera-space positions.
    // Kept between figures (figures are drawn from the game thread only, one at a time): no heap
    // allocation per figure. Plain statics: thread_local cost a call per access on some consoles.
    // With them the clip-space positions, once per vertex (a vertex is shared by up to six
    // triangles): the off-view test reads them, a triangle that stays takes its u, v and colour
    // on top. The matrix in floats once per figure (the same products as before: m / 4096 is
    // exact in float), not converted again for every vertex.
    static std::vector<float> cam;
    static std::vector<gfx::Vertex> clip;
    // Each vertex's side of the view volume, one bit per clip plane it lies past (off_view as
    // bits: a triangle whose three vertices share a bit is off screen). Tested per triangle with
    // one AND instead of six comparisons of three vertices.
    static std::vector<uint8_t> outside;
    cam.resize(nv * 3);
    clip.resize(nv);
    outside.resize(nv);
    {
        float f[12];
        for (int k = 0; k < 12; ++k) f[k] = (k & 3) == 3 ? float(m[k]) : float(m[k]) / 4096.0f;
        for (size_t i = 0; i < nv; ++i) {
            const float vx = xyz[i * 3], vy = xyz[i * 3 + 1], vz = xyz[i * 3 + 2];
            const float cx = f[0] * vx + f[1] * vy + f[2] * vz + f[3];
            const float cy = f[4] * vx + f[5] * vy + f[6] * vz + f[7];
            const float cz = f[8] * vx + f[9] * vy + f[10] * vz + f[11];
            cam[i * 3] = cx;
            cam[i * 3 + 1] = cy;
            cam[i * 3 + 2] = cz;
            const gfx::Vertex c = project(pr, cx, cy, cz, 0, 0, 0);
            clip[i] = c;
            outside[i] = uint8_t((c.x - c.w > 0) | (-c.x - c.w > 0) << 1 | (c.y - c.w > 0) << 2 | (-c.y - c.w > 0) << 3 |
                                 (c.z - c.w > 0) << 4 | (-c.z - c.w > 0) << 5);
        }
    }
    // The near and far planes count too, but not with figure_slices (off_view's depth).
    const uint8_t planes = figure_slices ? 0x0F : 0x3F;

    // Lighting per vertex. As in Abyssal's study: the normal after the bone pose (figure space)
    // against the light direction, light travelling along the vector.
    static std::vector<float> lit;
    lit.clear();
    const Light* L = effect.light_;
    if (L && !nrm.empty()) {
        float lx = float(L->dir_.x), ly = float(L->dir_.y), lz = float(L->dir_.z);
        float len = std::sqrt(lx * lx + ly * ly + lz * lz);
        if (len > 0) { lx /= len; ly /= len; lz /= len; }
        float amb = L->amb_ / 4096.0f, dirI = L->dir_i_ / 4096.0f;
        lit.resize(nv);
        for (size_t i = 0; i < nv; ++i) {
            float d = -(nrm[i * 3] * lx + nrm[i * 3 + 1] * ly + nrm[i * 3 + 2] * lz);
            lit[i] = amb + dirI * std::max(0.0f, d);
        }
    }

    // Sphere map (Effect3D's Texture(..., false), GoF1 / GoF2 spec.bmp): lit polygons marked
    // MAT_SPECULAR add the texel the camera-space normal points at, u, v = 0.5 + 0.5 n (x right,
    // y down). J2ME-Loader adds texture((n.xy * 32 + 32) / size) after the light, which is the
    // same for a 64-texel map; the galaxian2me remake maps the whole picture for any size, as
    // here. Drawn as a second, additive copy of the polygon (the blended ones keep their mode).
    const TextureM* sphere = L && !nrm.empty() ? effect.sphere_ : nullptr;
    static std::vector<float> suv;
    suv.clear();
    if (sphere) {
        suv.resize(nv * 2);
        for (size_t i = 0; i < nv; ++i) {
            const float nx = nrm[i * 3], ny = nrm[i * 3 + 1], nz = nrm[i * 3 + 2];
            float cx = float(m[0]) * nx + float(m[1]) * ny + float(m[2]) * nz;
            float cy = float(m[4]) * nx + float(m[5]) * ny + float(m[6]) * nz;
            const float cz = float(m[8]) * nx + float(m[9]) * ny + float(m[10]) * nz;
            const float len = std::sqrt(cx * cx + cy * cy + cz * cz);
            if (len > 0) { cx /= len; cy /= len; }
            suv[i * 2] = 0.5f + 0.5f * cx;
            suv[i * 2 + 1] = 0.5f + 0.5f * cy;
        }
    }

    const int pattern = fm->pattern();
    const auto& texs = fm->textures();
    bool any_blended = false;  // pass 0 saw a blended polygon: else pass 1 has nothing to draw
    // The draw state of the polygon before: neighbours mostly share texture, blend and colour key,
    // and building the two commands (the clip rectangle, the texture source) for every polygon was
    // a good part of the time per triangle on the Vita. Rebuilt when any of these changes.
    gfx::Cmd st, sst;
    const TextureM* st_tex = nullptr;
    int st_blend = -1, st_key = -1, st_spec = -1;
    for (int pass = 0; pass < 2; ++pass) {  // opaque first, then blended polygons in order
        if (pass == 1 && !any_blended) break;
        for (const auto* list : {&fig.polygons_c, &fig.polygons_t}) {
            for (const Polygon& p : *list) {
                if (p.pattern != 0 && (p.pattern & pattern) == 0) continue;
                gfx::Blend blend = gfx::Blend::None;
                if (effect.semi_) {
                    switch (p.blend()) {
                    case MAT_BLEND_HALF: blend = gfx::Blend::Half; break;
                    case MAT_BLEND_ADD: blend = gfx::Blend::Add; break;
                    case MAT_BLEND_SUB: blend = gfx::Blend::Sub; break;
                    default: break;
                    }
                }
                if (blend != gfx::Blend::None) any_blended = true;
                if ((blend != gfx::Blend::None) != (pass == 1)) continue;

                const TextureM* tex = nullptr;
                if (p.face >= 0) {
                    if (p.face >= int(texs.size()) || !texs[size_t(p.face)]) continue;
                    tex = texs[size_t(p.face)];
                }
                const bool lighting = !lit.empty() && (p.material & MAT_LIGHTING);
                const uint8_t alpha = blend == gfx::Blend::Half ? 128 : 255;
                const float itw = tex ? 1.0f / float(tex->data().width) : 1.0f, ith = tex ? 1.0f / float(tex->data().height) : 1.0f;

                // Colour-keyed polygons get no sphere pass: the extra copy could not cut the
                // holes of the base texture.
                const bool spec = sphere && lighting && (p.material & MAT_SPECULAR) && !p.transparent();
                if (tex != st_tex || int(blend) != st_blend || int(p.transparent()) != st_key || int(spec) != st_spec) {
                    st_tex = tex; st_blend = int(blend); st_key = int(p.transparent()); st_spec = int(spec);
                    st = gfx::Cmd{};
                    st.prim = gfx::Prim::Triangles;
                    st.depth = true;
                    st.depth_write = blend == gfx::Blend::None;
                    st.blend = blend;
                    for (int i = 0; i < 4; ++i) st.clip[i] = target_->clip()[i];
                    if (tex) {
                        tex->set_filter(filter_textures);
                        st.tex = p.transparent() ? &tex->keyed() : &tex->opaque();
                        st.alpha_test = p.transparent();
                    }
                    sst = st;
                    if (spec) {
                        sphere->set_filter(filter_textures);
                        sst.tex = &sphere->opaque();
                        sst.alpha_test = false;
                        sst.blend = blend == gfx::Blend::None ? gfx::Blend::Add : blend;
                        sst.depth_write = false;
                    }
                }
                auto vert = [&](int k) {
                    size_t i = size_t(p.idx[k]);
                    float l = lighting ? lit[i] : 1.0f;
                    gfx::Vertex out = clip[i];
                    out.rgba = tex ? grey_rgba(l, alpha) : tint_rgba(p.rgb, l, alpha);
                    out.u = tex ? (p.uv[k][0] + 0.5f) * itw : 0;
                    out.v = tex ? (p.uv[k][1] + 0.5f) * ith : 0;
                    return out;
                };
                // Sort key: the polygon's farthest vertex. Deliberate deviation (docs/J2CPP.md): by
                // the mean depth a long polygon came after a nearer face it lies behind (DEEP's
                // station tubes over the modules' ends, GoF2's stations), faces flickering in and
                // out as the camera turned; against a depth-buffer render of the same frames the
                // farthest vertex left 2.5x (DEEP) to 4x (GoF2) fewer wrong pixels.
                float key = cam[size_t(p.idx[0]) * 3 + 2];
                for (int k = 1; k < p.nverts; ++k) key = std::max(key, cam[size_t(p.idx[k]) * 3 + 2]);
                auto tri = [&](int a, int b, int c) {
                    if (!p.double_face()) {
                        // Back faces are culled: camera space is x right, y down, z forward, and
                        // a front face winds so that (B-A)x(C-A) points away from the eye (checked
                        // on closed DEEP stations against the unculled z-buffer render).
                        const float* A = &cam[size_t(p.idx[a]) * 3];
                        const float* B = &cam[size_t(p.idx[b]) * 3];
                        const float* C = &cam[size_t(p.idx[c]) * 3];
                        float ux = B[0] - A[0], uy = B[1] - A[1], uz = B[2] - A[2];
                        float vx = C[0] - A[0], vy = C[1] - A[1], vz = C[2] - A[2];
                        float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
                        float facing = pr.persp ? nx * A[0] + ny * A[1] + nz * A[2] : nz;
                        if (facing <= 0) return;
                    }
                    // A triangle wholly beyond one side of the view volume (all three vertices
                    // past the same clip plane) is what the GPU's clipper drops: not queued, so it
                    // is neither sorted nor sent. RallyMaster Pro's track tiles around the car
                    // left 43 % of their front faces off screen (the Vita: 20-30 ms a frame of
                    // micro3D). Not for a sky dome (make_sky reads every triangle of it).
                    if (!emit_sky_ && (outside[size_t(p.idx[a])] & outside[size_t(p.idx[b])] & outside[size_t(p.idx[c])] & planes))
                        return;
                    const gfx::Vertex va = vert(a), vb = vert(b), vc = vert(c);
                    emit_tri(st, va, vb, vc, key);
                    if (spec) {
                        const int k3[3] = {a, b, c};
                        const gfx::Vertex* base[3] = {&va, &vb, &vc};
                        gfx::Vertex sv[3];
                        for (int j = 0; j < 3; ++j) {
                            sv[j] = *base[j];
                            const size_t i = size_t(p.idx[k3[j]]);
                            sv[j].u = suv[i * 2];
                            sv[j].v = suv[i * 2 + 1];
                            sv[j].rgba = grey_rgba(1.0f, alpha);
                        }
                        emit_tri(sst, sv[0], sv[1], sv[2], key, true);
                    }
                };
                tri(0, 1, 2);
                if (p.nverts == 4) tri(2, 1, 3);
            }
        }
    }
}

void Graphics3D::renderPrimitives(const TextureM* tex, int x, int y, const FigureLayout& layout, const Effect3D& effect,
                                  int command, int num, const int32_t* vtx, const int32_t* /*normals*/, const int32_t* tc,
                                  const int32_t* colors) {
    if (!list_ || !target_ || num <= 0 || !vtx) return;
    deep::prof::Scope prof(deep::prof::Render3D);
    next_group(layout);
    emit_sky_ = false;
    const Proj pr = projection(layout, x, y);
    const int* m = layout.aff_.m;
    const int type = command & 0x07000000;
    gfx::Blend blend = gfx::Blend::None;
    if (effect.semi_) {
        switch (command & 0x60) {
        case PATTR_BLEND_HALF: blend = gfx::Blend::Half; break;
        case PATTR_BLEND_ADD: blend = gfx::Blend::Add; break;
        case PATTR_BLEND_SUB: blend = gfx::Blend::Sub; break;
        default: break;
        }
    }
    const bool colorkey = (command & PATTR_COLORKEY) != 0;
    gfx::Cmd st;
    st.depth = true;
    st.depth_write = blend == gfx::Blend::None;
    st.blend = blend;
    for (int i = 0; i < 4; ++i) st.clip[i] = target_->clip()[i];
    const bool textured = tex && ((command & 0x3000) != 0);
    if (textured) {
        tex->set_filter(filter_textures);
        st.tex = colorkey ? &tex->keyed() : &tex->opaque();
        st.alpha_test = colorkey;
    }
    const float tw = tex ? float(tex->data().width) : 1.0f, th = tex ? float(tex->data().height) : 1.0f;
    const uint8_t alpha = blend == gfx::Blend::Half ? 128 : 255;
    uint32_t cmd_color = 0xFFFFFF;
    if ((command & 0x0C00) == PDATA_COLOR_PER_COMMAND && colors) cmd_color = uint32_t(colors[0]);
    auto color_at = [&](int prim) -> uint32_t {
        uint32_t c = cmd_color;
        if ((command & 0x0C00) == PDATA_COLOR_PER_FACE && colors) c = uint32_t(colors[prim]);
        if (textured) c = 0xFFFFFF;  // texture coordinates win: the colours are not read (J2ME-Loader)
        return (c >> 16 & 255) | (c & 0xFF00) | (c & 255) << 16 | uint32_t(alpha) << 24;
    };
    auto cam = [&](const int32_t* v, float out[3]) {
        float vx = float(v[0]), vy = float(v[1]), vz = float(v[2]);
        out[0] = (m[0] * vx + m[1] * vy + m[2] * vz) / 4096.0f + float(m[3]);
        out[1] = (m[4] * vx + m[5] * vy + m[6] * vz) / 4096.0f + float(m[7]);
        out[2] = (m[8] * vx + m[9] * vy + m[10] * vz) / 4096.0f + float(m[11]);
    };

    if (type == PRIMITVE_TRIANGLES || type == PRIMITVE_QUADS) {
        const int n = type == PRIMITVE_TRIANGLES ? 3 : 4;
        for (int i = 0; i < num; ++i) {
            gfx::Vertex v[4];
            uint32_t c = color_at(i);
            float key = 0;
            for (int k = 0; k < n; ++k) {
                float p[3];
                cam(vtx + (i * n + k) * 3, p);
                key += p[2] / float(n);
                float u = 0, vv = 0;
                if (textured && tc) { u = (tc[(i * n + k) * 2] + 0.5f) / tw; vv = (tc[(i * n + k) * 2 + 1] + 0.5f) / th; }
                v[k] = project(pr, p[0], p[1], p[2], u, vv, c);
            }
            emit_tri(st, v[0], v[1], v[2], key);
            // Quads of renderPrimitives go round their corners (J2ME-Loader: A B C, D A C);
            // only MBAC quads are stored as a strip (a b c, c b d).
            if (n == 4) emit_tri(st, v[0], v[2], v[3], key);
        }
        return;
    }
    if (type == PRIMITVE_POINT_SPRITES) {
        // Params, 8 ints: width, height, angle (4096 = 360), u0, v0, u1, v1, flags.
        const int pmode = command & 0x3000;
        for (int i = 0; i < num; ++i) {
            const int32_t* sp = !tc ? nullptr : pmode == PDATA_POINT_SPRITE_PARAMS_PER_CMD ? tc : tc + i * 8;
            if (!sp) continue;
            float p[3];
            cam(vtx + i * 3, p);
            // Half size in clip units, before the divide by w (as J2ME-Loader's postPrimitives):
            // PIXEL_SIZE in canvas pixels, else in model units; NO_PERS keeps the size it has at
            // the near plane at every distance. Parallel layouts have w = 1.
            float hw, hh;
            const int flags = sp[7];
            const bool no_pers = (flags & POINT_SPRITE_NO_PERS) != 0;
            const float nearz = float(std::max(1, layout.near_));
            if (flags & POINT_SPRITE_PIXEL_SIZE) {
                hw = float(sp[0]) / float(list_->width);
                hh = float(sp[1]) / float(list_->height);
                if (pr.persp) { const float k = no_pers ? p[2] : nearz; hw *= k; hh *= k; }
            } else {
                hw = pr.sx * float(sp[0]) / 2.0f;
                hh = pr.sy * float(sp[1]) / 2.0f;
                if (pr.persp && no_pers) { hw *= p[2] / nearz; hh *= p[2] / nearz; }
            }
            gfx::Vertex c0 = project(pr, p[0], p[1], p[2], 0, 0, color_at(i));
            if (pr.persp && c0.w <= 0) continue;
            // The angle turns clockwise on screen (camera y points down; clip y here points up).
            float ang = -float(sp[2]) * 6.2831853f / 4096.0f;
            float ca = std::cos(ang), sa = std::sin(ang);
            float us[4] = {float(sp[3]), float(sp[5]), float(sp[5]), float(sp[3])};
            float vs[4] = {float(sp[4]), float(sp[4]), float(sp[6]), float(sp[6])};
            float dx[4] = {-1, 1, 1, -1}, dy[4] = {1, 1, -1, -1};  // clip y up: top edge first
            gfx::Vertex q[4];
            for (int k = 0; k < 4; ++k) {
                float ox = dx[k] * hw, oy = dy[k] * hh;
                q[k] = c0;
                q[k].x += ox * ca - oy * sa;
                q[k].y += ox * sa + oy * ca;
                // u1, v1 are exclusive (J2ME-Loader draws texels u0 .. u1 - 1).
                q[k].u = us[k] / tw;
                q[k].v = vs[k] / th;
            }
            emit_tri(st, q[0], q[1], q[2], p[2]);
            emit_tri(st, q[0], q[2], q[3], p[2]);
        }
        return;
    }
    if (type == PRIMITVE_LINES || type == PRIMITVE_POINTS) {
        // One canvas pixel wide (GoF1 t: the laser sparks through drawCommandList), as quads
        // so they sort with the polygons; the offset is in clip space, so it scales by w.
        const int n = type == PRIMITVE_LINES ? 2 : 1;
        const float px = 1.0f / float(list_->width), py = 1.0f / float(list_->height);
        for (int i = 0; i < num; ++i) {
            float a[3], b[3];
            cam(vtx + i * n * 3, a);
            cam(vtx + (i * n + n - 1) * 3, b);
            const uint32_t c = color_at(i);
            gfx::Vertex va = project(pr, a[0], a[1], a[2], 0, 0, c), vb = project(pr, b[0], b[1], b[2], 0, 0, c);
            if (pr.persp && (va.w <= 0 || vb.w <= 0)) continue;  // no near clipping for lines
            float dx = vb.x / vb.w - va.x / va.w, dy = vb.y / vb.w - va.y / va.w;
            float len = std::sqrt(dx * dx * float(list_->width) * float(list_->width) + dy * dy * float(list_->height) * float(list_->height));
            gfx::Vertex q[4] = {va, va, vb, vb};
            if (n == 1) {  // a point: one pixel square
                const float ox[4] = {-px, px, -px, px}, oy[4] = {-py, -py, py, py};
                for (int k = 0; k < 4; ++k) { q[k] = va; q[k].x += ox[k] * va.w; q[k].y += oy[k] * va.w; }
            } else {  // half a pixel to each side of the line
                if (len <= 0) continue;
                const float nx = -dy * float(list_->height) / len * px, ny = dx * float(list_->width) / len * py;
                q[0].x -= nx * va.w; q[0].y -= ny * va.w;
                q[1].x += nx * va.w; q[1].y += ny * va.w;
                q[2].x -= nx * vb.w; q[2].y -= ny * vb.w;
                q[3].x += nx * vb.w; q[3].y += ny * vb.w;
            }
            const float key = (a[2] + b[2]) / 2;
            emit_tri(st, q[0], q[1], q[2], key);
            emit_tri(st, q[2], q[1], q[3], key);
        }
    }
}

} // namespace m3d
