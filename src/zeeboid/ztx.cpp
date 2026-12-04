/**
 * @file ztx.cpp
 * @brief Software ATC decoder for `.ztx` (see ztx.hpp).
 */

#include "zsdk/zeeboid/ztx.hpp"

#include <string.h>

namespace zsdk {
namespace zeeboid {

namespace {

uint32_t U16(const uint8_t* b) { return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8); }
uint32_t E5(uint32_t v) { return (v << 3) | (v >> 2); }
uint32_t E6(uint32_t v) { return (v << 2) | (v >> 4); }
uint32_t SubSat(uint32_t a, uint32_t b) { return a > b ? a - b : 0u; }

/** Texel i (0..15) of an 8-byte ATC color block. */
void ColorTexel(const uint8_t* b, uint32_t i, uint8_t out[3]) {
    const uint32_t c0 = U16(b), c1 = U16(b + 2);
    const uint32_t bits = static_cast<uint32_t>(b[4]) | (static_cast<uint32_t>(b[5]) << 8) |
                          (static_cast<uint32_t>(b[6]) << 16) | (static_cast<uint32_t>(b[7]) << 24);
    const uint32_t idx = (bits >> (2u * i)) & 3u;
    const uint32_t r0 = E5((c0 >> 10) & 31u), g0 = E5((c0 >> 5) & 31u), b0 = E5(c0 & 31u);
    const uint32_t r1 = E5((c1 >> 11) & 31u), g1 = E6((c1 >> 5) & 63u), b1 = E5(c1 & 31u);
    uint32_t r, g, bl;
    if (c0 & 0x8000u) {
        // Mode 1: black, c0 - c1/4, c0, c1.
        switch (idx) {
            case 0u: r = 0u; g = 0u; bl = 0u; break;
            case 1u: r = SubSat(r0, r1 / 4u); g = SubSat(g0, g1 / 4u); bl = SubSat(b0, b1 / 4u); break;
            case 2u: r = r0; g = g0; bl = b0; break;
            default: r = r1; g = g1; bl = b1; break;
        }
    } else {
        // Mode 0: c0, 2/3 c0 + 1/3 c1, 1/3 c0 + 2/3 c1, c1.
        switch (idx) {
            case 0u: r = r0; g = g0; bl = b0; break;
            case 1u: r = (2u * r0 + r1) / 3u; g = (2u * g0 + g1) / 3u; bl = (2u * b0 + b1) / 3u; break;
            case 2u: r = (r0 + 2u * r1) / 3u; g = (g0 + 2u * g1) / 3u; bl = (b0 + 2u * b1) / 3u; break;
            default: r = r1; g = g1; bl = b1; break;
        }
    }
    out[0] = static_cast<uint8_t>(r);
    out[1] = static_cast<uint8_t>(g);
    out[2] = static_cast<uint8_t>(bl);
}

/** Alpha of texel i of an interpolated alpha block (same as DXT5). */
uint8_t AlphaTexel(const uint8_t* b, uint32_t i) {
    const uint32_t a0 = b[0], a1 = b[1];
    const uint32_t bit = 3u * i;
    // 48 bits of 3-bit codes; read the (up to) two bytes holding this one.
    const uint32_t byte = 2u + bit / 8u;
    uint32_t window = b[byte];
    if (byte + 1u < 8u) window |= static_cast<uint32_t>(b[byte + 1u]) << 8;
    const uint32_t code = (window >> (bit % 8u)) & 7u;
    if (code == 0u) return static_cast<uint8_t>(a0);
    if (code == 1u) return static_cast<uint8_t>(a1);
    if (a0 > a1) return static_cast<uint8_t>(((8u - code) * a0 + (code - 1u) * a1) / 7u);
    if (code == 6u) return 0u;
    if (code == 7u) return 255u;
    return static_cast<uint8_t>(((6u - code) * a0 + (code - 1u) * a1) / 5u);
}

} // namespace

Result ParseZtx(const void* data, uint32_t size, ZtxImage& out) {
    const uint8_t* b = static_cast<const uint8_t*>(data);
    if (!b || size < 20u || memcmp(b, "ZTX1", 4) != 0) return Result::NotSupported;
    out.fullWidth = static_cast<uint16_t>(U16(b + 4));
    out.fullHeight = static_cast<uint16_t>(U16(b + 6));
    out.x0 = static_cast<uint16_t>(U16(b + 8));
    out.y0 = static_cast<uint16_t>(U16(b + 10));
    out.width = static_cast<uint16_t>(U16(b + 12));
    out.height = static_cast<uint16_t>(U16(b + 14));
    out.rgba = b[16] != 0u;
    out.blocks = b + 20;
    const uint32_t blockSize = out.rgba ? 16u : 8u;
    const uint32_t need = (out.width / 4u) * (out.height / 4u) * blockSize;
    if ((out.width % 4u) != 0u || (out.height % 4u) != 0u || need > size - 20u) return Result::NotSupported;
    return Result::Ok;
}

void ZtxTexel(const ZtxImage& img, int32_t x, int32_t y, uint8_t outRgba[4]) {
    const int32_t lx = x - img.x0, ly = y - img.y0;
    if (lx < 0 || ly < 0 || lx >= img.width || ly >= img.height) {
        outRgba[0] = outRgba[1] = outRgba[2] = outRgba[3] = 0u;
        return;
    }
    const uint32_t bs = img.rgba ? 16u : 8u;
    const uint32_t off = ((static_cast<uint32_t>(ly) / 4u) * (img.width / 4u) + static_cast<uint32_t>(lx) / 4u) * bs;
    const uint32_t i = (static_cast<uint32_t>(ly) & 3u) * 4u + (static_cast<uint32_t>(lx) & 3u);
    const uint8_t* blk = img.blocks + off;
    if (img.rgba) {
        ColorTexel(blk + 8, i, outRgba);
        outRgba[3] = AlphaTexel(blk, i);
    } else {
        ColorTexel(blk, i, outRgba);
        outRgba[3] = 255u;
    }
}

Result DecodeZtx(const ZtxImage& img, uint16_t* outPixels, uint32_t maxPixels) {
    if (!outPixels) return Result::InvalidArg;
    const uint32_t w = img.fullWidth, h = img.fullHeight;
    if (w * h > maxPixels) return Result::OutOfMemory;
    uint8_t c[4];
    for (uint32_t y = 0u; y < h; ++y) {
        for (uint32_t x = 0u; x < w; ++x) {
            ZtxTexel(img, static_cast<int32_t>(x), static_cast<int32_t>(y), c);
            outPixels[y * w + x] = PackRgb565(c[0], c[1], c[2]);
        }
    }
    return Result::Ok;
}

void HalveRgb565(uint16_t* px, uint32_t side) {
    if (!px || side < 2u) return;
    const uint32_t half = side / 2u;
    // Each destination comes before the sources still to be read.
    for (uint32_t y = 0u; y < half; ++y) {
        for (uint32_t x = 0u; x < half; ++x) {
            uint32_t acc[3] = { 0u, 0u, 0u };
            for (uint32_t d = 0u; d < 4u; ++d) {
                uint32_t r, g, b;
                UnpackRgb565(px[(2u * y + (d >> 1)) * side + 2u * x + (d & 1u)], r, g, b);
                acc[0] += r;
                acc[1] += g;
                acc[2] += b;
            }
            px[y * half + x] = PackRgb565(acc[0] / 4u, acc[1] / 4u, acc[2] / 4u);
        }
    }
}

} // namespace zeeboid
} // namespace zsdk
