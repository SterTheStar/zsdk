use core::ffi::{c_char, c_void};
use crate::fs::zsdk_fs_t;
use crate::types::zsdk_result_t;

#[repr(C)] pub struct zsdk_zeeboid_db_t { _private: [u8; 0] }

pub const ZSDK_ZEEBOID_MAX: usize = 8;
pub const ZSDK_ZEEBOID_NICKNAME_LEN: usize = 24;
pub const ZSDK_ZEEBOID_PATH_LEN: usize = 64;
pub const ZSDK_ZEEBOID_HEAD_MAX_VERTS: usize = 1024;
pub const ZSDK_ZEEBOID_HEAD_MAX_IDX: usize = 4096;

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
pub struct zsdk_zeeboid_head_vertex_t {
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
        out_vertices: *mut zsdk_zeeboid_head_vertex_t, max_vertices: u32,
        out_indices: *mut u16, max_indices: u32,
        out_vertex_count: *mut u32, out_index_count: *mut u32,
    ) -> zsdk_result_t;
    pub fn zsdk_zeeboid_decode_face(
        data: *const c_void, size: u32,
        out_pixels: *mut u16, max_pixels: u32,
        out_width: *mut u32, out_height: *mut u32,
    ) -> zsdk_result_t;
}
