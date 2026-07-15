/**
 * @file FileMetadataImpl.hpp
 * @brief Concrete FileRecord builder/validator.
 */

#pragma once

#include "metadata/IFileMetadata.hpp"
#include "logging/ILogger.hpp"
#include "utils/UUIDGenerator.hpp"

namespace storagesphere::metadata {

/**
 * @brief Concrete file metadata builder with validation.
 *
 * Constructor injection:
 *   - IUUIDGenerator : for assigning FileIds.
 *   - ILogger        : for validation warnings.
 */
class FileMetadataImpl final : public IFileMetadata {
public:
    FileMetadataImpl(storagesphere::utils::UUIDGeneratorPtr uuid_gen,
                     storagesphere::logging::Logger         logger);

    [[nodiscard]] storagesphere::Result<FileRecord>
    build(const std::string& name,
          const std::string& virtual_path,
          storagesphere::Size size_bytes,
          const std::string& owner,
          storagesphere::ReplicationFactor replication_factor) const override;

    [[nodiscard]] storagesphere::Result<void>
    validate(const FileRecord& record) const override;

private:
    storagesphere::utils::UUIDGeneratorPtr uuid_gen_;
    storagesphere::logging::Logger         logger_;
};

[[nodiscard]] FileMetadataPtr make_file_metadata(
    storagesphere::utils::UUIDGeneratorPtr uuid_gen,
    storagesphere::logging::Logger         logger);

} // namespace storagesphere::metadata
