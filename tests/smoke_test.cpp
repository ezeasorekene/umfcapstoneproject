// Smoke test for the Stage 1 skeleton.
//
// Creates a temporary folder tree, baselines it, then modifies one file,
// deletes one file, and adds one new file. A scan must report exactly
// those three changes. Exits non-zero on any failure so CTest catches it.

#include "fim/baseline_store.h"
#include "fim/scanner.h"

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

} // namespace

int main() {
    const fs::path root =
        fs::temp_directory_path() / "fim_smoke_test_workspace";
    // The baseline database must live OUTSIDE the monitored tree; otherwise
    // the database file itself would be registered and scanned.
    const fs::path dbPath =
        fs::temp_directory_path() / "fim_smoke_test_baseline.db";

    std::error_code ec;
    fs::remove_all(root, ec);
    fs::remove(dbPath, ec);
    fs::remove(dbPath.string() + "-wal", ec);
    fs::remove(dbPath.string() + "-shm", ec);
    fs::create_directories(root / "nested");

    writeFile(root / "keep.txt", "untouched");
    writeFile(root / "modify.txt", "original content");
    writeFile(root / "delete.txt", "to be removed");
    writeFile(root / "nested" / "inner.txt", "nested file");

    {
        fim::BaselineStore store(dbPath.string());
        fim::Scanner scanner(store);

        expect(scanner.registerPath(root.string()) == 4,
               "registers all 4 files in the tree");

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
    }

    if (dbPath.extension() == ".db" && fs::exists(dbPath)) {
        // Persistence check: reopen the database and confirm records survive.
        fim::BaselineStore reopened(dbPath.string());
        expect(reopened.size() == 4, "baseline persists across restarts");
    }

    fs::remove_all(root, ec);

    if (failures > 0) {
        std::cout << failures << " check(s) FAILED\n";
        return 1;
    }
    std::cout << "All smoke test checks passed.\n";
    return 0;
}
