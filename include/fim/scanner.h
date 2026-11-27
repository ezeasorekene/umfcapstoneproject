#pragma once

#include "fim/baseline_store.h"
#include "fim/file_record.h"

#include <cstddef>
#include <string>
#include <vector>

namespace fim {

/// Registers monitored paths and detects integrity changes by comparing the
/// current filesystem state against the stored baseline.
class Scanner {
public:
    explicit Scanner(BaselineStore& store);

    /// Registers a file or folder (recursively) for monitoring and writes its
    /// baseline records. Returns the number of files registered.
    /// Throws std::runtime_error if the path does not exist.
    std::size_t registerPath(const std::string& path);

    /// Compares the filesystem against the baseline and returns every
    /// detected change: MODIFIED (hash mismatch), DELETED (baseline entry
    /// with no file on disk), or NEW (file in a monitored folder with no
    /// baseline entry).
    std::vector<ChangeEvent> scan() const;

private:
    BaselineStore& store_;
};

} // namespace fim
