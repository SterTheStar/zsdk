//! The Zeeboids saved on the console by the Zeeboids app: the shared database
//! (`fs:/zeeboiddata/zeeboid.db`) and each Zeeboid's baked head
//! (`NN/head00.m3g`, `NN/head01.m3g`) and face (`NN/texture.dds`).

use ::core::ffi::{c_char, c_void, CStr};
use zsdk_sys::*;
use crate::fs::FileSystem;
use crate::{check, Error, Result};

pub use zsdk_sys::{
    zsdk_zeeboid_head_vertex_t as HeadVertex,
    ZSDK_ZEEBOID_HEAD_MAX_IDX as HEAD_MAX_INDICES, ZSDK_ZEEBOID_HEAD_MAX_VERTS as HEAD_MAX_VERTICES,
    ZSDK_ZEEBOID_MAX as MAX_ZEEBOIDS, ZSDK_ZEEBOID_PATH_LEN as PATH_LEN,
};

/// One Zeeboid of the console.
#[derive(Copy, Clone, Debug)]
pub struct Entry {
    /// Slot in the Zeeboids app (0..).
    pub slot: u8,
    /// NN of the folder with the baked parts.
    pub folder: u8,
    /// `zeeboid_body.uniform_id`.
    pub uniform_id: u8,
    /// `zeeboids.gender` is 0.
    pub female: bool,
    pub lid: i32,
    nickname: [u8; ZSDK_ZEEBOID_NICKNAME_LEN],
}

impl Entry {
    /// Nickname (UTF-8; "?" if invalid).
    pub fn nickname(&self) -> &str {
        let n = self.nickname.iter().position(|&c| c == 0).unwrap_or(self.nickname.len());
        ::core::str::from_utf8(&self.nickname[..n]).unwrap_or("?")
    }
}

pub struct ZeeboidDb { raw: *mut zsdk_zeeboid_db_t }

impl ZeeboidDb {
    pub fn new() -> Result<Self> {
        let raw = unsafe { zsdk_zeeboid_db_create() };
        if raw.is_null() { return Err(Error::ErrOutOfMemory); }
        Ok(Self { raw })
    }
    /// Reads the console's database; `Err(ErrNotFound)` when there is no Zeeboid.
    pub fn load(&mut self, fs: &mut FileSystem) -> Result<()> {
        check(unsafe { zsdk_zeeboid_db_load(self.raw, fs.as_raw()) })
    }
    /// Same as [`load`](Self::load), from `base_dir` (no trailing slash).
    pub fn load_from(&mut self, fs: &mut FileSystem, base_dir: &CStr) -> Result<()> {
        check(unsafe { zsdk_zeeboid_db_load_from(self.raw, fs.as_raw(), base_dir.as_ptr()) })
    }
    pub fn count(&self) -> usize { unsafe { zsdk_zeeboid_db_count(self.raw) as usize } }
    pub fn get(&self, index: usize) -> Option<Entry> {
        let mut e = zsdk_zeeboid_entry_t { slot: 0, folder: 0, uniform_id: 0, female: 0, lid: 0, nickname: [0; ZSDK_ZEEBOID_NICKNAME_LEN] };
        check(unsafe { zsdk_zeeboid_db_get(self.raw, index as u32, &mut e) }).ok()?;
        Some(Entry {
            slot: e.slot,
            folder: e.folder,
            uniform_id: e.uniform_id,
            female: e.female != 0,
            lid: e.lid,
            nickname: e.nickname,
        })
    }
    /// "<base>/NN/<file>" for entry `index`, written into `buf`.
    pub fn path<'b>(&self, index: usize, file: &CStr, buf: &'b mut [u8; PATH_LEN]) -> Option<&'b CStr> {
        check(unsafe {
            zsdk_zeeboid_db_path(self.raw, index as u32, file.as_ptr(), buf.as_mut_ptr() as *mut c_char, PATH_LEN as u32)
        }).ok()?;
        CStr::from_bytes_until_nul(&buf[..]).ok()
    }
}

impl Drop for ZeeboidDb {
    fn drop(&mut self) {
        if !self.raw.is_null() { unsafe { zsdk_zeeboid_db_destroy(self.raw); } }
    }
}

/// Reads a baked head (`head00.m3g`/`head01.m3g`): returns (vertices, indices);
/// the indices form one triangle list.
pub fn parse_head(data: &[u8], vertices: &mut [HeadVertex], indices: &mut [u16]) -> Result<(usize, usize)> {
    let (mut nv, mut ni) = (0u32, 0u32);
    check(unsafe {
        zsdk_zeeboid_parse_head(
            data.as_ptr() as *const c_void, data.len() as u32,
            vertices.as_mut_ptr(), vertices.len() as u32,
            indices.as_mut_ptr(), indices.len() as u32,
            &mut nv, &mut ni,
        )
    })?;
    Ok((nv as usize, ni as usize))
}

/// Decodes the face (`texture.dds`, RGB565) into `pixels`: returns (width, height).
pub fn decode_face(data: &[u8], pixels: &mut [u16]) -> Result<(u32, u32)> {
    let (mut w, mut h) = (0u32, 0u32);
    check(unsafe {
        zsdk_zeeboid_decode_face(
            data.as_ptr() as *const c_void, data.len() as u32,
            pixels.as_mut_ptr(), pixels.len() as u32,
            &mut w, &mut h,
        )
    })?;
    Ok((w, h))
}
