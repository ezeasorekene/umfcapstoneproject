#pragma once

#include "fim/file_record.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#ifndef FIM_HAS_SQLITE
#include <unordered_map>
#endif

struct sqlite3; // forward declaration; real definition comes from <sqlite3.h>

namespace fim {

/// Persistent store for baseline integrity records.
///
/// When SQLite3 is available at configure time (FIM_HAS_SQLITE), records are
/// stored transactionally in a local database file. Otherwise an in-memory
/// fallback is used so the application still builds and runs; the fallback
/// loses data on exit and is only a development placeholder.
class BaselineStore {
public:
    /// Opens (creating if necessary) the baseline database at `databasePath`.
    /// In the in-memory fallback the path is recorded but unused.
    explicit BaselineStore(const std::string& databasePath);
    ~BaselineStore();

    BaselineStore(const BaselineStore&) = delete;
    BaselineStore& operator=(const BaselineStore&) = delete;

    /// Inserts or replaces the baseline record for rec.path.
    void upsert(const FileRecord& rec);

    /// Removes the baseline record for `path`. Returns true if one existed.
    bool remove(const std::string& path);

    /// Returns the baseline record for `path`, if present.
    std::optional<FileRecord> get(const std::string& path) const;

    /// Returns all baseline records.
    std::vector<FileRecord> all() const;

    /// Registers a folder whose contents are watched for new files.
    void addMonitoredRoot(const std::string& root);

    /// All monitored roots registered so far.
    std::vector<std::string> monitoredRoots() const;

    /// Number of baseline records currently stored.
    std::size_t size() const;

    /// True when backed by a real SQLite database, false for the fallback.
    bool isPersistent() const;

private:
    std::string dbPath_;
#ifdef FIM_HAS_SQLITE
    sqlite3* db_ = nullptr;
#else
    std::unordered_map<std::string, FileRecord> records_;
    std::vector<std::string> roots_;
#endif
};

} // namespace fim
