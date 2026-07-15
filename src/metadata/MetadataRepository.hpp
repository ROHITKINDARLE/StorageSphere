/**
 * @file MetadataRepository.hpp
 * @brief Phase 3: JSON-persisted metadata repository.
 *
 * Extends the Phase 2 in-memory store with automatic load/save to:
 *   <metadata_dir>/files.json
 *   <metadata_dir>/blocks.json
 *
 * Every mutating operation saves immediately so the on-disk store is
 * always consistent with the in-memory state.
 *
 * Performance timings are logged via ILogger at DEBUG level.
 */

#pragma once

#include "metadata/IMetadataRepository.hpp"
#include "logging/ILogger.hpp"

#include <filesystem>
#include <mutex>
#include <unordered_map>

namespace storagesphere::metadata {

class MetadataRepository final : public IMetadataRepository {
public:
    MetadataRepository(storagesphere::logging::Logger logger,
                       std::filesystem::path           metadata_dir);

    // ── FileRecord CRUD ───────────────────────────────────────────────────
    [[nodiscard]] storagesphere::Result<void>           save_file(const FileRecord&) override;
    [[nodiscard]] storagesphere::Result<FileRecord>     find_file(const storagesphere::FileId&) const override;
    [[nodiscard]] storagesphere::Result<FileRecord>     find_file_by_path(const std::string&) const override;
    [[nodiscard]] storagesphere::Result<void>           update_file(const FileRecord&) override;
    [[nodiscard]] storagesphere::Result<void>           delete_file(const storagesphere::FileId&) override;
    [[nodiscard]] storagesphere::Result<std::vector<FileRecord>> list_files() const override;

    /// Phase 3: return all FileRecords with the given base filename (all versions).
    [[nodiscard]] std::vector<FileRecord>
    find_files_by_name(const std::string& name) const;

    // ── BlockRecord CRUD ──────────────────────────────────────────────────
    [[nodiscard]] storagesphere::Result<void>           save_block(const BlockRecord&) override;
    [[nodiscard]] storagesphere::Result<BlockRecord>    find_block(const storagesphere::BlockId&) const override;
    [[nodiscard]] storagesphere::Result<std::vector<BlockRecord>> find_blocks_for_file(const storagesphere::FileId&) const override;
    [[nodiscard]] storagesphere::Result<void>           update_block(const BlockRecord&) override;
    [[nodiscard]] storagesphere::Result<void>           delete_block(const storagesphere::BlockId&) override;

    /// Phase 3: total number of BlockRecords across all files.
    [[nodiscard]] std::size_t total_block_count() const;

    /// Phase 3: combined size in bytes of files.json + blocks.json on disk.
    [[nodiscard]] std::uint64_t metadata_size_bytes() const;

private:
    storagesphere::logging::Logger              logger_;
    std::filesystem::path                       metadata_dir_;
    mutable std::mutex                          mutex_;

    std::unordered_map<storagesphere::FileId,  FileRecord>  file_store_;
    std::unordered_map<storagesphere::BlockId, BlockRecord> block_store_;

    /// Deserialises files.json + blocks.json into the in-memory maps.
    /// Called once during construction. Logs METADATA LOADED + timing.
    void load();

    /// Serialises the in-memory maps to files.json + blocks.json.
    /// Called after every mutating operation. Logs METADATA SAVED + timing.
    void save() const;
};

[[nodiscard]] MetadataRepositoryPtr make_metadata_repository(
    storagesphere::logging::Logger logger,
    std::filesystem::path          metadata_dir = "metadata");

} // namespace storagesphere::metadata
