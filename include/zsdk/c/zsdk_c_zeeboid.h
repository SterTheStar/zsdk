/**
 * @file zsdk_c_zeeboid.h
 * @brief C99 ABI for the console's Zeeboids: database (ZeeboidDb), baked head loaders and
 *        the extracted avatar parts (PartLibrary).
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
#define ZSDK_ZEEBOID_TEXTURE_SIDE   256u
#define ZSDK_ZEEBOID_ANIM_IDLE      0u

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

/** @brief Mirror of zsdk::zeeboid::Vertex. */
typedef struct zsdk_zeeboid_vertex_t {
    float x, y, z;
    float u, v;
} zsdk_zeeboid_vertex_t;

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
                                                      zsdk_zeeboid_vertex_t* out_vertices, uint32_t max_vertices,
                                                      uint16_t* out_indices, uint32_t max_indices,
                                                      uint32_t* out_vertex_count, uint32_t* out_index_count);
/* Uncompressed RGB565 DDS -> row-major RGB565 pixels in file order (first row is v = 0). */
ZSDK_C_API zsdk_result_t      zsdk_zeeboid_decode_face(const void* data, uint32_t size,
                                                       uint16_t* out_pixels, uint32_t max_pixels,
                                                       uint32_t* out_width, uint32_t* out_height);

/* ---- Avatar parts extracted by tools/zeeboid_extract.py (see zsdk/zeeboid/avatar_parts.hpp) ---- */

typedef struct zsdk_zeeboid_parts_t zsdk_zeeboid_parts_t;

typedef enum zsdk_zeeboid_part_kind_t {
    ZSDK_ZEEBOID_PART_HEAD     = 0,
    ZSDK_ZEEBOID_PART_NOSE     = 1,
    ZSDK_ZEEBOID_PART_HAIR     = 2,
    ZSDK_ZEEBOID_PART_BEARD    = 3,
    ZSDK_ZEEBOID_PART_MUSTACHE = 4,
    ZSDK_ZEEBOID_PART_GLASSES  = 5,
    ZSDK_ZEEBOID_PART_COUNT    = 6
} zsdk_zeeboid_part_kind_t;

/** @brief Mirror of zsdk::zeeboid::AvatarDesc (part ids from 0). */
typedef struct zsdk_zeeboid_desc_t {
    uint8_t female;
    uint8_t head;
    uint8_t skin;
    uint8_t hair;
    uint8_t hair_color;
    uint8_t eyes;
    uint8_t eye_color;
    uint8_t brows;
    uint8_t brow_color;
    uint8_t mouth;
    uint8_t nose;
    uint8_t uniform;
} zsdk_zeeboid_desc_t;

/** @brief Mirror of zsdk::zeeboid::HeadPose: neck anchor of one body frame. */
typedef struct zsdk_zeeboid_head_pose_t {
    float pos[3];
    float quat[4]; /* x, y, z, w */
} zsdk_zeeboid_head_pose_t;

ZSDK_C_API zsdk_zeeboid_parts_t* zsdk_zeeboid_parts_create(void);
ZSDK_C_API void                  zsdk_zeeboid_parts_destroy(zsdk_zeeboid_parts_t* parts);
/* Reads <dir>/body_m.zga, body_f.zga, head/nose/hair.zgm (dir NULL = "zeeboid"). NOT_FOUND: not extracted. */
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_load(zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, const char* dir);
ZSDK_C_API uint32_t              zsdk_zeeboid_parts_count(const zsdk_zeeboid_parts_t* parts, zsdk_zeeboid_part_kind_t kind);
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_unpack(const zsdk_zeeboid_parts_t* parts, zsdk_zeeboid_part_kind_t kind, uint32_t index,
                                                           zsdk_zeeboid_vertex_t* out_vertices, uint32_t max_vertices,
                                                           uint16_t* out_indices, uint32_t max_indices,
                                                           uint32_t* out_vertex_count, uint32_t* out_index_count);
/* Body (female != 0 for the female body): sizes, indices, animations and frames. */
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_body_info(const zsdk_zeeboid_parts_t* parts, int female,
                                                              uint32_t* out_vertex_count, uint32_t* out_index_count, uint32_t* out_anim_count);
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_body_indices(const zsdk_zeeboid_parts_t* parts, int female,
                                                                 uint16_t* out_indices, uint32_t max_indices);
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_anim_info(const zsdk_zeeboid_parts_t* parts, int female, uint32_t anim,
                                                              uint32_t* out_frames, uint32_t* out_frame_ms);
/* Frame shown time_ms after the start of anim (looping), and the head anchor pose of that frame. */
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_body_frame(const zsdk_zeeboid_parts_t* parts, int female, uint32_t anim, uint32_t time_ms,
                                                               zsdk_zeeboid_vertex_t* out_vertices, uint32_t max_vertices,
                                                               zsdk_zeeboid_head_pose_t* out_pose);
/* <dir>/tex/<name>.ztx to RGB565 (e.g. "skin" for the nose/hair atlas). */
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_texture(const zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, const char* name,
                                                            uint16_t* out_pixels, uint32_t max_pixels,
                                                            uint32_t* out_width, uint32_t* out_height);
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_uniform(const zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, uint8_t uniform,
                                                            uint16_t* out_pixels, uint32_t max_pixels);
/* Face texture (256x256 RGB565) of desc, for the head part. */
ZSDK_C_API zsdk_result_t         zsdk_zeeboid_parts_compose_face(const zsdk_zeeboid_parts_t* parts, zsdk_fs_t* fs, const zsdk_zeeboid_desc_t* desc,
                                                                 uint16_t* out_pixels, uint32_t max_pixels);

ZSDK_C_API void                  zsdk_zeeboid_default_desc(zsdk_zeeboid_desc_t* out_desc);
ZSDK_C_API void                  zsdk_zeeboid_palette_color(uint8_t index, uint8_t out_rgb[3]);
ZSDK_C_API void                  zsdk_zeeboid_skin_color(uint8_t index, uint8_t out_rgb[3]);
/* Column-major 4x4 (glMultMatrixf order): translate(pose.pos) * rotate(pose.quat). */
ZSDK_C_API void                  zsdk_zeeboid_head_matrix(const zsdk_zeeboid_head_pose_t* pose, float out_matrix[16]);
/* Halves a square RGB565 image in place (side x side -> side/2 x side/2). */
ZSDK_C_API void                  zsdk_zeeboid_halve_rgb565(uint16_t* pixels, uint32_t side);

ZSDK_C_EXTERN_END

#endif /* ZSDK_C_ZEEBOID_H */
