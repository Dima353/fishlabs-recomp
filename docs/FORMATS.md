# Formats

## Resource envelope: `cv.a(String)` (DEEP)
`cv.a(String)` returns an `Image` and `cv.a(String)[B` returns a `byte[]`. Both read the whole stream, then swap byte `i` with byte `n-1-i` for `i < k`:

| n | k |
|--|--|
| < 100 | 10 + n % 10 |
| < 200 | 50 + n % 20 |
| < 300 | 80 + n % 20 |
| else | 100 + n % 50 |

The operation is its own inverse. Implemented in `deep::unwrap_resource`.

Which files are wrapped (checked with `fl_inspect` against every file):

| JAR | png | mbac | mtra | bmp |
|--|--|--|--|--|
| DEEP 1.0.3 | 310/311 (not the icon) | 75/75 | 27/27 | 3/3 |
| GoF 1.1.2 | 91/92 | 46/46 | 25/25 | 6/6 |
| GoF2 1.0.3 | 290/295 | 0/221 | 0/78 | 0/2 |

TODO: find GoF1's and GoF2's loader methods and record where each one applies the envelope.

## micro3D v3 MBAC (figure)
The decoder is ported from J2ME-Loader (`Loader.loadMbacData`). Every file in the three JARs is version 5, with vertex format 2, normal format 2, polygon format 3 and bone format 1.
- Header: `MB`, version, 0. For v4 and later, 4 format bytes follow. Then u16 counts: vertices, textured tris, textured quads, bones. Polygon format 3 adds colour tris, colour quads, textures, patterns and colours.
- v5: pattern table. Each pattern holds (colour tri, quad) counts, then (tri, quad) counts per texture.
- Vertices: v2 packs them in bit blocks. Each block starts with a header byte: `type<<6 | count-1`. The block's values are signed, with widths 8/10/13/16 by type.
- Normals: v2 stores 7+7 bits plus a sign bit, with z derived from the unit length (scale 64). The value 64 escapes to a 3-bit index into the axis pool.
- Polygons: bit-packed `material, indices, uv` (uv as texel coordinates). A quad abcd is drawn as the triangles abc and cbd.
- Material: 1 transparent (texture index 0 is a hole), 2/4/6 blending half/add/sub, 16 double-sided, 32 lighting, 64 specular.
- Bones: `u16 vertex count, s16 parent`, then a 3x4 matrix (rotation in 1/4096, translation in integers). The vertices are grouped by bone, in order.
- Tail: v4 and later have a 20-byte trailer. The rest of the file is consumed exactly (checked on all 342 MBAC files).

## micro3D v3 MTRA (action table)
- Header: `MT`, version, 0. Then u16 action count, u16 bone count, 8 u16 counts per type, s32 data size.
- Per action: u16 key frame count, then one entry per bone of type 0..6. Type 0 is a matrix, type 1 is identity, types 2..6 combine translate/scale/rotate/roll tracks. v5 adds a dynamic pattern table (frame → mask).
- Frames are given in 1/65536 key frames (`Figure.setPosture(table, action, frame)`).
- World matrix of a bone: `parent_world * bind * action`.

## BMP texture
`Texture(byte[], boolean)` reads an uncompressed 8-bit indexed BMP (128x128 atlases; DEEP's sky is 8x64).
