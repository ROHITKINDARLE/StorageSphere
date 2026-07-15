/**
 * @file IMetadataRepository.hpp
 * @brief Persistence layer contract for file and block metadata.
 *
 * IMetadataRepository is the single persistence gateway for all metadata.
 * It is the repository pattern applied to StorageSphere's in-memory
 * (Phase 1) and future persistent (Phase 3+) metadata stores.
 *
 * Phase 1: In-memory std::unordered_map implementation.
 * Phase 3+: SQLite / RocksDB / etcd backend.
 *
 * @namespace storagesphere::metadata
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"
#include "metadata/IFileMetadata.hpp"
#include "metadata/IBlockMetadata.hpp"

#include <vector>

namespace storagesphere::metadata {

/**
 * @brief Abstract metadata repository (persistence gateway).
 *
 * Purpose:
 *   Provide CRUD operations for FileRecord and BlockRecord objects,
 *   decoupled from the in-memory or database storage backend.
 *
 * Responsibilities:
 *   - Save, update, retrieve, and delete FileRecord entries.
 *   - Save, update, retrieve, and delete BlockRecord entries.
 *   - List all blocks belonging to a given file.
 *   - Provide transactional semantics (Phase 3+).
 *
 * Public methods:
 *   FileRecord CRUD:
 *     - save_file()        — persist a new FileRecord.
 *     - find_file()        — look up by FileId.
 *     - find_file_by_path()— look up by virtual path.
 *     - update_file()      — replace an existing FileRecord.
 *     - delete_file()      — remove (or soft-delete) a FileRecord.
 *     - list_files()       — enumerate all non-deleted files.
 *
 *   BlockRecord CRUD:
 *     - save_block()       — persist a new BlockRecord.
 *     - find_block()       — look up by BlockId.
 *     - find_blocks_for_file()— return ordered blocks for a FileId.
 *     - update_block()     — replace an existing BlockRecord.
 *     - delete_block()     — remove a BlockRecord.
 *
 * Relationships:
 *   - Called by StorageEngine to register new files and blocks.
 *   - Called by MasterNode to query chunk locations.
 *   - Injected into StorageEngine and MasterNode via constructor.
 *
 * Future responsibilities:
 *   - Phase 3: Write-ahead log (WAL) for crash recovery.
 *   - Phase 4: Snapshot support for consistent backups.
 */
class IMetadataRepository {
public:
    virtual ~IMetadataRepository() = default;

    IMetadataRepository(const IMetadataRepository&)            = delete;
    IMetadataRepository& operator=(const IMetadataRepository&) = delete;
    IMetadataRepository(IMetadataRepository&&)                 = default;
    IMetadataRepository& operator=(IMetadataRepository&&)      = default;

    // ── FileRecord CRUD ───────────────────────────────────────────────────

    /// Persists @p record. Returns FileAlreadyExists if the FileId is taken.
    [[nodiscard]] virtual storagesphere::Result<void>
    save_file(const FileRecord& record) = 0;

    /// Retrieves the FileRecord for @p file_id. Returns FileNotFound if absent.
    [[nodiscard]] virtual storagesphere::Result<FileRecord>
    find_file(const storagesphere::FileId& file_id) const = 0;

    /// Retrieves the FileRecord for the given virtual @p path.
    [[nodiscard]] virtual storagesphere::Result<FileRecord>
    find_file_by_path(const std::string& path) const = 0;

    /// Replaces the stored FileRecord for record.file_id with @p record.
    [[nodiscard]] virtual storagesphere::Result<void>
    update_file(const FileRecord& record) = 0;

    /// Removes the FileRecord for @p file_id (hard delete).
    [[nodiscard]] virtual storagesphere::Result<void>
    delete_file(const storagesphere::FileId& file_id) = 0;

    /// Returns all non-deleted FileRecords in the repository.
    [[nodiscard]] virtual storagesphere::Result<std::vector<FileRecord>>
    list_files() const = 0;

    // ── BlockRecord CRUD ──────────────────────────────────────────────────

    /// Persists @p record. Returns ChunkWriteFailed if the BlockId is taken.
    [[nodiscard]] virtual storagesphere::Result<void>
    save_block(const BlockRecord& record) = 0;

    /// Retrieves the BlockRecord for @p block_id.
    [[nodiscard]] virtual storagesphere::Result<BlockRecord>
    find_block(const storagesphere::BlockId& block_id) const = 0;

    /// Returns all BlockRecords for @p file_id, ordered by block_index.
    [[nodiscard]] virtual storagesphere::Result<std::vector<BlockRecord>>
    find_blocks_for_file(const storagesphere::FileId& file_id) const = 0;

    /// Replaces the stored BlockRecord for record.block_id with @p record.
    [[nodiscard]] virtual storagesphere::Result<void>
    update_block(const BlockRecord& record) = 0;

    /// Removes the BlockRecord for @p block_id.
    [[nodiscard]] virtual storagesphere::Result<void>
    delete_block(const storagesphere::BlockId& block_id) = 0;

protected:
    IMetadataRepository() = default;
};

using MetadataRepositoryPtr = std::shared_ptr<IMetadataRepository>;

} // namespace storagesphere::metadata
