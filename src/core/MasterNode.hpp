/**
 * @file MasterNode.hpp
 * @brief MasterNode — Phase 4: online-aware allocation + node state management.
 *
 * Phase 4 additions (concrete-only, not on IMasterNode interface):
 *   set_node_state()   — transitions a node to ONLINE/OFFLINE/etc.
 *   get_node_state()   — returns the current StorageNodeState of a node.
 *   online_node_count()— counts nodes in ONLINE state (used by startup validation).
 *
 * allocate_chunk() is updated to skip offline/degraded nodes so new writes
 * only land on nodes that are currently accepting I/O.
 */

#pragma once

#include "core/IMasterNode.hpp"
#include "common/Types.hpp"
#include "logging/ILogger.hpp"

#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace storagesphere::core {

/**
 * @brief In-memory master node — Phase 2 implementation.
 *
 * Implements stateful round-robin chunk allocation, real chunk-location
 * tracking, and exposes get_node() for StorageEngine direct I/O.
 *
 * Constructor injection:
 *   - ILogger : structured logger.
 */
class MasterNode final : public IMasterNode {
public:
    explicit MasterNode(storagesphere::logging::Logger logger);

    [[nodiscard]] storagesphere::Result<void>
    register_node(StorageNodePtr node) override;

    [[nodiscard]] storagesphere::Result<void>
    deregister_node(const storagesphere::NodeId& node_id) override;

    [[nodiscard]] storagesphere::Result<ChunkPlacement>
    allocate_chunk(storagesphere::ReplicationFactor replication_factor) override;

    [[nodiscard]] storagesphere::Result<void>
    report_chunk(const storagesphere::NodeId&  node_id,
                 const storagesphere::ChunkId& chunk_id) override;

    [[nodiscard]] storagesphere::Result<std::vector<storagesphere::NodeId>>
    get_chunk_locations(const storagesphere::ChunkId& chunk_id) const override;

    [[nodiscard]] std::vector<NodeInfo> list_nodes() const override;
    [[nodiscard]] std::uint32_t         healthy_node_count() const noexcept override;

    [[nodiscard]] storagesphere::Result<void> start() override;
    void stop() noexcept override;

    /// Returns the StorageNodePtr for @p node_id, or nullptr if not found.
    /// Concrete-only method (not on IMasterNode interface) — used by
    /// StorageEngine to obtain direct I/O access to the selected node.
    [[nodiscard]] StorageNodePtr
    get_node(const storagesphere::NodeId& node_id) const;

    // ── Phase 4: concrete-only management methods ───────────────────────

    /// Transitions @p node_id to @p state via the concrete StorageNode.
    /// Returns NodeNotFound if the node is not registered.
    [[nodiscard]] storagesphere::Result<void>
    set_node_state(const storagesphere::NodeId& node_id,
                   storagesphere::StorageNodeState state);

    /// Returns the current StorageNodeState of @p node_id.
    [[nodiscard]] storagesphere::StorageNodeState
    get_node_state(const storagesphere::NodeId& node_id) const;

    /// Returns the count of nodes currently in StorageNodeState::ONLINE.
    /// Used by main.cpp for startup validation (RF ≤ online_node_count).
    [[nodiscard]] std::uint32_t online_node_count() const noexcept;

private:
    storagesphere::logging::Logger logger_;
    bool running_ = false;
    mutable std::mutex mutex_;

    std::unordered_map<storagesphere::NodeId, StorageNodePtr>              nodes_;
    std::vector<storagesphere::NodeId>                                     node_order_; ///< Stable insertion-order for round-robin.
    std::size_t                                                            rr_index_ = 0; ///< Next round-robin cursor.
    std::unordered_map<storagesphere::ChunkId,
                       std::vector<storagesphere::NodeId>>                 chunk_map_;

    std::uint64_t next_chunk_seq_ = 0; ///< Monotonic counter for chunk ID generation.
};

[[nodiscard]] MasterNodePtr make_master_node(storagesphere::logging::Logger logger);

} // namespace storagesphere::core
