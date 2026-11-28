#include "fim/audit_logger.h"

#include <fstream>

namespace fim {

bool AuditLogger::log(const ChangeEvent& event) const {
    std::ofstream out(logPath_, std::ios::app);
    if (!out) return false;
    out << event.timestamp << " [" << changeTypeName(event.type) << "] "
        << event.path << "\n";
    return true;
}

std::size_t AuditLogger::logAll(const std::vector<ChangeEvent>& events) const {
    std::size_t written = 0;
    for (const ChangeEvent& event : events) {
        if (log(event)) ++written;
    }
    return written;
}

} // namespace fim
