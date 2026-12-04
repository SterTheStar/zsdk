/**
 * @file baked_head.hpp
 * @brief Loaders for the baked head the Zeeboids app writes for each Zeeboid.
 *
 * - `head00.m3g` / `head01.m3g` (high / low LOD): an M3G file from the
 *   "Crazyball Engine" variant of JSR184 with one Mesh: positions + UV (no
 *   normals) and three submeshes (head, hair, nose) sharing one texture.
 *   Object type 27 holds plain triangle-list indices, not a strip array.
 * - `texture.dds`: the composed face, uncompressed RGB565 (256x256 on the
 *   console). Rows are stored bottom-up (the first row is v = 0, as in GL),
 *   so the UVs of the mesh work with the pixels uploaded as they are.
 *
 * Head space: y from 0 (neck) to about 0.9 (top of the hair), x within +-0.42,
 * front towards -Z. There are no normals: the shading is painted into the
 * face texture, so draw it unlit (GL_MODULATE with white).
 *
 * Both work on buffers (read them with FileSystem::ReadAllBytes and the paths
 * from ZeeboidDb::BuildPath) and never allocate.
 */

#ifndef ZSDK_ZEEBOID_BAKED_HEAD_HPP
#define ZSDK_ZEEBOID_BAKED_HEAD_HPP

#include "zsdk/core/types.hpp"

namespace zsdk {
namespace zeeboid {

/** @brief Head vertex: model-space position and texture coordinates. */
struct HeadVertex {
    float x, y, z;
    float u, v;
};

/** @brief Enough for every head the Zeeboids app writes (~443 vertices, ~2400 indices). */
static constexpr uint32_t kHeadMaxVertices = 1024u;
static constexpr uint32_t kHeadMaxIndices  = 4096u;

/**
 * @brief Reads the first Mesh of a Zeeboids `.m3g`; the indices of every
 * submesh are concatenated into one triangle list.
 * @return Result::NotSupported for an unknown layout, Result::OutOfMemory
 * if the output arrays are too small.
 */
Result ParseHeadM3g(const void* data, uint32_t size,
                    HeadVertex* outVertices, uint32_t maxVertices,
                    uint16_t* outIndices, uint32_t maxIndices,
                    uint32_t& outVertexCount, uint32_t& outIndexCount);

/**
 * @brief Decodes an uncompressed RGB565 `.dds` into @p outPixels (row-major,
 * in file order, ready for TextureFormat::RGB565).
 */
Result DecodeFaceDds(const void* data, uint32_t size,
                     uint16_t* outPixels, uint32_t maxPixels,
                     uint32_t& outWidth, uint32_t& outHeight);

} // namespace zeeboid
} // namespace zsdk

#endif /* ZSDK_ZEEBOID_BAKED_HEAD_HPP */
