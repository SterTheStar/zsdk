/**
 * @file zeeboid_db.cpp
 * @brief Reads the console's `zeeboid.db` (see zeeboid_db.hpp).
 */

#include "zsdk/zeeboid/zeeboid_db.hpp"
#include "zsdk/zeeboid/sqlite_reader.hpp"
#include "zsdk/fs/filesystem.hpp"
#include "zsdk/debug/logger.hpp"

#include <string.h>

namespace zsdk {
namespace zeeboid {

namespace {

const char* const kBaseDirs[] = { "fs:/zeeboiddata", "zeeboiddata" };

struct ParseCtx {
    ZeeboidEntry* entries;
    uint32_t      count;
};

ZeeboidEntry* FindByLid(ParseCtx* ctx, const SqliteRecord& r) {
    int64_t lid = 0;
    if (!r.GetInt(0u, lid)) return nullptr;
    for (uint32_t i = 0u; i < ctx->count; ++i) {
        if (ctx->entries[i].lid == lid) return &ctx->entries[i];
    }
    return nullptr;
}

// slots(lid, slot)
bool SlotRow(const SqliteRecord& r, void* ud) {
    ParseCtx* ctx = static_cast<ParseCtx*>(ud);
    int64_t lid = 0, slot = 0;
    if (ctx->count < kMaxZeeboids && r.GetInt(0u, lid) && r.GetInt(1u, slot) &&
        slot >= 0 && slot < 99 && lid >= 0 && lid < 0x7fffffff) {
        ZeeboidEntry& e = ctx->entries[ctx->count++];
        memset(&e, 0, sizeof(e));
        e.slot = static_cast<uint8_t>(slot);
        e.lid = static_cast<int32_t>(lid);
        e.folder = static_cast<uint8_t>(lid > 99 ? 99 : lid);
    }
    return true;
}

// zeeboids(lid, id, zid, password, creator_IMEI, nickname, gender, ...)
bool ZeeboidRow(const SqliteRecord& r, void* ud) {
    ParseCtx* ctx = static_cast<ParseCtx*>(ud);
    ZeeboidEntry* e = FindByLid(ctx, r);
    if (!e) return true;
    const uint8_t* name = nullptr;
    uint32_t len = 0u;
    if (r.GetText(5u, name, len)) {
        if (len > kNicknameLength - 1u) {
            len = kNicknameLength - 1u;
            // Do not cut a UTF-8 sequence in half.
            while (len > 0u && (name[len] & 0xc0u) == 0x80u) --len;
        }
        memcpy(e->nickname, name, len);
        e->nickname[len] = '\0';
    }
    int64_t gender = -1;
    e->female = (r.GetInt(6u, gender) && gender == 0) ? 1u : 0u;
    return true;
}

// zeeboid_body(lid, uniform_id, modified)
bool BodyRow(const SqliteRecord& r, void* ud) {
    ParseCtx* ctx = static_cast<ParseCtx*>(ud);
    ZeeboidEntry* e = FindByLid(ctx, r);
    int64_t uniform = 0;
    if (e && r.GetInt(1u, uniform)) {
        e->uniformId = static_cast<uint8_t>(uniform < 0 ? 0 : (uniform > 255 ? 255 : uniform));
    }
    return true;
}

void CopyStr(char* dst, uint32_t dstSize, const char* src) {
    uint32_t i = 0u;
    for (; src && src[i] && i + 1u < dstSize; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

} // namespace

ZeeboidDb::ZeeboidDb() : m_count(0u) {
    memset(m_entries, 0, sizeof(m_entries));
    m_baseDir[0] = '\0';
}

Result ZeeboidDb::Load(fs::FileSystem& fs) {
    Result last = Result::NotFound;
    for (uint32_t i = 0u; i < sizeof(kBaseDirs) / sizeof(kBaseDirs[0]); ++i) {
        last = LoadFrom(fs, kBaseDirs[i]);
        if (Succeeded(last)) return last;
    }
    return last;
}

Result ZeeboidDb::LoadFrom(fs::FileSystem& fs, const char* baseDir) {
    m_count = 0u;
    if (!baseDir) return Result::InvalidArg;
    char path[kZeeboidPathLength];
    static const char kDbFile[] = "/zeeboid.db";
    CopyStr(path, sizeof(path) - sizeof(kDbFile), baseDir);
    memcpy(path + strlen(path), kDbFile, sizeof(kDbFile));
    if (!fs.Exists(path)) return Result::NotFound;
    void* buf = nullptr;
    uint32_t size = 0u;
    Result r = fs.ReadAllBytes(path, &buf, size);
    if (Failed(r)) return r;
    r = Parse(buf, size, baseDir);
    fs::FileSystem::FreeBuffer(buf);
    if (Succeeded(r)) ResolveFolders(fs);
    return r;
}

Result ZeeboidDb::Parse(const void* data, uint32_t size, const char* baseDir) {
    m_count = 0u;
    CopyStr(m_baseDir, sizeof(m_baseDir), baseDir ? baseDir : "");
    SqliteReader db;
    Result r = db.Open(data, size);
    if (Failed(r)) return r;
    const uint32_t slots = db.FindTable("slots");
    const uint32_t zeeboids = db.FindTable("zeeboids");
    if (slots == 0u || zeeboids == 0u) return Result::NotSupported;

    ParseCtx ctx = { m_entries, 0u };
    uint32_t skipped = 0u, n = 0u;
    db.Scan(slots, SlotRow, &ctx, &n);
    skipped += n;
    // Slot order (insertion sort, at most kMaxZeeboids entries).
    for (uint32_t i = 1u; i < ctx.count; ++i) {
        ZeeboidEntry e = m_entries[i];
        uint32_t j = i;
        for (; j > 0u && m_entries[j - 1u].slot > e.slot; --j) m_entries[j] = m_entries[j - 1u];
        m_entries[j] = e;
    }
    db.Scan(zeeboids, ZeeboidRow, &ctx, &n);
    skipped += n;
    const uint32_t body = db.FindTable("zeeboid_body");
    if (body != 0u) {
        db.Scan(body, BodyRow, &ctx, &n);
        skipped += n;
    }
    if (skipped != 0u) {
        // Rows with SQLite overflow pages are not read (see SqliteReader); the list may be partial.
        ZSDK_LOG_WARN("ZBD", "zeeboid.db: %u row(s) skipped, list may be incomplete", skipped);
    }
    m_count = ctx.count;
    return Result::Ok;
}

void ZeeboidDb::ResolveFolders(fs::FileSystem& fs) {
    char path[kZeeboidPathLength];
    for (uint32_t i = 0u; i < m_count; ++i) {
        ZeeboidEntry& e = m_entries[i];
        const uint8_t byLid = e.folder;
        const uint8_t bySlot = static_cast<uint8_t>(e.slot + 1u);
        if (BuildPath(i, "head00.m3g", path, sizeof(path)) && fs.Exists(path)) continue;
        e.folder = bySlot;
        if (BuildPath(i, "head00.m3g", path, sizeof(path)) && fs.Exists(path)) continue;
        e.folder = byLid;
    }
}

const ZeeboidEntry* ZeeboidDb::GetEntry(uint32_t index) const {
    return index < m_count ? &m_entries[index] : nullptr;
}

bool ZeeboidDb::BuildPath(uint32_t index, const char* fileName, char* out, uint32_t outSize) const {
    if (index >= m_count || !fileName || !out || outSize == 0u) return false;
    const uint32_t baseLen = static_cast<uint32_t>(strlen(m_baseDir));
    const uint32_t fileLen = static_cast<uint32_t>(strlen(fileName));
    if (baseLen + 4u + fileLen + 1u > outSize) {
        out[0] = '\0';
        return false;
    }
    const uint32_t n = m_entries[index].folder;
    memcpy(out, m_baseDir, baseLen);
    char* p = out + baseLen;
    *p++ = '/';
    *p++ = static_cast<char>('0' + (n / 10u) % 10u);
    *p++ = static_cast<char>('0' + n % 10u);
    *p++ = '/';
    memcpy(p, fileName, fileLen + 1u);
    return true;
}

} // namespace zeeboid
} // namespace zsdk
