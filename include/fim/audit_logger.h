#pragma once

#include "fim/file_record.h"

#include <cstddef>
#include <string>
#include <vector>

namespace fim {

/// Persistent audit trail for detected changes (FR8).
///
/// Every scan result is appended as a human-readable line so users keep a
/// chronological record of modifications, deletions and new files.
class AuditLogger {
public:
    /// Appends to (creating if necessary) the log file at `logPath`.
    explicit AuditLogger(const std::string& logPath) : logPath_(logPath) {}

    /// Appends one event. Returns false when the file cannot be opened.
    bool log(const ChangeEvent& event) const;

    /// Appends all events. Returns the number of lines written.
    std::size_t logAll(const std::vector<ChangeEvent>& events) const;

    const std::string& logPath() const { return logPath_; }

private:
    std::string logPath_;
};

} // namespace fim
