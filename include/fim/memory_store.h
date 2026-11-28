#pragma once

#include "fim/baseline_store.h"

#include <unordered_map>

namespace fim {

/// In-memory baseline store: development fallback used only when SQLite3 is
/// not available at configure time. Records are lost when the process exits.
class MemoryStore final : public BaselineStore {
public:
    MemoryStore() = default;

    void upsert(const FileRecord& rec) override;
    bool remove(const std::string& path) override;
    std::optional<FileRecord> get(const std::string& path) const override;
    std::vector<FileRecord> all() const override;
    void addMonitoredRoot(const std::string& root) override;
    bool removeMonitoredRoot(const std::string& root) override;
    std::vector<std::string> monitoredRoots() const override;
    void addExclusion(const std::string& path) override;
    std::vector<std::string> exclusions() const override;
    std::size_t size() const override;
    bool isPersistent() const override { return false; }
    std::string backendName() const override { return "in-memory (placeholder)"; }

private:
    std::unordered_map<std::string, FileRecord> records_;
    std::vector<std::string> roots_;
    std::vector<std::string> exclusions_;
};

} // namespace fim
