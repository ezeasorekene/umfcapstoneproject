#pragma once

#include "fim/file_record.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace fim {

/// Abstract interface for baseline integrity storage (OOP: polymorphism).
///
/// Concrete backends (SQLite for persistence, in-memory as a development
/// fallback) implement this interface; Scanner and the UI only ever see
/// BaselineStore references, so the storage technology can be swapped
/// without touching detection logic.
class BaselineStore {
public:
    virtual ~BaselineStore() = default;

    /// Inserts or replaces the baseline record for rec.path.
    virtual void upsert(const FileRecord& rec) = 0;

    /// Removes the baseline record for `path`. Returns true if one existed.
    virtual bool remove(const std::string& path) = 0;

    /// Returns the baseline record for `path`, if present.
    virtual std::optional<FileRecord> get(const std::string& path) const = 0;

    /// Returns all baseline records, ordered by path.
    virtual std::vector<FileRecord> all() const = 0;

    /// Registers a folder whose contents are watched for new files.
    virtual void addMonitoredRoot(const std::string& root) = 0;

    /// Stops watching a folder. Returns true if it was registered.
    virtual bool removeMonitoredRoot(const std::string& root) = 0;

    /// All monitored roots registered so far.
    virtual std::vector<std::string> monitoredRoots() const = 0;

    /// Marks a path (file or folder) as excluded from future scans, so
    /// unmonitored files are not re-reported as new.
    virtual void addExclusion(const std::string& path) = 0;

    /// All excluded paths registered so far.
    virtual std::vector<std::string> exclusions() const = 0;

    /// Number of baseline records currently stored.
    virtual std::size_t size() const = 0;

    /// True when records survive application restarts.
    virtual bool isPersistent() const = 0;

    /// Human-readable backend name, for logs and diagnostics.
    virtual std::string backendName() const = 0;
};

/// Returns the best available backend: SQLite (persistent) when the library
/// was found at configure time, otherwise the in-memory placeholder.
std::unique_ptr<BaselineStore> makeBaselineStore(const std::string& databasePath);

} // namespace fim
