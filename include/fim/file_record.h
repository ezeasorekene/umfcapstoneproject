#pragma once

#include <cstdint>
#include <string>

namespace fim {

/// The kinds of integrity changes the scanner can detect.
enum class ChangeType { Modified, Deleted, New };

/// A single baseline integrity record for one monitored file.
struct FileRecord {
    std::string path;        ///< Absolute path of the monitored file
    std::string hash;        ///< Cryptographic hash of the file contents
    std::uintmax_t size = 0; ///< File size in bytes at baseline time
    std::string timestamp;   ///< ISO-8601 UTC time the record was written
};

/// A detected discrepancy between the baseline and the filesystem.
struct ChangeEvent {
    ChangeType type;
    std::string path;
    std::string timestamp; ///< ISO-8601 UTC time the change was detected
};

/// Current time as an ISO-8601 UTC string, e.g. "2026-11-27T21:00:00Z".
std::string currentTimestampUtc();

/// Human-readable name of a ChangeType for logs and reports.
std::string changeTypeName(ChangeType type);

} // namespace fim
