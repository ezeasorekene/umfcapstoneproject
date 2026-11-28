#include "fim/memory_store.h"

#include <algorithm>

namespace fim {

void MemoryStore::upsert(const FileRecord& rec) {
    records_[rec.path] = rec;
}

bool MemoryStore::remove(const std::string& path) {
    return records_.erase(path) > 0;
}

std::optional<FileRecord> MemoryStore::get(const std::string& path) const {
    auto it = records_.find(path);
    if (it == records_.end()) return std::nullopt;
    return it->second;
}

std::vector<FileRecord> MemoryStore::all() const {
    std::vector<FileRecord> records;
    records.reserve(records_.size());
    for (const auto& entry : records_) records.push_back(entry.second);
    std::sort(records.begin(), records.end(),
              [](const FileRecord& a, const FileRecord& b) {
                  return a.path < b.path;
              });
    return records;
}

void MemoryStore::addMonitoredRoot(const std::string& root) {
    if (std::find(roots_.begin(), roots_.end(), root) == roots_.end()) {
        roots_.push_back(root);
    }
}

bool MemoryStore::removeMonitoredRoot(const std::string& root) {
    auto it = std::find(roots_.begin(), roots_.end(), root);
    if (it == roots_.end()) return false;
    roots_.erase(it);
    return true;
}

std::vector<std::string> MemoryStore::monitoredRoots() const {
    return roots_;
}

void MemoryStore::addExclusion(const std::string& path) {
    if (std::find(exclusions_.begin(), exclusions_.end(), path) ==
        exclusions_.end()) {
        exclusions_.push_back(path);
    }
}

std::vector<std::string> MemoryStore::exclusions() const {
    return exclusions_;
}

std::size_t MemoryStore::size() const { return records_.size(); }

} // namespace fim
