#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>

namespace db {

class Error : public std::runtime_error {
public:
  Error(const std::string& message, int rc)
      : std::runtime_error(message), rc_(rc) {}
  int code() const noexcept { return rc_; }
private:
  int rc_;
};

class Database {
public:
  explicit Database(const std::string& path);
  ~Database();

  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;
  Database(Database&& other) noexcept;
  Database& operator=(Database&& other) noexcept;

  void exec(const std::string& sql);
  std::int64_t last_insert_rowid() const noexcept;
  int changes() const noexcept;
  sqlite3* handle() const noexcept { return db_; }

private:
  sqlite3* db_ = nullptr;
};

class Statement {
public:
  Statement(Database& database, const std::string& sql);
  ~Statement();

  Statement(const Statement&) = delete;
  Statement& operator=(const Statement&) = delete;
  Statement(Statement&& other) noexcept;
  Statement& operator=(Statement&& other) noexcept;

  void bind_text(int index, const std::string& value);
  void bind_int64(int index, std::int64_t value);
  void bind_null(int index);

  bool step();
  void reset();

  bool column_is_null(int index) const;
  std::int64_t column_int64(int index) const;
  std::optional<std::string> column_text(int index) const;

private:
  sqlite3_stmt* stmt_ = nullptr;
};

}  // namespace db