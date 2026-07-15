# StorageSphere Phase 2 — Data Flow Deep Dive

This document details the internal processing steps for data operations.

## 1. File Store / Upload Pipeline

When `store_file(local_path)` is called:

```
[Local File] ──(Read Stream)──> [Buffer (Block Size)]
                                       │
                              (Calculate Checksum)
                                       │
                           (Request Chunk Allocation)
                                       │
                                [IMasterNode]
                           (Calculates target node
                            and assigns block_00000X)
                                       │
                            (Resolve StorageNode)
                                       │
                                [NodeRegistry]
                                       │
                         (Direct StorageNode Write)
                                       │
                           (Save Metadata Records)
```

1. **Size check & Block Splitting**:
   - `StorageEngine` checks file existence and sizes.
   - Computes `block_count = ceil(file_size / block_size_bytes)`.
2. **Metadata initialization**:
   - Generates a UUID `file_id`.
   - Creates a new `FileRecord` in the `MetadataRepository`.
3. **Distribution loop**:
   - For each block `0` to `block_count - 1`:
     - Reads up to `block_size_bytes` into memory.
     - Calls `master_node_->allocate_chunk(file_id, block_index)` to allocate the chunk.
     - `MasterNode` returns a `ChunkAllocation` specifying the zero-padded `ChunkId` (e.g. `block_000001`) and target `NodeId` using a round-robin strategy.
     - Logs: `[1/N] Writing Block X -> NodeY (chunk=block_00000Z, SizeB)`.
     - `StorageEngine` queries `NodeRegistry` to resolve the `NodeId` to the concrete `StorageNodePtr` in O(1) time.
     - Invokes `StorageNode::write_chunk()` which writes the binary data to `{storage_root}/{node_id}/{chunk_id}.chunk`.
     - StorageNode logs `BLOCK WRITTEN: block_00000X`.
     - Saves a `BlockRecord` mapping the `file_id`, `block_index`, `chunk_id`, and target `node_id`.

---

## 2. File Retrieve / Download Pipeline

When `retrieve_file(file_id, dest_path)` is called:

1. **Metadata Resolution**:
   - Queries `MetadataRepository` for the `FileRecord` associated with `file_id`.
   - Retrieves all `BlockRecord` entries for the file, sorted by `block_index`.
2. **Reassembly**:
   - Opens a local write stream to the destination path.
   - For each block record:
     - Resolves the target `NodeId` to its `StorageNodePtr` via `NodeRegistry`.
     - Calls `StorageNode::read_chunk()`.
     - StorageNode reads `{storage_root}/{node_id}/{chunk_id}.chunk` into memory and logs `BLOCK READ: block_00000X`.
     - Writes the block buffer to the destination write stream.

---

## 3. File Delete Pipeline

When `delete_file(file_id)` is called:

1. **Metadata Resolution**:
   - Retrieves all `BlockRecord` entries for the file.
2. **Physical Deletion**:
   - For each block:
     - Resolves the target `NodeId` to `StorageNodePtr` via `NodeRegistry`.
     - Calls `StorageNode::delete_chunk()`.
     - StorageNode deletes `{storage_root}/{node_id}/{chunk_id}.chunk` from disk and logs `BLOCK DELETED: block_00000X`.
     - Deletes the block record from `MetadataRepository`.
3. **File Cleanup**:
   - Deletes the `FileRecord` from `MetadataRepository`.
