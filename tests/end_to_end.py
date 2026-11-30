#!/usr/bin/env python3
"""End-to-end integration test for FIM-TDS.

Drives the compiled `fim` binary through one complete user flow across two
process invocations (which also proves baseline persistence):

  Run 1: register a folder of three files, then exit.
  ---    tamper: modify one file, delete one, create one intruder ---
  Run 2: scan (alerts + audit log), re-baseline, rescan (clean), export a
         report, unmonitor the subfolder, rescan again (clean), exit.

Every component — Scanner, SqliteStore, Sha256Engine, AuditLogger,
ReportGenerator, and the menu UI — is exercised as a connected whole.

Usage: end_to_end.py /path/to/fim
"""

import pathlib
import shutil
import subprocess
import sys
import tempfile

failures = 0


def expect(condition, label):
    global failures
    print(("PASS: " if condition else "FAIL: ") + label)
    if not condition:
        failures += 1


def run_fim(binary, cwd, stdin_text):
    """Runs fim in `cwd`, feeding `stdin_text`, and returns its stdout."""
    proc = subprocess.run(
        [binary], input=stdin_text, capture_output=True, text=True,
        cwd=cwd, timeout=60)
    if proc.returncode != 0:
        print(proc.stdout)
        print(proc.stderr, file=sys.stderr)
        raise SystemExit(f"fim exited with code {proc.returncode}")
    return proc.stdout


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: end_to_end.py /path/to/fim")
    binary = sys.argv[1]

    work = pathlib.Path(tempfile.mkdtemp(prefix="fim_e2e_"))
    watch = work / "watch"
    (watch / "sub").mkdir(parents=True)
    (watch / "a.txt").write_text("alpha\n")
    (watch / "b.txt").write_text("bravo\n")
    (watch / "sub" / "c.txt").write_text("charlie\n")

    # --- Run 1: register the folder, then exit -------------------------
    out = run_fim(binary, work, "1\nwatch\n8\n")
    expect("Registered 3 file(s)" in out, "registers all 3 files")
    expect((work / "fim_baseline.db").exists(),
           "baseline database created on disk")

    # --- Tamper between runs --------------------------------------------
    (watch / "a.txt").write_text("TAMPERED\n")
    (watch / "b.txt").unlink()
    (watch / "sub" / "intruder.txt").write_text("unexpected\n")

    # --- Run 2: the full integrity workflow ------------------------------
    # 2 = scan now, 4 = re-baseline, 6 = export report (blank = default
    # path), 5 = unmonitor, 2 = scan again, 8 = exit.
    out = run_fim(binary, work, "2\n4\n6\n\n5\nwatch/sub\n2\n8\n")

    expect("[MODIFIED]" in out and "a.txt" in out,
           "detects the modified file")
    expect("[DELETED]" in out and "b.txt" in out,
           "detects the deleted file")
    expect("[NEW]" in out and "intruder.txt" in out,
           "detects the new intruder file")
    expect("Re-baselined 3 record(s)" in out,
           "re-baseline accepts all 3 changes")
    expect("Report written to integrity_report.txt" in out,
           "integrity report exported")
    expect("Removed 2 baseline record(s)" in out,
           "unmonitor removes the 2 subfolder records")
    expect(out.count("OK: no integrity changes detected") >= 2,
           "scans are clean after re-baseline and after unmonitor")

    audit = (work / "fim_audit.log").read_text()
    expect(all(tag in audit for tag in ("[MODIFIED]", "[DELETED]", "[NEW]")),
           "audit log persisted all three change types")
    expect((work / "integrity_report.txt").stat().st_size > 0,
           "exported report is non-empty")

    shutil.rmtree(work, ignore_errors=True)

    if failures:
        print(f"{failures} check(s) FAILED")
        return 1
    print("End-to-end user flow PASSED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
