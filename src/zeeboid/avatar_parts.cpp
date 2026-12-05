/**
 * @file avatar_parts.cpp
 * @brief `.zgm`/`.zga` readers, palettes and PartLibrary (see avatar_parts.hpp).
 */

#include "zsdk/zeeboid/avatar_parts.hpp"
#include "zsdk/zeeboid/ztx.hpp"
#include "zsdk/fs/filesystem.hpp"

#include <string.h>

namespace zsdk {
namespace zeeboid {

namespace {

// Editor palettes, sampled from the app's UI swatches (center pixel).
const uint8_t kColorTable[kColors][3] = {
    { 0xf7, 0xfb, 0xf7 }, { 0xe7, 0xd3, 0x94 }, { 0xe7, 0xcf, 0xa5 }, { 0xe7, 0xd3, 0xb5 },
    { 0xce, 0x92, 0x6b }, { 0xb5, 0x92, 0x6b }, { 0x73, 0x55, 0x31 }, { 0x42, 0x34, 0x29 },
    { 0x31, 0x24, 0x18 }, { 0xa5, 0x45, 0x29 }, { 0x94, 0xb2, 0xd6 }, { 0x7b, 0xc7, 0x6b },
    { 0x21, 0x20, 0x21 }, { 0x31, 0x28, 0x18 }, { 0x73, 0x51, 0x29 }, { 0x7b, 0x6d, 0x52 },
    { 0xd6, 0xc3, 0x73 }, { 0xde, 0xd7, 0x94 }, { 0x4a, 0x4d, 0x4a }, { 0xe7, 0xe3, 0xe7 },
    { 0x4a, 0x1c, 0x08 }, { 0x8c, 0x41, 0x29 }, { 0xe7, 0x65, 0xb5 }, { 0x8c, 0xc3, 0x5a },
    { 0x21, 0x24, 0x21 }, { 0x6b, 0x6d, 0x6b }, { 0x29, 0x14, 0x00 }, { 0x73, 0x49, 0x21 },
    { 0xad, 0x8e, 0x4a }, { 0x31, 0x45, 0x8c }, { 0x39, 0x55, 0x18 }, { 0x7b, 0x20, 0x00 },
    { 0xde, 0x82, 0x00 }, { 0xf7, 0xcb, 0x00 }, { 0x6b, 0x10, 0x84 }, { 0xad, 0x00, 0x73 },
};

const uint8_t kSkinTable[kSkins][3] = {
    { 0xf7, 0xeb, 0xd6 }, { 0xde, 0xbe, 0xa5 }, { 0xc6, 0xaa, 0xa5 }, { 0xc6, 0x9a, 0x8c },
    { 0xb5, 0x8a, 0x73 }, { 0x94, 0x6d, 0x5a }, { 0x7b, 0x61, 0x42 }, { 0x42, 0x30, 0x29 },
    { 0x73, 0x69, 0x8c }, { 0xb5, 0x86, 0x9c }, { 0x63, 0x86, 0x8c }, { 0x63, 0x96, 0x63 },
};

const char* const kPartFiles[static_cast<int>(PartKind::Count)] = {
    "head.zgm", "nose.zgm", "hair.zgm", "beard.zgm", "mustache.zgm", "glasses.zgm"
};
/** Parts every avatar needs; the others are optional. */
const uint32_t kRequiredParts = 3u;

uint32_t U16(const uint8_t* b) { return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8); }
uint32_t U32(const uint8_t* b) {
    return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) |
           (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24);
}
float F32(const uint8_t* b) {
    const uint32_t bits = U32(b);
    float f;
    memcpy(&f, &bits, sizeof(f));
    return f;
}
float I16(const uint8_t* b) { return static_cast<float>(static_cast<int16_t>(static_cast<uint16_t>(U16(b)))); }
uint32_t Pad4(uint32_t n) { return (n + 3u) & ~3u; }

/** Unpacks n vertices: i16 x3 positions and i16 x2 UVs with scale + bias. */
void Unpack(uint32_t n, const uint8_t* pos, float ps, const float pb[3],
            const uint8_t* uv, float us, const float ub[2], Vertex* out) {
    for (uint32_t i = 0u; i < n; ++i) {
        const uint8_t* p = pos + i * 6u;
        const uint8_t* t = uv + i * 4u;
        out[i].x = I16(p) * ps + pb[0];
        out[i].y = I16(p + 2) * ps + pb[1];
        out[i].z = I16(p + 4) * ps + pb[2];
        out[i].u = I16(t) * us + ub[0];
        out[i].v = I16(t + 2) * us + ub[1];
    }
}

void CopyIndices(const uint8_t* src, uint32_t n, uint16_t* out) {
    for (uint32_t i = 0u; i < n; ++i) out[i] = static_cast<uint16_t>(U16(src + 2u * i));
}

/** Appends @p s; false when it did not fit (the result is truncated and must not be used). */
bool AppendStr(char* dst, uint32_t size, uint32_t& len, const char* s) {
    while (*s && len + 1u < size) dst[len++] = *s++;
    dst[len] = '\0';
    return *s == '\0';
}

} // namespace

AvatarDesc DefaultAvatarDesc() {
    AvatarDesc d;
    d.female = 0u;
    d.head = 0u;
    d.skin = 1u;
    d.hair = 0u;
    d.hairColor = 6u;
    d.eyes = 0u;
    d.eyeColor = 7u;
    d.brows = 0u;
    d.browColor = 6u;
    d.mouth = 0u;
    d.nose = 0u;
    d.uniform = 0u;
    return d;
}

void HeadAnchorMatrix(const HeadPose& p, float m[16]) {
    const float x = p.quat[0], y = p.quat[1], z = p.quat[2], w = p.quat[3];
    // Works for non-unit quaternions too (s = 2 / |q|^2).
    const float n = x * x + y * y + z * z + w * w;
    const float s = n > 0.0f ? 2.0f / n : 0.0f;
    m[0] = 1.0f - s * (y * y + z * z);
    m[1] = s * (x * y + z * w);
    m[2] = s * (x * z - y * w);
    m[3] = 0.0f;
    m[4] = s * (x * y - z * w);
    m[5] = 1.0f - s * (x * x + z * z);
    m[6] = s * (y * z + x * w);
    m[7] = 0.0f;
    m[8] = s * (x * z + y * w);
    m[9] = s * (y * z - x * w);
    m[10] = 1.0f - s * (x * x + y * y);
    m[11] = 0.0f;
    m[12] = p.pos[0];
    m[13] = p.pos[1];
    m[14] = p.pos[2];
    m[15] = 1.0f;
}

void PaletteColor(uint8_t index, uint8_t out[3]) {
    const uint8_t* c = kColorTable[index % kColors];
    out[0] = c[0];
    out[1] = c[1];
    out[2] = c[2];
}

void SkinColor(uint8_t index, uint8_t out[3]) {
    const uint8_t* c = kSkinTable[index % kSkins];
    out[0] = c[0];
    out[1] = c[1];
    out[2] = c[2];
}

// ---------------------------------------------------------------------------
// .zgm
// ---------------------------------------------------------------------------

uint32_t StaticMeshCount(const void* data, uint32_t size) {
    const uint8_t* b = static_cast<const uint8_t*>(data);
    if (!b || size < 8u || memcmp(b, "ZGM1", 4) != 0) return 0u;
    const uint32_t n = U16(b + 4);
    return (8u + 4u * n <= size) ? n : 0u;
}

Result UnpackStaticMesh(const void* data, uint32_t size, uint32_t index,
                        Vertex* outVertices, uint32_t maxVertices,
                        uint16_t* outIndices, uint32_t maxIndices,
                        uint32_t& outVertexCount, uint32_t& outIndexCount) {
    outVertexCount = 0u;
    outIndexCount = 0u;
    if (!outVertices || !outIndices) return Result::InvalidArg;
    const uint8_t* b = static_cast<const uint8_t*>(data);
    if (index >= StaticMeshCount(data, size)) return Result::NotFound;
    const uint32_t o = U32(b + 8u + 4u * index);
    if (o > size || size - o < 32u) return Result::NotSupported;
    const uint32_t nv = U16(b + o), ni = U16(b + o + 2u);
    const float pb[3] = { F32(b + o + 8u), F32(b + o + 12u), F32(b + o + 16u) };
    const float ub[2] = { F32(b + o + 24u), F32(b + o + 28u) };
    const uint32_t p0 = o + 32u;
    const uint32_t u0 = p0 + Pad4(nv * 6u);
    const uint32_t i0 = u0 + nv * 4u;
    if (i0 + ni * 2u > size) return Result::NotSupported;
    if (nv > maxVertices || ni > maxIndices) return Result::OutOfMemory;
    Unpack(nv, b + p0, F32(b + o + 4u), pb, b + u0, F32(b + o + 20u), ub, outVertices);
    CopyIndices(b + i0, ni, outIndices);
    for (uint32_t i = 0u; i < ni; ++i) {
        if (outIndices[i] >= nv) return Result::NotSupported;
    }
    outVertexCount = nv;
    outIndexCount = ni;
    return Result::Ok;
}

// ---------------------------------------------------------------------------
// .zga
// ---------------------------------------------------------------------------

BodyMesh::BodyMesh()
    : m_data(nullptr), m_size(0u), m_nv(0u), m_ni(0u), m_anims(0u),
      m_uvOffset(0u), m_idxOffset(0u), m_table(0u), m_uvScale(0.0f) {
    m_uvBias[0] = m_uvBias[1] = 0.0f;
}

Result BodyMesh::Parse(const void* data, uint32_t size) {
    m_data = nullptr;
    const uint8_t* b = static_cast<const uint8_t*>(data);
    if (!b || size < 24u || memcmp(b, "ZGA1", 4) != 0) return Result::NotSupported;
    m_nv = U16(b + 4);
    m_ni = U16(b + 6);
    m_anims = U16(b + 8);
    m_uvScale = F32(b + 12);
    m_uvBias[0] = F32(b + 16);
    m_uvBias[1] = F32(b + 20);
    m_uvOffset = 24u;
    m_idxOffset = m_uvOffset + m_nv * 4u;
    m_table = Pad4(m_idxOffset + m_ni * 2u);
    if (m_table + 4u * m_anims > size) return Result::NotSupported;
    m_data = b;
    m_size = size;
    return Result::Ok;
}

uint32_t BodyMesh::FrameSize() const { return 44u + Pad4(m_nv * 6u); }

bool BodyMesh::GetAnim(uint32_t index, BodyAnim& out) const {
    if (!m_data || index >= m_anims) return false;
    const uint32_t o = U32(m_data + m_table + 4u * index);
    if (o > m_size || m_size - o < 4u) return false;
    out.frames = U16(m_data + o);
    out.frameMs = U16(m_data + o + 2u);
    if (out.frameMs == 0u) out.frameMs = 1u;
    out.offset = o + 4u;
    return out.frames > 0u && out.offset + out.frames * FrameSize() <= m_size;
}

uint32_t BodyMesh::FrameAt(const BodyAnim& anim, uint32_t timeMs) const {
    return anim.frames ? (timeMs / anim.frameMs) % anim.frames : 0u;
}

Result BodyMesh::CopyIndices(uint16_t* out, uint32_t maxIndices) const {
    if (!m_data || !out) return Result::InvalidArg;
    if (m_ni > maxIndices) return Result::OutOfMemory;
    zeeboid::CopyIndices(m_data + m_idxOffset, m_ni, out);
    return Result::Ok;
}

Result BodyMesh::UnpackFrame(const BodyAnim& anim, uint32_t frame, Vertex* out, uint32_t maxVertices,
                             HeadPose& pose) const {
    if (!m_data || !out) return Result::InvalidArg;
    if (frame >= anim.frames || anim.offset + anim.frames * FrameSize() > m_size) return Result::NotFound;
    if (m_nv > maxVertices) return Result::OutOfMemory;
    const uint8_t* f = m_data + anim.offset + frame * FrameSize();
    const float pb[3] = { F32(f + 4), F32(f + 8), F32(f + 12) };
    for (uint32_t k = 0u; k < 3u; ++k) pose.pos[k] = F32(f + 16u + 4u * k);
    for (uint32_t k = 0u; k < 4u; ++k) pose.quat[k] = F32(f + 28u + 4u * k);
    Unpack(m_nv, f + 44, F32(f), pb, m_data + m_uvOffset, m_uvScale, m_uvBias, out);
    return Result::Ok;
}

// ---------------------------------------------------------------------------
// PartLibrary
// ---------------------------------------------------------------------------

PartLibrary::PartLibrary() : m_loaded(false) {
    m_dir[0] = '\0';
    memset(m_buf, 0, sizeof(m_buf));
    memset(m_len, 0, sizeof(m_len));
}

PartLibrary::~PartLibrary() { Unload(); }

void PartLibrary::Unload() {
    for (uint32_t i = 0u; i < sizeof(m_buf) / sizeof(m_buf[0]); ++i) {
        if (m_buf[i]) fs::FileSystem::FreeBuffer(m_buf[i]);
        m_buf[i] = nullptr;
        m_len[i] = 0u;
    }
    m_bodyM = BodyMesh();
    m_bodyF = BodyMesh();
    m_loaded = false;
}

Result PartLibrary::Load(fs::FileSystem& fs, const char* dir) {
    Unload();
    if (!dir) dir = "zeeboid";
    uint32_t dirLen = 0u;
    m_dir[0] = '\0';
    if (!AppendStr(m_dir, sizeof(m_dir), dirLen, dir)) {
        // A truncated directory names another place: refuse it instead of reading from there.
        m_dir[0] = '\0';
        return Result::InvalidArg;
    }

    const uint32_t files = kFileParts + static_cast<uint32_t>(PartKind::Count);
    for (uint32_t i = 0u; i < files; ++i) {
        const char* name = (i == kFileBodyM) ? "body_m.zga" : (i == kFileBodyF) ? "body_f.zga" : kPartFiles[i - kFileParts];
        char path[96];
        uint32_t len = 0u;
        path[0] = '\0';
        if (!AppendStr(path, sizeof(path), len, m_dir) || !AppendStr(path, sizeof(path), len, "/") ||
            !AppendStr(path, sizeof(path), len, name)) {
            Unload();
            m_dir[0] = '\0';
            return Result::InvalidArg;
        }
        const bool required = i < kFileParts + kRequiredParts;
        if (!fs.Exists(path)) {
            if (required) {
                Unload();
                return Result::NotFound;
            }
            continue;
        }
        Result r = fs.ReadAllBytes(path, &m_buf[i], m_len[i]);
        if (Failed(r) && required) {
            Unload();
            return r;
        }
    }
    if (Failed(m_bodyM.Parse(m_buf[kFileBodyM], m_len[kFileBodyM])) ||
        Failed(m_bodyF.Parse(m_buf[kFileBodyF], m_len[kFileBodyF]))) {
        Unload();
        return Result::NotSupported;
    }
    m_loaded = true;
    return Result::Ok;
}

uint32_t PartLibrary::GetPartCount(PartKind kind) const {
    const uint32_t k = static_cast<uint32_t>(kind);
    if (k >= static_cast<uint32_t>(PartKind::Count)) return 0u;
    return StaticMeshCount(m_buf[kFileParts + k], m_len[kFileParts + k]);
}

Result PartLibrary::UnpackPart(PartKind kind, uint32_t index, Vertex* outVertices, uint32_t maxVertices,
                               uint16_t* outIndices, uint32_t maxIndices,
                               uint32_t& outVertexCount, uint32_t& outIndexCount) const {
    outVertexCount = 0u;
    outIndexCount = 0u;
    const uint32_t n = GetPartCount(kind);
    if (n == 0u) return Result::NotFound;
    const uint32_t k = kFileParts + static_cast<uint32_t>(kind);
    return UnpackStaticMesh(m_buf[k], m_len[k], index % n, outVertices, maxVertices,
                            outIndices, maxIndices, outVertexCount, outIndexCount);
}

Result PartLibrary::ReadTex(fs::FileSystem& fs, const char* name, void** outBuf, uint32_t& outSize) const {
    if (!m_loaded) return Result::NotInitialized;
    if (!name) return Result::InvalidArg;
    char path[96];
    uint32_t len = 0u;
    path[0] = '\0';
    if (!AppendStr(path, sizeof(path), len, m_dir) || !AppendStr(path, sizeof(path), len, "/tex/") ||
        !AppendStr(path, sizeof(path), len, name) || !AppendStr(path, sizeof(path), len, ".ztx")) {
        return Result::InvalidArg;
    }
    if (!fs.Exists(path)) return Result::NotFound;
    return fs.ReadAllBytes(path, outBuf, outSize);
}

Result PartLibrary::DecodeTexture(fs::FileSystem& fs, const char* name, uint16_t* outPixels, uint32_t maxPixels,
                                  uint32_t& outWidth, uint32_t& outHeight) const {
    outWidth = 0u;
    outHeight = 0u;
    void* buf = nullptr;
    uint32_t size = 0u;
    Result r = ReadTex(fs, name, &buf, size);
    if (Failed(r)) return r;
    ZtxImage img;
    r = ParseZtx(buf, size, img);
    if (Succeeded(r)) r = DecodeZtx(img, outPixels, maxPixels);
    if (Succeeded(r)) {
        outWidth = img.fullWidth;
        outHeight = img.fullHeight;
    }
    fs::FileSystem::FreeBuffer(buf);
    return r;
}

Result PartLibrary::DecodeUniform(fs::FileSystem& fs, uint8_t uniform, uint16_t* outPixels, uint32_t maxPixels) const {
    char name[12] = { 'b', 'o', 'd', 'y', 0 };
    const uint32_t n = static_cast<uint32_t>(uniform % kUniforms) + 1u;
    name[4] = static_cast<char>('0' + n / 100u % 10u);
    name[5] = static_cast<char>('0' + n / 10u % 10u);
    name[6] = static_cast<char>('0' + n % 10u);
    name[7] = '\0';
    uint32_t w = 0u, h = 0u;
    return DecodeTexture(fs, name, outPixels, maxPixels, w, h);
}

} // namespace zeeboid
} // namespace zsdk
