#include "duphunter/file_cache.h"
#include "duphunter/db.h"

namespace duphunter {
namespace {
db::Database open_and_init(const std::filesystem::path &db_path) {
  db::Database db(db_path.string());
  db.exec(R"(
        CREATE TABLE IF NOT EXISTS file_cache (
            path  TEXT PRIMARY KEY,
            size  INTEGER NOT NULL,
            mtime INTEGER NOT NULL,
            hash  INTEGER NOT NULL
        );
    )");
  return db;
}
} // namespace

FileCache::FileCache(const std::filesystem::path &db_path)
    : db_(open_and_init(db_path)),
      lookup_stmt_(db_,
                   "SELECT size, mtime, hash FROM file_cache WHERE path = ?;"),
      upsert_stmt_(
          db_, "INSERT OR REPLACE INTO file_cache (path, size, mtime, hash) "
               "VALUES (?, ?, ?, ?);") {}

std::optional<CacheEntry> FileCache::lookup(const std::filesystem::path &path) {
  lookup_stmt_.reset();
  auto u8 = path.u8string();
  std::string utf8_path(u8.begin(), u8.end());
  lookup_stmt_.bind_text(1, utf8_path);
  if (!lookup_stmt_.step()) {
    return std::nullopt;
  }
  return CacheEntry{static_cast<std::uintmax_t>(lookup_stmt_.column_int64(0)),
                    lookup_stmt_.column_int64(1),
                    static_cast<std::uint64_t>(lookup_stmt_.column_int64(2))};
}

void FileCache::store(const std::filesystem::path &path,
                      const CacheEntry &entry) {
  upsert_stmt_.reset();
  upsert_stmt_.bind_text(1, path.string());
  upsert_stmt_.bind_int64(2, static_cast<std::int64_t>(entry.size_bytes));
  upsert_stmt_.bind_int64(3, entry.mtime);
  upsert_stmt_.bind_int64(4, static_cast<std::int64_t>(entry.hash));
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