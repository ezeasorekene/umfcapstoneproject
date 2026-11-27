#include "fim/report_generator.h"

#include <fstream>
#include <iostream>

namespace fim {

void ReportGenerator::printAlerts(const std::vector<ChangeEvent>& events) {
    if (events.empty()) {
        std::cout << "OK: no integrity changes detected.\n";
        return;
    }
    std::cout << "ALERT: " << events.size() << " integrity change(s) detected:\n";
    for (const ChangeEvent& event : events) {
        std::cout << "  [" << changeTypeName(event.type) << "] "
                  << event.path << " (detected " << event.timestamp << ")\n";
    }
}

bool ReportGenerator::writeReport(const std::string& path,
                                  const std::vector<ChangeEvent>& events,
                                  std::size_t monitoredFileCount,
                                  const std::string& hashAlgorithm) {
    std::ofstream out(path);
    if (!out) return false;

    out << "FIM-TDS Integrity Report\n"
        << "Generated: " << currentTimestampUtc() << "\n"
        << "Hash algorithm: " << hashAlgorithm << "\n"
        << "Monitored files: " << monitoredFileCount << "\n"
        << "Changes detected: " << events.size() << "\n"
        << "----------------------------------------\n";

    if (events.empty()) {
        out << "No integrity changes detected. All monitored files are intact.\n";
    } else {
        for (const ChangeEvent& event : events) {
            out << "[" << changeTypeName(event.type) << "] "
                << event.path << " (detected " << event.timestamp << ")\n";
        }
    }
    return true;
}

} // namespace fim
