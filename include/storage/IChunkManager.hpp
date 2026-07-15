/**
 * @file IChunkManager.hpp
 * @brief Contract for low-level chunk read/write/delete operations.
 *
 * IChunkManager owns the raw byte I/O for individual chunks.
 * It sits below StorageEngine in the abstraction stack and does NOT
 * understand files — only opaque byte arrays identified by ChunkIds.
 *
 * @namespace storagesphere::storage
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"

#include <memory>
#include <span>
#include <vector>

namespace storagesphere::storage {

/**
 * @brief Abstract interface for low-level chunk I/O.
 *
 * Purpose:
 *   Manage the physical lifecycle of chunk data on a storage medium.
 *
 * Responsibilities:
 *   - Write raw bytes to a chunk identified by ChunkId.
 *   - Read raw bytes from a stored chunk.
 *   - Delete a stored chunk.
 *   - Report whether a chunk exists and its on-disk size.
 *
 * Public methods:
 *   - write_chunk()   — persist raw bytes under a given ChunkId.
 *   - read_chunk()    — retrieve raw bytes for a ChunkId.
 *   - delete_chunk()  — remove a chunk from the backing store.
 *   - chunk_exists()  — existence check with no data transfer.
 *   - chunk_size()    — on-disk size of a stored chunk.
 *   - list_chunks()   — enumerate all stored ChunkIds.
 *
 * Relationships:
 *   - Called by StorageEngine for each chunk of a file being stored.
 *   - Receives IChecksumService and IEncryption via constructor injection.
 *   - Physically writes to std::filesystem paths in Phase 1.
 *
 * Future responsibilities:
 *   - Phase 2: Async read/write via IThreadPool.
 *   - Phase 3: Apply ICompression before IEncryption in the write pipeline.
 *   - Phase 4: CRC-level verification on every read.
 */
class IChunkManager {
public:
    virtual ~IChunkManager() = default;

    IChunkManager(const IChunkManager&)            = delete;
    IChunkManager& operator=(const IChunkManager&) = delete;
    IChunkManager(IChunkManager&&)                 = default;
    IChunkManager& operator=(IChunkManager&&)      = default;

    /// Persists @p data on the backing store under @p chunk_id.
    [[nodiscard]] virtual storagesphere::Result<void>
    write_chunk(const storagesphere::ChunkId& chunk_id,
                std::span<const std::byte> data) = 0;

    /// Reads and returns all bytes stored under @p chunk_id.
    [[nodiscard]] virtual storagesphere::Result<std::vector<std::byte>>
    read_chunk(const storagesphere::ChunkId& chunk_id) const = 0;

    /// Deletes the chunk identified by @p chunk_id from the backing store.
    [[nodiscard]] virtual storagesphere::Result<void>
    delete_chunk(const storagesphere::ChunkId& chunk_id) = 0;

    /// Returns true if @p chunk_id is present in the backing store.
    [[nodiscard]] virtual bool
    chunk_exists(const storagesphere::ChunkId& chunk_id) const noexcept = 0;

    /// Returns the on-disk size in bytes for @p chunk_id.
    [[nodiscard]] virtual storagesphere::Result<storagesphere::Size>
    chunk_size(const storagesphere::ChunkId& chunk_id) const = 0;

    /// Returns all ChunkIds currently managed by this instance.
    [[nodiscard]] virtual storagesphere::Result<std::vector<storagesphere::ChunkId>>
    list_chunks() const = 0;

protected:
    IChunkManager() = default;
};

using ChunkManagerPtr = std::shared_ptr<IChunkManager>;

} // namespace storagesphere::storage
