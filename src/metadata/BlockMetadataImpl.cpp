/**
 * @file BlockMetadataImpl.cpp
 * @brief Concrete block metadata builder implementation.
 */

#include "metadata/BlockMetadataImpl.hpp"

namespace storagesphere::metadata {

BlockMetadataImpl::BlockMetadataImpl(
    storagesphere::utils::UUIDGeneratorPtr uuid_gen,
    storagesphere::logging::Logger         logger)
    : uuid_gen_(std::move(uuid_gen))
    , logger_(std::move(logger))
{}

storagesphere::Result<BlockRecord>
BlockMetadataImpl::build(const storagesphere::FileId&    file_id,
                          const storagesphere::ChunkId&   chunk_id,
                          std::uint32_t                   block_index,
                          storagesphere::Offset           offset,
                          storagesphere::Size             size_bytes,
                          const storagesphere::Checksum&  checksum,
                          std::vector<storagesphere::NodeId> replica_nodes) const {
    if (file_id.empty() || chunk_id.empty()) {
        return storagesphere::Result<BlockRecord>::Err(
            storagesphere::StorageError::InvalidArgument);
    }
    if (replica_nodes.empty()) {
        return storagesphere::Result<BlockRecord>::Err(
            storagesphere::StorageError::InsufficientNodes);
    }

    BlockRecord record{
        .block_id      = uuid_gen_->generate(),
        .file_id       = file_id,
        .chunk_id      = chunk_id,
        .block_index   = block_index,
        .offset        = offset,
        .size_bytes    = size_bytes,
        .checksum      = checksum,
        .replica_nodes = std::move(replica_nodes),
        .is_corrupted  = false,
    };

    logger_->debug("[BlockMetadata] Built block: " + record.block_id
                   + " index=" + std::to_string(block_index));
    return storagesphere::Result<BlockRecord>::Ok(std::move(record));
}

storagesphere::Result<void>
BlockMetadataImpl::validate(const BlockRecord& record) const {
    if (record.block_id.empty() || record.file_id.empty() || record.chunk_id.empty())
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    if (record.replica_nodes.empty())
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InsufficientNodes);
    return storagesphere::Result<void>::Ok();
}

std::uint32_t
BlockMetadataImpl::expected_block_count(storagesphere::Size file_size_bytes,
                                         storagesphere::Size chunk_size_bytes) const noexcept {
    if (chunk_size_bytes == 0) return 0;
    // Ceiling integer division: (a + b - 1) / b
    return static_cast<std::uint32_t>(
        (file_size_bytes + chunk_size_bytes - 1) / chunk_size_bytes);
}

BlockMetadataPtr make_block_metadata(
    storagesphere::utils::UUIDGeneratorPtr uuid_gen,
    storagesphere::logging::Logger         logger) {
    return std::make_shared<BlockMetadataImpl>(std::move(uuid_gen), std::move(logger));
}

} // namespace storagesphere::metadata
