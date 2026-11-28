#include "fim/scanner.h"

#include <filesystem>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

namespace fim {

namespace {

/// True when `path` is exactly an exclusion or lives under an excluded folder.
bool isExcluded(const std::string& path,
                const std::vector<std::string>& exclusions) {
    for (const std::string& excluded : exclusions) {
        if (path == excluded ||
            path.compare(0, excluded.size(), excluded) == 0 &&
                path.size() > excluded.size() &&
                path[excluded.size()] == '/') {
            return true;
        }
    }
    return false;
}

} // namespace

Scanner::Scanner(BaselineStore& store, const HashAlgorithm& hashEngine)
    : store_(store), hashEngine_(hashEngine) {}

FileRecord Scanner::makeRecord(const fs::path& path) const {
    FileRecord rec;
    rec.path = path.lexically_normal().string();
    std::error_code ec;
    rec.size = fs::file_size(path, ec);
    if (ec) rec.size = 0;
    rec.hash = hashEngine_.hashFile(rec.path);
    rec.timestamp = currentTimestampUtc();
    return rec;
}

std::size_t Scanner::registerPath(const std::string& path) {
    fs::path target = fs::absolute(path);
    std::error_code ec;

    if (!fs::exists(target, ec)) {
        throw std::runtime_error("Path does not exist: " + path);
    }

    std::size_t count = 0;
    if (fs::is_regular_file(target, ec)) {
        store_.upsert(makeRecord(target));
        count = 1;
    } else if (fs::is_directory(target, ec)) {
        store_.addMonitoredRoot(target.lexically_normal().string());
        for (fs::recursive_directory_iterator it(target, ec), end;
             !ec && it != end; it.increment(ec)) {
            if (it->is_regular_file(ec)) {
                store_.upsert(makeRecord(it->path()));
                ++count;
            }
        }
    } else {
        throw std::runtime_error("Path is neither a file nor a folder: " + path);
    }
    return count;
}

std::vector<ChangeEvent> Scanner::scan() const {
    std::vector<ChangeEvent> events;
    const std::string now = currentTimestampUtc();
    std::error_code ec;

    // 1. Baseline records: detect modification and deletion.
    for (const FileRecord& rec : store_.all()) {
        if (!fs::exists(rec.path, ec)) {
            events.push_back({ChangeType::Deleted, rec.path, now});
            continue;
        }
        const std::string currentHash = hashEngine_.hashFile(rec.path);
        if (currentHash != rec.hash) {
            events.push_back({ChangeType::Modified, rec.path, now});
        }
    }

    // 2. Monitored roots: detect newly created files, skipping exclusions.
    const std::vector<std::string> exclusions = store_.exclusions();
    for (const std::string& root : store_.monitoredRoots()) {
        if (!fs::exists(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, ec), end;
             !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const std::string path = it->path().lexically_normal().string();
            if (isExcluded(path, exclusions)) continue;
            if (!store_.get(path).has_value()) {
                events.push_back({ChangeType::New, path, now});
            }
        }
    }

    return events;
}

std::size_t Scanner::acceptChanges(const std::vector<ChangeEvent>& events) {
    std::size_t updated = 0;
    for (const ChangeEvent& event : events) {
        std::error_code ec;
        if (event.type == ChangeType::Deleted) {
            store_.remove(event.path);
            ++updated;
        } else if (fs::exists(event.path, ec)) {
            // Modified or New: re-hash the current content as the baseline.
            store_.upsert(makeRecord(fs::path(event.path)));
            ++updated;
        }
    }
    return updated;
}

std::size_t Scanner::unmonitor(const std::string& path) {
    const fs::path target = fs::absolute(path).lexically_normal();
    const std::string key = target.string();
    std::size_t removed = 0;

    // Remove every baseline record at or below the target path.
    for (const FileRecord& rec : store_.all()) {
        if (rec.path == key ||
            rec.path.compare(0, key.size(), key) == 0 &&
                rec.path.size() > key.size() && rec.path[key.size()] == '/') {
            store_.remove(rec.path);
            ++removed;
        }
    }
    store_.removeMonitoredRoot(key);
    store_.addExclusion(key);
    return removed;
}

} // namespace fim
