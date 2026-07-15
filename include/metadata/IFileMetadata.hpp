/**
 * @file IFileMetadata.hpp
 * @brief Contract for file-level metadata records.
 *
 * SRP split from the original IMetadataManager:
 *   IFileMetadata      — what a file IS (identity, name, size, timestamps).
 *   IBlockMetadata     — what a file CONTAINS (chunk locations, checksums).
 *   IMetadataRepository— how metadata is STORED (CRUD persistence layer).
 *
 * This file concerns only the data model for a logical file entry.
 *
 * @namespace storagesphere::metadata
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"

#include <optional>
#include <string>

namespace storagesphere::metadata {

/**
 * @brief Immutable data record describing a logical file in the system.
 *
 * Analogous to an inode in a POSIX filesystem or a file object in GCS.
 * Stored and retrieved through IMetadataRepository.
 */
struct FileRecord {
    storagesphere::FileId   file_id;       ///< System-assigned unique identifier.
    std::string             name;          ///< Original filename (basename only).
    std::string             virtual_path;  ///< Full virtual path (e.g., /user/data/foo.txt).
    storagesphere::Size     size_bytes;    ///< Total uncompressed file size.
    storagesphere::Checksum checksum;      ///< Whole-file SHA-256 checksum.
    std::uint32_t           version{1};    ///< File version, auto-incremented on re-upload.
    std::string             owner;         ///< Username or service account that owns the file.
    std::string             mime_type;     ///< MIME type (e.g., "application/octet-stream").
    storagesphere::ReplicationFactor replication_factor; ///< Target replica count.
    storagesphere::Timestamp created_at;   ///< Creation timestamp.
    storagesphere::Timestamp modified_at;  ///< Last modification timestamp.
    bool                    is_deleted;    ///< Soft-delete flag for versioning.
};

/**
 * @brief Interface for constructing and querying FileRecord values.
 *
 * Purpose:
 *   Model the data and invariants of a file entry, separate from persistence.
 *
 * Responsibilities:
 *   - Validate file record fields (e.g., name length, path format).
 *   - Build a FileRecord from raw inputs.
 *   - Provide immutable getters for each field.
 *
 * Public methods:
 *   - build()        — validate inputs and construct a FileRecord.
 *   - validate()     — check an existing FileRecord for consistency.
 *
 * Relationships:
 *   - Used by StorageEngine when registering a new file.
 *   - Persisted via IMetadataRepository.
 *   - IBlockMetadata uses FileId from FileRecord to link chunk locations.
 *
 * Future responsibilities:
 *   - Phase 4: Access control list (ACL) fields.
 *   - Phase 5: File versioning — link to previous FileRecord ID.
 */
class IFileMetadata {
public:
    virtual ~IFileMetadata() = default;

    IFileMetadata(const IFileMetadata&)            = delete;
    IFileMetadata& operator=(const IFileMetadata&) = delete;
    IFileMetadata(IFileMetadata&&)                 = default;
    IFileMetadata& operator=(IFileMetadata&&)      = default;

    /**
     * @brief Construct a validated FileRecord from the given fields.
     *
     * @param name       Filename (must not exceed MAX_FILENAME_LENGTH).
     * @param virtual_path Virtual path (must start with '/').
     * @param size_bytes Total uncompressed file size.
     * @param owner      Owning user or service account name.
     * @param replication_factor Target replica count (≥ 1).
     * @returns A populated FileRecord, or InvalidArgument on validation failure.
     */
    [[nodiscard]] virtual storagesphere::Result<FileRecord>
    build(const std::string& name,
          const std::string& virtual_path,
          storagesphere::Size size_bytes,
          const std::string& owner,
          storagesphere::ReplicationFactor replication_factor) const = 0;

    /// Validates all fields of an existing @p record for internal consistency.
    /// Returns Ok(void) if valid, or InvalidArgument with a description.
    [[nodiscard]] virtual storagesphere::Result<void>
    validate(const FileRecord& record) const = 0;

protected:
    IFileMetadata() = default;
};

using FileMetadataPtr = std::shared_ptr<IFileMetadata>;

} // namespace storagesphere::metadata
