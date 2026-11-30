# Integration Testing Notes

Bugs discovered while integrating the individual components into the
connected FIM-TDS system, and how each was fixed. Each entry lists the
symptom, the root cause, and the fix, followed by the regression check that
now guards it.

## 1. The monitor registered its own baseline database

- **Symptom:** Stage 1 smoke test failed — scans reported phantom changes
  that nobody made.
- **Root cause:** the baseline SQLite database file was created inside the
  monitored folder during registration, so the folder walk picked up
  `fim_baseline.db` (and its `-wal`/`-shm` journals) as ordinary files and
  baselined them. SQLite then rewrote those files on every transaction,
  making them look permanently "modified".
- **Fix:** the database path now lives outside the monitored tree; the test
  also cleans up the journal files explicitly.
- **Guard:** smoke test "registers all 4 files in the tree".

## 2. Unmonitored subfolder re-flagged as NEW by the parent scan

- **Symptom:** after unmonitoring a subfolder, the very next scan reported
  every file in it as a new, unauthorized file.
- **Root cause:** two features that were each correct in isolation
  conflicted semantically once connected. Unmonitor deleted the subfolder's
  baseline records, but the parent folder's new-file detection walked the
  whole tree and flagged anything without a baseline record. The data model
  had no way to express "the user deliberately abandoned this path".
- **Fix:** a data-model change — a new `exclusions` table in the SQLite
  schema, `addExclusion()`/`exclusions()` on the `BaselineStore` interface
  and both backends, and an `isExcluded()` filter in the scanner's
  new-file pass. Unmonitor now writes an exclusion along with removing the
  baseline records.
- **Guards:** smoke tests "unmonitor removes the 2 nested records" and
  "scan stays clean after unmonitoring the nested folder"; end-to-end test
  "scans are clean after re-baseline and after unmonitor".

## 3. Deadlock between the periodic scan and the menu

- **Symptom:** the application froze the first time a periodic scan fired
  while integration-testing the scheduler against the menu loop.
- **Root cause:** the periodic callback locked `scanMutex` to run the scan,
  then tried to lock the same (non-recursive) `std::mutex` a second time to
  print the alerts. A thread that locks a `std::mutex` it already holds
  blocks forever.
- **Fix:** removed the redundant second lock; the single guard now covers
  both scanning and printing for the duration of the callback.
- **Guard:** smoke test "scheduler stops on request" plus a manual
  start/tamper/stop menu session.

## 4. Whole-file reads blew up on large files

- **Symptom:** hashing a multi-gigabyte file in an early integration build
  spiked memory usage and stalled the UI.
- **Root cause:** a wrong first assumption that file contents could be read
  into memory in one call before hashing.
- **Fix:** the SHA-256 engine streams the file through a fixed 64 KB buffer
  (`EVP_DigestUpdate` per chunk), so memory use is constant regardless of
  file size.
- **Guard:** exercised during manual testing with large files; streaming is
  the only code path in `Sha256Engine`.

## Test suite summary

| Suite | Checks | What it proves |
|-------|--------|----------------|
| `smoke` (C++, CTest) | 18 | Registration, all three detection classes, audit log, scheduler, re-baseline, unmonitor + exclusions, persistence across restarts |
| `end_to_end` (Python driver, CTest) | 11 | One complete user flow through the compiled binary: register → tamper → scan alerts → audit log → re-baseline → report export → unmonitor → clean scans |

Run everything with `ctest --output-on-failure` from the build directory.
