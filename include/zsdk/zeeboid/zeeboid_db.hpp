/**
 * @file zeeboid_db.hpp
 * @brief The Zeeboids saved on the console by the Zeeboids app.
 *
 * The app keeps a SQLite database at `fs:/zeeboiddata/zeeboid.db`, readable by
 * any game, and one folder per Zeeboid, `fs:/zeeboiddata/NN/`, with the baked
 * head (`head00.m3g`, `head01.m3g`) and face texture (`texture.dds`). NN is the
 * Zeeboid's `lid` (two digits); if that folder has no head, `slot + 1` is tried.
 *
 * On Windows the base folder is `zeeboiddata/` in the working directory.
 * ZSDK ships no Zeeboid assets: the data on the console belongs to the user.
 */

#ifndef ZSDK_ZEEBOID_ZEEBOID_DB_HPP
#define ZSDK_ZEEBOID_ZEEBOID_DB_HPP

#include "zsdk/core/types.hpp"

namespace zsdk {
namespace fs { class FileSystem; }
namespace zeeboid {

static constexpr uint32_t kMaxZeeboids       = 8u;
static constexpr uint32_t kNicknameLength    = 24u;
static constexpr uint32_t kZeeboidPathLength = 64u;

/** @brief One Zeeboid of the console. */
struct ZeeboidEntry {
    uint8_t slot;                       /**< Slot in the Zeeboids app (0..). */
    uint8_t folder;                     /**< NN of the folder with the baked parts. */
    uint8_t uniformId;                  /**< `zeeboid_body.uniform_id`. */
    uint8_t female;                     /**< 1 when `zeeboids.gender` is 0. */
    int32_t lid;                        /**< Local id (`slots.lid`). */
    char    nickname[kNicknameLength];  /**< UTF-8, NUL-terminated (truncated). */
};

class ZeeboidDb : public NonCopyable {
public:
    ZeeboidDb();

    /**
     * @brief Reads the database from `fs:/zeeboiddata` (Zeebo) or `zeeboiddata`
     * (Windows) and finds each Zeeboid's folder.
     * @return Result::NotFound if there is no database (no Zeeboid on the console).
     */
    Result Load(fs::FileSystem& fs);

    /** @brief Same as Load(), from a given base folder (no trailing slash). */
    Result LoadFrom(fs::FileSystem& fs, const char* baseDir);

    /**
     * @brief Parses an in-memory `zeeboid.db` without touching the file system;
     * `folder` is set to the `lid` and the base folder to @p baseDir.
     */
    Result Parse(const void* data, uint32_t size, const char* baseDir);

    uint32_t            GetCount() const { return m_count; }
    const ZeeboidEntry* GetEntry(uint32_t index) const;
    const char*         GetBaseDir() const { return m_baseDir; }

    /**
     * @brief Builds "<base>/NN/<fileName>" for entry @p index
     * (e.g. "head00.m3g", "head01.m3g", "texture.dds").
     */
    bool BuildPath(uint32_t index, const char* fileName, char* out, uint32_t outSize) const;

private:
    void ResolveFolders(fs::FileSystem& fs);

    ZeeboidEntry m_entries[kMaxZeeboids];
    uint32_t     m_count;
    char         m_baseDir[32];
};

} // namespace zeeboid
} // namespace zsdk

#endif /* ZSDK_ZEEBOID_ZEEBOID_DB_HPP */
