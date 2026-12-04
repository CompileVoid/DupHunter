#pragma once

#include "db.h"

#include <cstdint>
#include <filesystem>
#include <optional>

namespace duphunter {

struct CacheEntry {
  std::uintmax_t size_bytes;
  std::int64_t mtime;
  std::uint64_t hash;
};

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

} // namespace duphunter