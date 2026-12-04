/**
 * @file zsdk_c_zeeboid.cpp
 * @brief C ABI bridge for ZeeboidDb and the baked head loaders.
 */

#include "zsdk/c/zsdk_c_zeeboid.h"
#include "zsdk_c_helpers.hpp"
#include "zsdk_c_fs_internal.hpp"
#include "zsdk/zeeboid/zeeboid_db.hpp"
#include "zsdk/zeeboid/baked_head.hpp"

#include <string.h>

struct zsdk_zeeboid_db_t {
    zsdk::zeeboid::ZeeboidDb db;
};

static_assert(sizeof(zsdk_zeeboid_entry_t) == sizeof(zsdk::zeeboid::ZeeboidEntry), "ZeeboidEntry layout");
static_assert(sizeof(zsdk_zeeboid_head_vertex_t) == sizeof(zsdk::zeeboid::HeadVertex), "HeadVertex layout");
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
                                      zsdk_zeeboid_head_vertex_t* out_vertices, uint32_t max_vertices,
                                      uint16_t* out_indices, uint32_t max_indices,
                                      uint32_t* out_vertex_count, uint32_t* out_index_count) {
    uint32_t nv = 0u, ni = 0u;
    zsdk::Result r = zsdk::zeeboid::ParseHeadM3g(
        data, size, reinterpret_cast<zsdk::zeeboid::HeadVertex*>(out_vertices), max_vertices,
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

} /* extern "C" */
