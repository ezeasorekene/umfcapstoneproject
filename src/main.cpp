// FIM-TDS: File Integrity Monitoring and Tampering Detection System
// CIS690 CS Capstone Project — University of MidFlorida
// Author: Ekene Ezeasor
//
// OOP refactor: hashing and storage now sit behind abstract interfaces
// (HashAlgorithm, BaselineStore) with concrete implementations chosen at
// startup through factories.

#include "fim/audit_logger.h"
#include "fim/baseline_store.h"
#include "fim/hash_algorithm.h"
#include "fim/report_generator.h"
#include "fim/scanner.h"

#include <exception>
#include <iostream>
#include <string>
#include <vector>

namespace {

void printMenu() {
    std::cout << "\n===== FIM-TDS: File Integrity Monitor =====\n"
              << "1. Register a file or folder for monitoring\n"
              << "2. Run integrity scan now\n"
              << "3. Export integrity report to file\n"
              << "4. Show monitoring status\n"
              << "5. Exit\n"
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
    std::cout << "FIM-TDS v0.2.0-dev (OOP refactor)\n";

    // Polymorphic construction: the best available backend/engine is chosen
    // at startup; everything below works through the abstract interfaces.
    auto store = fim::makeBaselineStore("fim_baseline.db");
    auto hashEngine = fim::makeDefaultHashEngine();
    fim::Scanner scanner(*store, *hashEngine);
    fim::AuditLogger auditLog("fim_audit.log");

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
                lastEvents = scanner.scan();
                fim::ReportGenerator::printAlerts(lastEvents);
                if (!lastEvents.empty()) {
                    const std::size_t logged = auditLog.logAll(lastEvents);
                    std::cout << "Logged " << logged
                              << " change(s) to fim_audit.log\n";
                }
            } else if (choice == "3") {
                const std::string path =
                    readLine("Report file path [integrity_report.txt]: ");
                const std::string target =
                    path.empty() ? "integrity_report.txt" : path;
                const bool ok = fim::ReportGenerator::writeReport(
                    target, lastEvents, store->size(), hashEngine->name());
                std::cout << (ok ? "Report written to " + target + "\n"
                                 : "ERROR: could not write report.\n");
            } else if (choice == "4") {
                std::cout << "Monitored files: " << store->size() << "\n"
                          << "Monitored folders:\n";
                for (const std::string& root : store->monitoredRoots()) {
                    std::cout << "  " << root << "\n";
                }
            } else if (choice == "5") {
                running = false;
            } else {
                std::cout << "Unknown option. Enter 1-5.\n";
            }
        } catch (const std::exception& ex) {
            std::cout << "ERROR: " << ex.what() << "\n";
        }
    }

    std::cout << "Goodbye.\n";
    return 0;
}
