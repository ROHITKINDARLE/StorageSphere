#!/usr/bin/env python3
"""
StorageSphere Phase 4 smoke test.
Tests:
  1. Strict Replication Engine (RF=2)
  2. Startup Validation (RF > healthy_node_count -> exit 405)
  3. Node Failure State Machine (disable-node, enable-node)
  4. Fault-Tolerant I/O (reads failover to replica when primary node is offline)
  5. Active Health Check (health, health --scan)
  6. Automated Self-Healing (repair, re-replicating under-replicated block)
"""

import subprocess
import sys
import os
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
CONF_PATH = os.path.join("configs", "storagesphere.conf")
ASSERT_PASS = 0
ASSERT_FAIL = 0

def run_repl_session(commands: list[str], timeout: int = 30) -> tuple[int, str]:
    """Run a REPL session with the given commands, return exit code and combined stdout+stderr."""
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
        return result.returncode, result.stdout + result.stderr
    except subprocess.TimeoutExpired:
        return -1, "TIMEOUT"

def assert_in(label: str, needle: str, haystack: str):
    global ASSERT_PASS, ASSERT_FAIL
    if needle in haystack:
        print(f"  [PASS] {label}")
        ASSERT_PASS += 1
    else:
        print(f"  [FAIL] {label}")
        print(f"         Expected substring: {needle!r}")
        print(f"         Output snapshot: {haystack[:1000]!r}")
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

def assert_equal(label: str, actual, expected):
    global ASSERT_PASS, ASSERT_FAIL
    if actual == expected:
        print(f"  [PASS] {label}")
        ASSERT_PASS += 1
    else:
        print(f"  [FAIL] {label}: got {actual!r}, expected {expected!r}")
        ASSERT_FAIL += 1

# Save original config
original_config_content = ""
if os.path.exists(CONF_PATH):
    with open(CONF_PATH, "r") as f:
        original_config_content = f.read()

def write_config(num_nodes: int, replication_factor: int):
    content = f"""# Test config
storage_root      = data/storage
block_size_bytes  = 1048576
num_nodes         = {num_nodes}
replication_factor = {replication_factor}
chunk_root        = data/chunks
heartbeat_interval_ms = 3000
node_timeout_ms   = 30000
thread_pool_size  = 4
log_level         = Debug
encryption        = none
compression       = none
"""
    with open(CONF_PATH, "w") as f:
        f.write(content)

try:
    print("=" * 60)
    print("StorageSphere Phase 4 Smoke Test")
    print("=" * 60)

    # Clean state
    for d in ["data", "metadata"]:
        if os.path.exists(d):
            shutil.rmtree(d)

    # Create a small test input file
    test_file = "test_phase4_input.txt"
    with open(test_file, "w") as f:
        f.write("Phase 4 Replication and Self-Healing Test Content.\n" * 10)

    # ─── Test 1: Startup Validation (RF > healthy_node_count) ───────────────
    print("\n[Test 1] Startup Validation: RF=3, nodes=2 (Invalid Config)")
    write_config(num_nodes=2, replication_factor=3)
    code, out = run_repl_session([])
    assert_equal("Exit code is 405 (ClusterConfigurationInvalid)", code, 405)
    assert_in("Error log message", "Cluster configuration invalid: replication factor exceeds available storage nodes.", out)

    # ─── Test 2: Healthy Upload & RF=2 replication ────────────────────────
    print("\n[Test 2] Upload & Status checking with RF=2, nodes=3")
    write_config(num_nodes=3, replication_factor=2)
    # Perform upload
    code, out = run_repl_session([
        f"upload {test_file}",
        "nodes",
        "health",
    ])
    assert_equal("Upload run exits with 0", code, 0)
    assert_in("Uploaded successfully message", "Uploaded successfully", out)
    assert_in("Nodes list shows node-0", "node-0", out)
    assert_in("Nodes list shows node-1", "node-1", out)
    assert_in("Nodes list shows node-2", "node-2", out)
    assert_in("Node status shows Online", "Online", out)
    assert_in("Health report shows HEALTHY Overall", "Overall Status           : HEALTHY", out)
    assert_in("Health report shows 0 offline nodes", "Offline Nodes            : 0", out)
    assert_in("Health report shows 0 under-replicated", "Under-replicated         : 0", out)

    # Check block status inside metadata
    assert_file_exists("metadata/blocks.json exists", "metadata/blocks.json")

    # ─── Test 3: Node Failure & Cached vs Live Health ───────────────────────
    print("\n[Test 3] Node Failure, Cached health (HEALTHY) vs Live health (DEGRADED)")
    # We will run a session where we disable node-0, then check health (which should use cached metadata status: HEALTHY)
    # then check health --scan (which should scan and find under-replicated block and update status to DEGRADED)
    code, out = run_repl_session([
        "disable-node node-0",
        "nodes",
        "health",          # Cached
        "health --scan",   # Live
    ])
    assert_equal("Session exits with 0", code, 0)
    assert_in("Disabled node-0 successfully", "Disabled node: node-0", out)
    assert_in("node-0 status shows Offline", "Offline", out)
    # The cached health check (health command without --scan) reads metadata which says HEALTHY for blocks,
    # but notes 1 offline node. So overall status is DEGRADED because of offline node.
    # The live health check (health --scan) scans replicas, finds that node-0 is offline so only 1 replica remains,
    # and marks blocks as UNDER_REPLICATED.
    assert_in("Live scan reports under-replicated blocks", "Under-replicated         : 1", out)

    # ─── Test 4: Fault-Tolerant I/O Failover ────────────────────────────────
    print("\n[Test 4] Fault-Tolerant Download Failover")
    code, out_list = run_repl_session(["list"])
    # Extract file ID from output
    file_id = ""
    for line in out_list.split("\n"):
        if "test_phase4_input.txt" in line:
            parts = line.split()
            if len(parts) > 0:
                file_id = parts[0]
                break

    print(f"Found File ID: {file_id}")
    assert_equal("File ID is not empty", file_id != "", True)

    # Download to target file with node-0 still disabled
    dest_file = "test_phase4_downloaded.txt"
    if os.path.exists(dest_file):
        os.remove(dest_file)

    code, out_dl = run_repl_session([
        "disable-node node-0",
        f"download {file_id} {dest_file}",
    ])
    assert_equal("Download exits with 0", code, 0)
    assert_in("Download succeeded message", "Downloaded", out_dl)
    assert_file_exists("Downloaded file exists", dest_file)
    with open(test_file, "r") as f1, open(dest_file, "r") as f2:
        assert_equal("Downloaded file content matches original", f1.read(), f2.read())

    # ─── Test 5: Automated Repair (Self-Healing) ───────────────────────────
    print("\n[Test 5] Automated Repair")
    code, out_repair = run_repl_session([
        "disable-node node-0",
        "repair",
        "health --scan",
    ])
    assert_equal("Repair session exits with 0", code, 0)
    assert_in("Repair scanned blocks", "Blocks Scanned           : 1", out_repair)
    assert_in("Repair repaired blocks", "Blocks Repaired          : 1", out_repair)
    assert_in("Replicas created", "Replicas Created         : 1", out_repair)
    assert_in("Health scan shows 0 under-replicated after repair", "Under-replicated         : 0", out_repair)
    assert_in("Health scan shows DEGRADED Overall Status due to offline node-0", "Overall Status           : DEGRADED", out_repair)

    # ─── Test 6: Node Recovery ──────────────────────────────────────────────
    print("\n[Test 6] Node Recovery")
    # Enable node-0 again
    code, out_enable = run_repl_session([
        "enable-node node-0",
        "nodes",
    ])
    assert_equal("Enable session exits with 0", code, 0)
    assert_in("Enabled node-0 message", "Enabled node: node-0", out_enable)
    assert_not_in("node-0 is no longer Offline", "node-0        127.0.0.1:9001    Offline", out_enable)

    # ─── Test 7: Benchmark Mode ─────────────────────────────────────────────
    print("\n[Test 7] Benchmark Mode")
    code, out_benchmark = run_repl_session([
        "benchmark 1",
    ])
    assert_equal("Benchmark session exits with 0", code, 0)
    assert_in("Upload Throughput in report", "Upload Throughput", out_benchmark)
    assert_in("Primary Write Time in report", "Primary Write Time", out_benchmark)
    assert_in("CSV representation header", "Metric,Value,Unit", out_benchmark)

    # Clean up test files
    for f in [test_file, dest_file]:
        if os.path.exists(f):
            os.remove(f)

finally:
    # Restore original config
    if original_config_content:
        with open(CONF_PATH, "w") as f:
            f.write(original_config_content)

print("\n" + "=" * 60)
print(f"Phase 4 Smoke Test Results: {ASSERT_PASS} passed, {ASSERT_FAIL} failed")
print("=" * 60)
sys.exit(0 if ASSERT_FAIL == 0 else 1)
