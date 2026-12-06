/**
 * @file avatar_face.cpp
 * @brief PartLibrary::ComposeFace: paints eyes, iris, brows and mouth over the
 * tinted skin atlas, the way the Zeeboids app builds the face texture.
 *
 * On the head part the front of the face is a linear map of head space
 * (x towards the avatar's left, y up, 0 at the chin) to UV:
 * u = U0 - K * x, v = V0 + K * y (measured on the vertices of head 1). The
 * face parts are 256x256 textures with the piece in the center. Their
 * placement and size were tuned by eye; the database's position_y, scale,
 * rotation and padding fields are not used yet.
 */

#include "zsdk/zeeboid/avatar_parts.hpp"
#include "zsdk/zeeboid/ztx.hpp"
#include "zsdk/fs/filesystem.hpp"

namespace zsdk {
namespace zeeboid {

namespace {

const float kU0 = 0.242f;
const float kV0 = 0.453f;
const float kK = 0.68f;
const float kEyeX = 0.11f;
const float kEyeY = 0.40f;
const float kEyeSize = 0.30f;
const float kBrowY = 0.53f;
const float kMouthY = 0.18f;
const float kMouthSize = 0.36f;

struct Layer {
    const char* prefix;
    uint8_t     index;
    uint8_t     tint[3];
    float       cx, cy;  /**< Center in head space. */
    float       size;    /**< Side of the 256-texel square in head space. */
    bool        mirror;  /**< Flipped horizontally (the eye on the other side). */
};

int32_t Floor(float v) {
    const int32_t i = static_cast<int32_t>(v);
    return (static_cast<float>(i) > v) ? i - 1 : i;
}

void Paint(uint16_t* px, const ZtxImage& t, const Layer& l) {
    const int32_t side = static_cast<int32_t>(kTextureSide);
    const float fside = static_cast<float>(kTextureSide);
    const float half = l.size * 0.5f;
    // Face rectangle covered by the piece, in texels.
    int32_t xLo = Floor((kU0 - kK * (l.cx + half)) * fside);
    int32_t xHi = Floor((kU0 - kK * (l.cx - half)) * fside) + 1;
    int32_t yLo = Floor((kV0 + kK * (l.cy - half)) * fside);
    int32_t yHi = Floor((kV0 + kK * (l.cy + half)) * fside) + 1;
    if (xLo < 0) xLo = 0;
    if (yLo < 0) yLo = 0;
    if (xHi > side) xHi = side;
    if (yHi > side) yHi = side;
    const float fw = static_cast<float>(t.fullWidth), fh = static_cast<float>(t.fullHeight);
    uint8_t c[4];
    for (int32_t y = yLo; y < yHi; ++y) {
        const float wy = ((static_cast<float>(y) + 0.5f) / fside - kV0) / kK;
        const float fy = (wy - l.cy) / l.size + 0.5f;
        if (fy < 0.0f || fy >= 1.0f) continue;
        for (int32_t x = xLo; x < xHi; ++x) {
            const float wx = (kU0 - (static_cast<float>(x) + 0.5f) / fside) / kK;
            float fx = (wx - l.cx) / l.size + 0.5f;
            if (l.mirror) fx = 1.0f - fx;
            if (fx < 0.0f || fx >= 1.0f) continue;
            ZtxTexel(t, static_cast<int32_t>(fx * fw), static_cast<int32_t>(fy * fh), c);
            const uint32_t a = c[3];
            if (a == 0u) continue;
            uint16_t& dst = px[y * side + x];
            uint32_t d[3];
            UnpackRgb565(dst, d[0], d[1], d[2]);
            uint32_t o[3];
            for (uint32_t k = 0u; k < 3u; ++k) {
                const uint32_t src = static_cast<uint32_t>(c[k]) * l.tint[k] / 255u;
                o[k] = (src * a + d[k] * (255u - a)) / 255u;
            }
            dst = PackRgb565(o[0], o[1], o[2]);
        }
    }
}

void PartName(char* out, const char* prefix, uint8_t index) {
    uint32_t i = 0u;
    while (prefix[i] && i < 12u) {
        out[i] = prefix[i];
        ++i;
    }
    const uint32_t n = static_cast<uint32_t>(index) + 1u;
    out[i++] = static_cast<char>('0' + n / 100u % 10u);
    out[i++] = static_cast<char>('0' + n / 10u % 10u);
    out[i++] = static_cast<char>('0' + n % 10u);
    out[i] = '\0';
}

} // namespace

Result PartLibrary::ComposeFace(fs::FileSystem& fs, const AvatarDesc& d, uint16_t* px, uint32_t maxPixels) const {
    if (!px) return Result::InvalidArg;
    if (maxPixels < kTextureSide * kTextureSide) return Result::OutOfMemory;

    // Base: skin atlas tinted with the skin color.
    uint32_t w = 0u, h = 0u;
    Result r = DecodeTexture(fs, "skin", px, maxPixels, w, h);
    if (Failed(r)) return r;
    if (w != kTextureSide || h != kTextureSide) return Result::NotSupported;
    uint8_t skin[3];
    SkinColor(d.skin, skin);
    for (uint32_t i = 0u; i < kTextureSide * kTextureSide; ++i) {
        uint32_t c[3];
        UnpackRgb565(px[i], c[0], c[1], c[2]);
        px[i] = PackRgb565(c[0] * skin[0] / 255u, c[1] * skin[1] / 255u, c[2] * skin[2] / 255u);
    }

    uint8_t eyeTint[3], browTint[3];
    PaletteColor(d.eyeColor, eyeTint);
    PaletteColor(d.browColor, browTint);
    const uint8_t eyes = static_cast<uint8_t>(d.eyes % kEyes);
    const uint8_t brows = static_cast<uint8_t>(d.brows % kBrows);
    const uint8_t mouth = static_cast<uint8_t>(d.mouth % kMouths);
    const Layer layers[] = {
        { "eyes", eyes, { 255, 255, 255 }, kEyeX, kEyeY, kEyeSize, false },
        { "eyes", eyes, { 255, 255, 255 }, -kEyeX, kEyeY, kEyeSize, true },
        { "color", eyes, { eyeTint[0], eyeTint[1], eyeTint[2] }, kEyeX, kEyeY, kEyeSize, false },
        { "color", eyes, { eyeTint[0], eyeTint[1], eyeTint[2] }, -kEyeX, kEyeY, kEyeSize, true },
        { "eyebrows", brows, { browTint[0], browTint[1], browTint[2] }, kEyeX, kBrowY, kEyeSize, false },
        { "eyebrows", brows, { browTint[0], browTint[1], browTint[2] }, -kEyeX, kBrowY, kEyeSize, true },
        { "mouth", mouth, { 255, 255, 255 }, 0.0f, kMouthY, kMouthSize, false },
    };
    for (uint32_t i = 0u; i < sizeof(layers) / sizeof(layers[0]); ++i) {
        char name[16];
        PartName(name, layers[i].prefix, layers[i].index);
        void* buf = nullptr;
        uint32_t size = 0u;
        // A missing part does not stop the avatar from showing up.
        if (Failed(ReadTex(fs, name, &buf, size))) continue;
        ZtxImage img;
        if (Succeeded(ParseZtx(buf, size, img))) Paint(px, img, layers[i]);
        fs::FileSystem::FreeBuffer(buf);
    }
    return Result::Ok;
}

} // namespace zeeboid
} // namespace zsdk
