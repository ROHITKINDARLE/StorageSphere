# StorageSphere Phase 2 - Interactive End-to-End Smoke Test
# This script starts the StorageSphere executable, interacts with the REPL,
# and verifies all commands in a single session to preserve in-memory metadata.

import os
import re
import sys
import subprocess
import shutil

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

EXE = "./build/StorageSphere.exe"
SRC_FILE = "./CMakeLists.txt"
OUT_DIR = "./build/smoke_output"
OUT_FILE = os.path.join(OUT_DIR, "CMakeLists_restored.txt")

passed = 0
failed = 0

def step(n, msg):
    print(f"\n[{n}] {msg}")

def check(cond, msg):
    global passed, failed
    if cond:
        print(f"    PASS  {msg}")
        passed += 1
    else:
        print(f"    FAIL  {msg}")
        failed += 1

def clean_output_dir():
    if os.path.exists(OUT_DIR):
        shutil.rmtree(OUT_DIR)
    os.makedirs(OUT_DIR, exist_ok=True)

def main():
    clean_output_dir()
    
    # 1. Start the REPL process
    step(1, "Starting StorageSphere REPL process...")
    proc = subprocess.Popen(
        [EXE],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1
    )

    # Helper function to read output until the prompt is encountered
    def read_until_prompt(timeout=5):
        buffer = []
        while True:
            # We read character by character to handle the prompt without newline
            char = proc.stdout.read(1)
            if not char:
                break
            buffer.append(char)
            text = "".join(buffer)
            if text.endswith("storagesphere> "):
                break
        return "".join(buffer)

    # Read the initial startup log and status table
    startup_output = read_until_prompt()
    print(startup_output, end="")
    
    # 2. Upload the file
    step(2, f"Uploading {SRC_FILE}...")
    proc.stdin.write(f"upload {SRC_FILE}\n")
    proc.stdin.flush()
    
    upload_output = read_until_prompt()
    print(upload_output, end="")
    
    # Parse File ID from upload output
    match = re.search(r"File ID\s*:\s*([a-f0-9\-]+)", upload_output)
    file_id = match.group(1) if match else None
    check(file_id is not None, "File ID parsed from output")
    if not file_id:
        print("Fatal: Could not parse File ID from upload. Exiting test.")
        proc.kill()
        sys.exit(1)
        
    check("Uploaded successfully" in upload_output, "Confirmed upload success message")
    check("[1/1]" in upload_output or "block_" in upload_output, "Progress tag [1/1] or block_ present")
    check("Writing Block" in upload_output or "BLOCK WRITTEN" in upload_output, "Progress message 'Writing Block' or 'BLOCK WRITTEN' present")
    check("node-" in upload_output, "Node assignment logged")

    # 3. List
    step(3, "Listing files...")
    proc.stdin.write("list\n")
    proc.stdin.flush()
    
    list_output = read_until_prompt()
    print(list_output, end="")
    check(file_id in list_output, "File ID appears in list output")
    check("BLOCKS" in list_output, "BLOCKS column header present")
    check("FILENAME" in list_output, "FILENAME column header present")
    check("CMakeLists" in list_output, "Filename appears in list")

    # 4. Status
    step(4, "Checking cluster status...")
    proc.stdin.write("status\n")
    proc.stdin.flush()
    
    status_output = read_until_prompt()
    print(status_output, end="")
    check("Healthy nodes" in status_output, "Healthy nodes summary line")
    check("node-0" in status_output, "node-0 listed")
    check("node-1" in status_output, "node-1 listed")
    check("node-2" in status_output, "node-2 listed")

    # 5. Download
    step(5, f"Downloading file_id={file_id} -> {OUT_FILE}...")
    proc.stdin.write(f"download {file_id} {OUT_FILE}\n")
    proc.stdin.flush()
    
    download_output = read_until_prompt()
    print(download_output, end="")
    check("Downloaded" in download_output, "Download success message")
    check(os.path.exists(OUT_FILE), "Restored file exists on disk")

    # 6. Byte-for-byte diff
    step(6, "Checking byte-for-byte integrity...")
    if os.path.exists(OUT_FILE):
        with open(SRC_FILE, "rb") as f1, open(OUT_FILE, "rb") as f2:
            identical = (f1.read() == f2.read())
        check(identical, f"Files are identical ({os.path.getsize(SRC_FILE)} bytes)")
    else:
        check(False, "Restored file not found - skipping diff")

    # 7. Round-robin distribution
    step(7, "Round-robin: uploading README.md, main.cpp, CMakeLists.txt again...")
    rr_files = ["./README.md", "./main.cpp", "./CMakeLists.txt"]
    rr_ids = []
    rr_nodes = []
    
    for f in rr_files:
        if not os.path.exists(f):
            print(f"  Skipping missing: {f}")
            continue
        proc.stdin.write(f"upload {f}\n")
        proc.stdin.flush()
        out = read_until_prompt()
        print(out, end="")
        
        id_match = re.search(r"File ID\s*:\s*([a-f0-9\-]+)", out)
        node_match = re.search(r"(?:Writing Block 1 ->|PRIMARY STORED: \w+ ->) (node-\d+)", out)
        if id_match:
            rr_ids.append(id_match.group(1))
        if node_match:
            rr_nodes.append(node_match.group(1))

    print(f"  Round-robin node assignments: {', '.join(rr_nodes)}")
    unique_nodes = set(rr_nodes)
    check(len(unique_nodes) >= 2, "At least 2 distinct nodes used (round-robin working)")

    # 8. Delete all uploaded files
    step(8, "Deleting all uploaded files...")
    all_ids = [file_id] + rr_ids
    for fid in all_ids:
        proc.stdin.write(f"delete {fid}\n")
        proc.stdin.flush()
        del_out = read_until_prompt()
        print(del_out, end="")
        check("Deleted" in del_out, f"Deleted {fid}")

    # 9. Exit REPL
    step(9, "Exiting REPL...")
    proc.stdin.write("exit\n")
    proc.stdin.flush()
    
    # Read final output until process termination
    final_output = proc.stdout.read()
    print(final_output, end="")
    proc.wait()
    
    check(proc.returncode == 0, "Process exited with 0")

    # Summary
    print("\n" + "=" * 60)
    total = passed + failed
    color = "PASSED" if failed == 0 else "FAILED"
    print(f"Results: {passed}/{total} passed ({color})")
    
    if failed > 0:
        sys.exit(1)
    else:
        sys.exit(0)

if __name__ == "__main__":
    main()
