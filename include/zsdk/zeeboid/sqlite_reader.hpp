/**
 * @file sqlite_reader.hpp
 * @brief Minimal read-only SQLite 3 reader over an in-memory database image.
 *
 * Enough to read the console's shared `zeeboid.db`: it finds a table root in
 * `sqlite_master` and walks the rows of a table b-tree. No allocation; the
 * reader keeps a pointer to the caller's buffer, which must outlive it.
 *
 * Limitations: rows larger than the page's local payload (rows with overflow
 * pages) are skipped and counted (see Scan's outSkipped); indices and WITHOUT
 * ROWID tables are not read.
 */

#ifndef ZSDK_ZEEBOID_SQLITE_READER_HPP
#define ZSDK_ZEEBOID_SQLITE_READER_HPP

#include "zsdk/core/types.hpp"

namespace zsdk {
namespace zeeboid {

/** @brief SQLite storage class of a column value. */
enum class SqlType : uint8_t {
    Null = 0,
    Int,
    Real,
    Text,
    Blob
};

/** @brief One column value. Text/Blob point into the database buffer (Text is not NUL-terminated). */
struct SqlValue {
    SqlType        type;
    int64_t        i;
    double         r;
    const uint8_t* data;
    uint32_t       size;
};

/** @brief One table row, valid while the database buffer lives. */
class SqliteRecord {
public:
    SqliteRecord();

    int64_t GetRowId() const { return m_rowId; }

    /** @brief Column @p col; false if the row has fewer columns or is malformed. */
    bool Get(uint32_t col, SqlValue& out) const;
    /** @brief Integer column (false for any other type). */
    bool GetInt(uint32_t col, int64_t& out) const;
    /** @brief Text or blob column. */
    bool GetText(uint32_t col, const uint8_t*& outData, uint32_t& outSize) const;
    /** @brief True if column @p col is text equal to the C string @p s. */
    bool TextEquals(uint32_t col, const char* s) const;

private:
    friend class SqliteReader;
    const uint8_t* m_body;
    uint32_t       m_size;
    uint32_t       m_headerLen;
    int64_t        m_rowId;
};

/** @brief Row visitor: return false to stop the scan. */
typedef bool (*SqliteRowFn)(const SqliteRecord& row, void* userData);

class SqliteReader {
public:
    SqliteReader();

    /** @brief Validates the header. Does not copy @p data. */
    Result Open(const void* data, uint32_t size);
    bool   IsOpen() const { return m_data != nullptr; }

    /** @brief Root page of table @p name, or 0 if not found. */
    uint32_t FindTable(const char* name) const;

    /**
     * @brief Visits every row of the table rooted at @p rootPage, in rowid order.
     * @param outSkipped Optional: receives the number of rows that were not visited because they
     *        use overflow pages or are malformed. 0 means the scan read the whole table.
     * @return false if the visitor stopped the scan.
     */
    bool Scan(uint32_t rootPage, SqliteRowFn fn, void* userData, uint32_t* outSkipped = nullptr) const;

private:
    bool ScanPage(uint32_t page, SqliteRowFn fn, void* userData, uint32_t depth, uint32_t& skipped) const;

    const uint8_t* m_data;
    uint32_t       m_size;
    uint32_t       m_pageSize;
    uint32_t       m_usable;
};

} // namespace zeeboid
} // namespace zsdk

#endif /* ZSDK_ZEEBOID_SQLITE_READER_HPP */
