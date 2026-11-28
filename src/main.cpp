// FIM-TDS: File Integrity Monitoring and Tampering Detection System
// CIS690 CS Capstone Project — University of MidFlorida
// Author: Ekene Ezeasor
//
// Core features: SHA-256 hashing (OpenSSL), SQLite baseline storage,
// modification/deletion/new-file detection, periodic scanning, audit log,
// re-baseline and unmonitor workflows — all behind abstract interfaces.

#include "fim/audit_logger.h"
#include "fim/baseline_store.h"
#include "fim/hash_algorithm.h"
#include "fim/report_generator.h"
#include "fim/scanner.h"
#include "fim/scheduler.h"

#include <chrono>
#include <exception>
#include <mutex>
#include <iostream>
#include <string>
#include <vector>

namespace {

void printMenu() {
    std::cout << "\n===== FIM-TDS: File Integrity Monitor =====\n"
              << "1. Register a file or folder for monitoring\n"
              << "2. Run integrity scan now\n"
              << "3. Start/stop periodic scan\n"
              << "4. Re-baseline: accept last scan's changes\n"
              << "5. Unmonitor a file or folder\n"
              << "6. Export integrity report to file\n"
              << "7. Show monitoring status\n"
              << "8. Exit\n"
              << "Choice: ";
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return line;
}

} // namespace

int main() {
    std::cout << "FIM-TDS v0.2.0\n";

    // Polymorphic construction: the best available backend/engine is chosen
    // at startup; everything below works through the abstract interfaces.
    auto store = fim::makeBaselineStore("fim_baseline.db");
    auto hashEngine = fim::makeDefaultHashEngine();
    fim::Scanner scanner(*store, *hashEngine);
    fim::AuditLogger auditLog("fim_audit.log");
    fim::Scheduler scheduler;
    std::mutex scanMutex; // serializes menu-driven and periodic scans

    std::cout << "Hash algorithm: " << hashEngine->name() << "\n"
              << "Baseline storage: " << store->backendName() << "\n";

    std::vector<fim::ChangeEvent> lastEvents;
    bool running = true;

    while (running) {
        printMenu();
        std::string choice;
        if (!std::getline(std::cin, choice)) break;

        try {
            if (choice == "1") {
                const std::string path = readLine("Enter file or folder path: ");
                if (!path.empty()) {
                    const std::size_t count = scanner.registerPath(path);
                    std::cout << "Registered " << count << " file(s).\n";
                }
            } else if (choice == "2") {
                std::lock_guard<std::mutex> guard(scanMutex);
                lastEvents = scanner.scan();
                fim::ReportGenerator::printAlerts(lastEvents);
                if (!lastEvents.empty()) {
                    const std::size_t logged = auditLog.logAll(lastEvents);
                    std::cout << "Logged " << logged
                              << " change(s) to fim_audit.log\n";
                }
            } else if (choice == "3") {
                if (scheduler.running()) {
                    scheduler.stop();
                    std::cout << "Periodic scanning stopped.\n";
                } else {
                    const std::string seconds = readLine(
                        "Scan interval in seconds [60]: ");
                    int interval = 60;
                    try {
                        if (!seconds.empty()) interval = std::stoi(seconds);
                    } catch (...) {
                        interval = 60;
                    }
                    if (interval < 1) interval = 1;
                    scheduler.start(std::chrono::seconds(interval), [&] {
                        std::lock_guard<std::mutex> guard(scanMutex);
                        auto events = scanner.scan();
                        if (!events.empty()) {
                            std::cout << "\n[periodic scan]\n";
                            fim::ReportGenerator::printAlerts(events);
                            auditLog.logAll(events);
                            std::cout << "Choice: " << std::flush;
                        }
                    });
                    std::cout << "Periodic scanning every " << interval
                              << " second(s).\n";
                }
            } else if (choice == "4") {
                if (lastEvents.empty()) {
                    std::cout << "No pending changes to accept. "
                                 "Run a scan first.\n";
                } else {
                    std::lock_guard<std::mutex> guard(scanMutex);
                    const std::size_t accepted =
                        scanner.acceptChanges(lastEvents);
                    std::cout << "Re-baselined " << accepted
                              << " record(s); rescanning...\n";
                    lastEvents = scanner.scan();
                    fim::ReportGenerator::printAlerts(lastEvents);
                }
            } else if (choice == "5") {
                const std::string path =
                    readLine("File or folder to unmonitor: ");
                if (!path.empty()) {
                    std::lock_guard<std::mutex> guard(scanMutex);
                    const std::size_t removed = scanner.unmonitor(path);
                    std::cout << "Removed " << removed
                              << " baseline record(s).\n";
                }
            } else if (choice == "6") {
                const std::string path =
                    readLine("Report file path [integrity_report.txt]: ");
                const std::string target =
                    path.empty() ? "integrity_report.txt" : path;
                const bool ok = fim::ReportGenerator::writeReport(
                    target, lastEvents, store->size(), hashEngine->name());
                std::cout << (ok ? "Report written to " + target + "\n"
                                 : "ERROR: could not write report.\n");
            } else if (choice == "7") {
                std::cout << "Monitored files: " << store->size() << "\n"
                          << "Monitored folders:\n";
                for (const std::string& root : store->monitoredRoots()) {
                    std::cout << "  " << root << "\n";
                }
                const std::vector<std::string> excluded = store->exclusions();
                if (!excluded.empty()) {
                    std::cout << "Excluded (unmonitored) paths:\n";
                    for (const std::string& x : excluded) {
                        std::cout << "  " << x << "\n";
                    }
                }
            } else if (choice == "8") {
                scheduler.stop();
                running = false;
            } else {
                std::cout << "Unknown option. Enter 1-8.\n";
            }
        } catch (const std::exception& ex) {
            std::cout << "ERROR: " << ex.what() << "\n";
        }
    }

    std::cout << "Goodbye.\n";
    return 0;
}
