# StorageSphere Phase 2 — Deployment & Operations Guide

This guide details configuration settings, build instructions, and troubleshooting steps.

## Build Requirements

- **C++ Compiler**: Modern compiler supporting C++20 (GCC 12+, Clang 15+, MSVC 2022+).
- **Build System**: CMake 3.20+ and Ninja/Make.

### Compiling
```bash
# Generate build configuration
cmake -B build -DCMAKE_BUILD_TYPE=Debug

# Compile
cmake --build build --config Debug
```

---

## Configuration Management

Subsystem configurations are located in `configs/storagesphere.conf`.

### Common Configuration Key-Value Parameters

| Key | Example Value | Description |
|---|---|---|
| `storage_root` | `data/storage` | Root path on local disk for all simulated nodes. |
| `block_size` | `4194304` | Chunk size limit in bytes (4MB). |
| `num_nodes` | `3` | Total number of simulated storage nodes to register at startup. |
| `coordinator.timeout_ms` | `30000` | Timeout threshold in milliseconds for status queries. |
| `checksum.algorithm` | `SHA-256` | Hash format for integrity check validations (Phase 1 Stub). |

---

## Troubleshooting Guide

### 1. `StorageNodeNotFound` during operations
* **Symptom**: CLI prints `StorageNodeNotFound` and exits.
* **Root Cause**: A node mapped in metadata could not be resolved in the current `NodeRegistry` service. This can happen if the `num_nodes` configuration is modified between interactive CLI runs.
* **Resolution**: Keep `num_nodes` consistent, or clear the storage root to reset the state:
  ```bash
  rm -rf ./data/storage/*
  ```

### 2. Missing logs or progress prints
* **Symptom**: Commands execute but progress messages like `[1/1] Writing Block 1` do not show up.
* **Root Cause**: Console logging level is set to `WARNING` or `ERROR`.
* **Resolution**: Ensure logger initialization configuration or command parameters do not suppress output below `INFO` level.

### 3. File not found error on download
* **Symptom**: File is successfully uploaded, but running the command `download <id> <path>` directly from the shell fails.
* **Root Cause**: The default metadata repository is in-memory only. Process termination clears the record map.
* **Resolution**: Run the commands sequentially in the **Interactive REPL** mode (run `StorageSphere.exe` with no command-line arguments).
