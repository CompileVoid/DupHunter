#include "duphunter/file_cache.h"
#include "duphunter/db.h"
#include "duphunter/path_utf8.h"

namespace duphunter {
namespace {
db::Database open_and_init(const std::filesystem::path &db_path) {
  db::Database db(to_utf8(db_path));
  db.exec(R"(
    CREATE TABLE IF NOT EXISTS file_cache (
        path  TEXT PRIMARY KEY,
        size  INTEGER NOT NULL,
        mtime INTEGER NOT NULL,
        partial_hash INTEGER NOT NULL DEFAULT 0,
        hash  INTEGER NOT NULL
    );
  )");

  try {
    db.exec("ALTER TABLE file_cache ADD COLUMN partial_hash INTEGER NOT NULL "
            "DEFAULT 0;");
  } catch (...) {
  }
  return db;
}
} // namespace

FileCache::FileCache(const std::filesystem::path &db_path)
    : db_(open_and_init(db_path)),
      lookup_stmt_(db_, "SELECT size, mtime, hash, partial_hash FROM "
                        "file_cache WHERE path = ?;"),
      upsert_stmt_(db_, "INSERT OR REPLACE INTO file_cache (path, size, mtime, "
                        "hash, partial_hash) VALUES (?, ?, ?, ?, ?);") {}

std::optional<CacheEntry> FileCache::lookup(const std::filesystem::path &path) {
  lookup_stmt_.reset();
  lookup_stmt_.bind_text(1, to_utf8(path));
  if (!lookup_stmt_.step())
    return std::nullopt;
  return CacheEntry{static_cast<std::uintmax_t>(lookup_stmt_.column_int64(0)),
                    lookup_stmt_.column_int64(1),
                    static_cast<std::uint64_t>(lookup_stmt_.column_int64(2)),
                    static_cast<std::uint64_t>(lookup_stmt_.column_int64(3))};
}

void FileCache::store(const std::filesystem::path &path,
                      const CacheEntry &entry) {
  upsert_stmt_.reset();
  upsert_stmt_.bind_text(1, to_utf8(path));
  upsert_stmt_.bind_int64(2, static_cast<std::int64_t>(entry.size_bytes));
  upsert_stmt_.bind_int64(3, entry.mtime);
  upsert_stmt_.bind_int64(4, static_cast<std::int64_t>(entry.hash));
  upsert_stmt_.bind_int64(5, static_cast<std::int64_t>(entry.partial_hash));
  upsert_stmt_.step();
}

void FileCache::begin_transaction() { db_.exec("BEGIN;"); }
void FileCache::commit() { db_.exec("COMMIT;"); }
void FileCache::rollback() { db_.exec("ROLLBACK;"); }

std::int64_t FileCache::entry_count() {
  db::Statement local_stmt(db_, "SELECT COUNT(*) FROM file_cache;");
  if (local_stmt.step()) {
    return local_stmt.column_int64(0);
  }
  return 0;
}

} // namespace duphunter