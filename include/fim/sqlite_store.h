#pragma once

#include "fim/baseline_store.h"

struct sqlite3; // forward declaration; real definition comes from <sqlite3.h>

namespace fim {

/// Persistent baseline store backed by an embedded SQLite database.
///
/// All writes are transactional (ACID), so a crash mid-update cannot leave a
/// half-written baseline. Encapsulation: the raw sqlite3 handle never leaves
/// this class.
class SqliteStore final : public BaselineStore {
public:
    /// Opens (creating if necessary) the database file at `databasePath`.
    explicit SqliteStore(const std::string& databasePath);
    ~SqliteStore() override;

    SqliteStore(const SqliteStore&) = delete;
    SqliteStore& operator=(const SqliteStore&) = delete;

    void upsert(const FileRecord& rec) override;
    bool remove(const std::string& path) override;
    std::optional<FileRecord> get(const std::string& path) const override;
    std::vector<FileRecord> all() const override;
    void addMonitoredRoot(const std::string& root) override;
    bool removeMonitoredRoot(const std::string& root) override;
    std::vector<std::string> monitoredRoots() const override;
    void addExclusion(const std::string& path) override;
    std::vector<std::string> exclusions() const override;
    std::size_t size() const override;
    bool isPersistent() const override { return true; }
    std::string backendName() const override { return "SQLite database (persistent)"; }

private:
    sqlite3* db_ = nullptr;
};

} // namespace fim
