#include "duphunter/db.h"

namespace db {
Database::Database(const std::string &path) {
  int rc = sqlite3_open(path.c_str(), &db_);
  if (rc != SQLITE_OK) {
    std::string msg = sqlite3_errmsg(db_);
    sqlite3_close(db_);
    db_ = nullptr;
    throw Error("Can't open '" + path + "': " + msg, rc);
  }
}

Database::~Database() { sqlite3_close(db_); }

Database::Database(Database &&other) noexcept : db_{other.db_} {
  other.db_ = nullptr;
}

Database &Database::operator=(Database &&other) noexcept {
  if (this == &other) {
    return *this;
  }

  sqlite3_close(db_);
  db_ = other.db_;
  other.db_ = nullptr;

  return *this;
}

void Database::exec(const std::string &sql) {
  char *errMsg = nullptr;
  int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
  if (rc != SQLITE_OK) {
    std::string msg = errMsg ? errMsg : sqlite3_errmsg(db_);
    sqlite3_free(errMsg);
    throw Error("SQLite exec error: " + msg, rc);
  }
}

std::int64_t Database::last_insert_rowid() const noexcept {
  return static_cast<std::int64_t>(sqlite3_last_insert_rowid(db_));
}

int Database::changes() const noexcept { return sqlite3_changes(db_); }

Statement::Statement(Database &database, const std::string &sql) {
  int rc =
      sqlite3_prepare_v2(database.handle(), sql.c_str(), -1, &stmt_, nullptr);
  if (rc != SQLITE_OK) {
    std::string msg = sqlite3_errmsg(database.handle());
    if (stmt_) {
      sqlite3_finalize(stmt_);
      stmt_ = nullptr;
    }
    throw Error("Can't prepare '" + sql + "': " + msg, rc);
  }
}

Statement::~Statement() { sqlite3_finalize(stmt_); }

Statement::Statement(Statement &&other) noexcept : stmt_(other.stmt_) {
  other.stmt_ = nullptr;
}

Statement &Statement::operator=(Statement &&other) noexcept {
  if (this == &other) {
    return *this;
  }

  sqlite3_finalize(stmt_);
  stmt_ = other.stmt_;
  other.stmt_ = nullptr;

  return *this;
}

void Statement::bind_text(int index, const std::string &value) {
  int rc = sqlite3_bind_text(stmt_, index, value.c_str(),
                             static_cast<int>(value.size()), SQLITE_TRANSIENT);
  if (rc != SQLITE_OK) {
    throw Error("bind_text failed at index " + std::to_string(index) + ": " +
                    sqlite3_errmsg(sqlite3_db_handle(stmt_)),
                rc);
  }
}

void Statement::bind_int64(int index, std::int64_t value) {
  int rc = sqlite3_bind_int64(stmt_, index, static_cast<sqlite3_int64>(value));
  if (rc != SQLITE_OK) {
    throw Error("bind_int64 failed at index " + std::to_string(index) + ": " +
                    sqlite3_errmsg(sqlite3_db_handle(stmt_)),
                rc);
  }
}

void Statement::bind_null(int index) {
  int rc = sqlite3_bind_null(stmt_, index);
  if (rc != SQLITE_OK) {
    throw Error("bind_null failed at index " + std::to_string(index) + ": " +
                    sqlite3_errmsg(sqlite3_db_handle(stmt_)),
                rc);
  }
}

bool Statement::step() {
  int rc = sqlite3_step(stmt_);
  if (rc == SQLITE_ROW)
    return true;
  if (rc == SQLITE_DONE)
    return false;
  throw Error(sqlite3_errmsg(sqlite3_db_handle(stmt_)), rc);
}

void Statement::reset() {
  int rc = sqlite3_reset(stmt_);
  sqlite3_clear_bindings(stmt_);
  if (rc != SQLITE_OK) {
    throw Error("Statement reset failed: " +
                    std::string(sqlite3_errmsg(sqlite3_db_handle(stmt_))),
                rc);
  }
}

bool Statement::column_is_null(int index) const {
  return sqlite3_column_type(stmt_, index) == SQLITE_NULL;
}

std::int64_t Statement::column_int64(int index) const {
  return static_cast<std::int64_t>(sqlite3_column_int64(stmt_, index));
}

std::optional<std::string> Statement::column_text(int index) const {
  if (column_is_null(index)) {
    return std::nullopt;
  }

  const unsigned char *raw_text = sqlite3_column_text(stmt_, index);
  if (!raw_text) {
    return std::nullopt;
  }

  int bytes = sqlite3_column_bytes(stmt_, index);
  return std::string(reinterpret_cast<const char *>(raw_text),
                     static_cast<std::size_t>(bytes));
}
} // namespace db