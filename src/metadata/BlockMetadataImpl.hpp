/**
 * @file BlockMetadataImpl.hpp
 * @brief Concrete BlockRecord builder/validator.
 */

#pragma once

#include "metadata/IBlockMetadata.hpp"
#include "logging/ILogger.hpp"
#include "utils/UUIDGenerator.hpp"

namespace storagesphere::metadata {

/**
 * @brief Concrete block metadata builder.
 *
 * Constructor injection:
 *   - IUUIDGenerator : for assigning BlockIds.
 *   - ILogger        : for validation warnings.
 */
class BlockMetadataImpl final : public IBlockMetadata {
public:
    BlockMetadataImpl(storagesphere::utils::UUIDGeneratorPtr uuid_gen,
                      storagesphere::logging::Logger         logger);

    [[nodiscard]] storagesphere::Result<BlockRecord>
    build(const storagesphere::FileId&   file_id,
          const storagesphere::ChunkId&  chunk_id,
          std::uint32_t                  block_index,
          storagesphere::Offset          offset,
          storagesphere::Size            size_bytes,
          const storagesphere::Checksum& checksum,
          std::vector<storagesphere::NodeId> replica_nodes) const override;

    [[nodiscard]] storagesphere::Result<void>
    validate(const BlockRecord& record) const override;

    [[nodiscard]] std::uint32_t
    expected_block_count(storagesphere::Size file_size_bytes,
                         storagesphere::Size chunk_size_bytes) const noexcept override;

private:
    storagesphere::utils::UUIDGeneratorPtr uuid_gen_;
    storagesphere::logging::Logger         logger_;
};

[[nodiscard]] BlockMetadataPtr make_block_metadata(
    storagesphere::utils::UUIDGeneratorPtr uuid_gen,
    storagesphere::logging::Logger         logger);

} // namespace storagesphere::metadata
