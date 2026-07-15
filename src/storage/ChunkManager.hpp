/**
 * @file ChunkManager.hpp
 * @brief Concrete filesystem-backed chunk manager skeleton.
 */

#pragma once

#include "storage/IChunkManager.hpp"
#include "logging/ILogger.hpp"
#include "utils/ChecksumService.hpp"

#include <filesystem>
#include <mutex>

namespace storagesphere::storage {

/**
 * @brief Chunk manager backed by local filesystem (Phase 1 skeleton).
 *
 * Constructor injection:
 *   - root_dir         : directory where chunk files are stored.
 *   - IChecksumService : verifies chunk integrity on read.
 *   - ILogger          : structured logger.
 */
class ChunkManager final : public IChunkManager {
public:
    ChunkManager(std::filesystem::path                       root_dir,
                 storagesphere::utils::ChecksumServicePtr   checksum_svc,
                 storagesphere::logging::Logger             logger);

    [[nodiscard]] storagesphere::Result<void>
    write_chunk(const storagesphere::ChunkId& chunk_id,
                std::span<const std::byte> data) override;

    [[nodiscard]] storagesphere::Result<std::vector<std::byte>>
    read_chunk(const storagesphere::ChunkId& chunk_id) const override;

    [[nodiscard]] storagesphere::Result<void>
    delete_chunk(const storagesphere::ChunkId& chunk_id) override;

    [[nodiscard]] bool
    chunk_exists(const storagesphere::ChunkId& chunk_id) const noexcept override;

    [[nodiscard]] storagesphere::Result<storagesphere::Size>
    chunk_size(const storagesphere::ChunkId& chunk_id) const override;

    [[nodiscard]] storagesphere::Result<std::vector<storagesphere::ChunkId>>
    list_chunks() const override;

private:
    std::filesystem::path                     root_dir_;
    storagesphere::utils::ChecksumServicePtr  checksum_svc_;
    storagesphere::logging::Logger            logger_;
    mutable std::mutex                        mutex_;

    [[nodiscard]] std::filesystem::path chunk_path(
        const storagesphere::ChunkId& id) const;
};

[[nodiscard]] ChunkManagerPtr make_chunk_manager(
    std::filesystem::path                      root_dir,
    storagesphere::utils::ChecksumServicePtr   checksum_svc,
    storagesphere::logging::Logger             logger);

} // namespace storagesphere::storage
