/**
 * @file IMasterNode.hpp
 * @brief Contract for the master node (cluster orchestrator).
 *
 * The master node is the central authority in the StorageSphere cluster.
 * In HDFS terminology this maps to the NameNode.
 *
 * It maintains the cluster topology, delegates chunk placement decisions,
 * and coordinates replication. There is exactly one logical master per cluster.
 *
 * @namespace storagesphere::core
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"
#include "core/IStorageNode.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace storagesphere::core {

/**
 * @brief Placement decision returned by the master for a new chunk.
 *
 * Tells the client which nodes should receive the chunk and in which order
 * the replication pipeline should flow.
 */
struct ChunkPlacement {
    storagesphere::ChunkId          chunk_id;   ///< Newly assigned ChunkId.
    std::vector<storagesphere::NodeId> node_ids; ///< Ordered replica node list.
};

/**
 * @brief Abstract master node interface.
 *
 * Purpose:
 *   Serve as the single source of truth for cluster state and chunk placement.
 *
 * Responsibilities:
 *   - Maintain a registry of active storage nodes.
 *   - Assign ChunkIds and select replica nodes for new chunks.
 *   - Track which nodes hold which chunks.
 *   - Detect node failures via heartbeat timeouts.
 *   - Trigger re-replication when replicas fall below target count.
 *
 * Public methods:
 *   - register_node()     — add a storage node to the cluster.
 *   - deregister_node()   — remove a node (graceful or failure).
 *   - allocate_chunk()    — generate a ChunkId and select replica nodes.
 *   - report_chunk()      — node informs master it holds a chunk.
 *   - get_chunk_locations()— query which nodes hold a given chunk.
 *   - list_nodes()        — enumerate all known nodes with their status.
 *   - healthy_node_count()— count of nodes currently in Online status.
 *   - start() / stop()    — lifecycle management.
 *
 * Relationships:
 *   - Holds a collection of IStorageNode references (via NodeId registry).
 *   - Consulted by StorageEngine before every chunk write.
 *   - Injected with ILogger and IClusterCoordinator via constructor.
 *
 * Future responsibilities:
 *   - Phase 2: Re-replication engine when node count drops.
 *   - Phase 3: Load balancing — prefer nodes with most available space.
 *   - Phase 5: Leader election when running in HA master mode.
 */
class IMasterNode {
public:
    virtual ~IMasterNode() = default;

    IMasterNode(const IMasterNode&)            = delete;
    IMasterNode& operator=(const IMasterNode&) = delete;
    IMasterNode(IMasterNode&&)                 = default;
    IMasterNode& operator=(IMasterNode&&)      = default;

    // ── Node registry ─────────────────────────────────────────────────────

    /// Registers @p node with the cluster. Returns an error if the node
    /// ID is already registered.
    [[nodiscard]] virtual storagesphere::Result<void>
    register_node(StorageNodePtr node) = 0;

    /// Removes the node identified by @p node_id. If the node holds
    /// under-replicated chunks, they are flagged for re-replication.
    [[nodiscard]] virtual storagesphere::Result<void>
    deregister_node(const storagesphere::NodeId& node_id) = 0;

    // ── Chunk placement ───────────────────────────────────────────────────

    /// Selects @p replication_factor nodes for a new chunk and returns
    /// the placement decision (ChunkId + ordered node list).
    [[nodiscard]] virtual storagesphere::Result<ChunkPlacement>
    allocate_chunk(storagesphere::ReplicationFactor replication_factor) = 0;

    /// Called by a storage node to inform the master it stores @p chunk_id.
    [[nodiscard]] virtual storagesphere::Result<void>
    report_chunk(const storagesphere::NodeId&  node_id,
                 const storagesphere::ChunkId& chunk_id) = 0;

    /// Returns the list of node IDs that hold a replica of @p chunk_id.
    [[nodiscard]] virtual storagesphere::Result<std::vector<storagesphere::NodeId>>
    get_chunk_locations(const storagesphere::ChunkId& chunk_id) const = 0;

    // ── Observability ─────────────────────────────────────────────────────

    /// Returns the NodeInfo snapshot for every registered node.
    [[nodiscard]] virtual std::vector<NodeInfo> list_nodes() const = 0;

    /// Returns the count of nodes currently in NodeStatus::Online.
    [[nodiscard]] virtual std::uint32_t healthy_node_count() const noexcept = 0;

    // ── Lifecycle ─────────────────────────────────────────────────────────

    /// Initialises master-node state and begins accepting registrations.
    [[nodiscard]] virtual storagesphere::Result<void> start() = 0;

    /// Graceful shutdown — persists in-memory state and releases resources.
    virtual void stop() noexcept = 0;

protected:
    IMasterNode() = default;
};

using MasterNodePtr = std::shared_ptr<IMasterNode>;

} // namespace storagesphere::core
