/**
 * @file sqlite_reader.cpp
 * @brief Minimal read-only SQLite 3 reader (see sqlite_reader.hpp).
 */

#include "zsdk/zeeboid/sqlite_reader.hpp"

#include <string.h>

namespace zsdk {
namespace zeeboid {

namespace {

const uint32_t kMaxDepth = 20u;

uint32_t U16Be(const uint8_t* b) { return (static_cast<uint32_t>(b[0]) << 8) | b[1]; }
uint32_t U32Be(const uint8_t* b) {
    return (static_cast<uint32_t>(b[0]) << 24) | (static_cast<uint32_t>(b[1]) << 16) |
           (static_cast<uint32_t>(b[2]) << 8) | b[3];
}

/** SQLite varint at b[i] (bounded by size). Returns bytes read, 0 on error. */
uint32_t Varint(const uint8_t* b, uint32_t size, uint32_t i, uint64_t& out) {
    uint64_t v = 0u;
    for (uint32_t k = 0u; k < 9u; ++k) {
        if (i + k >= size) return 0u;
        const uint8_t c = b[i + k];
        if (k == 8u) {
            out = (v << 8) | c;
            return 9u;
        }
        v = (v << 7) | (c & 0x7fu);
        if ((c & 0x80u) == 0u) {
            out = v;
            return k + 1u;
        }
    }
    return 0u;
}

/** Content size of a serial type; false for reserved types 10/11. */
bool SerialSize(uint64_t st, uint32_t& size) {
    if (st == 0u || st == 8u || st == 9u) size = 0u;
    else if (st <= 4u) size = static_cast<uint32_t>(st);
    else if (st == 5u) size = 6u;
    else if (st == 6u || st == 7u) size = 8u;
    else if (st == 10u || st == 11u) return false;
    else size = static_cast<uint32_t>((st - 12u) / 2u);
    return true;
}

struct FindCtx {
    const char* name;
    uint32_t    root;
};

bool FindTableRow(const SqliteRecord& r, void* ud) {
    FindCtx* ctx = static_cast<FindCtx*>(ud);
    int64_t root = 0;
    if (r.TextEquals(0u, "table") && r.TextEquals(1u, ctx->name) && r.GetInt(3u, root)) {
        ctx->root = (root > 0 && root < 0x7fffffff) ? static_cast<uint32_t>(root) : 0u;
        return false;
    }
    return true;
}

} // namespace

SqliteRecord::SqliteRecord() : m_body(nullptr), m_size(0u), m_headerLen(0u), m_rowId(0) {}

bool SqliteRecord::Get(uint32_t col, SqlValue& out) const {
    if (!m_body) return false;
    uint64_t hl = 0u;
    uint32_t h = Varint(m_body, m_size, 0u, hl);
    if (h == 0u) return false;
    uint32_t data = m_headerLen;
    uint32_t c = 0u;
    while (h < m_headerLen) {
        uint64_t st = 0u;
        const uint32_t n = Varint(m_body, m_headerLen, h, st);
        if (n == 0u) return false;
        h += n;
        uint32_t size = 0u;
        if (!SerialSize(st, size)) return false;
        if (c == col) {
            if (data + size > m_size || data + size < data) return false;
            const uint8_t* v = m_body + data;
            out.i = 0;
            out.r = 0.0;
            out.data = nullptr;
            out.size = 0u;
            if (st == 0u) {
                out.type = SqlType::Null;
            } else if (st == 8u || st == 9u) {
                out.type = SqlType::Int;
                out.i = (st == 9u) ? 1 : 0;
            } else if (st <= 6u) {
                // Big-endian two's complement integer.
                int64_t x = (v[0] & 0x80u) ? -1 : 0;
                for (uint32_t k = 0u; k < size; ++k) x = static_cast<int64_t>((static_cast<uint64_t>(x) << 8) | v[k]);
                out.type = SqlType::Int;
                out.i = x;
            } else if (st == 7u) {
                uint64_t bits = 0u;
                for (uint32_t k = 0u; k < 8u; ++k) bits = (bits << 8) | v[k];
                memcpy(&out.r, &bits, sizeof(out.r));
                out.type = SqlType::Real;
            } else {
                out.type = (st % 2u == 0u) ? SqlType::Blob : SqlType::Text;
                out.data = v;
                out.size = size;
            }
            return true;
        }
        data += size;
        ++c;
    }
    return false;
}

bool SqliteRecord::GetInt(uint32_t col, int64_t& out) const {
    SqlValue v;
    if (!Get(col, v) || v.type != SqlType::Int) return false;
    out = v.i;
    return true;
}

bool SqliteRecord::GetText(uint32_t col, const uint8_t*& outData, uint32_t& outSize) const {
    SqlValue v;
    if (!Get(col, v) || (v.type != SqlType::Text && v.type != SqlType::Blob)) return false;
    outData = v.data;
    outSize = v.size;
    return true;
}

bool SqliteRecord::TextEquals(uint32_t col, const char* s) const {
    const uint8_t* d = nullptr;
    uint32_t n = 0u;
    if (!s || !GetText(col, d, n)) return false;
    const size_t len = strlen(s);
    return len == n && (n == 0u || memcmp(d, s, n) == 0);
}

SqliteReader::SqliteReader() : m_data(nullptr), m_size(0u), m_pageSize(0u), m_usable(0u) {}

Result SqliteReader::Open(const void* data, uint32_t size) {
    m_data = nullptr;
    const uint8_t* d = static_cast<const uint8_t*>(data);
    if (!d || size < 100u) return Result::InvalidArg;
    if (memcmp(d, "SQLite format 3\0", 16) != 0) return Result::NotSupported;
    uint32_t ps = U16Be(d + 16);
    if (ps == 1u) ps = 65536u;
    if (ps < 512u || size < ps || d[20] >= ps - 480u) return Result::NotSupported;
    m_data = d;
    m_size = size;
    m_pageSize = ps;
    m_usable = ps - d[20];
    return Result::Ok;
}

uint32_t SqliteReader::FindTable(const char* name) const {
    if (!m_data || !name) return 0u;
    FindCtx ctx = { name, 0u };
    Scan(1u, FindTableRow, &ctx);
    return ctx.root;
}

bool SqliteReader::Scan(uint32_t rootPage, SqliteRowFn fn, void* userData, uint32_t* outSkipped) const {
    uint32_t skipped = 0u;
    bool done = true;
    if (m_data && fn) done = ScanPage(rootPage, fn, userData, 0u, skipped);
    if (outSkipped) *outSkipped = skipped;
    return done;
}

bool SqliteReader::ScanPage(uint32_t n, SqliteRowFn fn, void* userData, uint32_t depth,
                            uint32_t& skipped) const {
    if (n == 0u || depth > kMaxDepth) return true;
    const uint64_t off = static_cast<uint64_t>(n - 1u) * m_pageSize;
    if (off + m_pageSize > m_size) return true;
    const uint8_t* p = m_data + off;
    const uint32_t ps = m_pageSize;
    const uint32_t h = (n == 1u) ? 100u : 0u;
    const uint8_t kind = p[h];
    const uint32_t cells = U16Be(p + h + 3);

    if (kind == 0x05u) {
        // Interior table page: left child of each cell, then the right-most child.
        if (h + 12u + 2u * cells > ps) return true;
        for (uint32_t i = 0u; i < cells; ++i) {
            const uint32_t c = U16Be(p + h + 12u + 2u * i);
            if (c + 4u > ps) return true;
            if (!ScanPage(U32Be(p + c), fn, userData, depth + 1u, skipped)) return false;
        }
        return ScanPage(U32Be(p + h + 8u), fn, userData, depth + 1u, skipped);
    }
    if (kind == 0x0du) {
        // Leaf table page: payload size, rowid, payload.
        if (h + 8u + 2u * cells > ps) return true;
        const uint32_t maxLocal = m_usable - 35u;
        for (uint32_t i = 0u; i < cells; ++i) {
            const uint32_t c = U16Be(p + h + 8u + 2u * i);
            uint64_t len = 0u, rowid = 0u;
            const uint32_t a = Varint(p, ps, c, len);
            if (a == 0u) { ++skipped; continue; }
            const uint32_t b = Varint(p, ps, c + a, rowid);
            if (b == 0u) { ++skipped; continue; }
            if (len > maxLocal) { ++skipped; continue; } // overflow pages: not supported
            const uint32_t start = c + a + b;
            if (start + len > ps) { ++skipped; continue; }
            SqliteRecord r;
            r.m_body = p + start;
            r.m_size = static_cast<uint32_t>(len);
            r.m_rowId = static_cast<int64_t>(rowid);
            uint64_t hl = 0u;
            if (Varint(r.m_body, r.m_size, 0u, hl) == 0u || hl > len) { ++skipped; continue; }
            r.m_headerLen = static_cast<uint32_t>(hl);
            if (!fn(r, userData)) return false;
        }
        return true;
    }
    return true;
}

} // namespace zeeboid
} // namespace zsdk
