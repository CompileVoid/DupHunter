#pragma once

#include "db.h"

#include <cstdint>
#include <filesystem>
#include <optional>

namespace duphunter {

struct CacheEntry {
  std::uintmax_t size_bytes = 0;
  std::int64_t mtime = 0;
  std::uint64_t hash = 0;
  std::uint64_t partial_hash = 0;
};

inline std::int64_t file_mtime(const std::filesystem::path &p) noexcept {
  std::error_code ec;
  auto t = std::filesystem::last_write_time(p, ec);
  if (ec)
    return 0;
  return static_cast<std::int64_t>(t.time_since_epoch().count());
}

class FileCache {
public:
  explicit FileCache(const std::filesystem::path &db_path);

  std::optional<CacheEntry> lookup(const std::filesystem::path &path);
  void store(const std::filesystem::path &path, const CacheEntry &entry);

  void begin_transaction();
  void commit();
  void rollback();

  std::int64_t entry_count();

private:
  db::Database db_;
  db::Statement lookup_stmt_;
  db::Statement upsert_stmt_;
};

class CacheTransaction {
public:
  explicit CacheTransaction(FileCache &cache) : cache_(cache) {
    cache_.begin_transaction();
  }
  ~CacheTransaction() {
    if (!committed_) {
      try {
        cache_.rollback();
      } catch (...) {
      } // из dtor не бросаем
    }
  }
  void commit() {
    cache_.commit();
    committed_ = true;
  }

  CacheTransaction(const CacheTransaction &) = delete;
  CacheTransaction &operator=(const CacheTransaction &) = delete;

private:
  FileCache &cache_;
  bool committed_ = false;
};

} // namespace duphunter