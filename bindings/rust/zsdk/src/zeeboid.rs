//! The Zeeboids saved on the console by the Zeeboids app: the shared database
//! (`fs:/zeeboiddata/zeeboid.db`) and each Zeeboid's baked head
//! (`NN/head00.m3g`, `NN/head01.m3g`) and face (`NN/texture.dds`); and the
//! avatar parts extracted by `tools/zeeboid_extract.py` ([`PartLibrary`]).

use ::core::ffi::{c_char, c_void, CStr};
use zsdk_sys::*;
use crate::fs::FileSystem;
use crate::{check, Error, Result};

pub use zsdk_sys::{
    zsdk_zeeboid_vertex_t as Vertex, zsdk_zeeboid_desc_t as AvatarDesc, zsdk_zeeboid_head_pose_t as HeadPose,
    ZsdkZeeboidPart as PartKind, ZSDK_ZEEBOID_ANIM_IDLE as ANIM_IDLE, ZSDK_ZEEBOID_TEXTURE_SIDE as TEXTURE_SIDE,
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
pub fn parse_head(data: &[u8], vertices: &mut [Vertex], indices: &mut [u16]) -> Result<(usize, usize)> {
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

// ---------------------------------------------------------------------------
// Avatar parts
// ---------------------------------------------------------------------------

/// The default avatar, for when the console has no Zeeboid.
pub fn default_desc() -> AvatarDesc {
    let mut d = AvatarDesc::default();
    unsafe { zsdk_zeeboid_default_desc(&mut d) };
    d
}

/// Editor palette color (hair, eyes, brows...), RGB.
pub fn palette_color(index: u8) -> [u8; 3] {
    let mut c = [0u8; 3];
    unsafe { zsdk_zeeboid_palette_color(index, c.as_mut_ptr()) };
    c
}

/// Skin color, RGB.
pub fn skin_color(index: u8) -> [u8; 3] {
    let mut c = [0u8; 3];
    unsafe { zsdk_zeeboid_skin_color(index, c.as_mut_ptr()) };
    c
}

/// Column-major matrix of the head anchor: translate(pos) * rotate(quat).
pub fn head_matrix(pose: &HeadPose) -> [f32; 16] {
    let mut m = [0f32; 16];
    unsafe { zsdk_zeeboid_head_matrix(pose, m.as_mut_ptr()) };
    m
}

/// Halves a square RGB565 image in place (`side` x `side` -> `side/2` x `side/2`).
pub fn halve_rgb565(pixels: &mut [u16], side: u32) {
    if (side as usize) * (side as usize) <= pixels.len() {
        unsafe { zsdk_zeeboid_halve_rgb565(pixels.as_mut_ptr(), side) };
    }
}

/// The parts extracted by `tools/zeeboid_extract.py` (meshes in memory;
/// textures are read on demand from the file system passed to each call).
pub struct PartLibrary {
    raw: *mut zsdk_zeeboid_parts_t,
}

impl PartLibrary {
    /// Loads `<dir>` (default "zeeboid"); `Err(ErrNotFound)` if not extracted.
    pub fn load(fs: &mut FileSystem, dir: Option<&CStr>) -> Result<Self> {
        let raw = unsafe { zsdk_zeeboid_parts_create() };
        if raw.is_null() { return Err(Error::ErrOutOfMemory); }
        let dir = dir.map_or(::core::ptr::null(), |d| d.as_ptr());
        if let Err(e) = check(unsafe { zsdk_zeeboid_parts_load(raw, fs.as_raw(), dir) }) {
            unsafe { zsdk_zeeboid_parts_destroy(raw) };
            return Err(e);
        }
        Ok(Self { raw })
    }

    pub fn count(&self, kind: PartKind) -> u32 { unsafe { zsdk_zeeboid_parts_count(self.raw, kind) } }

    /// Unpacks part `index` of `kind`: (vertices, indices).
    pub fn unpack(&self, kind: PartKind, index: u32, vertices: &mut [Vertex], indices: &mut [u16]) -> Result<(usize, usize)> {
        let (mut nv, mut ni) = (0u32, 0u32);
        check(unsafe {
            zsdk_zeeboid_parts_unpack(
                self.raw, kind, index,
                vertices.as_mut_ptr(), vertices.len() as u32,
                indices.as_mut_ptr(), indices.len() as u32,
                &mut nv, &mut ni,
            )
        })?;
        Ok((nv as usize, ni as usize))
    }

    /// Body sizes: (vertices, indices, animations).
    pub fn body_info(&self, female: bool) -> Result<(usize, usize, usize)> {
        let (mut nv, mut ni, mut na) = (0u32, 0u32, 0u32);
        check(unsafe { zsdk_zeeboid_parts_body_info(self.raw, female as i32, &mut nv, &mut ni, &mut na) })?;
        Ok((nv as usize, ni as usize, na as usize))
    }

    pub fn body_indices(&self, female: bool, indices: &mut [u16]) -> Result<()> {
        check(unsafe { zsdk_zeeboid_parts_body_indices(self.raw, female as i32, indices.as_mut_ptr(), indices.len() as u32) })
    }

    /// (frames, milliseconds per frame) of animation `anim`.
    pub fn anim_info(&self, female: bool, anim: u32) -> Result<(u32, u32)> {
        let (mut frames, mut ms) = (0u32, 0u32);
        check(unsafe { zsdk_zeeboid_parts_anim_info(self.raw, female as i32, anim, &mut frames, &mut ms) })?;
        Ok((frames, ms))
    }

    /// Body frame shown `time_ms` into `anim` (looping) and its head pose.
    pub fn body_frame(&self, female: bool, anim: u32, time_ms: u32, vertices: &mut [Vertex]) -> Result<HeadPose> {
        let mut pose = HeadPose::default();
        check(unsafe {
            zsdk_zeeboid_parts_body_frame(self.raw, female as i32, anim, time_ms, vertices.as_mut_ptr(), vertices.len() as u32, &mut pose)
        })?;
        Ok(pose)
    }

    /// `<dir>/tex/<name>.ztx` as RGB565: (width, height).
    pub fn texture(&self, fs: &mut FileSystem, name: &CStr, pixels: &mut [u16]) -> Result<(u32, u32)> {
        let (mut w, mut h) = (0u32, 0u32);
        check(unsafe {
            zsdk_zeeboid_parts_texture(self.raw, fs.as_raw(), name.as_ptr(), pixels.as_mut_ptr(), pixels.len() as u32, &mut w, &mut h)
        })?;
        Ok((w, h))
    }

    /// Uniform texture (256x256 RGB565).
    pub fn uniform(&self, fs: &mut FileSystem, uniform: u8, pixels: &mut [u16]) -> Result<()> {
        check(unsafe { zsdk_zeeboid_parts_uniform(self.raw, fs.as_raw(), uniform, pixels.as_mut_ptr(), pixels.len() as u32) })
    }

    /// Face texture of `desc` (256x256 RGB565), for the head part.
    pub fn compose_face(&self, fs: &mut FileSystem, desc: &AvatarDesc, pixels: &mut [u16]) -> Result<()> {
        check(unsafe { zsdk_zeeboid_parts_compose_face(self.raw, fs.as_raw(), desc, pixels.as_mut_ptr(), pixels.len() as u32) })
    }
}

impl Drop for PartLibrary {
    fn drop(&mut self) {
        if !self.raw.is_null() { unsafe { zsdk_zeeboid_parts_destroy(self.raw) }; }
    }
}
