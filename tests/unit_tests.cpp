// Unit tests: focused per-class checks of the core logic, each isolating a
// single behavior. Complements the smoke suite (integration-level) and the
// end-to-end driver (whole-application level).

#include "fim/audit_logger.h"
#include "fim/baseline_store.h"
#include "fim/file_record.h"
#include "fim/hash_algorithm.h"
#include "fim/report_generator.h"
#include "fim/scanner.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

namespace {

int failures = 0;
int skipped = 0;

void expect(bool condition, const std::string& label) {
    if (condition) {
        std::cout << "PASS: " << label << "\n";
    } else {
        std::cout << "FAIL: " << label << "\n";
        ++failures;
    }
}

void skip(const std::string& label) {
    std::cout << "SKIP: " << label << "\n";
    ++skipped;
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

// Well-known SHA-256 digests from the FIPS 180-4 examples.
const std::string kSha256Abc =
    "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
const std::string kSha256Empty =
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "fim_unit_test_workspace";
    const fs::path dbPath = fs::temp_directory_path() / "fim_unit_test.db";
    std::error_code ec;
    fs::remove_all(root, ec);
    removeDbFiles(dbPath);
    fs::create_directories(root);

    // --- HashAlgorithm (SHA-256 known-answer tests) -----------------------
    auto hashEngine = fim::makeDefaultHashEngine();
    const bool realSha256 =
        hashEngine->name().find("SHA-256") != std::string::npos;

    writeFile(root / "abc.txt", "abc");
    writeFile(root / "empty.txt", "");
    if (realSha256) {
        expect(hashEngine->hashFile((root / "abc.txt").string()) == kSha256Abc,
               "SHA-256 of 'abc' matches the FIPS known answer");
        expect(hashEngine->hashFile((root / "empty.txt").string()) ==
                   kSha256Empty,
               "SHA-256 of an empty file matches the FIPS known answer");
    } else {
        skip("SHA-256 known answers (OpenSSL not available in this build)");
        skip("SHA-256 known answers (OpenSSL not available in this build)");
    }
    bool threw = false;
    try {
        hashEngine->hashFile((root / "does_not_exist.txt").string());
    } catch (const std::exception&) {
        threw = true;
    }
    expect(threw, "hashFile throws on a nonexistent file");

    // --- FileRecord helpers ------------------------------------------------
    const std::string ts = fim::currentTimestampUtc();
    expect(ts.size() == 20 && ts.back() == 'Z' && ts[10] == 'T',
           "currentTimestampUtc returns ISO-8601 UTC format");
    expect(fim::changeTypeName(fim::ChangeType::Modified) == "MODIFIED" &&
           fim::changeTypeName(fim::ChangeType::Deleted) == "DELETED" &&
           fim::changeTypeName(fim::ChangeType::New) == "NEW",
           "changeTypeName maps all three change types");

    // --- BaselineStore (SQLite backend via the factory) --------------------
    {
        auto store = fim::makeBaselineStore(dbPath.string());
        fim::FileRecord rec;
        rec.path = "/tmp/example.txt";
        rec.hash = "deadbeef";
        rec.size = 42;
        rec.timestamp = ts;

        expect(store->get(rec.path) == std::nullopt,
               "get returns nullopt for an unknown path");
        store->upsert(rec);
        auto fetched = store->get(rec.path);
        expect(fetched.has_value() && fetched->hash == "deadbeef" &&
               fetched->size == 42,
               "upsert/get round-trips a baseline record");

        rec.hash = "cafebabe";
        store->upsert(rec);
        expect(store->get(rec.path)->hash == "cafebabe" &&
               store->size() == 1,
               "upsert replaces an existing record in place");

        store->addMonitoredRoot("/tmp/root");
        store->addMonitoredRoot("/tmp/root"); // duplicate must be ignored
        expect(store->monitoredRoots().size() == 1,
               "addMonitoredRoot ignores duplicates");

        store->addExclusion("/tmp/root/old");
        store->addExclusion("/tmp/root/old");
        expect(store->exclusions().size() == 1,
               "addExclusion ignores duplicates");

        expect(store->remove(rec.path) && !store->remove(rec.path),
               "remove returns true once, then false");
    }
    {   // Persistence: a fresh store instance on the same file sees data.
        auto reopened = fim::makeBaselineStore(dbPath.string());
        expect(reopened->exclusions().size() == 1 &&
               reopened->monitoredRoots().size() == 1,
               "roots and exclusions persist across instances");
    }

    // --- Scanner ------------------------------------------------------------
    {
        auto store = fim::makeBaselineStore(
            (fs::temp_directory_path() / "fim_unit_scanner.db").string());
        fim::Scanner scanner(*store, *hashEngine);

        bool registerThrew = false;
        try {
            scanner.registerPath((root / "missing_dir").string());
        } catch (const std::exception&) {
            registerThrew = true;
        }
        expect(registerThrew,
               "registerPath throws on a nonexistent path");

        expect(scanner.registerPath((root / "abc.txt").string()) == 1,
               "registering a single file counts exactly 1");
        expect(store->size() == 1, "single-file registration stores 1 record");
        expect(scanner.scan().empty(),
               "a freshly registered file scans clean");
    }

    // --- AuditLogger ---------------------------------------------------------
    {
        const fs::path logPath = root / "audit.log";
        fim::AuditLogger logger(logPath.string());
        const fim::ChangeEvent event{fim::ChangeType::Modified,
                                     "/tmp/watched.txt", ts};
        expect(logger.log(event), "log() accepts an event");
        std::ifstream in(logPath);
        const std::string content((std::istreambuf_iterator<char>(in)),
                                  std::istreambuf_iterator<char>());
        expect(content.find("[MODIFIED] /tmp/watched.txt") !=
                   std::string::npos,
               "log line contains type tag and path");
    }

    // --- ReportGenerator ------------------------------------------------------
    {
        const fs::path reportPath = root / "report.txt";
        const std::vector<fim::ChangeEvent> events{
            {fim::ChangeType::New, "/tmp/intruder.txt", ts}};
        expect(fim::ReportGenerator::writeReport(
                   reportPath.string(), events, 5, "SHA-256"),
               "writeReport writes a report file");
        expect(fs::file_size(reportPath, ec) > 0 && !ec,
               "report file is non-empty");
    }

    fs::remove_all(root, ec);
    removeDbFiles(dbPath);
    removeDbFiles(fs::temp_directory_path() / "fim_unit_scanner.db");

    std::cout << "---\n";
    if (failures > 0) {
        std::cout << failures << " check(s) FAILED\n";
        return 1;
    }
    std::cout << "All unit test checks passed";
    if (skipped > 0) std::cout << " (" << skipped << " skipped)";
    std::cout << ".\n";
    return 0;
}
