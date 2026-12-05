/**
 * @file sqlite_reader_test.cpp
 * @brief Host test for zeeboid::SqliteReader: reads a hand-built SQLite image and checks that rows
 *        with overflow pages are skipped and counted, as documented in chapter 13.
 */

#include "zsdk/zeeboid/sqlite_reader.hpp"

#include <stdio.h>
#include <string.h>

using zsdk::zeeboid::SqliteReader;
using zsdk::zeeboid::SqliteRecord;

namespace {

const uint32_t kPage = 512u;
uint8_t g_db[2u * kPage];
int g_failures = 0;

void Check(const char* what, bool ok) {
    if (!ok) {
        fprintf(stderr, "FAIL %s\n", what);
        ++g_failures;
    }
}

/** Builds a record (all values < 128 bytes): text when s is set, otherwise a 1-byte integer. */
struct Col {
    const char* s;
    int8_t      i;
};

uint32_t Record(const Col* cols, uint32_t n, uint8_t* out) {
    uint32_t h = 1u;
    for (uint32_t k = 0u; k < n; ++k) {
        out[h++] = cols[k].s ? static_cast<uint8_t>(2u * strlen(cols[k].s) + 13u) : 1u;
    }
    out[0] = static_cast<uint8_t>(h);
    uint32_t b = h;
    for (uint32_t k = 0u; k < n; ++k) {
        if (cols[k].s) {
            const uint32_t len = static_cast<uint32_t>(strlen(cols[k].s));
            memcpy(out + b, cols[k].s, len);
            b += len;
        } else {
            out[b++] = static_cast<uint8_t>(cols[k].i);
        }
    }
    return b;
}

/** Leaf table page with the given cells, written from the end of the page down. */
struct Cell {
    const uint8_t* data;
    uint32_t       size;
};

void LeafPage(uint32_t page, const Cell* cells, uint32_t n) {
    uint8_t* p = g_db + (page - 1u) * kPage;
    const uint32_t h = (page == 1u) ? 100u : 0u;
    p[h] = 0x0du;
    p[h + 3u] = 0u;
    p[h + 4u] = static_cast<uint8_t>(n);
    uint32_t top = kPage;
    for (uint32_t k = 0u; k < n; ++k) {
        top -= cells[k].size;
        memcpy(p + top, cells[k].data, cells[k].size);
        p[h + 8u + 2u * k] = static_cast<uint8_t>(top >> 8);
        p[h + 9u + 2u * k] = static_cast<uint8_t>(top & 0xffu);
    }
    p[h + 5u] = static_cast<uint8_t>(top >> 8);
    p[h + 6u] = static_cast<uint8_t>(top & 0xffu);
}

uint32_t SmallCell(uint8_t rowid, const Col* cols, uint32_t n, uint8_t* out) {
    const uint32_t len = Record(cols, n, out + 2u);
    out[0] = static_cast<uint8_t>(len);
    out[1] = rowid;
    return len + 2u;
}

void BuildDb() {
    memset(g_db, 0, sizeof(g_db));
    memcpy(g_db, "SQLite format 3", 16u);
    g_db[16] = static_cast<uint8_t>(kPage >> 8);
    g_db[17] = static_cast<uint8_t>(kPage & 0xffu);

    // Page 1, sqlite_master: table "t" rooted at page 2.
    static uint8_t master[128];
    const Col m[] = { { "table", 0 }, { "t", 0 }, { "t", 0 }, { nullptr, 2 }, { "CREATE TABLE t(a)", 0 } };
    const Cell page1[] = { { master, SmallCell(1u, m, 5u, master) } };
    LeafPage(1u, page1, 1u);

    // Page 2: rowid 1 (a = 7), rowid 2 with a 1000-byte payload (overflow), rowid 3 (a = 9).
    static uint8_t r1[16], r3[16], big[64];
    const Col a7[] = { { nullptr, 7 } };
    const Col a9[] = { { nullptr, 9 } };
    big[0] = 0x87u; // varint 1000
    big[1] = 0x68u;
    big[2] = 2u;    // rowid; the local payload and overflow page number follow and are not read
    const Cell page2[] = { { r1, SmallCell(1u, a7, 1u, r1) }, { big, sizeof(big) }, { r3, SmallCell(3u, a9, 1u, r3) } };
    LeafPage(2u, page2, 3u);
}

struct Seen {
    int64_t  rowid[4];
    int64_t  a[4];
    uint32_t count;
    uint32_t stopAfter;
};

bool Visit(const SqliteRecord& r, void* ud) {
    Seen* s = static_cast<Seen*>(ud);
    if (s->count < 4u) {
        s->rowid[s->count] = r.GetRowId();
        if (!r.GetInt(0u, s->a[s->count])) s->a[s->count] = -1;
    }
    ++s->count;
    return s->count != s->stopAfter;
}

} // namespace

int main() {
    BuildDb();
    SqliteReader db;
    Check("Open", db.Open(g_db, sizeof(g_db)) == zsdk::Result::Ok);
    const uint32_t root = db.FindTable("t");
    Check("FindTable(t) == 2", root == 2u);
    Check("FindTable(missing) == 0", db.FindTable("missing") == 0u);

    Seen s;
    memset(&s, 0, sizeof(s));
    uint32_t skipped = 99u;
    Check("Scan completes", db.Scan(root, Visit, &s, &skipped));
    Check("two rows visited", s.count == 2u);
    Check("row 1 is a = 7", s.rowid[0] == 1 && s.a[0] == 7);
    Check("row 3 is a = 9", s.rowid[1] == 3 && s.a[1] == 9);
    Check("overflow row counted as skipped", skipped == 1u);

    memset(&s, 0, sizeof(s));
    s.stopAfter = 1u;
    Check("Scan reports a stop by the visitor", !db.Scan(root, Visit, &s));

    memset(&s, 0, sizeof(s));
    Check("sqlite_master has no skipped rows", db.Scan(1u, Visit, &s, &skipped) && skipped == 0u);

    if (g_failures == 0) printf("sqlite_reader_test: OK\n");
    return g_failures == 0 ? 0 : 1;
}
