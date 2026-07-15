/**
 * @file StorageEngine.hpp
 * @brief Concrete StorageEngine — Phase 4 additions.
 *
 * Phase 4 extensions (concrete class only; IStorageEngine interface unchanged):
 *   replication_factor_ — injected RF (default=2); used by store_file().
 *   store_file()        — writes to RF nodes; logs PRIMARY STORED / REPLICA STORED.
 *   retrieve_file()     — tries primary first, falls back to replicas;
 *                         logs PRIMARY FAILED / SECONDARY USED.
 *   health_check()      — scans every block+replica, reads ReplicationStatus
 *                         from metadata, updates it, returns HealthReport.
 *   repair()            — finds under-replicated blocks, copies to new node,
 *                         updates BlockRecord.replication_status, returns RepairReport.
 *
 * Phase 3 extensions (unchanged):
 *   list_versions(), restore_version(), verify_all().
 */

#pragma once

#include "storage/IStorageEngine.hpp"
#include "storage/IChunkManager.hpp"
#include "metadata/IMetadataRepository.hpp"
#include "metadata/IFileMetadata.hpp"
#include "metadata/IBlockMetadata.hpp"
#include "metadata/MetadataRepository.hpp"   // concrete — for find_files_by_name
#include "core/IMasterNode.hpp"
#include "core/NodeRegistry.hpp"
#include "utils/IChecksumService.hpp"
#include "logging/ILogger.hpp"

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

namespace storagesphere::storage {

// ─────────────────────────────────────────────────────────────────────────────
// VerifyReport — result of verify_all() (Phase 3, unchanged)
// ─────────────────────────────────────────────────────────────────────────────

struct VerifyReport {
    std::uint32_t                files_checked  = 0;
    std::uint32_t                blocks_checked = 0;
    std::uint32_t                corrupted      = 0;
    std::vector<std::string>     corrupted_block_ids;
    std::chrono::milliseconds    elapsed{0};
};

// ─────────────────────────────────────────────────────────────────────────────
// HealthReport — result of health_check() (Phase 4)
// ─────────────────────────────────────────────────────────────────────────────

struct HealthReport {
    std::uint32_t              healthy_blocks{0};
    std::uint32_t              missing_blocks{0};
    std::uint32_t              corrupted_blocks{0};
    std::uint32_t              under_replicated_blocks{0};
    std::uint32_t              healthy_nodes{0};
    std::uint32_t              offline_nodes{0};
    std::string                overall_status{"HEALTHY"};  // "HEALTHY"|"DEGRADED"|"CRITICAL"
    std::chrono::milliseconds  elapsed{0};
};

// ─────────────────────────────────────────────────────────────────────────────
// RepairReport — result of repair() (Phase 4)
// ─────────────────────────────────────────────────────────────────────────────

struct RepairReport {
    std::uint32_t             blocks_scanned{0};
    std::uint32_t             blocks_repaired{0};
    std::uint32_t             replicas_created{0};
    std::chrono::milliseconds elapsed{0};
};

// ─────────────────────────────────────────────────────────────────────────────
// StorageEngine
// ─────────────────────────────────────────────────────────────────────────────

class StorageEngine final : public IStorageEngine {
public:
    StorageEngine(
        storagesphere::storage::ChunkManagerPtr              chunk_manager,
        storagesphere::metadata::MetadataRepositoryPtr       metadata_repo,
        storagesphere::core::MasterNodePtr                   master_node,
        storagesphere::core::NodeRegistryPtr                 node_registry,
        storagesphere::metadata::FileMetadataPtr             file_metadata,
        storagesphere::metadata::BlockMetadataPtr            block_metadata,
        storagesphere::utils::ChecksumServicePtr             checksum_svc,
        storagesphere::logging::Logger                       logger,
        storagesphere::Size                                  block_size_bytes,
        storagesphere::ReplicationFactor                     replication_factor = 2);

    // ── IStorageEngine interface ───────────────────────────────────────────
    [[nodiscard]] storagesphere::Result<storagesphere::FileId>
    store_file(const std::filesystem::path& source_path) override;

    [[nodiscard]] storagesphere::Result<void>
    retrieve_file(const storagesphere::FileId& file_id,
                  const std::filesystem::path& dest_path) override;

    [[nodiscard]] storagesphere::Result<void>
    delete_file(const storagesphere::FileId& file_id) override;

    [[nodiscard]] bool
    file_exists(const storagesphere::FileId& file_id) const noexcept override;

    [[nodiscard]] storagesphere::Result<FileInfo>
    file_info(const storagesphere::FileId& file_id) const override;

    [[nodiscard]] storagesphere::Result<std::vector<FileInfo>>
    list_files() const override;

    // ── Phase 3 concrete-class extensions (not on IStorageEngine) ─────────

    /// Returns all versions of a file, sorted by version number ascending.
    [[nodiscard]] storagesphere::Result<std::vector<FileInfo>>
    list_versions(const std::string& filename) const;

    /// Finds the given version of filename, then writes it to dest_path.
    /// Auto-generates dest_path as "<stem>_v<N>_restored<ext>" if not specified.
    [[nodiscard]] storagesphere::Result<std::filesystem::path>
    restore_version(const std::string& filename,
                    std::uint32_t      version,
                    std::filesystem::path dest_path = {});

    /// Re-reads every stored block, recomputes SHA-256, compares against stored
    /// checksum. Marks corrupted blocks in metadata. Returns a VerifyReport.
    [[nodiscard]] VerifyReport verify_all();

    // ── Phase 4 concrete-class extensions (not on IStorageEngine) ─────────

    /// Scans every block and replica: checks node liveness, chunk existence,
    /// and checksum. Updates BlockRecord.replication_status in metadata.
    /// Returns a HealthReport — overall_status is read from stored metadata.
    [[nodiscard]] HealthReport health_check();

    /// Finds under-replicated blocks and copies data to a healthy candidate node.
    /// Updates BlockRecord.replica_nodes and replication_status. Returns RepairReport.
    [[nodiscard]] RepairReport repair();

private:
    storagesphere::storage::ChunkManagerPtr              chunk_manager_;
    storagesphere::metadata::MetadataRepositoryPtr       metadata_repo_;
    storagesphere::core::MasterNodePtr                   master_node_;
    storagesphere::core::NodeRegistryPtr                 node_registry_;
    storagesphere::metadata::FileMetadataPtr             file_metadata_;
    storagesphere::metadata::BlockMetadataPtr            block_metadata_;
    storagesphere::utils::ChecksumServicePtr             checksum_svc_;
    storagesphere::logging::Logger                       logger_;
    storagesphere::Size                                  block_size_bytes_;
    storagesphere::ReplicationFactor                     replication_factor_;

    double last_primary_write_time_ms_ = 0.0;
    double last_replica_write_time_ms_ = 0.0;
    double last_total_replication_time_ms_ = 0.0;

    /// Resolves NodeId → StorageNodePtr via NodeRegistry.
    [[nodiscard]] storagesphere::core::StorageNodePtr
    resolve_node(const storagesphere::NodeId& node_id) const;

public:
    /// Casts metadata_repo_ to concrete MetadataRepository for Phase 3/4 helpers.
    [[nodiscard]] storagesphere::metadata::MetadataRepository*
    concrete_repo() const;

    [[nodiscard]] double get_last_primary_write_time_ms() const;
    [[nodiscard]] double get_last_replica_write_time_ms() const;
    [[nodiscard]] double get_last_total_replication_time_ms() const;
};

[[nodiscard]] StorageEnginePtr make_storage_engine(
    storagesphere::storage::ChunkManagerPtr              chunk_manager,
    storagesphere::metadata::MetadataRepositoryPtr       metadata_repo,
    storagesphere::core::MasterNodePtr                   master_node,
    storagesphere::core::NodeRegistryPtr                 node_registry,
    storagesphere::metadata::FileMetadataPtr             file_metadata,
    storagesphere::metadata::BlockMetadataPtr            block_metadata,
    storagesphere::utils::ChecksumServicePtr             checksum_svc,
    storagesphere::logging::Logger                       logger,
    storagesphere::Size                                  block_size_bytes,
    storagesphere::ReplicationFactor                     replication_factor = 2);

} // namespace storagesphere::storage
