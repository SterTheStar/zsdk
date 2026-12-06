use core::ffi::{c_char, c_int, c_void};
use crate::types::zsdk_result_t;

#[repr(C)] pub struct zsdk_gl_context_t   { _private: [u8; 0] }
#[repr(C)] pub struct zsdk_texture_t      { _private: [u8; 0] }
#[repr(C)] pub struct zsdk_mesh_buffer_t  { _private: [u8; 0] }
#[repr(C)] pub struct zsdk_sprite_batch_t { _private: [u8; 0] }
#[repr(C)] pub struct zsdk_frustum_t      { _private: [u8; 0] }

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkBlendMode {
    Opaque   = 0,
    Alpha    = 1,
    Additive = 2,
}
pub type zsdk_blend_mode_t = ZsdkBlendMode;

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkPrimitiveType {
    Triangles     = 0,
    TriangleStrip = 1,
    Lines         = 2,
    Points        = 3,
}
pub type zsdk_primitive_type_t = ZsdkPrimitiveType;

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkTexFormat {
    Alpha8   = 0,
    Rgb565   = 1,
    Rgba4444 = 2,
    Rgba5551 = 3,
    Rgb888   = 4,
    Rgba8888 = 5,
}
pub type zsdk_tex_format_t = ZsdkTexFormat;

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkTexFilter {
    Nearest = 0,
    Linear  = 1,
}
pub type zsdk_tex_filter_t = ZsdkTexFilter;

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkTexWrap {
    ClampToEdge    = 0,
    Repeat         = 1,
    MirroredRepeat = 2,
}
pub type zsdk_tex_wrap_t = ZsdkTexWrap;

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkPalettedFormat {
    Pal4Rgb8   = 0,
    Pal4Rgba8  = 1,
    Pal4Rgb565 = 2,
    Pal4Rgba4  = 3,
    Pal4Rgb5A1 = 4,
    Pal8Rgb8   = 5,
    Pal8Rgba8  = 6,
    Pal8Rgb565 = 7,
    Pal8Rgba4  = 8,
    Pal8Rgb5A1 = 9,
}
pub type zsdk_paletted_format_t = ZsdkPalettedFormat;

#[repr(C)]
#[derive(Copy, Clone, Debug)]
pub struct zsdk_gl_config_t {
    pub red_bits:      u8,
    pub green_bits:    u8,
    pub blue_bits:     u8,
    pub alpha_bits:    u8,
    pub depth_bits:    u8,
    pub stencil_bits:  u8,
    pub swap_interval: u8,
}

extern "C" {
    pub fn zsdk_gl_create() -> *mut zsdk_gl_context_t;
    pub fn zsdk_gl_destroy(ctx: *mut zsdk_gl_context_t);
    pub fn zsdk_gl_init(ctx: *mut zsdk_gl_context_t, platform_ctx: *mut c_void, cfg: *const zsdk_gl_config_t) -> zsdk_result_t;
    pub fn zsdk_gl_shutdown(ctx: *mut zsdk_gl_context_t);
    pub fn zsdk_gl_make_current(ctx: *mut zsdk_gl_context_t) -> zsdk_result_t;
    pub fn zsdk_gl_swap_buffers(ctx: *mut zsdk_gl_context_t) -> zsdk_result_t;
    pub fn zsdk_gl_has_extension(ctx: *const zsdk_gl_context_t, name: *const c_char) -> c_int;
    pub fn zsdk_gl_set_swap_interval(ctx: *mut zsdk_gl_context_t, interval: i32) -> zsdk_result_t;
    pub fn zsdk_gl_set_surface_transparency(ctx: *mut zsdk_gl_context_t, enable: c_int, alpha: u8) -> zsdk_result_t;
    pub fn zsdk_gl_set_surface_color_key(ctx: *mut zsdk_gl_context_t, enable: c_int, r: u8, g: u8, b: u8) -> zsdk_result_t;
    pub fn zsdk_gl_set_surface_overlay(ctx: *mut zsdk_gl_context_t, enable: c_int) -> zsdk_result_t;
    pub fn zsdk_gl_get_width(ctx: *const zsdk_gl_context_t) -> i32;
    pub fn zsdk_gl_get_height(ctx: *const zsdk_gl_context_t) -> i32;

    pub fn zsdk_texture_create() -> *mut zsdk_texture_t;
    pub fn zsdk_texture_destroy(tex: *mut zsdk_texture_t);
    pub fn zsdk_texture_init_2d(tex: *mut zsdk_texture_t, width: u16, height: u16, fmt: zsdk_tex_format_t, pixels: *const c_void, filter: zsdk_tex_filter_t) -> zsdk_result_t;
    pub fn zsdk_texture_create_from_atitc(tex: *mut zsdk_texture_t, file_bytes: *const c_void, file_size_bytes: u32, filter: zsdk_tex_filter_t) -> zsdk_result_t;
    pub fn zsdk_texture_create_from_paletted(tex: *mut zsdk_texture_t, width: u16, height: u16, fmt: zsdk_paletted_format_t, image_size_bytes: u32, data: *const c_void, filter: zsdk_tex_filter_t) -> zsdk_result_t;
    pub fn zsdk_texture_update_sub_image(tex: *mut zsdk_texture_t, x: u16, y: u16, width: u16, height: u16, pixels: *const c_void) -> zsdk_result_t;
    pub fn zsdk_texture_set_wrap(tex: *mut zsdk_texture_t, wrap_s: zsdk_tex_wrap_t, wrap_t: zsdk_tex_wrap_t) -> zsdk_result_t;
    pub fn zsdk_texture_bind(tex: *const zsdk_texture_t, unit: u8);
    pub fn zsdk_texture_release(tex: *mut zsdk_texture_t);
    pub fn zsdk_texture_is_valid(tex: *const zsdk_texture_t) -> c_int;
    pub fn zsdk_texture_get_width(tex: *const zsdk_texture_t) -> u16;
    pub fn zsdk_texture_get_height(tex: *const zsdk_texture_t) -> u16;
    pub fn zsdk_texture_get_gl_id(tex: *const zsdk_texture_t) -> u32;

    pub fn zsdk_mesh_create() -> *mut zsdk_mesh_buffer_t;
    pub fn zsdk_mesh_destroy(buf: *mut zsdk_mesh_buffer_t);
    pub fn zsdk_mesh_init(buf: *mut zsdk_mesh_buffer_t, is_index_buffer: c_int, is_dynamic: c_int, size_bytes: u32, data: *const c_void) -> zsdk_result_t;
    pub fn zsdk_mesh_update(buf: *mut zsdk_mesh_buffer_t, offset_bytes: u32, size_bytes: u32, data: *const c_void) -> zsdk_result_t;
    pub fn zsdk_mesh_release(buf: *mut zsdk_mesh_buffer_t);
    pub fn zsdk_mesh_is_valid(buf: *const zsdk_mesh_buffer_t) -> c_int;

    pub fn zsdk_render_reset_state_cache();
    pub fn zsdk_render_set_viewport(x: i32, y: i32, width: i32, height: i32);
    pub fn zsdk_render_set_scissor(enabled: c_int, x: i32, y: i32, width: i32, height: i32);
    pub fn zsdk_render_clear(r: u8, g: u8, b: u8, a: u8, clear_depth: c_int, clear_stencil: c_int);
    pub fn zsdk_render_set_blend_mode(mode: zsdk_blend_mode_t);
    pub fn zsdk_render_set_depth_test(enabled: c_int);
    pub fn zsdk_render_set_cull_face(enabled: c_int);
    pub fn zsdk_render_set_ortho(left: f32, right: f32, bottom: f32, top: f32, near_z: f32, far_z: f32);
    pub fn zsdk_render_set_perspective(fov_y_deg: f32, aspect: f32, near_z: f32, far_z: f32);
    pub fn zsdk_render_reset_modelview();
    pub fn zsdk_render_look_at(eye_x: f32, eye_y: f32, eye_z: f32, target_x: f32, target_y: f32, target_z: f32, up_x: f32, up_y: f32, up_z: f32);
    pub fn zsdk_render_push_matrix();
    pub fn zsdk_render_pop_matrix();
    pub fn zsdk_render_translate(x: f32, y: f32, z: f32);
    pub fn zsdk_render_rotate(angle_deg: f32, x: f32, y: f32, z: f32);
    pub fn zsdk_render_scale(x: f32, y: f32, z: f32);
    pub fn zsdk_render_set_color(r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_render_bind_raw_vertex_arrays(positions: *const c_void, pos_components: u8, normals: *const c_void, colors: *const c_void, tex_coords: *const c_void, stride_bytes: i32);
    pub fn zsdk_render_unbind_vertex_attributes();
    pub fn zsdk_render_draw_arrays(type_: zsdk_primitive_type_t, first_vertex: i32, vertex_count: i32);
    pub fn zsdk_render_draw_elements_u16(type_: zsdk_primitive_type_t, index_count: i32, indices: *const u16);
    pub fn zsdk_render_begin_2d(viewport_width: i32, viewport_height: i32);
    pub fn zsdk_render_begin_2d_virtual(virtual_width: f32, virtual_height: f32, real_width: i32, real_height: i32);
    pub fn zsdk_render_end_2d();
    pub fn zsdk_render_draw_rect_2d(x: f32, y: f32, width: f32, height: f32, r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_render_draw_text_2d(x: f32, y: f32, scale: f32, text: *const c_char, r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_render_draw_textured_quad_2d(tex: *const zsdk_texture_t, x: f32, y: f32, width: f32, height: f32, u0: f32, v0: f32, u1: f32, v1: f32, r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_render_draw_texture_oes(tex: *const zsdk_texture_t, src_x: i32, src_y: i32, src_w: i32, src_h: i32, dst_x: f32, dst_y: f32, dst_z: f32, dst_w: f32, dst_h: f32);
    pub fn zsdk_render_set_fog(enabled: c_int);
    pub fn zsdk_render_configure_fog(mode: u8, r: u8, g: u8, b: u8, a: u8, start_z: f32, end_z: f32, density: f32);
    pub fn zsdk_render_set_lighting(enabled: c_int);
    pub fn zsdk_render_configure_light(light_index: u8, x: f32, y: f32, z: f32, ar: u8, ag: u8, ab: u8, aa: u8, dr: u8, dg: u8, db: u8, da: u8, sr: u8, sg: u8, sb: u8, sa: u8);
    pub fn zsdk_render_set_alpha_test(enabled: c_int, compare_func: u8, ref_val: f32);
    pub fn zsdk_render_set_stencil_test(enabled: c_int);
    pub fn zsdk_render_set_color_mask(r: c_int, g: c_int, b: c_int, a: c_int);
    pub fn zsdk_render_draw_blob_shadow(x: f32, y: f32, z: f32, radius: f32, r: u8, g: u8, b: u8, a: u8);

    pub fn zsdk_batch_create() -> *mut zsdk_sprite_batch_t;
    pub fn zsdk_batch_destroy(batch: *mut zsdk_sprite_batch_t);
    pub fn zsdk_batch_init(batch: *mut zsdk_sprite_batch_t, max_sprites: u16) -> zsdk_result_t;
    pub fn zsdk_batch_shutdown(batch: *mut zsdk_sprite_batch_t);
    pub fn zsdk_batch_begin(batch: *mut zsdk_sprite_batch_t, viewport_w: i32, viewport_h: i32);
    pub fn zsdk_batch_begin_virtual(batch: *mut zsdk_sprite_batch_t, vw: f32, vh: f32, rw: i32, rh: i32);
    pub fn zsdk_batch_end(batch: *mut zsdk_sprite_batch_t);
    pub fn zsdk_batch_flush(batch: *mut zsdk_sprite_batch_t);
    pub fn zsdk_batch_draw_rect(batch: *mut zsdk_sprite_batch_t, x: f32, y: f32, w: f32, h: f32, r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_batch_draw_quad(batch: *mut zsdk_sprite_batch_t, tex: *const zsdk_texture_t, x: f32, y: f32, w: f32, h: f32, u0: f32, v0: f32, u1: f32, v1: f32, r: u8, g: u8, b: u8, a: u8);

    pub fn zsdk_frustum_create() -> *mut zsdk_frustum_t;
    pub fn zsdk_frustum_destroy(frustum: *mut zsdk_frustum_t);
    pub fn zsdk_frustum_extract_camera(frustum: *mut zsdk_frustum_t, ex: f32, ey: f32, ez: f32, tx: f32, ty: f32, tz: f32, ux: f32, uy: f32, uz: f32, fov_y_deg: f32, aspect: f32, near_z: f32, far_z: f32);
    pub fn zsdk_frustum_test_sphere(frustum: *const zsdk_frustum_t, cx: f32, cy: f32, cz: f32, radius: f32) -> c_int;
    pub fn zsdk_frustum_test_aabb(frustum: *const zsdk_frustum_t, min_x: f32, min_y: f32, min_z: f32, max_x: f32, max_y: f32, max_z: f32) -> c_int;
    pub fn zsdk_frustum_extract_view_proj(frustum: *mut zsdk_frustum_t, vp16: *const f32);

    pub fn zsdk_gl_get_render_width(ctx: *const zsdk_gl_context_t) -> i32;
    pub fn zsdk_gl_get_render_height(ctx: *const zsdk_gl_context_t) -> i32;
    pub fn zsdk_gl_set_render_resolution(ctx: *mut zsdk_gl_context_t, w: i32, h: i32) -> zsdk_result_t;
    pub fn zsdk_gl_get_power_level(ctx: *const zsdk_gl_context_t, out_level: *mut i32) -> zsdk_result_t;
    pub fn zsdk_gl_enable_surface_scale(ctx: *mut zsdk_gl_context_t, enabled: c_int) -> zsdk_result_t;
    pub fn zsdk_gl_set_surface_rotate(ctx: *mut zsdk_gl_context_t, rot90: c_int, h_mirror: c_int, v_mirror: c_int, enabled: c_int) -> zsdk_result_t;
    pub fn zsdk_texture_get_vram_bytes(tex: *const zsdk_texture_t) -> u32;
    pub fn zsdk_mesh_get_size_bytes(buf: *const zsdk_mesh_buffer_t) -> u32;
    pub fn zsdk_render_set_front_face(clockwise: c_int);
    pub fn zsdk_render_set_depth_func(func: u8);
    pub fn zsdk_render_set_depth_mask(write_enabled: c_int);
    pub fn zsdk_render_set_dither(enabled: c_int);
    pub fn zsdk_render_set_shade_model(model: u8);
    pub fn zsdk_render_set_line_width(width: f32);
    pub fn zsdk_render_set_point_size(size: f32);
    pub fn zsdk_render_set_light_enabled(index: u8, enabled: c_int);
    pub fn zsdk_render_set_global_ambient(r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_render_set_material(ar: u8, ag: u8, ab: u8, aa: u8, dr: u8, dg: u8, db: u8, da: u8, sr: u8, sg: u8, sb: u8, sa: u8, shininess: f32);
    pub fn zsdk_render_set_polygon_offset(enabled: c_int, factor: f32, units: f32);
    pub fn zsdk_render_set_texture_2d(enabled: c_int);
    pub fn zsdk_render_set_active_texture_unit(unit: u8);
    pub fn zsdk_render_set_normalize_normals(enabled: c_int);
    pub fn zsdk_render_load_matrix(mat16: *const f32);
    pub fn zsdk_render_mult_matrix(mat16: *const f32);
    pub fn zsdk_render_set_frustum(left: f32, right: f32, bottom: f32, top: f32, near_z: f32, far_z: f32);
    pub fn zsdk_batch_draw_rotated(batch: *mut zsdk_sprite_batch_t, tex: *const zsdk_texture_t, cx: f32, cy: f32, w: f32, h: f32, angle_rad: f32, u0: f32, v0: f32, u1: f32, v1: f32, r: u8, g: u8, b: u8, a: u8);
    pub fn zsdk_gl_set_surface_scale(ctx: *mut zsdk_gl_context_t, sx: i32, sy: i32, sw: i32, sh: i32, dx: i32, dy: i32, dw: i32, dh: i32, enable: c_int) -> zsdk_result_t;
    pub fn zsdk_texture_create_compressed(tex: *mut zsdk_texture_t, w: u16, h: u16, gl_internal_fmt: u32, image_size: u32, data: *const c_void, filter: zsdk_tex_filter_t) -> zsdk_result_t;
    pub fn zsdk_texture_copy_from_framebuffer(tex: *mut zsdk_texture_t, x: i32, y: i32, w: u16, h: u16, filter: zsdk_tex_filter_t) -> zsdk_result_t;
    pub fn zsdk_texture_read_framebuffer(x: i32, y: i32, w: u16, h: u16, fmt: zsdk_tex_format_t, out_pixels: *mut c_void) -> zsdk_result_t;
    pub fn zsdk_mesh_unbind(is_index_buffer: c_int);
    pub fn zsdk_render_set_perspective_correction_fast(fast: c_int);
    pub fn zsdk_render_set_stencil_func(func: u8, ref_val: i32, mask: u32);
    pub fn zsdk_render_set_stencil_op(fail: u8, zfail: u8, zpass: u8);
    pub fn zsdk_render_set_clip_plane(index: u8, enabled: c_int, a: f32, b: f32, c: f32, d: f32);
    pub fn zsdk_render_set_texture_env_mode(mode: u8);
    pub fn zsdk_render_reset_texture_matrix();
    pub fn zsdk_render_translate_texture(u: f32, v: f32);
    pub fn zsdk_render_scale_texture(su: f32, sv: f32);
    pub fn zsdk_render_set_point_sprites(enabled: c_int);
    pub fn zsdk_render_set_matrix_palette(enabled: c_int);
    pub fn zsdk_render_get_safe_area(vw: i32, vh: i32, margin_px: i32, out_x: *mut i32, out_y: *mut i32, out_w: *mut i32, out_h: *mut i32);
    pub fn zsdk_render_draw_billboard_3d(tex: *const zsdk_texture_t, wx: f32, wy: f32, wz: f32, w: f32, h: f32, rx: f32, ry: f32, rz: f32, ux: f32, uy: f32, uz: f32, u0: f32, v0: f32, u1: f32, v1: f32, r: u8, g: u8, b: u8, a: u8);
}
