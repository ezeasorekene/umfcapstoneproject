# FIM-TDS: File Integrity Monitoring and Tampering Detection System

A command-line C++17 application that watches selected files and folders,
records their SHA-256 integrity baseline, and alerts when files are
**modified**, **deleted**, or **created** without authorization.

CIS690 CS Capstone Project — University of MidFlorida
Author: Ekene Ezeasor

## Features (from the SRS)

| Req. | Feature | Status |
|------|---------|--------|
| FR1  | Register individual files for monitoring | Done |
| FR2  | Register folders recursively for monitoring | Done |
| FR3  | Generate cryptographic SHA-256 hashes (OpenSSL EVP) | Done |
| FR4  | Periodically scan on a configurable interval | Done |
| FR5  | Detect file modifications (hash mismatch) | Done |
| FR6  | Detect file deletions | Done |
| FR7  | Detect newly created files in monitored folders | Done |
| FR8  | Record all detected changes to a persistent audit log | Done |
| FR9  | Generate human-readable integrity reports | Done |
| FR10 | Alert the user on the console when files change | Done |
| FR11 | Re-baseline: accept detected changes as the new trusted state | Done |
| FR12 | Unmonitor files/folders without false "new file" alerts | Done |

## OOP Design

- **Encapsulation** — every class keeps its state private (`sqlite3*` handle,
  worker thread, baseline maps); all access goes through public methods.
- **Inheritance & polymorphism** — two abstract interfaces decouple policy
  from mechanism:
  - `HashAlgorithm` ← `Sha256Engine` (production, OpenSSL) and
    `Fnv1aEngine` (clearly-marked fallback)
  - `BaselineStore` ← `SqliteStore` (persistent, transactional) and
    `MemoryStore` (development fallback)
  - `Scanner` and the UI hold *base-class references*; factories
    (`makeDefaultHashEngine`, `makeBaselineStore`) pick the best available
    concrete implementation at startup.
- **RAII** — `SqliteStore` owns the database connection, a `Statement`
  wrapper owns prepared statements, and `Scheduler`'s destructor stops and
  joins its worker thread.

## Build

Requirements: CMake ≥ 3.16, a C++17 compiler, OpenSSL (libcrypto), SQLite3.

```bash
mkdir build && cd build
cmake ..
make
ctest --output-on-failure   # runs the smoke suite AND the end-to-end test
```

Two suites run under CTest: the C++ smoke suite (18 checks against the
`fim_core` library) and a Python-driven end-to-end test (11 checks) that
drives the compiled `fim` binary through one complete user flow —
register, tamper, scan, re-baseline, report export, unmonitor — across two
process invocations, proving the components work as a connected whole and
that the baseline survives restarts. See `docs/TESTING_NOTES.md` for the
bugs found during integration and their fixes.

If OpenSSL or SQLite3 is missing, the build still succeeds with clearly
marked fallbacks (FNV-1a placeholder hash / in-memory store) so the code can
be reviewed anywhere.

## Run

```bash
./fim
```

| Menu option | Action |
|-------------|--------|
| 1 | Register a file or folder for monitoring |
| 2 | Run integrity scan now |
| 3 | Start/stop periodic scan (configurable interval) |
| 4 | Re-baseline: accept the last scan's changes as trusted |
| 5 | Unmonitor a file or folder |
| 6 | Export integrity report to file |
| 7 | Show monitoring status |
| 8 | Exit |

The baseline lives in `fim_baseline.db` (SQLite, WAL mode); detected changes
are appended to `fim_audit.log`.

## Project layout

```
├── CMakeLists.txt
├── include/fim/          # public headers (interfaces + implementations)
├── src/                  # implementations + main.cpp (menu UI)
├── tests/                # smoke test (18 checks) + end-to-end driver (11 checks)
└── docs/                 # design documents and integration testing notes
```

## Roadmap

- [x] Stage 1: skeleton, hashing, baseline storage, detection engine
- [x] Stage 2: OOP refactor, periodic scans, audit log, re-baseline/unmonitor
- [x] Stage 3: full integration, end-to-end user-flow test, testing notes
- [ ] Stage 4: JSON/CSV report export, baseline DB integrity self-check,
      expanded unit tests, packaging
