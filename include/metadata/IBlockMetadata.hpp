/**
 * @file IBlockMetadata.hpp
 * @brief Contract for block (chunk) location and integrity metadata.
 *
 * Block metadata tracks WHERE each chunk of a file lives in the cluster
 * and verifies its integrity via checksum. It is the physical mapping layer
 * between logical files (IFileMetadata) and storage nodes (IStorageNode).
 *
 * @namespace storagesphere::metadata
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace storagesphere::metadata {

/**
 * @brief Phase 4: Typed replication health status for a block.
 *
 * Written by health_check() and repair(). Health reports read this stored
 * value directly — no recalculation needed at display time.
 *
 * State transitions:
 *   upload         → HEALTHY
 *   health_check() → HEALTHY | UNDER_REPLICATED | UNAVAILABLE
 *   repair start   → REPAIRING
 *   repair done    → HEALTHY
 */
enum class ReplicationStatus : std::uint8_t {
    HEALTHY          = 0,  ///< All replicas present and checksums valid.
    UNDER_REPLICATED = 1,  ///< Fewer live replicas than replication_factor.
    UNAVAILABLE      = 2,  ///< No readable replica exists.
    REPAIRING        = 3,  ///< Repair is in progress for this block.
};

/// Returns a human-readable label for a ReplicationStatus value.
[[nodiscard]] inline std::string_view to_string(ReplicationStatus s) noexcept {
    switch (s) {
        case ReplicationStatus::HEALTHY:          return "HEALTHY";
        case ReplicationStatus::UNDER_REPLICATED: return "UNDER_REPLICATED";
        case ReplicationStatus::UNAVAILABLE:      return "UNAVAILABLE";
        case ReplicationStatus::REPAIRING:        return "REPAIRING";
    }
    return "UNKNOWN";
}

/// Parses a string produced by to_string() back into a ReplicationStatus.
[[nodiscard]] inline ReplicationStatus parse_replication_status(std::string_view s) noexcept {
    if (s == "UNDER_REPLICATED") return ReplicationStatus::UNDER_REPLICATED;
    if (s == "UNAVAILABLE")      return ReplicationStatus::UNAVAILABLE;
    if (s == "REPAIRING")        return ReplicationStatus::REPAIRING;
    return ReplicationStatus::HEALTHY;  // default / "HEALTHY"
}

/**
 * @brief Record describing one block (chunk) of a stored file.
 *
 * Analogous to an HDFS block report entry or a Ceph object map entry.
 * A file is composed of an ordered sequence of BlockRecords.
 *
 * Phase 4 additions (all have defaults — backwards-compatible with Phase 3 JSON):
 *   primary_node       — node ID that holds the authoritative copy.
 *   replication_factor — target replica count for this block.
 *   replication_status — typed health status, written by health_check/repair.
 *   last_verified      — timestamp of the last health_check pass.
 *   repair_count       — cumulative number of repair operations applied.
 */
struct BlockRecord {
    // ── Phase 1–3 fields (unchanged) ─────────────────────────────────────
    storagesphere::BlockId   block_id;      ///< Unique block identifier.
    storagesphere::FileId    file_id;       ///< Parent file this block belongs to.
    storagesphere::ChunkId   chunk_id;      ///< The physical chunk storing this block's data.
    std::uint32_t            block_index;   ///< Zero-based position in the file's block sequence.
    storagesphere::Offset    offset;        ///< Byte offset within the original file.
    storagesphere::Size      size_bytes;    ///< Size of this block's data in bytes.
    storagesphere::Checksum  checksum;      ///< SHA-256 of the raw block data.
    std::vector<storagesphere::NodeId> replica_nodes; ///< Nodes holding replicas (ordered; [0]=primary).
    bool                     is_corrupted{false}; ///< Set true if a checksum mismatch was detected.

    // ── Phase 4 additions ─────────────────────────────────────────────────
    std::string              primary_node;                                    ///< Primary replica node ID.
    std::uint8_t             replication_factor{1};                           ///< Target replica count.
    ReplicationStatus        replication_status{ReplicationStatus::HEALTHY};  ///< Typed health status.
    storagesphere::Timestamp last_verified{};                                 ///< Last health_check timestamp.
    std::uint32_t            repair_count{0};                                 ///< Cumulative repair count.
};

/**
 * @brief Interface for constructing and querying BlockRecord values.
 *
 * Purpose:
 *   Model block/chunk location data, separate from its persistence.
 *
 * Responsibilities:
 *   - Build a BlockRecord from raw chunk placement data.
 *   - Validate block record integrity.
 *   - Compute the expected block count for a given file size.
 *
 * Public methods:
 *   - build()             — validate and construct a BlockRecord.
 *   - validate()          — check a record for consistency.
 *   - expected_block_count()— calculate how many blocks a file produces.
 *
 * Relationships:
 *   - Created by StorageEngine after each chunk write.
 *   - Persisted via IMetadataRepository.
 *   - Replica node list populated from IMasterNode::allocate_chunk().
 *   - Checksum field computed by IChecksumService.
 *
 * Future responsibilities:
 *   - Phase 3: Mark corrupted blocks for scrubbing jobs.
 *   - Phase 4: Track compression ratio per block for analytics.
 */
class IBlockMetadata {
public:
    virtual ~IBlockMetadata() = default;

    IBlockMetadata(const IBlockMetadata&)            = delete;
    IBlockMetadata& operator=(const IBlockMetadata&) = delete;
    IBlockMetadata(IBlockMetadata&&)                 = default;
    IBlockMetadata& operator=(IBlockMetadata&&)      = default;

    /**
     * @brief Constructs a validated BlockRecord.
     *
     * @param file_id       Parent file ID.
     * @param chunk_id      Physical chunk identifier.
     * @param block_index   Zero-based block position in the file.
     * @param offset        Byte offset within the original file.
     * @param size_bytes    Block data size in bytes.
     * @param checksum      Pre-computed checksum of raw block data.
     * @param replica_nodes Ordered list of nodes holding replicas.
     */
    [[nodiscard]] virtual storagesphere::Result<BlockRecord>
    build(const storagesphere::FileId&   file_id,
          const storagesphere::ChunkId&  chunk_id,
          std::uint32_t                  block_index,
          storagesphere::Offset          offset,
          storagesphere::Size            size_bytes,
          const storagesphere::Checksum& checksum,
          std::vector<storagesphere::NodeId> replica_nodes) const = 0;

    /// Validates all fields of @p record for internal consistency.
    [[nodiscard]] virtual storagesphere::Result<void>
    validate(const BlockRecord& record) const = 0;

    /// Calculates the number of blocks required for a file of @p file_size_bytes
    /// given a chunk size of @p chunk_size_bytes.
    [[nodiscard]] virtual std::uint32_t
    expected_block_count(storagesphere::Size file_size_bytes,
                         storagesphere::Size chunk_size_bytes) const noexcept = 0;

protected:
    IBlockMetadata() = default;
};

using BlockMetadataPtr = std::shared_ptr<IBlockMetadata>;

} // namespace storagesphere::metadata
