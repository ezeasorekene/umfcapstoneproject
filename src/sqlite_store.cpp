#include "fim/sqlite_store.h"

#ifdef FIM_HAS_SQLITE

#include <stdexcept>

#include <sqlite3.h>

namespace fim {

namespace {

void execOrThrow(sqlite3* db, const char* sql) {
    char* error = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &error) != SQLITE_OK) {
        std::string message = error ? error : "unknown SQLite error";
        sqlite3_free(error);
        throw std::runtime_error("SQLite error: " + message);
    }
}

/// RAII wrapper for sqlite3_stmt (OOP: encapsulation of resource lifetime).
class Statement {
public:
    Statement(sqlite3* db, const char* sql) : db_(db), stmt_(nullptr) {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK) {
            throw std::runtime_error("SQLite prepare failed: " +
                                     std::string(sqlite3_errmsg(db)));
        }
    }
    ~Statement() { sqlite3_finalize(stmt_); }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    sqlite3_stmt* get() const { return stmt_; }
private:
    sqlite3* db_;
    sqlite3_stmt* stmt_;
};

FileRecord readRow(sqlite3_stmt* stmt) {
    FileRecord rec;
    rec.path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
    rec.hash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    rec.size = static_cast<std::uintmax_t>(sqlite3_column_int64(stmt, 2));
    rec.timestamp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
    return rec;
}

} // namespace

SqliteStore::SqliteStore(const std::string& databasePath) {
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
        ");"
        "CREATE TABLE IF NOT EXISTS exclusions ("
        "  path TEXT PRIMARY KEY"
        ");");
}

SqliteStore::~SqliteStore() {
    if (db_) sqlite3_close(db_);
}

void SqliteStore::upsert(const FileRecord& rec) {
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

bool SqliteStore::remove(const std::string& path) {
    Statement stmt(db_, "DELETE FROM baseline WHERE path = ?;");
    sqlite3_bind_text(stmt.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite delete failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
    return sqlite3_changes(db_) > 0;
}

std::optional<FileRecord> SqliteStore::get(const std::string& path) const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path, hash, size, updated FROM baseline WHERE path = ?;");
    sqlite3_bind_text(stmt.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_ROW) {
        return std::nullopt;
    }
    return readRow(stmt.get());
}

std::vector<FileRecord> SqliteStore::all() const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path, hash, size, updated FROM baseline ORDER BY path;");
    std::vector<FileRecord> records;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        records.push_back(readRow(stmt.get()));
    }
    return records;
}

void SqliteStore::addMonitoredRoot(const std::string& root) {
    Statement stmt(db_,
        "INSERT OR IGNORE INTO monitored_roots (path) VALUES (?);");
    sqlite3_bind_text(stmt.get(), 1, root.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite insert failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
}

bool SqliteStore::removeMonitoredRoot(const std::string& root) {
    Statement stmt(db_, "DELETE FROM monitored_roots WHERE path = ?;");
    sqlite3_bind_text(stmt.get(), 1, root.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite delete failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
    return sqlite3_changes(db_) > 0;
}

std::vector<std::string> SqliteStore::monitoredRoots() const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path FROM monitored_roots ORDER BY path;");
    std::vector<std::string> roots;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        roots.emplace_back(
            reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0)));
    }
    return roots;
}

void SqliteStore::addExclusion(const std::string& path) {
    Statement stmt(db_,
        "INSERT OR IGNORE INTO exclusions (path) VALUES (?);");
    sqlite3_bind_text(stmt.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        throw std::runtime_error("SQLite insert failed: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
}

std::vector<std::string> SqliteStore::exclusions() const {
    Statement stmt(const_cast<sqlite3*>(db_),
        "SELECT path FROM exclusions ORDER BY path;");
    std::vector<std::string> paths;
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        paths.emplace_back(
            reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 0)));
    }
    return paths;
}

std::size_t SqliteStore::size() const {
    Statement stmt(const_cast<sqlite3*>(db_), "SELECT COUNT(*) FROM baseline;");
    if (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        return static_cast<std::size_t>(sqlite3_column_int64(stmt.get(), 0));
    }
    return 0;
}

} // namespace fim

#endif // FIM_HAS_SQLITE
