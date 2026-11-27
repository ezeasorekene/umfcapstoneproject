#include "fim/file_record.h"

#include <ctime>

namespace fim {

std::string currentTimestampUtc() {
    std::time_t now = std::time(nullptr);
    std::tm tm_utc{};
#if defined(_WIN32)
    gmtime_s(&tm_utc, &now);
#else
    gmtime_r(&now, &tm_utc);
#endif
    char buffer[21]; // "YYYY-MM-DDTHH:MM:SSZ" + null
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);
    return buffer;
}

std::string changeTypeName(ChangeType type) {
    switch (type) {
        case ChangeType::Modified: return "MODIFIED";
        case ChangeType::Deleted:  return "DELETED";
        case ChangeType::New:      return "NEW";
    }
    return "UNKNOWN";
}

} // namespace fim
