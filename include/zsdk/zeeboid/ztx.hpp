/**
 * @file ztx.hpp
 * @brief `.ztx`: ATC texture (ATI_texture_compression_atitc, the Adreno 130's
 * native format) cropped to its visible rectangle, as written by
 * tools/zeeboid_extract.py.
 *
 * @code
 * "ZTX1" u16 full_w u16 full_h u16 x0 u16 y0 u16 w u16 h u8 fmt (0 RGB, 1 RGBA) u8[3]
 * 4x4 blocks of the rectangle (x0, y0, w, h), row by row (8 bytes RGB, 16 RGBA)
 * @endcode
 *
 * Decoding is done in software, one texel at a time, so a face can be
 * composed without an RGBA buffer the size of the texture. Rows are stored
 * bottom-up (the first row is v = 0, as in GL).
 */

#ifndef ZSDK_ZEEBOID_ZTX_HPP
#define ZSDK_ZEEBOID_ZTX_HPP

#include "zsdk/core/types.hpp"

namespace zsdk {
namespace zeeboid {

/** @brief A parsed `.ztx`; points into the caller's buffer. */
struct ZtxImage {
    uint16_t       fullWidth;
    uint16_t       fullHeight;
    uint16_t       x0, y0;  /**< Stored rectangle; texels outside it are transparent black. */
    uint16_t       width, height;
    bool           rgba;
    const uint8_t* blocks;
};

Result ParseZtx(const void* data, uint32_t size, ZtxImage& out);

/** @brief RGBA texel at (x, y) of the full image. */
void ZtxTexel(const ZtxImage& img, int32_t x, int32_t y, uint8_t outRgba[4]);

/**
 * @brief Decodes the full image to RGB565 (alpha dropped, transparent texels
 * black); @p outPixels must hold fullWidth * fullHeight entries.
 */
Result DecodeZtx(const ZtxImage& img, uint16_t* outPixels, uint32_t maxPixels);

inline uint16_t PackRgb565(uint32_t r, uint32_t g, uint32_t b) {
    return static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

inline void UnpackRgb565(uint16_t p, uint32_t& r, uint32_t& g, uint32_t& b) {
    const uint32_t r5 = (p >> 11) & 31u, g6 = (p >> 5) & 63u, b5 = p & 31u;
    r = (r5 << 3) | (r5 >> 2);
    g = (g6 << 2) | (g6 >> 4);
    b = (b5 << 3) | (b5 >> 2);
}

/**
 * @brief Halves a square RGB565 image in place (2x2 average): @p side x @p side
 * becomes side/2 x side/2 at the start of the buffer. Use it for Zeeboids seen
 * from afar (a 128x128 face takes 32 KB instead of 128 KB).
 */
void HalveRgb565(uint16_t* pixels, uint32_t side);

} // namespace zeeboid
} // namespace zsdk

#endif /* ZSDK_ZEEBOID_ZTX_HPP */
