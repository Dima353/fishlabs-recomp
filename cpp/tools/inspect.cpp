// fl_inspect <game.jar> [model.mbac texture.bmp out.bmp [action.mtra action frame]]
// Without extra arguments: decodes every MBAC / MTRA / BMP in the JAR and reports failures.
// With them: renders one figure into a 512x512 BMP (a software check, not the game renderer).
#include "core/jar.hpp"
#include "micro3d/model.hpp"
#include "micro3d/texture.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

using deep::Bytes;

// The games differ in which files carry the cv.a(String) envelope; detect by magic for the check.
static bool load(const deep::Jar& jar, const std::string& name, const char* magic, Bytes& out, bool& wrapped) {
    if (!jar.read(name, out)) return false;
    wrapped = false;
    if (out.size() >= 2 && std::memcmp(out.data(), magic, 2) == 0) return true;
    deep::unwrap_resource(out);
    wrapped = true;
    return out.size() >= 2 && std::memcmp(out.data(), magic, 2) == 0;
}

static bool ends(const std::string& s, const char* e) {
    size_t n = std::strlen(e);
    return s.size() >= n && s.compare(s.size() - n, n, e) == 0;
}

static void write_bmp(const char* path, int w, int h, const std::vector<uint32_t>& px) {
    FILE* f = std::fopen(path, "wb");
    if (!f) return;
    uint32_t size = 54 + uint32_t(w * h * 4);
    uint8_t hd[54] = {'B', 'M'};
    auto put32 = [&](int at, uint32_t v) { for (int i = 0; i < 4; ++i) hd[at + i] = uint8_t(v >> (8 * i)); };
    put32(2, size); put32(10, 54); put32(14, 40); put32(18, uint32_t(w)); put32(22, uint32_t(-h));
    hd[26] = 1; hd[28] = 32;
    std::fwrite(hd, 1, 54, f);
    std::fwrite(px.data(), 4, px.size(), f);
    std::fclose(f);
}

static int render(const deep::Jar& jar, char** argv, int argc) {
    Bytes b; bool w;
    m3d::Figure fig; m3d::Texture tex; std::string err;
    if (!load(jar, argv[2], "MB", b, w) || !m3d::load_mbac(b.data(), b.size(), fig, err)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.c_str()); return 1;
    }
    if (!load(jar, argv[3], "BM", b, w) || !m3d::load_bmp(b.data(), b.size(), tex, err)) {
        std::fprintf(stderr, "%s: %s\n", argv[3], err.c_str()); return 1;
    }
    std::vector<m3d::Affine> pose;
    if (argc >= 8) {
        m3d::ActionTable at;
        if (!load(jar, argv[5], "MT", b, w) || !m3d::load_mtra(b.data(), b.size(), at, err)) {
            std::fprintf(stderr, "%s: %s\n", argv[5], err.c_str()); return 1;
        }
        pose = m3d::action_pose(fig, at, std::atoi(argv[6]), std::atoi(argv[7]) << 16);
    }
    std::vector<float> xyz;
    m3d::pose_vertices(fig, pose.empty() ? nullptr : &pose, xyz);

    // View: yaw 35 deg, pitch 25 deg, fit to the frame.
    const float cy = std::cos(0.6f), sy = std::sin(0.6f), cp = std::cos(0.45f), sp = std::sin(0.45f);
    size_t nv = xyz.size() / 3;
    std::vector<float> sx(nv), syv(nv), sz(nv);
    float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
    for (size_t i = 0; i < nv; ++i) {
        float x = xyz[i * 3], y = xyz[i * 3 + 1], z = xyz[i * 3 + 2];
        float x1 = x * cy - z * sy, z1 = x * sy + z * cy;
        float y1 = y * cp - z1 * sp, z2 = y * sp + z1 * cp;
        sx[i] = x1; syv[i] = y1; sz[i] = z2;  // micro3D: y grows downwards on screen
        lo[0] = std::min(lo[0], x1); hi[0] = std::max(hi[0], x1);
        lo[1] = std::min(lo[1], y1); hi[1] = std::max(hi[1], y1);
    }
    const int W = 512, H = 512;
    float scale = 0.9f * W / std::max(1.0f, std::max(hi[0] - lo[0], hi[1] - lo[1]));
    float ox = W / 2 - (lo[0] + hi[0]) / 2 * scale, oy = H / 2 - (lo[1] + hi[1]) / 2 * scale;
    for (size_t i = 0; i < nv; ++i) { sx[i] = sx[i] * scale + ox; syv[i] = syv[i] * scale + oy; }

    std::vector<uint32_t> px(size_t(W * H), 0xFF203040u);
    std::vector<float> zb(size_t(W * H), 1e30f);
    auto tri = [&](const m3d::Polygon& p, int a, int bb, int c) {
        int id[3] = {p.idx[a], p.idx[bb], p.idx[c]};
        float X[3], Y[3], Z[3];
        for (int k = 0; k < 3; ++k) { X[k] = sx[size_t(id[k])]; Y[k] = syv[size_t(id[k])]; Z[k] = sz[size_t(id[k])]; }
        float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
        if (area == 0) return;
        int x0 = std::max(0, int(std::floor(std::min({X[0], X[1], X[2]})))), x1 = std::min(W - 1, int(std::ceil(std::max({X[0], X[1], X[2]}))));
        int y0 = std::max(0, int(std::floor(std::min({Y[0], Y[1], Y[2]})))), y1 = std::min(H - 1, int(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
        int vi[3] = {a, bb, c};
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                float px_ = x + 0.5f, py = y + 0.5f;
                float w0 = ((X[1] - px_) * (Y[2] - py) - (X[2] - px_) * (Y[1] - py)) / area;
                float w1 = ((X[2] - px_) * (Y[0] - py) - (X[0] - px_) * (Y[2] - py)) / area;
                float w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                float z = w0 * Z[0] + w1 * Z[1] + w2 * Z[2];
                size_t at = size_t(y * W + x);
                if (z >= zb[at]) continue;
                uint32_t col;
                if (p.face < 0) {
                    col = 0xFF000000u | uint32_t(p.rgb[0]) << 16 | uint32_t(p.rgb[1]) << 8 | p.rgb[2];
                } else {
                    float u = w0 * p.uv[vi[0]][0] + w1 * p.uv[vi[1]][0] + w2 * p.uv[vi[2]][0];
                    float v = w0 * p.uv[vi[0]][1] + w1 * p.uv[vi[1]][1] + w2 * p.uv[vi[2]][1];
                    int iu = int(u), iv = int(v);
                    if (p.transparent() && tex.index[size_t(((iv % tex.height) + tex.height) % tex.height) * size_t(tex.width) + size_t(((iu % tex.width) + tex.width) % tex.width)] == 0) continue;
                    col = tex.texel(iu, iv);
                }
                if (p.blend()) {  // half / add: rough preview only
                    uint32_t d = px[at];
                    uint32_t r = ((col >> 16 & 255) + (d >> 16 & 255)) / 2, g = ((col >> 8 & 255) + (d >> 8 & 255)) / 2, bl = ((col & 255) + (d & 255)) / 2;
                    px[at] = 0xFF000000u | r << 16 | g << 8 | bl;
                    continue;
                }
                zb[at] = z;
                px[at] = col;
            }
    };
    for (auto* list : {&fig.polygons_c, &fig.polygons_t})
        for (const auto& p : *list) {
            if (p.pattern != 0) continue;
            tri(p, 0, 1, 2);
            if (p.nverts == 4) tri(p, 2, 1, 3);
        }
    write_bmp(argv[4], W, H, px);
    std::printf("%s: %zu vertices, %zu colour + %zu textured polygons, %zu bones -> %s\n", argv[2], nv,
                fig.polygons_c.size(), fig.polygons_t.size(), fig.bones.size(), argv[4]);
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: fl_inspect game.jar [model.mbac texture.bmp out.bmp [anim.mtra action frame]]\n"); return 2; }
    deep::Jar jar;
    if (!jar.open(argv[1])) { std::fprintf(stderr, "%s\n", jar.error().c_str()); return 1; }
    if (argc >= 5) return render(jar, argv, argc);

    std::map<std::string, int> ok, wrapped_count, bad;
    for (const auto& n : jar.names()) {
        Bytes b; bool w = false; std::string err; bool good = false; const char* kind = nullptr;
        if (ends(n, ".mbac")) { kind = "mbac"; m3d::Figure f; good = load(jar, n, "MB", b, w) && m3d::load_mbac(b.data(), b.size(), f, err); }
        else if (ends(n, ".mtra")) { kind = "mtra"; m3d::ActionTable t; good = load(jar, n, "MT", b, w) && m3d::load_mtra(b.data(), b.size(), t, err); }
        else if (ends(n, ".bmp")) { kind = "bmp"; m3d::Texture t; good = load(jar, n, "BM", b, w) && m3d::load_bmp(b.data(), b.size(), t, err); }
        else if (ends(n, ".png")) { kind = "png"; good = load(jar, n, "\x89P", b, w); }
        if (!kind) continue;
        if (good) { ok[kind]++; if (w) wrapped_count[kind]++; }
        else { bad[kind]++; std::printf("FAIL %s: %s\n", n.c_str(), err.empty() ? "bad magic" : err.c_str()); }
    }
    for (auto& [k, v] : ok) std::printf("%-5s ok %4d (wrapped %d)\n", k.c_str(), v, wrapped_count[k]);
    int fails = 0;
    for (auto& [k, v] : bad) { std::printf("%-5s FAILED %d\n", k.c_str(), v); fails += v; }
    return fails ? 1 : 0;
}
