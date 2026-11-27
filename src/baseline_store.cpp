#include "fim/baseline_store.h"

#include <algorithm>
#include <stdexcept>

#ifdef FIM_HAS_SQLITE
#include <sqlite3.h>
#endif

namespace fim {

#ifdef FIM_HAS_SQLITE

namespace {

void execOrThrow(sqlite3* db, const char* sql) {
    char* error = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : "unknown SQLite error";
        sqlite3_free(error);
        throw std::runtime_error("SQLite error: " + message);
    }
}

class Statement {
public:
    Statement(sqlite3* db, const char* sql) : db_(db), stmt_(nullptr) {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK) {
            throw std::runtime_error("SQLite prepare failed: " +
                                     std::string(sqlite3_errmsg(db)));
        }
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    sqlite3_stmt* get() const { return stmt_; }
private:
    sqlite3* db_;
    sqlite3_stmt* stmt_;
};

} // namespace

BaselineStore::BaselineStore(const std::string& databasePath)
    : dbPath_(databasePath) {
    if (sqlite3_open(databasePath.c_str(), &db_) != SQLITE_OK) {
        std::string message = db_ ? sqlite3_errmsg(db_) : "out of memory";
        if (db_) sqlite3_close(db_);
        throw std::runtime_error("Cannot open baseline database: " + message);
    }
    execOrThrow(db_,
        "PRAGMA journal_mode=WAL;"
        "CREATE TABLE IF NOT EXISTS baseline ("
        "  path TEXT PRIMARY KEY,"
        "  hash TEXT NOT NULL,"
        "  size INTEGER NOT NULL,"
        "  updated TEXT NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS monitored_roots ("
        "  path TEXT PRIMARY KEY"
        ");");
}

BaselineStore::~BaselineStore() {
    if (db_) sqlite3_close(db_);
}

void BaselineStore::upsert(const FileRecord& rec) {
    Statement stmt(db_,
        "INSERT INTO baseline (path, hash, size, updated) VALUES (?, ?, ?, ?) "
        "ON CONFLICT(path) DO UPDATE SET hash=excluded.hash, "
        "size=excluded.size, updated=excluded.updated;");
    sqlite3_bind_text(stmt.get(), 1, rec.path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, rec.hash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt.get(), 3, static_cast<sqlite3_int64>(rec.size));
    sqlite3_bind_text(stmt.get(), 4, rec.timestamp.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite upsert failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
}

bool BaselineStore::remove(const std::string& path) {
    Statement stmt(db_, "DELETE FROM baseline WHERE path = ?;");
    sqlite3_bind_text(stmt.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite delete failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
    return sqlite3_changes(db_) > 0;
}

std::optional<FileRecord> BaselineStore::get(const std::string& path) const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path, hash, size, updated FROM baseline WHERE path = ?;");
    sqlite3_bind_text(stmt.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_ROW) {
        return std::nullopt;
    }
    FileRecord rec;
    rec.path = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0));
    rec.hash = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 1));
    rec.size = static_cast<std::uintmax_t>(sqlite3_column_int64(stmt.get(), 2));
    rec.timestamp = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 3));
    return rec;
}

std::vector<FileRecord> BaselineStore::all() const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path, hash, size, updated FROM baseline ORDER BY path;");
    std::vector<FileRecord> records;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        FileRecord rec;
        rec.path = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0));
        rec.hash = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 1));
        rec.size = static_cast<std::uintmax_t>(sqlite3_column_int64(stmt.get(), 2));
        rec.timestamp = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 3));
        records.push_back(std::move(rec));
    }
    return records;
}

void BaselineStore::addMonitoredRoot(const std::string& root) {
    Statement stmt(db_,
        "INSERT OR IGNORE INTO monitored_roots (path) VALUES (?);");
    sqlite3_bind_text(stmt.get(), 1, root.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite insert failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
}

std::vector<std::string> BaselineStore::monitoredRoots() const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path FROM monitored_roots ORDER BY path;");
    std::vector<std::string> roots;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        roots.emplace_back(
            reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0)));
    }
    return roots;
}

std::size_t BaselineStore::size() const {
    Statement stmt(const_cast<sqlite3*>(db_), "SELECT COUNT(*) FROM baseline;");
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        return static_cast<std::size_t>(sqlite3_column_int64(stmt.get(), 0));
    }
    return 0;
}

bool BaselineStore::isPersistent() const { return true; }

#else // !FIM_HAS_SQLITE — in-memory development fallback

BaselineStore::BaselineStore(const std::string& databasePath)
    : dbPath_(databasePath) {}

BaselineStore::~BaselineStore() = default;

void BaselineStore::upsert(const FileRecord& rec) {
    records_[rec.path] = rec;
}

bool BaselineStore::remove(const std::string& path) {
    return records_.erase(path) > 0;
}

std::optional<FileRecord> BaselineStore::get(const std::string& path) const {
    auto it = records_.find(path);
    if (it == records_.end()) return std::nullopt;
    return it->second;
}

std::vector<FileRecord> BaselineStore::all() const {
    std::vector<FileRecord> records;
    records.reserve(records_.size());
    for (const auto& entry : records_) records.push_back(entry.second);
    std::sort(records.begin(), records.end(),
              [](const FileRecord& a, const FileRecord& b) {
                  return a.path < b.path;
              });
    return records;
}

void BaselineStore::addMonitoredRoot(const std::string& root) {
    if (std::find(roots_.begin(), roots_.end(), root) == roots_.end()) {
        roots_.push_back(root);
    }
}

std::vector<std::string> BaselineStore::monitoredRoots() const {
    return roots_;
}

std::size_t BaselineStore::size() const { return records_.size(); }

bool BaselineStore::isPersistent() const { return false; }

#endif // FIM_HAS_SQLITE

} // namespace fim
