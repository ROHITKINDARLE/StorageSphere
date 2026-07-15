/**
 * @file FileMetadataImpl.cpp
 * @brief Concrete file metadata builder implementation.
 */

#include "metadata/FileMetadataImpl.hpp"
#include "common/Constants.hpp"

#include <chrono>

namespace storagesphere::metadata {

FileMetadataImpl::FileMetadataImpl(
    storagesphere::utils::UUIDGeneratorPtr uuid_gen,
    storagesphere::logging::Logger         logger)
    : uuid_gen_(std::move(uuid_gen))
    , logger_(std::move(logger))
{}

storagesphere::Result<FileRecord>
FileMetadataImpl::build(const std::string& name,
                         const std::string& virtual_path,
                         storagesphere::Size size_bytes,
                         const std::string& owner,
                         storagesphere::ReplicationFactor replication_factor) const {
    // Validate inputs before building
    if (name.empty() || name.size() > storagesphere::constants::MAX_FILENAME_LENGTH) {
        return storagesphere::Result<FileRecord>::Err(
            storagesphere::StorageError::InvalidArgument);
    }
    if (virtual_path.empty() || virtual_path.front() != '/') {
        return storagesphere::Result<FileRecord>::Err(
            storagesphere::StorageError::InvalidArgument);
    }
    if (owner.empty()) {
        return storagesphere::Result<FileRecord>::Err(
            storagesphere::StorageError::InvalidArgument);
    }
    if (replication_factor == 0) {
        return storagesphere::Result<FileRecord>::Err(
            storagesphere::StorageError::InvalidArgument);
    }

    const auto now = std::chrono::system_clock::now();
    FileRecord record{
        .file_id           = uuid_gen_->generate(),
        .name              = name,
        .virtual_path      = virtual_path,
        .size_bytes        = size_bytes,
        .checksum          = "",  // Set by StorageEngine after chunk writes
        .owner             = owner,
        .mime_type         = "application/octet-stream",
        .replication_factor= replication_factor,
        .created_at        = now,
        .modified_at       = now,
        .is_deleted        = false,
    };

    logger_->debug("[FileMetadata] Built record: " + record.file_id + " -> " + virtual_path);
    return storagesphere::Result<FileRecord>::Ok(std::move(record));
}

storagesphere::Result<void>
FileMetadataImpl::validate(const FileRecord& record) const {
    if (record.file_id.empty())
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    if (record.name.empty() || record.name.size() > storagesphere::constants::MAX_FILENAME_LENGTH)
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    if (record.virtual_path.empty() || record.virtual_path.front() != '/')
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    return storagesphere::Result<void>::Ok();
}

FileMetadataPtr make_file_metadata(
    storagesphere::utils::UUIDGeneratorPtr uuid_gen,
    storagesphere::logging::Logger         logger) {
    return std::make_shared<FileMetadataImpl>(std::move(uuid_gen), std::move(logger));
}

} // namespace storagesphere::metadata
