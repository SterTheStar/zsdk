use core::ffi::{c_char, c_int, c_void};
use crate::fs::zsdk_fs_t;
use crate::types::zsdk_result_t;

#[repr(C)] pub struct zsdk_zeeboid_db_t { _private: [u8; 0] }
#[repr(C)] pub struct zsdk_zeeboid_parts_t { _private: [u8; 0] }

pub const ZSDK_ZEEBOID_MAX: usize = 8;
pub const ZSDK_ZEEBOID_NICKNAME_LEN: usize = 24;
pub const ZSDK_ZEEBOID_PATH_LEN: usize = 64;
pub const ZSDK_ZEEBOID_HEAD_MAX_VERTS: usize = 1024;
pub const ZSDK_ZEEBOID_HEAD_MAX_IDX: usize = 4096;
pub const ZSDK_ZEEBOID_TEXTURE_SIDE: usize = 256;
pub const ZSDK_ZEEBOID_ANIM_IDLE: u32 = 0;

#[repr(u32)]
#[derive(Copy, Clone, Debug, Eq, PartialEq)]
pub enum ZsdkZeeboidPart {
    Head     = 0,
    Nose     = 1,
    Hair     = 2,
    Beard    = 3,
    Mustache = 4,
    Glasses  = 5,
    Count    = 6,
}
pub type zsdk_zeeboid_part_kind_t = ZsdkZeeboidPart;

#[repr(C)]
#[derive(Copy, Clone, Debug, Default, Eq, PartialEq)]
pub struct zsdk_zeeboid_desc_t {
    pub female: u8,
    pub head: u8,
    pub skin: u8,
    pub hair: u8,
    pub hair_color: u8,
    pub eyes: u8,
    pub eye_color: u8,
    pub brows: u8,
    pub brow_color: u8,
    pub mouth: u8,
    pub nose: u8,
    pub uniform: u8,
}

#[repr(C)]
#[derive(Copy, Clone, Debug, Default)]
pub struct zsdk_zeeboid_head_pose_t {
    pub pos: [f32; 3],
    pub quat: [f32; 4],
}

#[repr(C)]
#[derive(Copy, Clone, Debug)]
pub struct zsdk_zeeboid_entry_t {
    pub slot: u8,
    pub folder: u8,
    pub uniform_id: u8,
    pub female: u8,
    pub lid: i32,
    pub nickname: [u8; ZSDK_ZEEBOID_NICKNAME_LEN],
}

#[repr(C)]
#[derive(Copy, Clone, Debug, Default)]
pub struct zsdk_zeeboid_vertex_t {
    pub x: f32,
    pub y: f32,
    pub z: f32,
    pub u: f32,
    pub v: f32,
}

extern "C" {
    pub fn zsdk_zeeboid_db_create() -> *mut zsdk_zeeboid_db_t;
    pub fn zsdk_zeeboid_db_destroy(db: *mut zsdk_zeeboid_db_t);
    pub fn zsdk_zeeboid_db_load(db: *mut zsdk_zeeboid_db_t, fs: *mut zsdk_fs_t) -> zsdk_result_t;
    pub fn zsdk_zeeboid_db_load_from(db: *mut zsdk_zeeboid_db_t, fs: *mut zsdk_fs_t, base_dir: *const c_char) -> zsdk_result_t;
    pub fn zsdk_zeeboid_db_count(db: *const zsdk_zeeboid_db_t) -> u32;
    pub fn zsdk_zeeboid_db_get(db: *const zsdk_zeeboid_db_t, index: u32, out_entry: *mut zsdk_zeeboid_entry_t) -> zsdk_result_t;
    pub fn zsdk_zeeboid_db_path(db: *const zsdk_zeeboid_db_t, index: u32, file_name: *const c_char, out_path: *mut c_char, out_size: u32) -> zsdk_result_t;

    pub fn zsdk_zeeboid_parse_head(
        data: *const c_void, size: u32,
        out_vertices: *mut zsdk_zeeboid_vertex_t, max_vertices: u32,
        out_indices: *mut u16, max_indices: u32,
        out_vertex_count: *mut u32, out_index_count: *mut u32,
    ) -> zsdk_result_t;
    pub fn zsdk_zeeboid_decode_face(
        data: *const c_void, size: u32,
        out_pixels: *mut u16, max_pixels: u32,
        out_width: *mut u32, out_height: *mut u32,
    ) -> zsdk_result_t;

    pub fn zsdk_zeeboid_parts_create() -> *mut zsdk_zeeboid_parts_t;
    pub fn zsdk_zeeboid_parts_destroy(parts: *mut zsdk_zeeboid_parts_t);
    pub fn zsdk_zeeboid_parts_load(parts: *mut zsdk_zeeboid_parts_t, fs: *mut zsdk_fs_t, dir: *const c_char) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_count(parts: *const zsdk_zeeboid_parts_t, kind: zsdk_zeeboid_part_kind_t) -> u32;
    pub fn zsdk_zeeboid_parts_unpack(
        parts: *const zsdk_zeeboid_parts_t, kind: zsdk_zeeboid_part_kind_t, index: u32,
        out_vertices: *mut zsdk_zeeboid_vertex_t, max_vertices: u32,
        out_indices: *mut u16, max_indices: u32,
        out_vertex_count: *mut u32, out_index_count: *mut u32,
    ) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_body_info(
        parts: *const zsdk_zeeboid_parts_t, female: c_int,
        out_vertex_count: *mut u32, out_index_count: *mut u32, out_anim_count: *mut u32,
    ) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_body_indices(parts: *const zsdk_zeeboid_parts_t, female: c_int, out_indices: *mut u16, max_indices: u32) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_anim_info(parts: *const zsdk_zeeboid_parts_t, female: c_int, anim: u32, out_frames: *mut u32, out_frame_ms: *mut u32) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_body_frame(
        parts: *const zsdk_zeeboid_parts_t, female: c_int, anim: u32, time_ms: u32,
        out_vertices: *mut zsdk_zeeboid_vertex_t, max_vertices: u32,
        out_pose: *mut zsdk_zeeboid_head_pose_t,
    ) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_texture(
        parts: *const zsdk_zeeboid_parts_t, fs: *mut zsdk_fs_t, name: *const c_char,
        out_pixels: *mut u16, max_pixels: u32,
        out_width: *mut u32, out_height: *mut u32,
    ) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_uniform(parts: *const zsdk_zeeboid_parts_t, fs: *mut zsdk_fs_t, uniform: u8, out_pixels: *mut u16, max_pixels: u32) -> zsdk_result_t;
    pub fn zsdk_zeeboid_parts_compose_face(
        parts: *const zsdk_zeeboid_parts_t, fs: *mut zsdk_fs_t, desc: *const zsdk_zeeboid_desc_t,
        out_pixels: *mut u16, max_pixels: u32,
    ) -> zsdk_result_t;

    pub fn zsdk_zeeboid_default_desc(out_desc: *mut zsdk_zeeboid_desc_t);
    pub fn zsdk_zeeboid_palette_color(index: u8, out_rgb: *mut u8);
    pub fn zsdk_zeeboid_skin_color(index: u8, out_rgb: *mut u8);
    pub fn zsdk_zeeboid_head_matrix(pose: *const zsdk_zeeboid_head_pose_t, out_matrix: *mut f32);
    pub fn zsdk_zeeboid_halve_rgb565(pixels: *mut u16, side: u32);
}
