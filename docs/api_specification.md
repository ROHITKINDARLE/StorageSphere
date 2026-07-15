# StorageSphere Phase 2 — API Specification

This document details the public interfaces, service methods, parameters, return types, and error codes for the Phase 2 Local Storage Engine.

## Core Types (`common/Types.hpp`)
- `using FileId = std::string` (UUID v4 format)
- `using BlockId = std::string` (UUID v4 format)
- `using ChunkId = std::string` (Standardized: `block_NNNNNN`)
- `using NodeId = std::string`
- `using Size = std::uint64_t`
- `using Port = std::uint16_t`

## Subsystem APIs

### 1. `storagesphere::storage::IStorageEngine`
Orchestrates file upload (splitting), download (retrieval), deletion, and listing.

- `virtual Result<FileId> store_file(const std::filesystem::path& local_path) = 0`
  - **Inputs**: Absolute or relative local source path.
  - **Outputs**: Returns a unique `FileId` on success, or `StorageError` on failure.
  - **Behavior**: Splits the file into blocks, registers metadata, distributes chunks to nodes, and updates progress.

- `virtual Result<void> retrieve_file(const FileId& file_id, const std::filesystem::path& dest_path) = 0`
  - **Inputs**: Target `FileId` and the destination local path.
  - **Outputs**: Empty Success, or `StorageError` on failure.
  - **Behavior**: Resolves block sequence, reads chunks from nodes, aggregates data, and writes the output file.

- `virtual Result<void> delete_file(const FileId& file_id) = 0`
  - **Inputs**: Target `FileId`.
  - **Outputs**: Success, or `StorageError` on failure.
  - **Behavior**: Cleans up all chunk files from respective nodes and deletes metadata records.

- `virtual Result<std::vector<FileInfo>> list_files() const = 0`
  - **Outputs**: List of stored files including IDs, sizes, block counts, and timestamps.

---

### 2. `storagesphere::core::IMasterNode`
Manages cluster orchestration and block routing.

- `virtual Result<void> register_node(StorageNodePtr node) = 0`
  - Registers a storage node. Returns error if the ID is already registered.

- `virtual Result<ChunkAllocation> allocate_chunk(const FileId& file_id, std::uint32_t block_index) = 0`
  - Calculates the round-robin target node assignment and returns a `ChunkAllocation` (assigning a zero-padded chunk ID and target `NodeId`).

- `virtual std::vector<NodeStatusInfo> list_nodes() const = 0`
  - Returns status details (address, port, capacity, active chunk count) of all registered nodes.

- `virtual std::size_t healthy_node_count() const = 0`
  - Returns the count of active nodes matching the `NodeStatus::Online` state.

---

### 3. `storagesphere::core::NodeRegistry`
Provides high-performance node lookups.

- `Result<void> register_node(StorageNodePtr node)`
  - Adds a storage node reference to the registry.

- `Result<StorageNodePtr> find_node(const NodeId& node_id) const`
  - Looks up a node. Returns `StorageNodeNotFound` if the node is unregistered.

- `std::vector<StorageNodePtr> list_nodes() const`
  - Returns a list of all registered nodes in insertion-order.

---

## Error Handling (`common/Result.hpp`)

All APIs return a `storagesphere::Result<T>` structure containing either a value `T` or a `StorageError` enum value.

### Error Codes
- `StorageError::OK`: Operation succeeded.
- `StorageError::FileNotFound`: Local file could not be read or located.
- `StorageError::FileAlreadyExists`: Target upload collision or registration issue.
- `StorageError::ChunkNotFound`: Specific chunk file missing from a storage node directory.
- `StorageError::StorageNodeNotFound`: Target node requested by `StorageEngine` is not registered.
- `StorageError::NoHealthyNodes`: No active nodes registered in the cluster.
- `StorageError::DiskFull`: Node storage directory cannot accept further write operations.
- `StorageError::InvalidArgument`: Null pointers, empty paths, or invalid command-line flags.
