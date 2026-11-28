#pragma once

#include "fim/baseline_store.h"
#include "fim/file_record.h"
#include "fim/hash_algorithm.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace fim {

/// Registers monitored paths and detects integrity changes by comparing the
/// current filesystem state against the stored baseline.
///
/// Works against the abstract BaselineStore and HashAlgorithm interfaces
/// (polymorphism): any storage backend or hash engine can be plugged in.
class Scanner {
public:
    Scanner(BaselineStore& store, const HashAlgorithm& hashEngine);

    /// Registers a file or folder (recursively) for monitoring and writes its
    /// baseline records. Returns the number of files registered.
    /// Throws std::runtime_error if the path does not exist.
    std::size_t registerPath(const std::string& path);

    /// Compares the filesystem against the baseline and returns every
    /// detected change: MODIFIED (hash mismatch), DELETED (baseline entry
    /// with no file on disk), or NEW (file in a monitored folder with no
    /// baseline entry).
    std::vector<ChangeEvent> scan() const;

    /// Accepts the given changes as the new trusted state (FR11): modified
    /// and new files are re-hashed into the baseline; deleted entries are
    /// removed. Returns the number of baseline records written or removed.
    std::size_t acceptChanges(const std::vector<ChangeEvent>& events);

    /// Stops monitoring a file or folder (FR12): removes its baseline
    /// records, unregisters the monitored root, and excludes the path so it
    /// is not re-reported as new by a parent folder scan. Returns the number
    /// of baseline records removed.
    std::size_t unmonitor(const std::string& path);

private:
    FileRecord makeRecord(const std::filesystem::path& path) const;

    BaselineStore& store_;
    const HashAlgorithm& hashEngine_;
};

} // namespace fim
