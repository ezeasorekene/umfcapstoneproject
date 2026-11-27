# FIM-TDS — File Integrity Monitoring and Tampering Detection System

A C++17 console application that monitors user-selected files and folders,
records their original integrity values (SHA-256 hashes), and detects
unauthorized **modification**, **deletion**, or **replacement**, as well as
**newly created files** inside monitored folders.

**Course:** CIS690 — CS Capstone Project, University of MidFlorida
**Author:** Ekene Ezeasor
**Track:** A (Developer Track)

---

## How It Works

1. **Register** a file or folder — the system computes a SHA-256 hash of each
   file and stores a baseline record (path, hash, size, timestamp) in a local
   SQLite database.
2. **Scan** on demand (scheduled scanning is on the roadmap) — hashes are
   recomputed and compared against the baseline.
3. **Get alerted** — every discrepancy is reported immediately and can be
   exported as a human-readable integrity report.

## Directory Structure

```
umfcapstoneproject/
├── CMakeLists.txt          # Build configuration (CMake >= 3.16, C++17)
├── README.md
├── include/fim/            # Public headers
│   ├── file_record.h       #   Baseline record and change-event types
│   ├── hash_engine.h       #   Streaming file hashing (SHA-256 via OpenSSL)
│   ├── baseline_store.h    #   Persistent baseline storage (SQLite)
│   ├── scanner.h           #   Baseline-vs-current comparison engine
│   └── report_generator.h  #   Alerts and integrity reports
├── src/                    # Implementations + application entry point
│   ├── main.cpp            #   Menu-driven console UI
│   ├── file_record.cpp
│   ├── hash_engine.cpp
│   ├── baseline_store.cpp
│   ├── scanner.cpp
│   └── report_generator.cpp
└── tests/
    └── smoke_test.cpp      # End-to-end scenario test (wired into CTest)
```

## Requirements

- CMake 3.16 or newer
- A C++17 compiler (GCC 9+, Clang 10+, MSVC 2019+)
- **OpenSSL** (optional but required for production): provides real SHA-256.
  Without it, the build uses a clearly-marked non-cryptographic placeholder.
- **SQLite3** (optional but required for production): provides the persistent
  baseline database. Without it, an in-memory placeholder store is used.

Installing the dependencies on Debian/Ubuntu:

```bash
sudo apt install build-essential cmake libssl-dev libsqlite3-dev
```

## Build

```bash
git clone https://github.com/ezeasorekene/umfcapstoneproject.git
cd umfcapstoneproject
cmake -S . -B build
cmake --build build
```

## Run Tests

```bash
cd build && ctest --output-on-failure
```

The smoke test baselines a temporary folder tree, then modifies one file,
deletes one file, and adds one new file — a scan must detect exactly those
three changes, and the baseline must persist across a restart.

## Run the Application

```bash
./build/fim
```

Menu options:

| Option | Action |
|--------|--------|
| 1 | Register a file or folder for monitoring (writes baseline records) |
| 2 | Run an integrity scan now (prints alerts for detected changes) |
| 3 | Export an integrity report to a text file |
| 4 | Show monitoring status (file count, monitored folders) |
| 5 | Exit |

The baseline database is stored as `fim_baseline.db` in the working directory.

## Roadmap

- [ ] Scheduled/periodic scanning at a user-configurable interval
- [ ] Baseline re-baselining workflow for authorized changes
- [ ] Integrity protection of the baseline database itself
- [ ] Structured (JSON/CSV) report export
- [ ] Full unit test suite

## License

Academic project for CIS690, University of MidFlorida.
