/**
 * @file baked_head.cpp
 * @brief Crazyball M3G head and RGB565 DDS face loaders (see baked_head.hpp).
 */

#include "zsdk/zeeboid/baked_head.hpp"

#include <string.h>

namespace zsdk {
namespace zeeboid {

namespace {

const uint8_t kM3gId[12] = { 0xab, 'J', 'S', 'R', '1', '8', '4', 0xbb, '\r', '\n', 0x1a, '\n' };
const uint8_t kMesh = 14u;
const uint8_t kVertexArray = 20u;
const uint8_t kVertexBuffer = 21u;
const uint8_t kIndices = 27u;
/** Indexed objects kept (a baked head has about 20). */
const uint32_t kMaxObjects = 64u;

/** Bounds-checked little-endian view of one object or file. */
struct Bytes {
    const uint8_t* p;
    uint32_t       n;

    bool U8(uint32_t i, uint32_t& out) const {
        if (i >= n) return false;
        out = p[i];
        return true;
    }
    bool U16(uint32_t i, uint32_t& out) const {
        if (i + 2u > n || i + 2u < i) return false;
        out = static_cast<uint32_t>(p[i]) | (static_cast<uint32_t>(p[i + 1]) << 8);
        return true;
    }
    bool U32(uint32_t i, uint32_t& out) const {
        if (i + 4u > n || i + 4u < i) return false;
        out = static_cast<uint32_t>(p[i]) | (static_cast<uint32_t>(p[i + 1]) << 8) |
              (static_cast<uint32_t>(p[i + 2]) << 16) | (static_cast<uint32_t>(p[i + 3]) << 24);
        return true;
    }
    bool F32(uint32_t i, float& out) const {
        uint32_t bits = 0u;
        if (!U32(i, bits)) return false;
        memcpy(&out, &bits, sizeof(out));
        return true;
    }
};

/** Does the section chain starting at @p p end exactly at the end of the file? */
bool ChainOk(const Bytes& d, uint32_t p) {
    while (p < d.n) {
        uint32_t comp = 0u, total = 0u;
        if (!d.U8(p, comp) || comp > 1u || !d.U32(p + 1u, total) || total < 13u) return false;
        p += total;
        if (p < total) return false;
    }
    return p == d.n;
}

/** End of the Object3D header (user id, animation tracks, user parameters). */
bool Object3DEnd(const Bytes& b, uint32_t& end) {
    uint32_t tracks = 0u, params = 0u;
    if (!b.U32(4u, tracks) || tracks > b.n / 4u) return false;
    uint32_t p = 8u + 4u * tracks;
    if (!b.U32(p, params)) return false;
    p += 4u;
    for (uint32_t i = 0u; i < params; ++i) {
        uint32_t len = 0u;
        if (!b.U32(p + 4u, len) || len > b.n) return false;
        p += 8u + len;
        if (p > b.n) return false;
    }
    end = p;
    return true;
}

bool SkipTransformable(const Bytes& b, uint32_t& p) {
    uint32_t has = 0u;
    if (!b.U8(p, has)) return false;
    p += 1u + (has ? 40u : 0u);
    if (!b.U8(p, has)) return false;
    p += 1u + (has ? 64u : 0u);
    return p <= b.n;
}

struct Objects {
    uint8_t  type[kMaxObjects];
    Bytes    body[kMaxObjects];
    uint32_t count;

    void Push(uint8_t t, const uint8_t* p, uint32_t n) {
        if (count < kMaxObjects) {
            type[count] = t;
            body[count].p = p;
            body[count].n = n;
            ++count;
        }
    }

    /** Object by M3G reference (1 = header). */
    bool Get(uint32_t ref, uint8_t kind, Bytes& out) const {
        if (ref == 0u || ref > count || type[ref - 1u] != kind) return false;
        out = body[ref - 1u];
        return true;
    }
};

bool ParseObjects(const Bytes& d, Objects& o) {
    o.count = 0u;
    if (d.n < 30u || memcmp(d.p, kM3gId, sizeof(kM3gId)) != 0) return false;
    // The header section has non-standard sizes: read its object, then look
    // for the start of the next section.
    uint32_t hlen = 0u;
    if (!d.U32(22u, hlen) || 26u + hlen + 4u > d.n) return false;
    uint32_t p = 26u + hlen + 4u;
    bool found = false;
    for (uint32_t k = 0u; k < 8u; ++k) {
        if (ChainOk(d, p + k)) {
            p += k;
            found = true;
            break;
        }
    }
    if (!found) return false;
    o.Push(0u, d.p + 26u, hlen);
    while (p < d.n) {
        uint32_t comp = 0u, total = 0u;
        if (!d.U8(p, comp) || !d.U32(p + 1u, total)) return false;
        if (comp != 0u) return false; // zlib sections: not used by the Zeeboids app
        if (total < 13u || p + total > d.n) return false;
        const Bytes body = { d.p + p + 9u, total - 13u };
        uint32_t q = 0u;
        while (q + 5u <= body.n) {
            uint32_t t = 0u, len = 0u;
            body.U8(q, t);
            if (!body.U32(q + 1u, len) || q + 5u + len > body.n) return false;
            o.Push(static_cast<uint8_t>(t), body.p + q + 5u, len);
            q += 5u + len;
        }
        p += total;
    }
    return true;
}

struct VArray {
    uint32_t       compSize;
    uint32_t       compCount;
    uint32_t       count;
    const uint8_t* data;

    float Comp(uint32_t i) const {
        if (compSize == 1u) return static_cast<float>(static_cast<int8_t>(data[i]));
        return static_cast<float>(static_cast<int16_t>(
            static_cast<uint16_t>(data[2u * i] | (data[2u * i + 1u] << 8))));
    }
};

bool ReadVertexArray(const Bytes& b, VArray& out) {
    uint32_t p = 0u, enc = 0u;
    if (!Object3DEnd(b, p)) return false;
    if (!b.U8(p, out.compSize) || !b.U8(p + 1u, out.compCount) || !b.U8(p + 2u, enc) ||
        !b.U16(p + 3u, out.count)) return false;
    if (enc != 0u || (out.compSize != 1u && out.compSize != 2u)) return false; // delta: not used
    const uint32_t bytes = out.count * out.compCount * out.compSize;
    if (p + 5u + bytes > b.n) return false;
    out.data = b.p + p + 5u;
    return true;
}

} // namespace

Result ParseHeadM3g(const void* data, uint32_t size,
                    HeadVertex* outVertices, uint32_t maxVertices,
                    uint16_t* outIndices, uint32_t maxIndices,
                    uint32_t& outVertexCount, uint32_t& outIndexCount) {
    outVertexCount = 0u;
    outIndexCount = 0u;
    if (!data || !outVertices || !outIndices) return Result::InvalidArg;
    const Bytes d = { static_cast<const uint8_t*>(data), size };
    Objects o;
    if (!ParseObjects(d, o)) return Result::NotSupported;

    uint32_t meshRef = 0u;
    for (uint32_t r = 1u; r <= o.count && meshRef == 0u; ++r) {
        if (o.type[r - 1u] == kMesh) meshRef = r;
    }
    Bytes m;
    if (!o.Get(meshRef, kMesh, m)) return Result::NotSupported;
    uint32_t p = 0u;
    if (!Object3DEnd(m, p) || !SkipTransformable(m, p)) return Result::NotSupported;
    p += 8u; // Node fields + one extra byte of the Crazyball variant
    uint32_t vbRef = 0u, subCount = 0u;
    if (!m.U32(p, vbRef) || !m.U32(p + 4u, subCount)) return Result::NotSupported;

    // VertexBuffer: default color, positions (+ bias, scale), normals, colors, UVs.
    Bytes vb;
    uint32_t q = 0u;
    if (!o.Get(vbRef, kVertexBuffer, vb) || !Object3DEnd(vb, q)) return Result::NotSupported;
    q += 4u;
    uint32_t posRef = 0u, uvCount = 0u, uvRef = 0u;
    float pb[3], ps = 0.0f, ub[2], us = 0.0f;
    if (!vb.U32(q, posRef) || !vb.F32(q + 4u, pb[0]) || !vb.F32(q + 8u, pb[1]) || !vb.F32(q + 12u, pb[2]) ||
        !vb.F32(q + 16u, ps) || !vb.U32(q + 28u, uvCount) || uvCount == 0u || !vb.U32(q + 32u, uvRef) ||
        !vb.F32(q + 36u, ub[0]) || !vb.F32(q + 40u, ub[1]) || !vb.F32(q + 48u, us)) {
        return Result::NotSupported;
    }
    Bytes posObj, uvObj;
    VArray pos, uv;
    if (!o.Get(posRef, kVertexArray, posObj) || !o.Get(uvRef, kVertexArray, uvObj) ||
        !ReadVertexArray(posObj, pos) || !ReadVertexArray(uvObj, uv) ||
        pos.compCount != 3u || uv.compCount != 2u || uv.count != pos.count) {
        return Result::NotSupported;
    }
    if (pos.count > maxVertices) return Result::OutOfMemory;
    for (uint32_t i = 0u; i < pos.count; ++i) {
        HeadVertex& v = outVertices[i];
        v.x = pos.Comp(i * 3u) * ps + pb[0];
        v.y = pos.Comp(i * 3u + 1u) * ps + pb[1];
        v.z = pos.Comp(i * 3u + 2u) * ps + pb[2];
        v.u = uv.Comp(i * 2u) * us + ub[0];
        v.v = uv.Comp(i * 2u + 1u) * us + ub[1];
    }

    // Submeshes: the indices (object 27) of each one, concatenated.
    uint32_t ni = 0u;
    for (uint32_t s = 0u; s < subCount; ++s) {
        uint32_t ibRef = 0u, r = 0u, enc = 0u, nb = 0u, count = 0u;
        Bytes ib;
        if (!m.U32(p + 8u + 8u * s, ibRef) || !o.Get(ibRef, kIndices, ib) || !Object3DEnd(ib, r) ||
            !ib.U8(r, enc) || !ib.U8(r + 3u, nb) || !ib.U32(r + 4u + nb, count)) {
            return Result::NotSupported;
        }
        enc &= 0x7fu;
        const uint32_t start = r + 8u + nb;
        if (enc != 1u && enc != 2u) return Result::NotSupported;
        if (count > ib.n || start + count * enc > ib.n) return Result::NotSupported;
        if (ni + count > maxIndices) return Result::OutOfMemory;
        for (uint32_t k = 0u; k < count; ++k) {
            uint32_t idx = 0u;
            if (enc == 1u) ib.U8(start + k, idx);
            else ib.U16(start + 2u * k, idx);
            if (idx >= pos.count) return Result::NotSupported;
            outIndices[ni + k] = static_cast<uint16_t>(idx);
        }
        ni += count;
    }
    outVertexCount = pos.count;
    outIndexCount = ni;
    return Result::Ok;
}

Result DecodeFaceDds(const void* data, uint32_t size,
                     uint16_t* outPixels, uint32_t maxPixels,
                     uint32_t& outWidth, uint32_t& outHeight) {
    outWidth = 0u;
    outHeight = 0u;
    if (!data || !outPixels) return Result::InvalidArg;
    const Bytes b = { static_cast<const uint8_t*>(data), size };
    uint32_t h = 0u, w = 0u, pfFlags = 0u, bits = 0u, rMask = 0u, gMask = 0u, bMask = 0u;
    if (size < 128u || memcmp(b.p, "DDS ", 4) != 0 || !b.U32(12u, h) || !b.U32(16u, w) ||
        !b.U32(80u, pfFlags) || !b.U32(88u, bits) || !b.U32(92u, rMask) || !b.U32(96u, gMask) ||
        !b.U32(100u, bMask)) {
        return Result::NotSupported;
    }
    // DDPF_RGB, 16 bits, 5:6:5 masks.
    if ((pfFlags & 0x40u) == 0u || bits != 16u || rMask != 0xf800u || gMask != 0x07e0u || bMask != 0x001fu ||
        w == 0u || h == 0u || w > 2048u || h > 2048u) {
        return Result::NotSupported;
    }
    const uint32_t n = w * h;
    if (128u + 2u * n > size) return Result::NotSupported;
    if (n > maxPixels) return Result::OutOfMemory;
    for (uint32_t i = 0u; i < n; ++i) {
        outPixels[i] = static_cast<uint16_t>(b.p[128u + 2u * i] | (b.p[128u + 2u * i + 1u] << 8));
    }
    outWidth = w;
    outHeight = h;
    return Result::Ok;
}

} // namespace zeeboid
} // namespace zsdk
