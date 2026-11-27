// Mascot Capsule micro3D v3 data: MBAC figures and MTRA action tables.
// Format decoding ported from J2ME-Loader (Copyright 2020 Yury Kharchenko, Apache-2.0),
// as adapted in Abyssal (runtime/java/com/mascotcapsule/micro3d/v3/Loader.java, Action.java).
// See THIRD_PARTY_NOTICES.md.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace m3d {

// Polygon material flags (Model.Polygon).
enum : int {
    MAT_TRANSPARENT = 1,  // colour index 0 of the texture is a hole
    MAT_BLEND_HALF = 2,
    MAT_BLEND_ADD = 4,
    MAT_BLEND_SUB = 6,
    MAT_BLEND_MASK = 6,
    MAT_DOUBLE_FACE = 16,
    MAT_LIGHTING = 32,
    MAT_SPECULAR = 64,
};

struct Polygon {
    int material = 0;
    int nverts = 3;          // 3 or 4 (quad a,b,c,d = triangles abc + cbd)
    int idx[4] = {};
    uint8_t uv[4][2] = {};   // texel coordinates (textured polygons)
    uint8_t rgb[3] = {};     // colour (colour polygons)
    int face = -1;           // texture index, -1 for colour polygons
    int pattern = 0;         // 0 = always drawn, else bit mask (1 << pattern index)
    int blend() const { return material & MAT_BLEND_MASK; }
    bool double_face() const { return (material & MAT_DOUBLE_FACE) != 0; }
    bool transparent() const { return (material & MAT_TRANSPARENT) != 0; }
};

// Affine 3x4 matrix, rows [r0 r1 r2 tx]; rotation part scaled to 1.0 (file value / 4096).
using Affine = std::array<float, 12>;
Affine affine_identity();
Affine affine_mul(const Affine& a, const Affine& b);

struct Bone {
    int vertex_count = 0;
    int parent = -1;
    Affine matrix{};
};

struct Figure {
    int version = 0;
    int num_textures = 0;
    int num_patterns = 0;
    std::vector<int16_t> vertices;   // x,y,z per vertex, model space
    std::vector<int8_t> normals;     // x,y,z per vertex, length 64 (empty if none)
    std::vector<Polygon> polygons_c; // colour polygons
    std::vector<Polygon> polygons_t; // textured polygons
    std::vector<Bone> bones;         // vertices are grouped by bone, in order
};

struct KeyTrack {
    std::vector<int> keys;
    std::vector<std::array<float, 3>> values;
    bool get(float frame, float out[3]) const;
};

struct RollTrack {
    std::vector<int> keys;
    std::vector<float> values;  // radians
    float get(float frame) const;
};

struct BoneAction {
    int type = 1;  // 0 fixed matrix, 1 identity, 2..6 animated (see Action.java)
    Affine fixed{};
    KeyTrack translate, scale, rotate;
    RollTrack roll;
    Affine at(int frame) const;  // frame in 1/65536 key-frame units, as Figure.setPosture
};

struct Action {
    int keyframes = 0;
    std::vector<BoneAction> bones;
    std::map<int, int> dynamic;  // frame -> pattern mask (version 5)
};

struct ActionTable {
    int version = 0;
    int num_bones = 0;
    std::vector<Action> actions;
};

// Both throw nothing; on error return false with a message.
bool load_mbac(const uint8_t* data, size_t size, Figure& out, std::string& err);
bool load_mtra(const uint8_t* data, size_t size, ActionTable& out, std::string& err);

// Posed vertex positions: every bone's matrix applied over its parent chain.
// `pose` = per-bone local matrix (bind pose when empty).
void pose_vertices(const Figure& fig, const std::vector<Affine>* pose, std::vector<float>& xyz,
                   std::vector<float>* nrm = nullptr);
// Local bone matrices of an action frame (Figure.setPosture(table, action, frame)).
std::vector<Affine> action_pose(const Figure& fig, const ActionTable& table, int action, int frame);

} // namespace m3d
