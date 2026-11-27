// MBAC / MTRA decoding. Ported from J2ME-Loader's micro3d Loader/Action (Yury Kharchenko,
// Apache-2.0) as adapted by Abyssal; structure and validation kept, buffers replaced.
#include "micro3d/model.hpp"

#include <cmath>
#include <cstdio>

namespace m3d {

static constexpr float TO_FLOAT = 1.0f / 4096.0f;
static constexpr float TO_RADIANS = float(3.14159265358979323846 * 2 / 4096);

Affine affine_identity() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; }

Affine affine_mul(const Affine& a, const Affine& b) {
    Affine o{};
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c) {
            float x = c == 3 ? a[r * 4 + 3] : 0.0f;
            for (int k = 0; k < 3; ++k) x += a[r * 4 + k] * b[k * 4 + c];
            o[r * 4 + c] = x;
        }
    return o;
}

namespace {

struct Reader {
    const uint8_t* b;
    size_t n, pos = 0;
    uint32_t cache = 0;
    int cached = 0;
    bool fail = false;

    int ubyte() {
        if (pos >= n) { fail = true; return 0; }
        return b[pos++];
    }
    int sbyte() { return int(int8_t(ubyte())); }
    int s16() {
        if (pos + 1 >= n) { fail = true; return 0; }  // same bound as the Java reader
        int v = int16_t(uint16_t(b[pos] | b[pos + 1] << 8));
        pos += 2;
        return v;
    }
    int u16() {
        if (pos + 1 >= n) { fail = true; return 0; }
        int v = b[pos] | b[pos + 1] << 8;
        pos += 2;
        return v;
    }
    int s32() {
        if (pos + 3 >= n) { fail = true; return 0; }
        uint32_t v = uint32_t(b[pos]) | uint32_t(b[pos + 1]) << 8 | uint32_t(b[pos + 2]) << 16 |
                     uint32_t(b[pos + 3]) << 24;
        pos += 4;
        return int32_t(v);
    }
    int ubits(int size) {
        if (size > 25) { fail = true; return 0; }
        while (size > cached) {
            cache |= uint32_t(ubyte()) << cached;
            cached += 8;
        }
        uint32_t mask = size >= 32 ? 0xffffffffu : ~(0xffffffffu << size);
        int r = int(cache & mask);
        cached -= size;
        cache = size >= 32 ? 0 : cache >> size;
        return r;
    }
    int sbits(int size) {
        int lzb = 32 - size;
        return int32_t(uint32_t(ubits(size)) << lzb) >> lzb;
    }
    void clear() { cache = 0; cached = 0; }
    long available() const { return long(n) - long(pos); }
};

constexpr int SIZES[4] = {8, 10, 13, 16};
constexpr int POOL_NORMALS[8] = {0, 0, 64, 0, 0, -64, 0, 0};

bool read_poly_c(Reader& r, Figure& f, int nv, int ncolors, int ntri, std::string& err) {
    int material_bits = r.ubyte(), index_bits = r.ubyte(), color_bits = r.ubyte(),
        color_id_bits = r.ubyte();
    r.ubyte();  // unknown, always 0
    std::vector<uint8_t> colors(size_t(ncolors) * 3);
    for (auto& c : colors) c = uint8_t(r.ubits(color_bits));
    for (size_t i = 0; i < f.polygons_c.size(); ++i) {
        Polygon& p = f.polygons_c[i];
        p.material = r.ubits(material_bits) << 1;
        if (p.material & 0xFC09) { err = "unexpected colour material"; return false; }
        p.nverts = int(i) < ntri ? 3 : 4;
        for (int k = 0; k < p.nverts; ++k) {
            p.idx[k] = r.ubits(index_bits);
            if (p.idx[k] >= nv) { err = "colour polygon index out of range"; return false; }
        }
        int cid = r.ubits(color_id_bits) * 3;
        if (cid + 2 >= int(colors.size())) {
            err = "colour index out of range"; return false;
        }
        p.rgb[0] = colors[size_t(cid)]; p.rgb[1] = colors[size_t(cid) + 1]; p.rgb[2] = colors[size_t(cid) + 2];
    }
    return !r.fail;
}

bool read_poly_t(Reader& r, Figure& f, int format, int nv, int ntri, std::string& err) {
    int material_bits = 0, index_bits = 0, uv_bits = 7;
    if (format == 2) {
        material_bits = r.ubyte(); index_bits = r.ubyte();
    } else if (format == 3) {
        material_bits = r.ubits(8); index_bits = r.ubits(8); uv_bits = r.ubits(8); r.ubits(8);
    }
    for (size_t i = 0; i < f.polygons_t.size(); ++i) {
        Polygon& p = f.polygons_t[i];
        p.nverts = int(i) < ntri ? 3 : 4;
        if (format == 1) {
            int m = r.u16();
            if (p.nverts == 3 ? (m & 0xFFF9) != 0 : ((m & 0xFFF8) != 0 || (m & 1) == 0)) {
                err = "unexpected texture material (v1)"; return false;
            }
            p.material = (m & 4) << 2 | (m & 2) >> 1;  // double face, transparent
            for (int k = 0; k < p.nverts; ++k) p.idx[k] = r.u16();
            for (int k = 0; k < p.nverts; ++k) { p.uv[k][0] = uint8_t(r.sbyte()); p.uv[k][1] = uint8_t(r.sbyte()); }
        } else {
            p.material = r.ubits(material_bits);
            if (p.material & (format == 2 ? 0xFF88 : 0xFC08)) { err = "unexpected texture material"; return false; }
            for (int k = 0; k < p.nverts; ++k) p.idx[k] = r.ubits(index_bits);
            for (int k = 0; k < p.nverts; ++k) { p.uv[k][0] = uint8_t(r.ubits(uv_bits)); p.uv[k][1] = uint8_t(r.ubits(uv_bits)); }
        }
        for (int k = 0; k < p.nverts; ++k)
            if (p.idx[k] >= nv) { err = "texture polygon index out of range"; return false; }
    }
    return !r.fail;
}

void read_matrix(Reader& r, Affine& m) {
    for (int row = 0; row < 3; ++row) {
        m[row * 4 + 0] = r.s16() * TO_FLOAT;
        m[row * 4 + 1] = r.s16() * TO_FLOAT;
        m[row * 4 + 2] = r.s16() * TO_FLOAT;
        m[row * 4 + 3] = float(r.s16());
    }
}

void read_track(Reader& r, KeyTrack& t, float scale) {
    int count = r.u16();
    t.keys.resize(size_t(count));
    t.values.resize(size_t(count));
    for (int j = 0; j < count && !r.fail; ++j) {
        t.keys[size_t(j)] = r.u16();
        for (int k = 0; k < 3; ++k) t.values[size_t(j)][size_t(k)] = r.s16() * scale;
    }
}

void read_roll(Reader& r, RollTrack& t) {
    int count = r.u16();
    t.keys.resize(size_t(count));
    t.values.resize(size_t(count));
    for (int j = 0; j < count && !r.fail; ++j) {
        t.keys[size_t(j)] = r.u16();
        t.values[size_t(j)] = r.s16() * TO_RADIANS;
    }
}

} // namespace

bool load_mbac(const uint8_t* data, size_t size, Figure& f, std::string& err) {
    f = Figure{};
    Reader r{data, size};
    if (r.ubyte() != 'M' || r.ubyte() != 'B') { err = "not an MBAC file"; return false; }
    int version = r.ubyte();
    if (r.ubyte() != 0 || version < 2 || version > 5) { err = "unsupported MBAC version"; return false; }
    f.version = version;
    int vertex_format = 1, normal_format = 0, polygon_format = 1, bone_format = 1;
    if (version > 3) {
        vertex_format = r.ubyte(); normal_format = r.ubyte(); polygon_format = r.ubyte(); bone_format = r.ubyte();
    }
    if (bone_format != 1) { err = "unexpected bone format"; return false; }
    int nv = r.u16(), nt3 = r.u16(), nt4 = r.u16(), nbones = r.u16();
    int ntex = 1, nc3 = 0, nc4 = 0, npat = 1, ncol = 0;
    if (polygon_format >= 3) {
        nc3 = r.u16(); nc4 = r.u16(); ntex = r.u16(); npat = r.u16(); ncol = r.u16();
    }
    // every model of the three games has ntex >= 1 and npat >= 1; patterns[0][1] is indexed below
    if (nv > 21845 || ntex < 1 || ntex > 16 || npat < 1 || npat > 33 || ncol > 256 || r.fail) {
        err = "MBAC header out of range";
        return false;
    }
    f.num_textures = ntex;
    f.num_patterns = npat;

    // patterns[i][0] = colour (tri, quad) counts, [1..ntex] = textured counts per texture
    std::vector<std::vector<std::array<int, 2>>> patterns(size_t(npat), std::vector<std::array<int, 2>>(size_t(ntex) + 1));
    if (version == 5) {
        for (auto& pat : patterns)
            for (auto& c : pat) { c[0] = r.u16(); c[1] = r.u16(); }
    } else {
        patterns[0][0] = {nc3, nc4};
        patterns[0][1] = {nt3, nt4};
    }

    f.vertices.resize(size_t(nv) * 3);
    if (vertex_format == 1) {
        for (auto& v : f.vertices) v = int16_t(r.s16());
    } else if (vertex_format == 2) {
        size_t at = 0;
        while (at < f.vertices.size() && !r.fail) {
            int chunk = r.ubits(8);
            int bits = SIZES[chunk >> 6];
            int count = (chunk & 0x3F) + 1;
            if (at + size_t(count) * 3 > f.vertices.size()) { err = "vertex block past vertex count"; return false; }
            for (int i = 0; i < count * 3; ++i) f.vertices[at++] = int16_t(r.sbits(bits));
        }
    } else { err = "unexpected vertex format"; return false; }
    r.clear();

    if (normal_format != 0) {
        f.normals.resize(size_t(nv) * 3);
        for (int i = 0; i < nv && !r.fail; ++i) {
            int x, y, z;
            if (normal_format == 1) {
                x = r.s16(); y = r.s16(); z = r.s16();
            } else if (normal_format == 2) {
                x = r.ubits(7);
                if (x == 64) {
                    int type = r.ubits(3);
                    if (type > 5) { err = "normal pool index"; return false; }
                    z = POOL_NORMALS[type]; y = POOL_NORMALS[type + 1]; x = POOL_NORMALS[type + 2];
                } else {
                    x = int32_t(uint32_t(x) << 25) >> 25;
                    y = int32_t(uint32_t(r.ubits(7)) << 25) >> 25;
                    int sign = r.ubits(1);
                    int dq = 4096 - x * x - y * y;
                    z = dq > 0 ? int(std::lround(std::sqrt(double(dq)))) : 0;
                    if (sign) z = -z;
                }
            } else { err = "unsupported normal format"; return false; }
            f.normals[size_t(i) * 3] = int8_t(x);
            f.normals[size_t(i) * 3 + 1] = int8_t(y);
            f.normals[size_t(i) * 3 + 2] = int8_t(z);
        }
    }
    r.clear();

    f.polygons_c.resize(size_t(nc3 + nc4));
    f.polygons_t.resize(size_t(nt3 + nt4));
    if (!f.polygons_c.empty() && !read_poly_c(r, f, nv, ncol, nc3, err)) return false;
    if (!f.polygons_t.empty()) {
        if (polygon_format < 1 || polygon_format > 3) { err = "unexpected polygon format"; return false; }
        if (!read_poly_t(r, f, polygon_format, nv, nt3, err)) return false;
    }
    r.clear();

    // Pattern and texture assignment, in the file's order: tris first, then quads.
    size_t c3 = 0, c4 = size_t(nc3), t3 = 0, t4 = size_t(nt3);
    for (int i = 0; i < npat; ++i) {
        const int p = i == 0 ? 0 : 1 << i;
        auto assign = [&](std::vector<Polygon>& v, size_t& at, int cnt, int face) {
            for (int j = 0; j < cnt; ++j) {
                if (at >= v.size()) return false;
                v[at].pattern = p;
                if (face >= 0) v[at].face = face;
                ++at;
            }
            return true;
        };
        auto& pat = patterns[size_t(i)];
        if (!assign(f.polygons_c, c3, pat[0][0], -1) || !assign(f.polygons_c, c4, pat[0][1], -1)) {
            err = "pattern colour counts"; return false;
        }
        for (int j = 0; j < ntex; ++j)
            if (!assign(f.polygons_t, t3, pat[size_t(j) + 1][0], j) || !assign(f.polygons_t, t4, pat[size_t(j) + 1][1], j)) {
                err = "pattern texture counts"; return false;
            }
    }

    int sum = 0;
    f.bones.resize(size_t(nbones));
    for (int i = 0; i < nbones; ++i) {
        Bone& b = f.bones[size_t(i)];
        b.vertex_count = r.u16();
        b.parent = r.s16();
        if (b.parent < -1 || b.parent >= i) { err = "bad bone parent"; return false; }
        read_matrix(r, b.matrix);
        sum += b.vertex_count;
    }
    if (r.fail) { err = "truncated MBAC"; return false; }
    if (sum != nv) { err = "bone vertices do not cover all vertices"; return false; }
    long left = r.available() - (version >= 4 ? 20 : 0);  // v4+: 20-byte trailer
    if (left != 0) { err = "MBAC size mismatch (" + std::to_string(left) + " bytes)"; return false; }
    return true;
}

bool load_mtra(const uint8_t* data, size_t size, ActionTable& t, std::string& err) {
    t = ActionTable{};
    Reader r{data, size};
    if (r.ubyte() != 'M' || r.ubyte() != 'T') { err = "not an MTRA file"; return false; }
    int version = r.ubyte();
    if (r.ubyte() != 0 || version < 2 || version > 5) { err = "unsupported MTRA version"; return false; }
    t.version = version;
    int nactions = r.u16();
    t.num_bones = r.u16();
    for (int i = 0; i < 8; ++i) r.u16();  // bone counts per transform type
    r.s32();                             // data size
    // each action takes 2 bytes and each of its bones at least 1: no allocation the file cannot fill
    if (r.fail || int64_t(nactions) * (2 + t.num_bones) > int64_t(r.available())) { err = "truncated MTRA"; return false; }
    t.actions.resize(size_t(nactions));
    for (auto& a : t.actions) {
        a.keyframes = r.u16();
        a.bones.resize(size_t(t.num_bones));
        for (auto& b : a.bones) {
            b.type = r.ubyte();
            switch (b.type) {
            case 0: read_matrix(r, b.fixed); break;
            case 1: b.fixed = affine_identity(); break;
            case 2: read_track(r, b.translate, 1.0f); read_track(r, b.scale, TO_FLOAT);
                    read_track(r, b.rotate, 1.0f); read_roll(r, b.roll); break;
            case 3: {
                b.translate.keys = {0};
                b.translate.values = {{float(r.s16()), float(r.s16()), float(r.s16())}};
                read_track(r, b.rotate, 1.0f);
                b.roll.keys = {0};
                b.roll.values = {r.s16() * TO_RADIANS};
                break;
            }
            case 4: read_track(r, b.rotate, 1.0f); read_roll(r, b.roll); break;
            case 5: read_track(r, b.rotate, 1.0f); break;
            case 6: read_track(r, b.translate, 1.0f); read_track(r, b.rotate, 1.0f); read_roll(r, b.roll); break;
            default: err = "animation type " + std::to_string(b.type); return false;
            }
            if (r.fail) { err = "truncated MTRA"; return false; }
        }
        if (version < 5) continue;
        int count = r.u16();
        for (int j = 0; j < count; ++j) {
            int frame = r.u16();
            a.dynamic[frame] = r.s32();
        }
    }
    if (r.fail) { err = "truncated MTRA"; return false; }
    long left = r.available() - (version >= 4 ? 20 : 0);
    if (left != 0) { err = "MTRA size mismatch (" + std::to_string(left) + " bytes)"; return false; }
    return true;
}

// Action.Animation.get: below the first key the output is left unchanged (returns false).
bool KeyTrack::get(float kgf, float arr[3]) const {
    if (keys.empty()) return false;
    const int max = int(keys.size()) - 1;
    if (kgf >= float(keys[size_t(max)])) {
        for (int k = 0; k < 3; ++k) arr[k] = values[size_t(max)][size_t(k)];
        return true;
    }
    for (int i = max - 1; i >= 0; --i) {
        const int prev = keys[size_t(i)];
        if (float(prev) > kgf) continue;
        const auto& pv = values[size_t(i)];
        if (float(prev) == kgf) { for (int k = 0; k < 3; ++k) arr[k] = pv[size_t(k)]; return true; }
        const auto& nvv = values[size_t(i) + 1];
        float d = (kgf - float(prev)) / float(keys[size_t(i) + 1] - prev);
        for (int k = 0; k < 3; ++k) arr[k] = pv[size_t(k)] + (nvv[size_t(k)] - pv[size_t(k)]) * d;
        return true;
    }
    return false;
}

float RollTrack::get(float kgf) const {
    if (keys.empty()) return 0;
    const int max = int(keys.size()) - 1;
    if (kgf >= float(keys[size_t(max)])) return values[size_t(max)];
    for (int i = max - 1; i >= 0; --i) {
        const int key = keys[size_t(i)];
        if (float(key) > kgf) continue;
        float v = values[size_t(i)];
        if (float(key) == kgf) return v;
        return v + (values[size_t(i) + 1] - v) / float(keys[size_t(i) + 1] - key) * (kgf - float(key));
    }
    return 0;
}

namespace {
// Action.Bone.rotate: turn the z axis onto (x, y, z).
void rotate_z_to(Affine& m, float x, float y, float z) {
    if (x == 0.0f && y == 0.0f) {
        if (z < 0.0f) { m[5] = -1.0f; m[10] = -1.0f; }
        return;
    }
    float rld = 1.0f / std::sqrt(x * x + y * y + z * z);
    x *= rld; y *= rld; z *= rld;
    float rx = -y, ry = x;
    float rls = 1.0f / std::sqrt(rx * rx + ry * ry);
    rx *= rls; ry *= rls;
    float s = std::sqrt(1.0f - z * z);
    if (rx == 1.0f && ry == 0.0f) {
        m[5] = z; m[6] = -s; m[9] = s; m[10] = z;
    } else if (rx == 0.0f && ry == 1.0f) {
        m[0] = z; m[2] = s; m[8] = -s; m[10] = z;
    } else {
        float nc = 1.0f - z, xy = rx * ry, xs = rx * s, ys = ry * s;
        m[0] = rx * rx * nc + z; m[1] = xy * nc; m[2] = ys;
        m[4] = xy * nc; m[5] = ry * ry * nc + z; m[6] = -xs;
        m[8] = -ys; m[9] = xs; m[10] = z;
    }
}

void apply_roll(Affine& m, float a) {
    if (a == 0.0f) return;
    float s = std::sin(a), c = std::cos(a);
    float m00 = m[0], m10 = m[4], m20 = m[8], m01 = m[1], m11 = m[5], m21 = m[9];
    m[0] = m00 * c + m01 * s; m[4] = m10 * c + m11 * s; m[8] = m20 * c + m21 * s;
    m[1] = m01 * c - m00 * s; m[5] = m11 * c - m10 * s; m[9] = m21 * c - m20 * s;
}
} // namespace

Affine BoneAction::at(int frame) const {
    if (type == 0 || type == 1) return fixed;
    Affine m = affine_identity();
    float kgf = float(frame) / 65536.0f;
    // One scratch array as in Action.Bone.setFrame: a track whose first key lies after the frame
    // leaves the previous track's values in it.
    float a[3] = {0, 0, 0};
    if (type == 2 || type == 3 || type == 6) {
        if (type == 3) { a[0] = translate.values[0][0]; a[1] = translate.values[0][1]; a[2] = translate.values[0][2]; }
        else translate.get(kgf, a);
        m[3] = a[0]; m[7] = a[1]; m[11] = a[2];
    }
    rotate.get(kgf, a);
    rotate_z_to(m, a[0], a[1], a[2]);
    if (type != 5) apply_roll(m, type == 3 ? roll.values[0] : roll.get(kgf));
    if (type == 2) {
        scale.get(kgf, a);
        for (int r = 0; r < 3; ++r) { m[r * 4] *= a[0]; m[r * 4 + 1] *= a[1]; m[r * 4 + 2] *= a[2]; }
    }
    return m;
}

std::vector<Affine> action_pose(const Figure& fig, const ActionTable& table, int action, int frame) {
    std::vector<Affine> pose(fig.bones.size(), affine_identity());
    if (action < 0 || action >= int(table.actions.size())) return pose;
    const Action& a = table.actions[size_t(action)];
    for (size_t i = 0; i < pose.size() && i < a.bones.size(); ++i) pose[i] = a.bones[i].at(frame);
    return pose;
}

void pose_vertices(const Figure& fig, const std::vector<Affine>* pose, std::vector<float>& xyz,
                   std::vector<float>* nrm) {
    std::vector<Affine> world(fig.bones.size());
    xyz.resize(fig.vertices.size());
    if (nrm) nrm->assign(fig.normals.size(), 0.0f);
    size_t v = 0;
    for (size_t i = 0; i < fig.bones.size(); ++i) {
        const Bone& b = fig.bones[i];
        Affine m = b.parent >= 0 ? affine_mul(world[size_t(b.parent)], b.matrix) : b.matrix;
        if (pose && i < pose->size()) m = affine_mul(m, (*pose)[i]);
        world[i] = m;
        for (int k = 0; k < b.vertex_count && v * 3 + 2 < fig.vertices.size(); ++k, ++v) {
            float x = fig.vertices[v * 3], y = fig.vertices[v * 3 + 1], z = fig.vertices[v * 3 + 2];
            xyz[v * 3] = m[0] * x + m[1] * y + m[2] * z + m[3];
            xyz[v * 3 + 1] = m[4] * x + m[5] * y + m[6] * z + m[7];
            xyz[v * 3 + 2] = m[8] * x + m[9] * y + m[10] * z + m[11];
            if (nrm && !fig.normals.empty()) {
                float nx = fig.normals[v * 3], ny = fig.normals[v * 3 + 1], nz = fig.normals[v * 3 + 2];
                (*nrm)[v * 3] = (m[0] * nx + m[1] * ny + m[2] * nz) / 64.0f;
                (*nrm)[v * 3 + 1] = (m[4] * nx + m[5] * ny + m[6] * nz) / 64.0f;
                (*nrm)[v * 3 + 2] = (m[8] * nx + m[9] * ny + m[10] * nz) / 64.0f;
            }
        }
    }
}

} // namespace m3d
