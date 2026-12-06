/**
 * @file zsdk_c_graphics.h
 * @brief C99 ABI for ZSDK GLContext, Texture, MeshBuffer, and Renderer.
 */

#ifndef ZSDK_C_GRAPHICS_H
#define ZSDK_C_GRAPHICS_H

#include "zsdk/c/zsdk_c_types.h"

ZSDK_C_EXTERN_BEGIN

typedef struct zsdk_gl_context_t  zsdk_gl_context_t;
typedef struct zsdk_texture_t     zsdk_texture_t;
typedef struct zsdk_mesh_buffer_t zsdk_mesh_buffer_t;
typedef struct zsdk_sprite_batch_t zsdk_sprite_batch_t;
typedef struct zsdk_frustum_t      zsdk_frustum_t;

typedef enum zsdk_blend_mode_t {
    ZSDK_BLEND_OPAQUE   = 0,
    ZSDK_BLEND_ALPHA    = 1,
    ZSDK_BLEND_ADDITIVE = 2
} zsdk_blend_mode_t;

typedef enum zsdk_primitive_type_t {
    ZSDK_PRIM_TRIANGLES      = 0,
    ZSDK_PRIM_TRIANGLE_STRIP = 1,
    ZSDK_PRIM_LINES          = 2,
    ZSDK_PRIM_POINTS         = 3
} zsdk_primitive_type_t;

typedef enum zsdk_tex_format_t {
    ZSDK_TEX_ALPHA8   = 0,
    ZSDK_TEX_RGB565   = 1,
    ZSDK_TEX_RGBA4444 = 2,
    ZSDK_TEX_RGBA5551 = 3,
    ZSDK_TEX_RGB888   = 4,
    ZSDK_TEX_RGBA8888 = 5
} zsdk_tex_format_t;

typedef enum zsdk_tex_filter_t {
    ZSDK_FILTER_NEAREST = 0,
    ZSDK_FILTER_LINEAR  = 1
} zsdk_tex_filter_t;

typedef enum zsdk_tex_wrap_t {
    ZSDK_WRAP_CLAMP_TO_EDGE   = 0,
    ZSDK_WRAP_REPEAT          = 1,
    ZSDK_WRAP_MIRRORED_REPEAT = 2
} zsdk_tex_wrap_t;

typedef enum zsdk_paletted_format_t {
    ZSDK_PAL4_RGB8    = 0,
    ZSDK_PAL4_RGBA8   = 1,
    ZSDK_PAL4_RGB565  = 2,
    ZSDK_PAL4_RGBA4   = 3,
    ZSDK_PAL4_RGB5_A1 = 4,
    ZSDK_PAL8_RGB8    = 5,
    ZSDK_PAL8_RGBA8   = 6,
    ZSDK_PAL8_RGB565  = 7,
    ZSDK_PAL8_RGBA4   = 8,
    ZSDK_PAL8_RGB5_A1 = 9
} zsdk_paletted_format_t;

typedef struct zsdk_gl_config_t {
    uint8_t red_bits;
    uint8_t green_bits;
    uint8_t blue_bits;
    uint8_t alpha_bits;
    uint8_t depth_bits;
    uint8_t stencil_bits;
    uint8_t swap_interval;
} zsdk_gl_config_t;

/* GLContext */
ZSDK_C_API zsdk_gl_context_t* zsdk_gl_create(void);
ZSDK_C_API void               zsdk_gl_destroy(zsdk_gl_context_t* ctx);
ZSDK_C_API zsdk_result_t      zsdk_gl_init(zsdk_gl_context_t* ctx, void* platform_ctx, const zsdk_gl_config_t* cfg);
ZSDK_C_API void               zsdk_gl_shutdown(zsdk_gl_context_t* ctx);
ZSDK_C_API zsdk_result_t      zsdk_gl_make_current(zsdk_gl_context_t* ctx);
ZSDK_C_API zsdk_result_t      zsdk_gl_swap_buffers(zsdk_gl_context_t* ctx);
/* Whole-token match against GL_EXTENSIONS (needs a current context). */
ZSDK_C_API int                zsdk_gl_has_extension(const zsdk_gl_context_t* ctx, const char* name);
ZSDK_C_API zsdk_result_t      zsdk_gl_set_swap_interval(zsdk_gl_context_t* ctx, int32_t interval);
ZSDK_C_API zsdk_result_t      zsdk_gl_set_surface_transparency(zsdk_gl_context_t* ctx, int enable, uint8_t alpha);
ZSDK_C_API zsdk_result_t      zsdk_gl_set_surface_color_key(zsdk_gl_context_t* ctx, int enable, uint8_t r, uint8_t g, uint8_t b);
ZSDK_C_API zsdk_result_t      zsdk_gl_set_surface_overlay(zsdk_gl_context_t* ctx, int enable);
ZSDK_C_API int32_t            zsdk_gl_get_width(const zsdk_gl_context_t* ctx);
ZSDK_C_API int32_t            zsdk_gl_get_height(const zsdk_gl_context_t* ctx);

/* Texture */
ZSDK_C_API zsdk_texture_t* zsdk_texture_create(void);
ZSDK_C_API void            zsdk_texture_destroy(zsdk_texture_t* tex);
ZSDK_C_API zsdk_result_t   zsdk_texture_init_2d(zsdk_texture_t* tex, uint16_t width, uint16_t height,
                                                zsdk_tex_format_t fmt, const void* pixels, zsdk_tex_filter_t filter);
ZSDK_C_API zsdk_result_t   zsdk_texture_create_from_atitc(zsdk_texture_t* tex, const void* file_bytes,
                                                          uint32_t file_size_bytes, zsdk_tex_filter_t filter);
ZSDK_C_API zsdk_result_t   zsdk_texture_create_from_paletted(zsdk_texture_t* tex, uint16_t width, uint16_t height,
                                                             zsdk_paletted_format_t fmt, uint32_t image_size_bytes,
                                                             const void* data, zsdk_tex_filter_t filter);
ZSDK_C_API zsdk_result_t   zsdk_texture_update_sub_image(zsdk_texture_t* tex, uint16_t x, uint16_t y,
                                                         uint16_t width, uint16_t height, const void* pixels);
ZSDK_C_API zsdk_result_t   zsdk_texture_set_wrap(zsdk_texture_t* tex, zsdk_tex_wrap_t wrap_s, zsdk_tex_wrap_t wrap_t);
ZSDK_C_API void            zsdk_texture_bind(const zsdk_texture_t* tex, uint8_t unit);
ZSDK_C_API void            zsdk_texture_release(zsdk_texture_t* tex);
ZSDK_C_API int             zsdk_texture_is_valid(const zsdk_texture_t* tex);
ZSDK_C_API uint16_t        zsdk_texture_get_width(const zsdk_texture_t* tex);
ZSDK_C_API uint16_t        zsdk_texture_get_height(const zsdk_texture_t* tex);
ZSDK_C_API uint32_t        zsdk_texture_get_gl_id(const zsdk_texture_t* tex);

/* MeshBuffer */
ZSDK_C_API zsdk_mesh_buffer_t* zsdk_mesh_create(void);
ZSDK_C_API void                zsdk_mesh_destroy(zsdk_mesh_buffer_t* buf);
ZSDK_C_API zsdk_result_t       zsdk_mesh_init(zsdk_mesh_buffer_t* buf, int is_index_buffer, int is_dynamic,
                                              uint32_t size_bytes, const void* data);
ZSDK_C_API zsdk_result_t       zsdk_mesh_update(zsdk_mesh_buffer_t* buf, uint32_t offset_bytes,
                                                uint32_t size_bytes, const void* data);
ZSDK_C_API void                zsdk_mesh_release(zsdk_mesh_buffer_t* buf);
ZSDK_C_API int                 zsdk_mesh_is_valid(const zsdk_mesh_buffer_t* buf);

/* Renderer */
ZSDK_C_API void zsdk_render_reset_state_cache(void);
ZSDK_C_API void zsdk_render_set_viewport(int32_t x, int32_t y, int32_t width, int32_t height);
ZSDK_C_API void zsdk_render_set_scissor(int enabled, int32_t x, int32_t y, int32_t width, int32_t height);
ZSDK_C_API void zsdk_render_clear(uint8_t r, uint8_t g, uint8_t b, uint8_t a, int clear_depth, int clear_stencil);
ZSDK_C_API void zsdk_render_set_blend_mode(zsdk_blend_mode_t mode);
ZSDK_C_API void zsdk_render_set_depth_test(int enabled);
ZSDK_C_API void zsdk_render_set_cull_face(int enabled);
ZSDK_C_API void zsdk_render_set_ortho(float left, float right, float bottom, float top, float near_z, float far_z);
ZSDK_C_API void zsdk_render_set_perspective(float fov_y_deg, float aspect, float near_z, float far_z);
ZSDK_C_API void zsdk_render_reset_modelview(void);
ZSDK_C_API void zsdk_render_look_at(float eye_x, float eye_y, float eye_z,
                                    float target_x, float target_y, float target_z,
                                    float up_x, float up_y, float up_z);
ZSDK_C_API void zsdk_render_push_matrix(void);
ZSDK_C_API void zsdk_render_pop_matrix(void);
ZSDK_C_API void zsdk_render_translate(float x, float y, float z);
ZSDK_C_API void zsdk_render_rotate(float angle_deg, float x, float y, float z);
ZSDK_C_API void zsdk_render_scale(float x, float y, float z);
ZSDK_C_API void zsdk_render_set_color(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API void zsdk_render_bind_raw_vertex_arrays(const void* positions, uint8_t pos_components,
                                                   const void* normals, const void* colors,
                                                   const void* tex_coords, int32_t stride_bytes);
ZSDK_C_API void zsdk_render_unbind_vertex_attributes(void);
ZSDK_C_API void zsdk_render_draw_arrays(zsdk_primitive_type_t type, int32_t first_vertex, int32_t vertex_count);
ZSDK_C_API void zsdk_render_draw_elements_u16(zsdk_primitive_type_t type, int32_t index_count, const uint16_t* indices);
ZSDK_C_API void zsdk_render_begin_2d(int32_t viewport_width, int32_t viewport_height);
ZSDK_C_API void zsdk_render_begin_2d_virtual(float virtual_width, float virtual_height, int32_t real_width, int32_t real_height);
ZSDK_C_API void zsdk_render_end_2d(void);
ZSDK_C_API void zsdk_render_draw_rect_2d(float x, float y, float width, float height,
                                         uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API void zsdk_render_draw_text_2d(float x, float y, float scale, const char* text,
                                         uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API void zsdk_render_draw_textured_quad_2d(const zsdk_texture_t* tex, float x, float y, float width, float height,
                                                  float u0, float v0, float u1, float v1,
                                                  uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API void zsdk_render_draw_texture_oes(const zsdk_texture_t* tex, int32_t src_x, int32_t src_y,
                                             int32_t src_w, int32_t src_h, float dst_x, float dst_y,
                                             float dst_z, float dst_w, float dst_h);
ZSDK_C_API void zsdk_render_set_fog(int enabled);
ZSDK_C_API void zsdk_render_configure_fog(uint8_t mode, uint8_t r, uint8_t g, uint8_t b, uint8_t a,
                                          float start_z, float end_z, float density);
ZSDK_C_API void zsdk_render_set_lighting(int enabled);
ZSDK_C_API void zsdk_render_configure_light(uint8_t light_index, float x, float y, float z,
                                            uint8_t ar, uint8_t ag, uint8_t ab, uint8_t aa,
                                            uint8_t dr, uint8_t dg, uint8_t db, uint8_t da,
                                            uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa);
ZSDK_C_API void zsdk_render_set_alpha_test(int enabled, uint8_t compare_func, float ref_val);
ZSDK_C_API void zsdk_render_set_stencil_test(int enabled);
ZSDK_C_API void zsdk_render_set_color_mask(int r, int g, int b, int a);
ZSDK_C_API void zsdk_render_draw_blob_shadow(float x, float y, float z, float radius,
                                             uint8_t r, uint8_t g, uint8_t b, uint8_t a);

/* SpriteBatch2D */
ZSDK_C_API zsdk_sprite_batch_t* zsdk_batch_create(void);
ZSDK_C_API void                 zsdk_batch_destroy(zsdk_sprite_batch_t* batch);
ZSDK_C_API zsdk_result_t        zsdk_batch_init(zsdk_sprite_batch_t* batch, uint16_t max_sprites);
ZSDK_C_API void                 zsdk_batch_shutdown(zsdk_sprite_batch_t* batch);
ZSDK_C_API void                 zsdk_batch_begin(zsdk_sprite_batch_t* batch, int32_t viewport_w, int32_t viewport_h);
ZSDK_C_API void                 zsdk_batch_begin_virtual(zsdk_sprite_batch_t* batch, float vw, float vh, int32_t rw, int32_t rh);
ZSDK_C_API void                 zsdk_batch_end(zsdk_sprite_batch_t* batch);
ZSDK_C_API void                 zsdk_batch_flush(zsdk_sprite_batch_t* batch);
ZSDK_C_API void                 zsdk_batch_draw_rect(zsdk_sprite_batch_t* batch, float x, float y, float w, float h,
                                                     uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API void                 zsdk_batch_draw_quad(zsdk_sprite_batch_t* batch, const zsdk_texture_t* tex,
                                                     float x, float y, float w, float h,
                                                     float u0, float v0, float u1, float v1,
                                                     uint8_t r, uint8_t g, uint8_t b, uint8_t a);

/* Frustum */
ZSDK_C_API zsdk_frustum_t* zsdk_frustum_create(void);
ZSDK_C_API void            zsdk_frustum_destroy(zsdk_frustum_t* frustum);
ZSDK_C_API void            zsdk_frustum_extract_camera(zsdk_frustum_t* frustum,
                                                       float ex, float ey, float ez,
                                                       float tx, float ty, float tz,
                                                       float ux, float uy, float uz,
                                                       float fov_y_deg, float aspect, float near_z, float far_z);
ZSDK_C_API int             zsdk_frustum_test_sphere(const zsdk_frustum_t* frustum, float cx, float cy, float cz, float radius);
ZSDK_C_API int             zsdk_frustum_test_aabb(const zsdk_frustum_t* frustum,
                                                  float min_x, float min_y, float min_z,
                                                  float max_x, float max_y, float max_z);
ZSDK_C_API void            zsdk_frustum_extract_view_proj(zsdk_frustum_t* frustum, const float* vp16);

/* Extended GLContext / Texture / Mesh / Renderer / SpriteBatch2D */
ZSDK_C_API int32_t         zsdk_gl_get_render_width(const zsdk_gl_context_t* ctx);
ZSDK_C_API int32_t         zsdk_gl_get_render_height(const zsdk_gl_context_t* ctx);
ZSDK_C_API zsdk_result_t   zsdk_gl_set_render_resolution(zsdk_gl_context_t* ctx, int32_t w, int32_t h);
ZSDK_C_API zsdk_result_t   zsdk_gl_get_power_level(const zsdk_gl_context_t* ctx, int32_t* out_level);
ZSDK_C_API zsdk_result_t   zsdk_gl_enable_surface_scale(zsdk_gl_context_t* ctx, int enabled);
ZSDK_C_API zsdk_result_t   zsdk_gl_set_surface_rotate(zsdk_gl_context_t* ctx, int rot90, int h_mirror, int v_mirror, int enabled);
ZSDK_C_API uint32_t        zsdk_texture_get_vram_bytes(const zsdk_texture_t* tex);
ZSDK_C_API uint32_t        zsdk_mesh_get_size_bytes(const zsdk_mesh_buffer_t* buf);
ZSDK_C_API void            zsdk_render_set_front_face(int clockwise);
ZSDK_C_API void            zsdk_render_set_depth_func(uint8_t func);
ZSDK_C_API void            zsdk_render_set_depth_mask(int write_enabled);
ZSDK_C_API void            zsdk_render_set_dither(int enabled);
ZSDK_C_API void            zsdk_render_set_shade_model(uint8_t model);
ZSDK_C_API void            zsdk_render_set_line_width(float width);
ZSDK_C_API void            zsdk_render_set_point_size(float size);
ZSDK_C_API void            zsdk_render_set_light_enabled(uint8_t index, int enabled);
ZSDK_C_API void            zsdk_render_set_global_ambient(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API void            zsdk_render_set_material(uint8_t ar, uint8_t ag, uint8_t ab, uint8_t aa,
                                                    uint8_t dr, uint8_t dg, uint8_t db, uint8_t da,
                                                    uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa, float shininess);
ZSDK_C_API void            zsdk_render_set_polygon_offset(int enabled, float factor, float units);
ZSDK_C_API void            zsdk_render_set_texture_2d(int enabled);
ZSDK_C_API void            zsdk_render_set_active_texture_unit(uint8_t unit);
ZSDK_C_API void            zsdk_render_set_normalize_normals(int enabled);
ZSDK_C_API void            zsdk_render_load_matrix(const float* mat16);
ZSDK_C_API void            zsdk_render_mult_matrix(const float* mat16);
ZSDK_C_API void            zsdk_render_set_frustum(float left, float right, float bottom, float top, float near_z, float far_z);
ZSDK_C_API void            zsdk_batch_draw_rotated(zsdk_sprite_batch_t* batch, const zsdk_texture_t* tex,
                                                   float cx, float cy, float w, float h, float angle_rad,
                                                   float u0, float v0, float u1, float v1,
                                                   uint8_t r, uint8_t g, uint8_t b, uint8_t a);
ZSDK_C_API zsdk_result_t   zsdk_gl_set_surface_scale(zsdk_gl_context_t* ctx, int32_t sx, int32_t sy, int32_t sw, int32_t sh,
                                                     int32_t dx, int32_t dy, int32_t dw, int32_t dh, int enable);
ZSDK_C_API zsdk_result_t   zsdk_texture_create_compressed(zsdk_texture_t* tex, uint16_t w, uint16_t h, uint32_t gl_internal_fmt,
                                                          uint32_t image_size, const void* data, zsdk_tex_filter_t filter);
ZSDK_C_API zsdk_result_t   zsdk_texture_copy_from_framebuffer(zsdk_texture_t* tex, int32_t x, int32_t y, uint16_t w, uint16_t h, zsdk_tex_filter_t filter);
ZSDK_C_API zsdk_result_t   zsdk_texture_read_framebuffer(int32_t x, int32_t y, uint16_t w, uint16_t h, zsdk_tex_format_t fmt, void* out_pixels);
ZSDK_C_API void            zsdk_mesh_unbind(int is_index_buffer);
ZSDK_C_API void            zsdk_render_set_perspective_correction_fast(int fast);
ZSDK_C_API void            zsdk_render_set_stencil_func(uint8_t func, int32_t ref_val, uint32_t mask);
ZSDK_C_API void            zsdk_render_set_stencil_op(uint8_t fail, uint8_t zfail, uint8_t zpass);
ZSDK_C_API void            zsdk_render_set_clip_plane(uint8_t index, int enabled, float a, float b, float c, float d);
ZSDK_C_API void            zsdk_render_set_texture_env_mode(uint8_t mode);
ZSDK_C_API void            zsdk_render_reset_texture_matrix(void);
ZSDK_C_API void            zsdk_render_translate_texture(float u, float v);
ZSDK_C_API void            zsdk_render_scale_texture(float su, float sv);
ZSDK_C_API void            zsdk_render_set_point_sprites(int enabled);
ZSDK_C_API void            zsdk_render_set_matrix_palette(int enabled);
ZSDK_C_API void            zsdk_render_get_safe_area(int32_t vw, int32_t vh, int32_t margin_px,
                                                     int32_t* out_x, int32_t* out_y, int32_t* out_w, int32_t* out_h);
ZSDK_C_API void            zsdk_render_draw_billboard_3d(const zsdk_texture_t* tex,
                                                         float wx, float wy, float wz, float w, float h,
                                                         float rx, float ry, float rz, float ux, float uy, float uz,
                                                         float u0, float v0, float u1, float v1,
                                                         uint8_t r, uint8_t g, uint8_t b, uint8_t a);

ZSDK_C_EXTERN_END

#endif /* ZSDK_C_GRAPHICS_H */
