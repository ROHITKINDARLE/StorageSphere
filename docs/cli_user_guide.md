# StorageSphere Phase 2 — CLI User Guide

This guide details the usage of the StorageSphere CLI executable and its interactive REPL mode.

## Starting the Application

The executable is compiled into `build/StorageSphere.exe`. It can be run in two modes:

1. **Single-Command Mode**: Run a command directly and exit immediately.
   ```bash
   ./build/StorageSphere.exe <command> [args]
   ```

2. **Interactive REPL Mode** (Recommended for Phase 2): Run the executable without arguments.
   ```bash
   ./build/StorageSphere.exe
   ```
   This keeps the process alive, retaining the in-memory metadata repository and storage node configurations.

---

## REPL Commands Reference

### 1. `upload <local_path>`
Uploads a local file. The file is split into fixed-size blocks (default 4MB) and distributed round-robin.
- **Example**:
  ```
  storagesphere> upload report.pdf
  ```
- **Output**:
  ```
  ✓ Uploaded successfully.
    File ID : 27848de8-2c9c-4d4d-b48b-752aad37f104
    Source  : report.pdf
    Size    : 10.51 KiB
  ```

### 2. `download <file_id> <dest_path>`
Downloads a file from the cluster by assembling its blocks and saving it to `<dest_path>`.
- **Example**:
  ```
  storagesphere> download 27848de8-2c9c-4d4d-b48b-752aad37f104 ./restored.pdf
  ```

### 3. `delete <file_id>`
Deletes a file, removing all block chunks from the storage node directories and deleting metadata entries.
- **Example**:
  ```
  storagesphere> delete 27848de8-2c9c-4d4d-b48b-752aad37f104
  ```

### 4. `list`
Lists stored files with details:
```
FILE ID                               FILENAME                    BLOCKS    SIZE        UPLOADED AT
------------------------------------------------------------------------------------------------
27848de8-2c9c-4d4d-b48b-752aad37f104  report.pdf                  1         10.51 KiB   2026-07-13 13:29:52
```

### 5. `status`
Displays the cluster health:
```
Cluster Status
========================================================================
Healthy nodes: 3 / 3

NODE ID       ADDRESS:PORT      STATUS        CHUNKS    AVAILABLE     USED
------------------------------------------------------------------------
node-0        127.0.0.1:9001    Online        2         175.13 GiB    49.48 GiB
node-1        127.0.0.1:9002    Online        0         175.13 GiB    49.48 GiB
node-2        127.0.0.1:9003    Online        0         175.13 GiB    49.48 GiB
```

### 6. `exit` or `quit`
Terminates the interactive session cleanly.

---

## Log Messages Format

Logs are printed to stdout in a structured format:

- **Upload Progress**:
  `[2026-07-13 13:29:52] [INFO ] [1/1] Writing Block 1 -> node-0 (chunk=block_000001, 10764B)`
- **Symmetric Block Logs**:
  - Write: `[DEBUG] [StorageNode:node-0] BLOCK WRITTEN: block_000001 (10764 bytes)`
  - Read: `[DEBUG] [StorageNode:node-0] BLOCK READ: block_000001 (10764 bytes)`
  - Delete: `[DEBUG] [StorageNode:node-0] BLOCK DELETED: block_000001`
