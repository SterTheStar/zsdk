/**
 * @file zsdk_c_zeeboid.cpp
 * @brief C ABI bridge for ZeeboidDb, the baked head loaders and PartLibrary.
 */

#include "zsdk/c/zsdk_c_zeeboid.h"
#include "zsdk_c_helpers.hpp"
#include "zsdk_c_fs_internal.hpp"
#include "zsdk/zeeboid/zeeboid_db.hpp"
#include "zsdk/zeeboid/baked_head.hpp"
#include "zsdk/zeeboid/avatar_parts.hpp"
#include "zsdk/zeeboid/ztx.hpp"

#include <string.h>

struct zsdk_zeeboid_db_t {
    zsdk::zeeboid::ZeeboidDb db;
};

struct zsdk_zeeboid_parts_t {
    zsdk::zeeboid::PartLibrary lib;
};

static_assert(sizeof(zsdk_zeeboid_desc_t) == sizeof(zsdk::zeeboid::AvatarDesc), "AvatarDesc layout");
static_assert(sizeof(zsdk_zeeboid_head_pose_t) == sizeof(zsdk::zeeboid::HeadPose), "HeadPose layout");
static_assert(ZSDK_ZEEBOID_TEXTURE_SIDE == zsdk::zeeboid::kTextureSide, "kTextureSide");
static_assert(ZSDK_ZEEBOID_ANIM_IDLE == zsdk::zeeboid::kAnimIdle, "kAnimIdle");
static_assert(ZSDK_ZEEBOID_PART_COUNT == static_cast<int>(zsdk::zeeboid::PartKind::Count), "PartKind");
static_assert(sizeof(zsdk_zeeboid_entry_t) == sizeof(zsdk::zeeboid::ZeeboidEntry), "ZeeboidEntry layout");
static_assert(sizeof(zsdk_zeeboid_vertex_t) == sizeof(zsdk::zeeboid::Vertex), "Vertex layout");
static_assert(ZSDK_ZEEBOID_MAX == zsdk::zeeboid::kMaxZeeboids, "kMaxZeeboids");
static_assert(ZSDK_ZEEBOID_NICKNAME_LEN == zsdk::zeeboid::kNicknameLength, "kNicknameLength");
static_assert(ZSDK_ZEEBOID_PATH_LEN == zsdk::zeeboid::kZeeboidPathLength, "kZeeboidPathLength");
static_assert(ZSDK_ZEEBOID_HEAD_MAX_VERTS == zsdk::zeeboid::kHeadMaxVertices, "kHeadMaxVertices");
static_assert(ZSDK_ZEEBOID_HEAD_MAX_IDX == zsdk::zeeboid::kHeadMaxIndices, "kHeadMaxIndices");

extern "C" {

zsdk_zeeboid_db_t* zsdk_zeeboid_db_create(void) {
    return zsdk::c_abi::Alloc<zsdk_zeeboid_db_t>(zsdk::debug::MemorySubsystem::Filesystem);
}

void zsdk_zeeboid_db_destroy(zsdk_zeeboid_db_t* db) {
    zsdk::c_abi::Free(zsdk::debug::MemorySubsystem::Filesystem, db);
}

zsdk_result_t zsdk_zeeboid_db_load(zsdk_zeeboid_db_t* db, zsdk_fs_t* fs) {
    if (!db || !fs) return ZSDK_C_ERR_INVALID_ARG;
    return zsdk::c_abi::ToCResult(db->db.Load(fs->fs));
}

zsdk_result_t zsdk_zeeboid_db_load_from(zsdk_zeeboid_db_t* db, zsdk_fs_t* fs, const char* base_dir) {
    if (!db || !fs || !base_dir) return ZSDK_C_ERR_INVALID_ARG;
    return zsdk::c_abi::ToCResult(db->db.LoadFrom(fs->fs, base_dir));
}

uint32_t zsdk_zeeboid_db_count(const zsdk_zeeboid_db_t* db) {
    return db ? db->db.GetCount() : 0u;
}

zsdk_result_t zsdk_zeeboid_db_get(const zsdk_zeeboid_db_t* db, uint32_t index, zsdk_zeeboid_entry_t* out_entry) {
    if (!db || !out_entry) return ZSDK_C_ERR_INVALID_ARG;
    const zsdk::zeeboid::ZeeboidEntry* e = db->db.GetEntry(index);
    if (!e) return ZSDK_C_ERR_NOT_FOUND;
    out_entry->slot = e->slot;
    out_entry->folder = e->folder;
    out_entry->uniform_id = e->uniformId;
    out_entry->female = e->female;
    out_entry->lid = e->lid;
    memcpy(out_entry->nickname, e->nickname, sizeof(out_entry->nickname));
    return ZSDK_C_OK;
}

zsdk_result_t zsdk_zeeboid_db_path(const zsdk_zeeboid_db_t* db, uint32_t index, const char* file_name,
                                   char* out_path, uint32_t out_size) {
    if (!db || !file_name || !out_path || out_size == 0u) return ZSDK_C_ERR_INVALID_ARG;
    if (index >= db->db.GetCount()) return ZSDK_C_ERR_NOT_FOUND;
    return db->db.BuildPath(index, file_name, out_path, out_size) ? ZSDK_C_OK : ZSDK_C_ERR_INVALID_ARG;
}

zsdk_result_t zsdk_zeeboid_parse_head(const void* data, uint32_t size,
                                      zsdk_zeeboid_vertex_t* out_vertices, uint32_t max_vertices,
                                      uint16_t* out_indices, uint32_t max_indices,
                                      uint32_t* out_vertex_count, uint32_t* out_index_count) {
    uint32_t nv = 0u, ni = 0u;
    zsdk::Result r = zsdk::zeeboid::ParseHeadM3g(
        data, size, reinterpret_cast<zsdk::zeeboid::Vertex*>(out_vertices), max_vertices,
        out_indices, max_indices, nv, ni);
    if (out_vertex_count) *out_vertex_count = nv;
    if (out_index_count) *out_index_count = ni;
    return zsdk::c_abi::ToCResult(r);
}

zsdk_result_t zsdk_zeeboid_decode_face(const void* data, uint32_t size,
                                       uint16_t* out_pixels, uint32_t max_pixels,
                                       uint32_t* out_width, uint32_t* out_height) {
    uint32_t w = 0u, h = 0u;
    zsdk::Result r = zsdk::zeeboid::DecodeFaceDds(data, size, out_pixels, max_pixels, w, h);
    if (out_width) *out_width = w;
    if (out_height) *out_height = h;
    return zsdk::c_abi::ToCResult(r);
}

zsdk_zeeboid_parts_t* zsdk_zeeboid_parts_create(void) {
    return zsdk::c_abi::Alloc<zsdk_zeeboid_parts_t>(zsdk::debug::MemorySubsystem::Filesystem);
}

void zsdk_zeeboid_parts_destroy(zsdk_zeeboid_parts_t* parts) {
    zsdk::c_abi::Free(zsdk::debug::MemorySubsystem::Filesystem, parts);
}

zsdk_result_t zsdk_zeeboid_parts_load(zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, const char* dir) {
    if (!parts || !fs) return ZSDK_C_ERR_INVALID_ARG;
    return zsdk::c_abi::ToCResult(parts->lib.Load(fs->fs, dir));
}

uint32_t zsdk_zeeboid_parts_count(const zsdk_zeeboid_parts_t* parts, zsdk_zeeboid_part_kind_t kind) {
    return parts ? parts->lib.GetPartCount(static_cast<zsdk::zeeboid::PartKind>(kind)) : 0u;
}

zsdk_result_t zsdk_zeeboid_parts_unpack(const zsdk_zeeboid_parts_t* parts, zsdk_zeeboid_part_kind_t kind, uint32_t index,
                                        zsdk_zeeboid_vertex_t* out_vertices, uint32_t max_vertices,
                                        uint16_t* out_indices, uint32_t max_indices,
                                        uint32_t* out_vertex_count, uint32_t* out_index_count) {
    if (!parts) return ZSDK_C_ERR_INVALID_ARG;
    uint32_t nv = 0u, ni = 0u;
    zsdk::Result r = parts->lib.UnpackPart(static_cast<zsdk::zeeboid::PartKind>(kind), index,
                                           reinterpret_cast<zsdk::zeeboid::Vertex*>(out_vertices), max_vertices,
                                           out_indices, max_indices, nv, ni);
    if (out_vertex_count) *out_vertex_count = nv;
    if (out_index_count) *out_index_count = ni;
    return zsdk::c_abi::ToCResult(r);
}

zsdk_result_t zsdk_zeeboid_parts_body_info(const zsdk_zeeboid_parts_t* parts, int female,
                                           uint32_t* out_vertex_count, uint32_t* out_index_count, uint32_t* out_anim_count) {
    if (!parts) return ZSDK_C_ERR_INVALID_ARG;
    const zsdk::zeeboid::BodyMesh& b = parts->lib.GetBody(female != 0);
    if (out_vertex_count) *out_vertex_count = b.GetVertexCount();
    if (out_index_count) *out_index_count = b.GetIndexCount();
    if (out_anim_count) *out_anim_count = b.GetAnimCount();
    return b.IsValid() ? ZSDK_C_OK : ZSDK_C_ERR_NOT_INITIALIZED;
}

zsdk_result_t zsdk_zeeboid_parts_body_indices(const zsdk_zeeboid_parts_t* parts, int female,
                                              uint16_t* out_indices, uint32_t max_indices) {
    if (!parts) return ZSDK_C_ERR_INVALID_ARG;
    return zsdk::c_abi::ToCResult(parts->lib.GetBody(female != 0).CopyIndices(out_indices, max_indices));
}

zsdk_result_t zsdk_zeeboid_parts_anim_info(const zsdk_zeeboid_parts_t* parts, int female, uint32_t anim,
                                           uint32_t* out_frames, uint32_t* out_frame_ms) {
    if (!parts) return ZSDK_C_ERR_INVALID_ARG;
    zsdk::zeeboid::BodyAnim a;
    if (!parts->lib.GetBody(female != 0).GetAnim(anim, a)) return ZSDK_C_ERR_NOT_FOUND;
    if (out_frames) *out_frames = a.frames;
    if (out_frame_ms) *out_frame_ms = a.frameMs;
    return ZSDK_C_OK;
}

zsdk_result_t zsdk_zeeboid_parts_body_frame(const zsdk_zeeboid_parts_t* parts, int female, uint32_t anim, uint32_t time_ms,
                                            zsdk_zeeboid_vertex_t* out_vertices, uint32_t max_vertices,
                                            zsdk_zeeboid_head_pose_t* out_pose) {
    if (!parts || !out_pose) return ZSDK_C_ERR_INVALID_ARG;
    const zsdk::zeeboid::BodyMesh& b = parts->lib.GetBody(female != 0);
    zsdk::zeeboid::BodyAnim a;
    if (!b.GetAnim(anim, a)) return ZSDK_C_ERR_NOT_FOUND;
    return zsdk::c_abi::ToCResult(b.UnpackFrame(a, b.FrameAt(a, time_ms),
                                                reinterpret_cast<zsdk::zeeboid::Vertex*>(out_vertices), max_vertices,
                                                *reinterpret_cast<zsdk::zeeboid::HeadPose*>(out_pose)));
}

zsdk_result_t zsdk_zeeboid_parts_texture(const zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, const char* name,
                                         uint16_t* out_pixels, uint32_t max_pixels,
                                         uint32_t* out_width, uint32_t* out_height) {
    if (!parts || !fs) return ZSDK_C_ERR_INVALID_ARG;
    uint32_t w = 0u, h = 0u;
    zsdk::Result r = parts->lib.DecodeTexture(fs->fs, name, out_pixels, max_pixels, w, h);
    if (out_width) *out_width = w;
    if (out_height) *out_height = h;
    return zsdk::c_abi::ToCResult(r);
}

zsdk_result_t zsdk_zeeboid_parts_uniform(const zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, uint8_t uniform,
                                         uint16_t* out_pixels, uint32_t max_pixels) {
    if (!parts || !fs) return ZSDK_C_ERR_INVALID_ARG;
    return zsdk::c_abi::ToCResult(parts->lib.DecodeUniform(fs->fs, uniform, out_pixels, max_pixels));
}

zsdk_result_t zsdk_zeeboid_parts_compose_face(const zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, const zsdk_zeeboid_desc_t* desc,
                                              uint16_t* out_pixels, uint32_t max_pixels) {
    if (!parts || !fs || !desc) return ZSDK_C_ERR_INVALID_ARG;
    return zsdk::c_abi::ToCResult(parts->lib.ComposeFace(
        fs->fs, *reinterpret_cast<const zsdk::zeeboid::AvatarDesc*>(desc), out_pixels, max_pixels));
}

void zsdk_zeeboid_default_desc(zsdk_zeeboid_desc_t* out_desc) {
    if (!out_desc) return;
    const zsdk::zeeboid::AvatarDesc d = zsdk::zeeboid::DefaultAvatarDesc();
    memcpy(out_desc, &d, sizeof(*out_desc));
}

void zsdk_zeeboid_palette_color(uint8_t index, uint8_t out_rgb[3]) {
    if (out_rgb) zsdk::zeeboid::PaletteColor(index, out_rgb);
}

void zsdk_zeeboid_skin_color(uint8_t index, uint8_t out_rgb[3]) {
    if (out_rgb) zsdk::zeeboid::SkinColor(index, out_rgb);
}

void zsdk_zeeboid_head_matrix(const zsdk_zeeboid_head_pose_t* pose, float out_matrix[16]) {
    if (pose && out_matrix) {
        zsdk::zeeboid::HeadAnchorMatrix(*reinterpret_cast<const zsdk::zeeboid::HeadPose*>(pose), out_matrix);
    }
}

void zsdk_zeeboid_halve_rgb565(uint16_t* pixels, uint32_t side) {
    zsdk::zeeboid::HalveRgb565(pixels, side);
}

} /* extern "C" */
