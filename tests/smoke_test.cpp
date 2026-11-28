// Smoke test: verifies registration, detection of modification/deletion/
// new files, audit logging (FR8), periodic scheduling (FR4), re-baseline
// (FR11), unmonitor with exclusions (FR12), and baseline persistence across
// restarts, all through the abstract BaselineStore and HashAlgorithm
// interfaces.

#include "fim/audit_logger.h"
#include "fim/baseline_store.h"
#include "fim/hash_algorithm.h"
#include "fim/scanner.h"
#include "fim/scheduler.h"

#include <atomic>
#include <chrono>
#include <thread>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

namespace {

int failures = 0;

void expect(bool condition, const std::string& label) {
    if (condition) {
        std::cout << "PASS: " << label << "\n";
    } else {
        std::cout << "FAIL: " << label << "\n";
        ++failures;
    }
}

void writeFile(const fs::path& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    out << content;
}

void removeDbFiles(const fs::path& dbPath) {
    std::error_code ec;
    fs::remove(dbPath, ec);
    fs::remove(dbPath.string() + "-wal", ec);
    fs::remove(dbPath.string() + "-shm", ec);
}

} // namespace

int main() {
    const fs::path root =
        fs::temp_directory_path() / "fim_smoke_test_workspace";
    // The baseline database must live OUTSIDE the monitored tree; otherwise
    // the database file itself would be registered and scanned.
    const fs::path dbPath =
        fs::temp_directory_path() / "fim_smoke_test_baseline.db";
    const fs::path auditPath =
        fs::temp_directory_path() / "fim_smoke_test_audit.log";

    std::error_code ec;
    fs::remove(auditPath, ec);
    fs::remove_all(root, ec);
    removeDbFiles(dbPath);
    fs::remove(auditPath, ec);
    fs::create_directories(root / "nested");

    writeFile(root / "keep.txt", "untouched");
    writeFile(root / "modify.txt", "original content");
    writeFile(root / "delete.txt", "to be removed");
    writeFile(root / "nested" / "inner.txt", "nested file");

    {
        auto store = fim::makeBaselineStore(dbPath.string());
        auto hashEngine = fim::makeDefaultHashEngine();
        fim::Scanner scanner(*store, *hashEngine);

        expect(scanner.registerPath(root.string()) == 4,
               "registers all 4 files in the tree");
        expect(store->isPersistent(), "uses the persistent SQLite backend");

        // Introduce the three kinds of tampering.
        writeFile(root / "modify.txt", "tampered content");
        fs::remove(root / "delete.txt");
        writeFile(root / "nested" / "brand_new.txt", "unexpected");

        const auto events = scanner.scan();
        int modified = 0, deleted = 0, added = 0;
        for (const auto& event : events) {
            if (event.type == fim::ChangeType::Modified) ++modified;
            if (event.type == fim::ChangeType::Deleted) ++deleted;
            if (event.type == fim::ChangeType::New) ++added;
        }
        expect(modified == 1, "detects exactly 1 modification");
        expect(deleted == 1, "detects exactly 1 deletion");
        expect(added == 1, "detects exactly 1 new file");
        expect(events.size() == 3, "detects exactly 3 changes in total");

        // FR8: every detected change is appended to the audit log.
        fim::AuditLogger auditLog(auditPath.string());
        expect(auditLog.logAll(events) == 3, "audit log accepts 3 events");
        std::ifstream logFile(auditPath);
        const std::string logContent((std::istreambuf_iterator<char>(logFile)),
                                     std::istreambuf_iterator<char>());
        expect(logContent.find("[MODIFIED]") != std::string::npos &&
               logContent.find("[DELETED]") != std::string::npos &&
               logContent.find("[NEW]") != std::string::npos,
               "audit log records all change types");

        // FR11: re-baseline accepts the pending changes as the new
        // trusted state; the next scan is clean again.
        expect(scanner.acceptChanges(events) == 3,
               "re-baseline accepts 3 changes");
        expect(store->size() == 4, "baseline holds 4 records after accept");
        expect(scanner.scan().empty(),
               "scan is clean after re-baseline");

        // FR12: unmonitoring the nested folder removes its baseline records
        // and excludes it, so its files are not re-flagged as new.
        expect(scanner.unmonitor((root / "nested").string()) == 2,
               "unmonitor removes the 2 nested records");
        expect(store->size() == 2, "baseline holds 2 records after unmonitor");
        expect(scanner.scan().empty(),
               "scan stays clean after unmonitoring the nested folder");
    }

    if (fs::exists(dbPath)) {
        // Persistence check: reopen the database and confirm records survive.
        auto reopened = fim::makeBaselineStore(dbPath.string());
        expect(reopened->size() == 2, "baseline persists across restarts");
    }

    // FR4: the scheduler invokes its task periodically and stops cleanly.
    {
        fim::Scheduler scheduler;
        std::atomic<int> ticks{0};
        scheduler.start(std::chrono::seconds(1),
                        [&] { ticks.fetch_add(1); });
        expect(scheduler.running(), "scheduler reports running");
        std::this_thread::sleep_for(std::chrono::milliseconds(2300));
        scheduler.stop();
        expect(!scheduler.running(), "scheduler stops on request");
        expect(ticks.load() >= 2, "scheduler ticked at least twice");
    }

    fs::remove_all(root, ec);
    removeDbFiles(dbPath);
    fs::remove(auditPath, ec);

    if (failures > 0) {
        std::cout << failures << " check(s) FAILED\n";
        return 1;
    }
    std::cout << "All smoke test checks passed.\n";
    return 0;
}
