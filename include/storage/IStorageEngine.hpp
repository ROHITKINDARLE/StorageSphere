/**
 * @file IStorageEngine.hpp
 * @brief Contract for the high-level file storage orchestrator.
 *
 * Renamed from IFileManager to IStorageEngine to better reflect that this
 * class ORCHESTRATES the full storage pipeline (chunk splitting, metadata
 * registration, replica placement) rather than just managing files.
 *
 * StorageEngine is the primary entry point for external callers. It
 * coordinates IChunkManager, IMetadataRepository, IMasterNode, and
 * IChecksumService to deliver a seamless file-level API.
 *
 * @namespace storagesphere::storage
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"

#include <filesystem>
#include <memory>
#include <vector>

namespace storagesphere::storage {

/**
 * @brief Clean public summary of a stored file, suitable for directory listings.
 *
 * FileInfo is the value object returned by list_files() and file_info().
 * It carries every field a caller needs to display or reason about a file
 * without exposing internal FileRecord / BlockRecord implementation details.
 *
 * block_count is populated by StorageEngine by querying the MetadataRepository
 * for the number of BlockRecords associated with the file.
 */
struct FileInfo {
    storagesphere::FileId    file_id;       ///< System-assigned unique identifier.
    std::string              filename;      ///< Original filename (basename only).
    std::string              virtual_path;  ///< Full virtual path (e.g., /report.pdf).
    storagesphere::Size      size_bytes;    ///< Uncompressed file size in bytes.
    std::uint32_t            block_count;   ///< Number of blocks the file was split into.
    std::uint32_t            version{1};    ///< File version (Phase 3).
    storagesphere::Checksum  checksum;      ///< Whole-file SHA-256.
    storagesphere::Timestamp created_at;   ///< Ingestion timestamp.
};

/**
 * @brief Abstract file storage orchestration interface.
 *
 * Purpose:
 *   Provide a high-level file API that hides chunk splitting, metadata,
 *   and replica placement from the CLI and future API layers.
 *
 * Responsibilities:
 *   - Accept a local file path, split it into chunks, and store each chunk.
 *   - Register the resulting FileRecord and BlockRecords in the metadata store.
 *   - Request chunk placement from IMasterNode.
 *   - Reassemble chunks into a local file on retrieval.
 *   - Delete all associated chunks and metadata on file deletion.
 *   - Verify file integrity via IChecksumService on retrieval.
 *
 * Public methods:
 *   - store_file()    — ingest a file from a local path into the system.
 *   - retrieve_file() — export a stored file to a local path.
 *   - delete_file()   — remove a file and all its chunks/metadata.
 *   - file_exists()   — check if a FileId is present.
 *   - file_info()     — return a FileSummary for a given FileId.
 *   - list_files()    — enumerate all stored files.
 *
 * Relationships:
 *   - Composes: IChunkManager, IMetadataRepository, IMasterNode,
 *               IChecksumService, ILogger, IUUIDGenerator, IThreadPool.
 *   - All dependencies received via constructor injection.
 *   - Called by CLIHandler and (future) HTTP API layer.
 *
 * Future responsibilities:
 *   - Phase 2: Parallel chunk writes via IThreadPool.
 *   - Phase 3: Streaming upload for files larger than available RAM.
 *   - Phase 4: Copy-on-write semantics for file versioning.
 */
class IStorageEngine {
public:
    virtual ~IStorageEngine() = default;

    IStorageEngine(const IStorageEngine&)            = delete;
    IStorageEngine& operator=(const IStorageEngine&) = delete;
    IStorageEngine(IStorageEngine&&)                 = default;
    IStorageEngine& operator=(IStorageEngine&&)      = default;

    /// Ingests the file at @p source_path and returns its assigned FileId.
    [[nodiscard]] virtual storagesphere::Result<storagesphere::FileId>
    store_file(const std::filesystem::path& source_path) = 0;

    /// Writes the file identified by @p file_id to @p dest_path on the local FS.
    [[nodiscard]] virtual storagesphere::Result<void>
    retrieve_file(const storagesphere::FileId& file_id,
                  const std::filesystem::path& dest_path) = 0;

    /// Deletes the file, all its block records, and all its chunk data.
    [[nodiscard]] virtual storagesphere::Result<void>
    delete_file(const storagesphere::FileId& file_id) = 0;

    /// Returns true if @p file_id is registered in the metadata repository.
    [[nodiscard]] virtual bool
    file_exists(const storagesphere::FileId& file_id) const noexcept = 0;

    /// Returns a FileInfo for @p file_id.
    [[nodiscard]] virtual storagesphere::Result<FileInfo>
    file_info(const storagesphere::FileId& file_id) const = 0;

    /// Returns a FileInfo list for all non-deleted files in the system.
    [[nodiscard]] virtual storagesphere::Result<std::vector<FileInfo>>
    list_files() const = 0;

protected:
    IStorageEngine() = default;
};

using StorageEnginePtr = std::shared_ptr<IStorageEngine>;

} // namespace storagesphere::storage
