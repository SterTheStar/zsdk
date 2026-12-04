/**
 * @file zsdk_c_zeeboid.h
 * @brief C99 ABI for the console's Zeeboids: database (ZeeboidDb) and baked head loaders.
 */

#ifndef ZSDK_C_ZEEBOID_H
#define ZSDK_C_ZEEBOID_H

#include "zsdk/c/zsdk_c_types.h"
#include "zsdk/c/zsdk_c_fs.h"

ZSDK_C_EXTERN_BEGIN

#define ZSDK_ZEEBOID_MAX            8u
#define ZSDK_ZEEBOID_NICKNAME_LEN   24u
#define ZSDK_ZEEBOID_PATH_LEN       64u
#define ZSDK_ZEEBOID_HEAD_MAX_VERTS 1024u
#define ZSDK_ZEEBOID_HEAD_MAX_IDX   4096u

typedef struct zsdk_zeeboid_db_t zsdk_zeeboid_db_t;

/** @brief Mirror of zsdk::zeeboid::ZeeboidEntry. */
typedef struct zsdk_zeeboid_entry_t {
    uint8_t slot;        /* slot in the Zeeboids app (0..) */
    uint8_t folder;      /* NN of the folder with the baked parts */
    uint8_t uniform_id;  /* zeeboid_body.uniform_id */
    uint8_t female;      /* 1 when zeeboids.gender is 0 */
    int32_t lid;
    char    nickname[ZSDK_ZEEBOID_NICKNAME_LEN]; /* UTF-8, NUL-terminated */
} zsdk_zeeboid_entry_t;

/** @brief Mirror of zsdk::zeeboid::HeadVertex. */
typedef struct zsdk_zeeboid_head_vertex_t {
    float x, y, z;
    float u, v;
} zsdk_zeeboid_head_vertex_t;

/* ZeeboidDb */
ZSDK_C_API zsdk_zeeboid_db_t* zsdk_zeeboid_db_create(void);
ZSDK_C_API void               zsdk_zeeboid_db_destroy(zsdk_zeeboid_db_t* db);
/* Reads fs:/zeeboiddata/zeeboid.db (Zeebo) or zeeboiddata/zeeboid.db (Windows). NOT_FOUND: no Zeeboid. */
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_db_load(zsdk_zeeboid_db_t* db, zsdk_fs_t* fs);
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_db_load_from(zsdk_zeeboid_db_t* db, zsdk_fs_t* fs, const char* base_dir);
ZSDK_C_API uint32_t           zsdk_zeeboid_db_count(const zsdk_zeeboid_db_t* db);
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_db_get(const zsdk_zeeboid_db_t* db, uint32_t index, zsdk_zeeboid_entry_t* out_entry);
/* "<base>/NN/<file_name>", e.g. file_name = "head00.m3g", "head01.m3g", "texture.dds". */
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_db_path(const zsdk_zeeboid_db_t* db, uint32_t index, const char* file_name,
                                                   char* out_path, uint32_t out_size);

/* Baked head: buffers from zsdk_fs_read_all_bytes. Indices are one triangle list. */
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_parse_head(const void* data, uint32_t size,
                                                      zsdk_zeeboid_head_vertex_t* out_vertices, uint32_t max_vertices,
                                                      uint16_t* out_indices, uint32_t max_indices,
                                                      uint32_t* out_vertex_count, uint32_t* out_index_count);
/* Uncompressed RGB565 DDS -> row-major RGB565 pixels in file order (first row is v = 0). */
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_decode_face(const void* data, uint32_t size,
                                                       uint16_t* out_pixels, uint32_t max_pixels,
                                                       uint32_t* out_width, uint32_t* out_height);

ZSDK_C_EXTERN_END

#endif /* ZSDK_C_ZEEBOID_H */
