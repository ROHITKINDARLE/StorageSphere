#!/usr/bin/env python3
"""
StorageSphere Phase 3 smoke test.
Tests: versioning, restore (both forms), verify, metadata persistence.
All Phase 2 operations remain tested.
"""

import subprocess
import sys
import os
import json
import shutil
import time

if sys.platform == "win32":
    # OpenSSL dependency path: configurable via environment variable with local fallbacks
    openssl_bin = os.environ.get("STORAGESPHERE_OPENSSL_BIN")
    if not openssl_bin:
        for fallback in [r"C:\mingw64\opt\bin", r"C:\msys64\mingw64\bin"]:
            if os.path.exists(fallback):
                openssl_bin = fallback
                break
    if openssl_bin:
        os.environ["PATH"] = openssl_bin + ";" + os.environ.get("PATH", "")

EXE = os.path.join("build", "StorageSphere.exe")
ASSERT_PASS = 0
ASSERT_FAIL = 0

def run_repl_session(commands: list[str], timeout: int = 30) -> str:
    """Run a REPL session with the given commands, return combined stdout+stderr."""
    input_text = "\n".join(commands) + "\nexit\n"
    try:
        result = subprocess.run(
            [EXE],
            input=input_text,
            capture_output=True,
            text=True,
            timeout=timeout,
            cwd=os.getcwd(),
        )
        return result.stdout + result.stderr
    except subprocess.TimeoutExpired:
        return "TIMEOUT"

def assert_in(label: str, needle: str, haystack: str):
    global ASSERT_PASS, ASSERT_FAIL
    if needle in haystack:
        print(f"  [PASS] {label}")
        ASSERT_PASS += 1
    else:
        print(f"  [FAIL] {label}")
        print(f"         Expected: {needle!r}")
        ASSERT_FAIL += 1

def assert_not_in(label: str, needle: str, haystack: str):
    global ASSERT_PASS, ASSERT_FAIL
    if needle not in haystack:
        print(f"  [PASS] {label}")
        ASSERT_PASS += 1
    else:
        print(f"  [FAIL] {label}: unexpected text found: {needle!r}")
        ASSERT_FAIL += 1

def assert_file_exists(label: str, path: str):
    global ASSERT_PASS, ASSERT_FAIL
    if os.path.exists(path):
        print(f"  [PASS] {label}")
        ASSERT_PASS += 1
    else:
        print(f"  [FAIL] {label}: file not found: {path}")
        ASSERT_FAIL += 1

def assert_files_identical(label: str, a: str, b: str):
    global ASSERT_PASS, ASSERT_FAIL
    try:
        with open(a, "rb") as fa, open(b, "rb") as fb:
            if fa.read() == fb.read():
                print(f"  [PASS] {label}")
                ASSERT_PASS += 1
            else:
                print(f"  [FAIL] {label}: files differ")
                ASSERT_FAIL += 1
    except Exception as e:
        print(f"  [FAIL] {label}: {e}")
        ASSERT_FAIL += 1

# ─── Setup ──────────────────────────────────────────────────────────────────

print("=" * 60)
print("StorageSphere Phase 3 Smoke Test")
print("=" * 60)

# Clean state between runs
for d in ["data", "metadata"]:
    if os.path.exists(d):
        shutil.rmtree(d)

# Create test file
test_file = "test_phase3_input.txt"
with open(test_file, "w") as f:
    f.write("StorageSphere Phase 3 — integrity + versioning test data.\n" * 50)

# ─── Test 1: Phase 2 baseline still works ───────────────────────────────────

print("\n[Test 1] Phase 2 baseline: upload / list / download / delete")
out = run_repl_session([
    f"upload {test_file}",
    "list",
    "status",
])
assert_in("Upload succeeds",        "Uploaded successfully", out)
assert_in("SHA-256 computed",       "SHA-256 (OpenSSL)",     out)
assert_in("METADATA LOADED logged", "METADATA LOADED",       out)
assert_in("List shows file",        "test_phase3_input.txt", out)
assert_in("List shows version col", "v1",                    out)

# ─── Test 2: Metadata persistence ───────────────────────────────────────────

print("\n[Test 2] Metadata persistence: files.json / blocks.json exist on disk")
# Upload in one session, then restart and verify list still works
upload_out = run_repl_session([f"upload {test_file}"])
assert_in("Upload in session 1",    "Uploaded successfully", upload_out)
assert_file_exists("files.json created",  "metadata/files.json")
assert_file_exists("blocks.json created", "metadata/blocks.json")

# Restart and list
restart_out = run_repl_session(["list"])
assert_in("Files persist after restart", "test_phase3_input.txt", restart_out)
assert_in("METADATA LOADED on restart",  "METADATA LOADED",       restart_out)

# ─── Test 3: File versioning ─────────────────────────────────────────────────

print("\n[Test 3] File versioning: same filename -> auto-increment version")
shutil.rmtree("data", ignore_errors=True)
shutil.rmtree("metadata", ignore_errors=True)

v_out = run_repl_session([
    f"upload {test_file}",   # v1
    f"upload {test_file}",   # v2
    "list",
    f"versions {test_file}",
])
assert_in("First upload v1",          "version=1",              v_out)
assert_in("Second upload v2",         "VERSION CREATED",        v_out)
assert_in("versions cmd shows v1",    "v1",                     v_out)
assert_in("versions cmd shows v2",    "v2",                     v_out)
assert_in("versions 2 total",         "2 version(s)",           v_out)

# ─── Test 4: restore (auto-generated destination) ────────────────────────────

print("\n[Test 4] restore <filename> <version> — auto-generated destination")
# Use the state from test 3 (v1 and v2 exist)
restore_auto_out = run_repl_session([
    f"restore {test_file} 1",
])
restored_name = f"test_phase3_input_v1_restored.txt"
assert_in("Restore reports success", "Restored version 1",      restore_auto_out)
assert_in("Dest is auto-generated",  "_v1_restored",            restore_auto_out)
assert_not_in("FileId NOT in output", "-", restore_auto_out.split("Restored version")[1].split("\n")[0] if "Restored version" in restore_auto_out else "")
assert_file_exists("Auto-restored file exists", restored_name)
assert_files_identical("Restored file == original", test_file, restored_name)

# ─── Test 5: restore with explicit destination ───────────────────────────────

print("\n[Test 5] restore <filename> <version> <dest> — explicit destination")
explicit_dest = "v2_explicit.txt"
restore_explicit_out = run_repl_session([
    f"restore {test_file} 2 {explicit_dest}",
])
assert_in("Explicit restore success", "Restored version 2",     restore_explicit_out)
assert_in("Dest is explicit path",    explicit_dest,             restore_explicit_out)
assert_file_exists("Explicit dest exists", explicit_dest)
assert_files_identical("Explicit restored == original", test_file, explicit_dest)

# ─── Test 6: verify (clean store — 0 corrupted) ──────────────────────────────

print("\n[Test 6] verify — clean store should report 0 corrupted")
verify_clean_out = run_repl_session(["verify"])
assert_in("VERIFY STARTED logged",    "VERIFY STARTED",          verify_clean_out)
assert_in("VERIFY COMPLETE logged",   "VERIFY COMPLETE",         verify_clean_out)
assert_in("0 corrupted reported",     "Corrupted      : 0",      verify_clean_out)
assert_in("All blocks verified msg",  "All blocks verified",     verify_clean_out)

# ─── Test 7: verify detects corruption ───────────────────────────────────────

print("\n[Test 7] verify — detects corrupted block")
# Find all .chunk files and corrupt one byte in each
chunk_files = []
for root, dirs, files in os.walk("data"):
    for fn in files:
        if fn.endswith(".chunk"):
            chunk_files.append(os.path.join(root, fn))

if chunk_files:
    original_bytes = {}
    for target in chunk_files:
        with open(target, "r+b") as cf:
            cf.seek(0)
            original_bytes[target] = cf.read(1)
            cf.seek(0)
            cf.write(bytes([original_bytes[target][0] ^ 0xFF]))  # flip all bits

    verify_corrupt_out = run_repl_session(["verify"])
    assert_in("CHECKSUM FAILED logged", "CHECKSUM FAILED",       verify_corrupt_out)
    assert_not_in("Corrupted count is not 0", "Corrupted      : 0", verify_corrupt_out)

    # Restore the bytes
    for target in chunk_files:
        with open(target, "r+b") as cf:
            cf.seek(0)
            cf.write(original_bytes[target])
else:
    print("  [SKIP] No chunk files found to corrupt")

# ─── Summary ─────────────────────────────────────────────────────────────────

print("\n" + "=" * 60)
print(f"Results: {ASSERT_PASS} passed, {ASSERT_FAIL} failed")
print("=" * 60)

# Cleanup
for f in [test_file, restored_name, explicit_dest]:
    try:
        os.remove(f)
    except FileNotFoundError:
        pass

sys.exit(0 if ASSERT_FAIL == 0 else 1)
