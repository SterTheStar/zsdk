/**
 * @file avatar_parts.hpp
 * @brief Building a complete Zeeboid (animated body + head) from the parts of
 * the Zeeboids app.
 *
 * The console only has each Zeeboid's baked head (see baked_head.hpp); the
 * body, its animations, the uniforms and the loose head parts live inside the
 * Zeeboids app. tools/zeeboid_extract.py converts them, from the user's own
 * copy of the app, to the compact files read here (the parts are Tectoy's and
 * are not distributed with ZSDK):
 *
 * @code
 * <dir>/body_m.zga, body_f.zga        bodies with animations (per-frame meshes)
 * <dir>/head.zgm, nose.zgm, hair.zgm  static parts (beard, mustache, glasses optional)
 * <dir>/tex/skin.ztx                  skin atlas (head, nose and hair texture)
 * <dir>/tex/bodyNNN.ztx               uniforms
 * <dir>/tex/eyesNNN.ztx, colorNNN.ztx, eyebrowsNNN.ztx, mouthNNN.ztx   face parts
 * @endcode
 *
 * `.zgm`: "ZGM1" u16 count u16 0 | u32 offset[count]; mesh: u16 nv u16 ni |
 * f32 pos_scale, pos_bias[3], uv_scale, uv_bias[2] | i16 pos[nv*3] (pad 4) |
 * i16 uv[nv*2] | u16 idx[ni].
 *
 * `.zga`: "ZGA1" u16 nv u16 ni u16 nanims u16 0 | f32 uv_scale, uv_bias[2] |
 * i16 uv[nv*2] | u16 idx[ni] (pad 4) | u32 anim_offset[nanims]; anim: u16 frames
 * u16 frame_ms | per frame: f32 pos_scale, pos_bias[3], head_pos[3],
 * head_quat[4] (x, y, z, w) | i16 pos[nv*3] (pad 4).
 *
 * Bodies are 1.0 tall, feet at y = 0, facing -Z. Each frame carries the pose
 * of the neck anchor where the head is drawn:
 * @code
 * draw body frame; push; mult(HeadAnchorMatrix(pose)); draw head; pop
 * @endcode
 * Nothing here draws or allocates GPU resources: the outputs are vertex
 * arrays and RGB565 pixels for your renderer.
 */

#ifndef ZSDK_ZEEBOID_AVATAR_PARTS_HPP
#define ZSDK_ZEEBOID_AVATAR_PARTS_HPP

#include "zsdk/core/types.hpp"
#include "zsdk/zeeboid/baked_head.hpp"

namespace zsdk {
namespace fs { class FileSystem; }
namespace zeeboid {

/** @brief Number of each part in the Zeeboids app. */
static constexpr uint8_t kHeadShapes = 5u;
static constexpr uint8_t kNoses      = 9u;
static constexpr uint8_t kHairs      = 57u;
static constexpr uint8_t kEyes       = 82u;
static constexpr uint8_t kBrows      = 38u;
static constexpr uint8_t kMouths     = 50u;
static constexpr uint8_t kUniforms   = 12u;
static constexpr uint8_t kColors     = 36u; /**< Hair, eye, brow, beard and mustache palette. */
static constexpr uint8_t kSkins      = 12u;
/** @brief Idle animation of the bodies (standing, breathing). */
static constexpr uint32_t kAnimIdle = 0u;
/** @brief Side of the face, skin and uniform textures. */
static constexpr uint32_t kTextureSide = 256u;

/** @brief Static parts stored in `.zgm` files. */
enum class PartKind : uint8_t {
    Head = 0,
    Nose,
    Hair,
    Beard,
    Mustache,
    Glasses,
    Count
};

/** @brief Description of an avatar: part ids (from 0) as in the `zeeboid_*` tables. */
struct AvatarDesc {
    uint8_t female;
    uint8_t head;
    uint8_t skin;
    uint8_t hair;
    uint8_t hairColor;
    uint8_t eyes;
    uint8_t eyeColor;
    uint8_t brows;
    uint8_t browColor;
    uint8_t mouth;
    uint8_t nose;
    uint8_t uniform;
};

/** @brief The default avatar, for when the console has no Zeeboid. */
AvatarDesc DefaultAvatarDesc();

/** @brief Pose of the head anchor in one body frame. */
struct HeadPose {
    float pos[3];
    float quat[4]; /**< x, y, z, w */
};

/** @brief Column-major 4x4 matrix (glMultMatrixf order): translate(pos) * rotate(quat). */
void HeadAnchorMatrix(const HeadPose& pose, float outMatrix[16]);

/** @brief Editor palettes (RGB). Indices wrap around. */
void PaletteColor(uint8_t index, uint8_t outRgb[3]);
void SkinColor(uint8_t index, uint8_t outRgb[3]);

/** @brief One animation of a body. */
struct BodyAnim {
    uint32_t frames;
    uint32_t frameMs;
    uint32_t offset;
};

/** @brief View over a `.zga` buffer. */
class BodyMesh {
public:
    BodyMesh();
    Result Parse(const void* data, uint32_t size);
    bool   IsValid() const { return m_data != nullptr; }

    uint32_t GetVertexCount() const { return m_nv; }
    uint32_t GetIndexCount() const { return m_ni; }
    uint32_t GetAnimCount() const { return m_anims; }

    bool     GetAnim(uint32_t index, BodyAnim& out) const;
    /** @brief Frame shown @p timeMs after the start of @p anim (looping). */
    uint32_t FrameAt(const BodyAnim& anim, uint32_t timeMs) const;
    Result   CopyIndices(uint16_t* out, uint32_t maxIndices) const;
    /** @brief Unpacks frame @p frame of @p anim and returns the head pose. */
    Result   UnpackFrame(const BodyAnim& anim, uint32_t frame, Vertex* out, uint32_t maxVertices,
                         HeadPose& outPose) const;

private:
    uint32_t FrameSize() const;

    const uint8_t* m_data;
    uint32_t       m_size;
    uint32_t       m_nv, m_ni, m_anims;
    uint32_t       m_uvOffset, m_idxOffset, m_table;
    float          m_uvScale, m_uvBias[2];
};

/** @brief Number of meshes in a `.zgm` buffer (0 if invalid). */
uint32_t StaticMeshCount(const void* data, uint32_t size);
/** @brief Unpacks mesh @p index of a `.zgm` buffer. */
Result   UnpackStaticMesh(const void* data, uint32_t size, uint32_t index,
                          Vertex* outVertices, uint32_t maxVertices,
                          uint16_t* outIndices, uint32_t maxIndices,
                          uint32_t& outVertexCount, uint32_t& outIndexCount);

/**
 * @brief The extracted parts, loaded from a folder (default "zeeboid").
 * Keeps the mesh files in memory; textures are read on demand from the
 * FileSystem passed to each call.
 */
class PartLibrary : public NonCopyable {
public:
    PartLibrary();
    ~PartLibrary();

    /**
     * @brief Reads the meshes. NotFound if the parts were not extracted;
     * InvalidArg if @p dir is longer than 47 bytes (it is never truncated).
     */
    Result Load(fs::FileSystem& fs, const char* dir);
    void   Unload();
    bool   IsLoaded() const { return m_loaded; }

    const BodyMesh& GetBody(bool female) const { return female ? m_bodyF : m_bodyM; }
    uint32_t        GetPartCount(PartKind kind) const;
    /** @brief Unpacks part @p index (wraps around) of @p kind. */
    Result          UnpackPart(PartKind kind, uint32_t index, Vertex* outVertices, uint32_t maxVertices,
                               uint16_t* outIndices, uint32_t maxIndices,
                               uint32_t& outVertexCount, uint32_t& outIndexCount) const;

    /**
     * @brief Decodes `<dir>/tex/<name>.ztx` to RGB565 (e.g. "skin", "body001").
     * @p outPixels must hold kTextureSide * kTextureSide entries.
     */
    Result DecodeTexture(fs::FileSystem& fs, const char* name, uint16_t* outPixels, uint32_t maxPixels,
                         uint32_t& outWidth, uint32_t& outHeight) const;
    /** @brief Uniform texture (`body<NNN>`) of @p uniform. */
    Result DecodeUniform(fs::FileSystem& fs, uint8_t uniform, uint16_t* outPixels, uint32_t maxPixels) const;

    /**
     * @brief Paints the face of @p desc (eyes, iris, brows and mouth over the
     * skin atlas tinted with the skin color) into a 256x256 RGB565 buffer,
     * the texture of the head part. A missing face part is skipped.
     */
    Result ComposeFace(fs::FileSystem& fs, const AvatarDesc& desc, uint16_t* outPixels, uint32_t maxPixels) const;

private:
    enum { kFileBodyM = 0, kFileBodyF, kFileParts };
    Result ReadTex(fs::FileSystem& fs, const char* name, void** outBuf, uint32_t& outSize) const;

    bool            m_loaded;
    char            m_dir[48];
    void*           m_buf[kFileParts + static_cast<int>(PartKind::Count)];
    uint32_t        m_len[kFileParts + static_cast<int>(PartKind::Count)];
    BodyMesh        m_bodyM;
    BodyMesh        m_bodyF;
};

} // namespace zeeboid
} // namespace zsdk

#endif /* ZSDK_ZEEBOID_AVATAR_PARTS_HPP */
