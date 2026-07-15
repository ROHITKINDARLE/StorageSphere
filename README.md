# StorageSphere

> Enterprise Distributed File Storage System — Phase 4 Replication & Fault Tolerance

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/CMake-3.22%2B-green)](https://cmake.org/)
[![License](https://img.shields.io/badge/license-MIT-lightgrey)](#)

---

## Project Overview

StorageSphere is an educational enterprise-grade distributed file storage system built in modern C++20. It is architecturally inspired by **HDFS** (Hadoop Distributed File System) and **Dropbox** — providing chunk-based file storage, metadata management, cluster coordination, and a full service-layer pipeline behind a clean CLI.

> **Implementation note:** Storage nodes are simulated as independent local directories in this educational implementation. The architecture models a distributed storage system while remaining practical for learning and interview discussion.

This repository contains **Phase 4**: multi-node replication (RF=2), fault-tolerant retrieval (read-failover), active cluster health checking with persistent `ReplicationStatus` (Healthy, Under-Replicated, Unavailable, Repairing) metadata tracking, node disable/enable administration CLI, and automated self-healing block repairs.

---

## Features

- **Chunk-Based File Storage**: Splits files into fixed-size logical blocks mapped to storage node chunks.
- **Multi-Node Replication (RF=2)**: Automatically replicates blocks across nodes for fault tolerance.
- **Failover Read Engine**: Automatically falls back to healthy replicas if the primary storage node is offline.
- **Active Integrity Auditing**: Scans block checksums (SHA-256) at runtime to detect corruption.
- **Automated Self-Healing**: Detects under-replicated blocks and automatically spawns missing replicas.
- **Node Administration**: Administrative command suite to dynamically fail (offline) and recover (online) storage nodes.
- **Performance Benchmarking**: Integrated timing suite profiling replication latency and read/write throughput.

---

## Architecture

```
┌──────────────────────────────────────────────┐
│                   CLI Layer                  │  ICLIHandler
├──────────────────────────────────────────────┤
│              Storage Engine                  │  IStorageEngine  ← orchestrator
├─────────────┬────────────────────────────────┤
│ IChunkManager│      IMetadataRepository      │  storage layer
│             ├──────────────────────────────  │
│             │  IFileMetadata  IBlockMetadata │  SRP metadata split
├─────────────┴────────────────────────────────┤
│         IMasterNode  +  IStorageNode         │  core cluster nodes
├──────────────────────────────────────────────┤
│           IClusterCoordinator                │  simulated networking
├───────────────────────────────────────────── ┤
│    IChecksumService  IEncryption ICompression│  utilities + security
├──────────────────────────────────────────────┤
│         Result<T,E>  Types  Constants        │  common foundation
└──────────────────────────────────────────────┘
```

---

## Design Philosophy

| Principle | How it's applied |
|---|---|
| **SOLID** | Every class has one reason to change; interfaces define contracts |
| **RAII** | No raw `new`/`delete`; `std::shared_ptr` / `std::unique_ptr` throughout |
| **Dependency Injection** | All classes receive dependencies via constructors; no global state |
| **Result<T,E> monad** | Every fallible operation returns `Result<T,E>` — no silent failures |
| **Interface segregation** | MetadataManager split into 3 focused interfaces (SRP) |
| **Open/closed** | Swap encryption, compression, storage backends without touching callers |

---

## Folder Structure

```
StorageSphere/
├── CMakeLists.txt               Root CMake configuration
├── main.cpp                     DI wiring + entry point
├── assets/                      Static resources (banner, etc.)
├── configs/
│   └── storagesphere.conf       Runtime configuration file
├── docs/
│   ├── architecture.md          Mermaid UML diagrams
│   └── coding_standards.md      Style guide
├── scripts/
│   └── build.sh                 Convenience build script
├── tests/
│   └── CMakeLists.txt           GTest placeholder (Phase 2)
│
├── include/                     PUBLIC interfaces (consumed by all)
│   ├── common/
│   │   ├── Constants.hpp        System-wide compile-time constants
│   │   ├── Result.hpp           Result<T,E> error monad + StorageError enum
│   │   └── Types.hpp            NodeId, ChunkId, FileId, Size … aliases
│   ├── core/
│   │   ├── IMasterNode.hpp      Master/coordinator node contract
│   │   └── IStorageNode.hpp     Data node contract
│   ├── metadata/
│   │   ├── IBlockMetadata.hpp   Block record builder contract
│   │   ├── IFileMetadata.hpp    File record builder contract
│   │   └── IMetadataRepository.hpp  Persistence gateway contract
│   ├── storage/
│   │   ├── IChunkManager.hpp    Low-level chunk I/O contract
│   │   └── IStorageEngine.hpp   High-level file orchestration contract
│   ├── network/
│   │   └── IClusterCoordinator.hpp  Cluster topology contract
│   ├── logging/
│   │   └── ILogger.hpp          Structured logger contract
│   ├── utils/
│   │   ├── ChecksumService.hpp  SHA-256 checksum contract
│   │   ├── IThreadPool.hpp      Thread pool contract (impl deferred)
│   │   └── UUIDGenerator.hpp    UUID v4 contract
│   ├── security/
│   │   ├── ICompression.hpp     Compression contract
│   │   └── IEncryption.hpp      Encryption contract
│   └── cli/
│       └── ICLIHandler.hpp      CLI dispatcher contract
│
└── src/                         PRIVATE concrete implementations
    ├── common/Types.cpp
    ├── logging/ConsoleLogger.{hpp,cpp}
    ├── utils/{UUIDGenerator,ChecksumService}.cpp
    ├── security/{AES,ZLib}.{hpp,cpp}
    ├── config/ConfigManager.{hpp,cpp}
    ├── metadata/{FileMetadataImpl,BlockMetadataImpl,MetadataRepository}.{hpp,cpp}
    ├── storage/{ChunkManager,StorageEngine}.{hpp,cpp}
    ├── core/{StorageNode,MasterNode}.{hpp,cpp}
    ├── network/ClusterCoordinator.{hpp,cpp}
    └── cli/CLIHandler.{hpp,cpp}
```

---

## Build Instructions

### Prerequisites

| Tool | Minimum version |
|---|---|
| CMake | 3.22 |
| GCC | 12+ **or** Clang 14+ **or** MSVC 19.29+ (VS 2022) |
| OpenSSL | 1.1.1+ or 3.0+ |

> [!NOTE]
> **OpenSSL Dependency Configuration**: 
> The project utilizes OpenSSL's `libcrypto` library for SHA-256 block checksum hashing.
> - **CMake Search**: The build script uses the standard CMake `find_package(OpenSSL REQUIRED)` search path. If OpenSSL is installed in a non-standard location, set the `OPENSSL_ROOT_DIR` CMake variable (e.g. `cmake -DOPENSSL_ROOT_DIR="C:/mingw64/opt" -S . -B build`).
> - **Windows Runtime DLL Path**: On Windows, to run the executable and smoke tests, the OpenSSL DLL directory must be in your system `PATH`. The Python smoke tests automatically search standard MinGW/MSYS2 directories as a convenience, but you can override this by setting the `STORAGESPHERE_OPENSSL_BIN` environment variable (e.g. `$env:STORAGESPHERE_OPENSSL_BIN="C:\mingw64\opt\bin"`).

### Build (Windows / MSVC)

```powershell
cd d:\projects\StorageSphere
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
.\build\Debug\StorageSphere.exe help
```

### Build (Linux / macOS)

```bash
chmod +x scripts/build.sh
./scripts/build.sh Debug
./build/StorageSphere help
```

### CMake Targets

| Target | Type | Purpose |
|---|---|---|
| `ss_common` | STATIC | Types, Result<T,E>, StorageError |
| `ss_logging` | STATIC | ConsoleLogger |
| `ss_utils` | STATIC | UUIDGenerator, ChecksumService |
| `ss_security` | STATIC | AESEncryption stub, ZLibCompression stub |
| `ss_config` | STATIC | ConfigManager |
| `ss_metadata` | STATIC | FileMetadataImpl, BlockMetadataImpl, MetadataRepository |
| `ss_storage` | STATIC | ChunkManager, StorageEngine |
| `ss_core` | STATIC | StorageNode, MasterNode |
| `ss_network` | STATIC | ClusterCoordinator |
| `ss_cli` | STATIC | CLIHandler |
| `StorageSphere` | EXECUTABLE | Links all above targets |

---

## CLI Commands

StorageSphere includes an interactive CLI shell (REPL) and direct command line dispatching.

- `upload <local_path>`: Uploads a local file into the storage cluster (replicated to primary and replica nodes).
- `download <file_id> <dest_path>`: Downloads a file by its ID, with automatic failover to replica nodes if primary is down.
- `delete <file_id>`: Permanently deletes a file record and all its replicated chunk blocks.
- `list`: Lists all files stored in the metadata repository.
- `versions <filename>`: Lists all versions of an uploaded file (for tracking historical uploads).
- `restore <filename> <version> [dest_path]`: Restores/downloads a specific version of a file.
- `verify`: Triggers a cluster-wide integrity verify pass, checking SHA-256 hashes of all blocks.
- `health [--scan]`: Performs an active cluster health check and displays overall status, showing cached status or running a deep scan.
- `repair`: Auto-heals the cluster by finding under-replicated blocks and re-replicating them.
- `nodes`: Lists all registered storage nodes with their network ports, statuses (Online/Offline), and capacity.
- `replicas <filename>`: Displays node-level replica placement details for a file's blocks.
- `disable-node <node_id>`: Dynamically sets a storage node's status to Offline (to simulate failure).
- `enable-node <node_id>`: Restores a storage node's status to Online (to simulate recovery).
- `status`: Displays high-level cluster stats, total capacity, health status, and node count.
- `help`: Prints the CLI help menu.
- `exit` or `quit`: Exits the interactive shell.

---

## Coding Standards

- **C++20** everywhere — concepts, ranges, std::filesystem, designated initialisers
- **No raw `new`/`delete`** — use `make_shared` / `make_unique` factory functions
- **`[[nodiscard]]`** on every function returning a `Result<T,E>` or meaningful value
- **`const` correctness** — all read-only methods are `const`
- **Structured bindings** and **range-for** preferred over index loops
- **Factory functions** (`make_*`) instead of public constructors for concrete classes
- **`std::string_view`** for read-only string parameters
- **`std::span<const std::byte>`** for read-only byte buffer parameters

---

## Module Responsibilities

### `Result<T, E>` (common/Result.hpp)
A hand-rolled `std::expected`-equivalent for C++20. Forces callers to handle errors at compile time. Every fallible function in StorageSphere returns `Result<T, StorageError>`.

### `ILogger` / `ConsoleLogger` (logging/)
Strategy pattern — all components accept a `Logger` (shared_ptr) via constructor. Enables silent logging in tests and remote logging in future phases.

### `IChecksumService` (utils/ChecksumService.hpp)
Renamed from `HashUtils` for clarity. Phase 1 provides a stub; Phase 3 integrates OpenSSL SHA-256.

### `IThreadPool` (utils/IThreadPool.hpp)
Interface introduced in Phase 1 so all services can declare their threading dependency. Concrete implementation deferred to Phase 2.

### Metadata split (metadata/)
`IMetadataManager` was split into three focused interfaces following SRP:
- **`IFileMetadata`** — file record data model and validation
- **`IBlockMetadata`** — block record data model, replica tracking, block count calculation
- **`IMetadataRepository`** — CRUD persistence gateway (in-memory Phase 1, RocksDB Phase 3+)

### `IStorageEngine` (storage/IStorageEngine.hpp)
Renamed from `IFileManager` to better reflect its role as the top-level pipeline orchestrator. Composes chunk I/O, metadata persistence, and master node placement decisions.

### `IClusterCoordinator` (network/IClusterCoordinator.hpp)
Renamed from `INetworkManager` because networking is simulated in Phase 1. Manages heartbeat callbacks and node timeout detection without any real socket I/O.

## Future Roadmap

| Phase | Feature | Status |
|---|---|---|
| **Phase 1** | Architectural skeletons, mock structures, CMake configuration | **Complete** |
| **Phase 2** | Chunk manager, round-robin, interactive REPL CLI handler | **Complete** |
| **Phase 3** | OpenSSL SHA-256 integrity, JSON persistence, file versioning, verify/restore CLI | **Complete** |
| **Phase 4** | Replication engine, node state control, download failover, active health check, auto repair | **Complete** |
| **Phase 5** | Encryption key management, Merkle tree verification | Planned |
| **Phase 6** | REST API, web dashboard, metrics endpoint | Planned |
| **Phase 7** | HA master (Raft consensus), auto-healing scrubber | Planned |

## Benchmark Mode

StorageSphere includes a built-in high-performance performance benchmark engine. It executes end-to-end performance workflows to verify upload, download, health check, and repair throughput and latency, directly measuring replication overheads with microsecond-level precision.

### Execution

To run the default benchmark (5 MB test dataset):
```bash
./build/StorageSphere benchmark
```

To run the benchmark with a custom dataset size (e.g. 10 MB):
```bash
./build/StorageSphere benchmark 10
```

### Metrics Measured

- **Upload/Download Throughput (MB/s)**: End-to-end data transfer speed.
- **Replication Overhead**: Directly measures:
  - **Primary Write Time**: Microsecond timing around authoritative primary node writes.
  - **Replica Write Time**: Microsecond timing around secondary backup replica writes.
  - **Total Replication Time**: Sum of primary and replica write times.
- **Average Write/Read Latencies (ms)**: Per-block read and write latency across node operations.
- **Health Scan Duration (ms)**: Live audit duration for checksum validation across the cluster.
- **Repair Throughput (MB/s)**: Replication speed during auto-healing replication recovery.

### Sample Output

```text
==============================================================================
                        STORAGESPHERE BENCHMARK REPORT
==============================================================================
Dataset Size                  : 5.00 MB (2 blocks)
Upload Time                   : 107.29 ms
Upload Throughput             : 46.60 MB/s
Download Time                 : 801.01 ms
Download Throughput           : 6.24 MB/s
------------------------------------------------------------------------------
Primary Write Time            : 5.89 ms
Replica Write Time            : 7.33 ms
Total Replication Time        : 13.22 ms
Avg Block Write Latency       : 3.30 ms
Avg Block Read Latency        : 400.51 ms
------------------------------------------------------------------------------
Health Scan Duration          : 1621.03 ms
Repair Execution Time         : 943.19 ms
Repair Throughput             : 8.48 MB/s
==============================================================================

CSV Representation:
Metric,Value,Unit
Dataset Size,5.0000,MB
Block Count,2,count
Upload Time,107.2924,ms
Upload Throughput,46.6016,MB/s
Download Time,801.0119,ms
Download Throughput,6.2421,MB/s
Primary Write Time,5.8872,ms
Replica Write Time,7.3279,ms
Total Replication Time,13.2151,ms
Avg Block Write Latency,3.3038,ms
Avg Block Read Latency,400.5059,ms
Health Scan Duration,1621.0301,ms
Repair Execution Time,943.1919,ms
Repair Throughput,8.4818,MB/s
```

---

## Why This Architecture?

**Separation of concerns via interfaces** means every subsystem can be tested in isolation by injecting mock implementations. The `Result<T,E>` monad eliminates exception-based control flow and makes error paths visible in the type system. Splitting `MetadataManager` into three classes means adding a new metadata field doesn't require touching the persistence layer. Renaming `FileManager` to `StorageEngine` and `NetworkManager` to `ClusterCoordinator` improves self-documentation — the class name tells you *what role it plays*, not just *what it manages*.

---

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.
