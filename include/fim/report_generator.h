#pragma once

#include "fim/file_record.h"

#include <string>
#include <vector>

namespace fim {

/// Formats detected changes for the console (alerts) and for exportable
/// integrity report files.
class ReportGenerator {
public:
    /// Prints an alert line for every event to standard output.
    static void printAlerts(const std::vector<ChangeEvent>& events);

    /// Writes a human-readable integrity report to `path`.
    /// Returns false if the file cannot be written.
    static bool writeReport(const std::string& path,
                            const std::vector<ChangeEvent>& events,
                            std::size_t monitoredFileCount,
                            const std::string& hashAlgorithm);
};

} // namespace fim
