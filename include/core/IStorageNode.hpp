/**
 * @file IStorageNode.hpp
 * @brief Contract for a storage node in the StorageSphere cluster.
 *
 * A storage node is responsible for persisting and serving chunk data.
 * In production (HDFS terminology) this maps to a DataNode.
 *
 * The master (coordinator) interacts with storage nodes exclusively
 * through this interface, enabling future remote implementations.
 *
 * @namespace storagesphere::core
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace storagesphere::core {

/// Describes the operational status of a storage node.
enum class NodeStatus {
    Online,       ///< Node is healthy and accepting I/O.
    Offline,      ///< Node is intentionally shut down.
    Unreachable,  ///< Node failed to respond to heartbeat.
    Degraded,     ///< Node is online but reporting errors (e.g., disk full).
};

/// Returns a string label for a NodeStatus value.
[[nodiscard]] std::string to_string(NodeStatus status);

/**
 * @brief Snapshot of a storage node's operational metrics.
 *
 * Transmitted as part of each heartbeat to the cluster coordinator.
 */
struct NodeInfo {
    storagesphere::NodeId    node_id;        ///< Unique node identifier.
    storagesphere::HostAddress address;      ///< IP or hostname.
    storagesphere::Port      port;           ///< Data transfer port.
    NodeStatus               status;         ///< Current operational status.
    storagesphere::Size      total_bytes;    ///< Total disk capacity.
    storagesphere::Size      used_bytes;     ///< Bytes currently used.
    storagesphere::Size      available_bytes;///< Bytes available for new chunks.
    std::uint32_t            chunk_count;    ///< Number of chunks stored.
};

/**
 * @brief Abstract storage node interface.
 *
 * Purpose:
 *   Define the contract for persisting and retrieving data chunks on a node.
 *
 * Responsibilities:
 *   - Store raw chunk bytes identified by a ChunkId.
 *   - Retrieve chunk bytes by ChunkId.
 *   - Delete chunks by ChunkId.
 *   - Report node health and capacity information.
 *   - Participate in heartbeat protocol with the cluster coordinator.
 *
 * Public methods:
 *   - store_chunk()   — persist raw bytes and associate with a ChunkId.
 *   - retrieve_chunk()— return bytes for a given ChunkId.
 *   - delete_chunk()  — remove a chunk from local storage.
 *   - chunk_exists()  — fast existence check (no data transfer).
 *   - node_info()     — return current NodeInfo snapshot.
 *   - start()         — initialise and register with the coordinator.
 *   - stop()          — graceful shutdown; flush pending writes.
 *
 * Relationships:
 *   - Managed by IMasterNode which holds a registry of IStorageNode instances.
 *   - Receives an ILogger via constructor injection.
 *
 * Future responsibilities:
 *   - Phase 2: Heartbeat emission via IClusterCoordinator.
 *   - Phase 3: Chunk replication push to peer nodes.
 *   - Phase 4: Node failure simulation and self-healing.
 */
class IStorageNode {
public:
    virtual ~IStorageNode() = default;

    IStorageNode(const IStorageNode&)            = delete;
    IStorageNode& operator=(const IStorageNode&) = delete;
    IStorageNode(IStorageNode&&)                 = default;
    IStorageNode& operator=(IStorageNode&&)      = default;

    // ── I/O ───────────────────────────────────────────────────────────────

    /// Persists @p data on this node and associates it with @p chunk_id.
    [[nodiscard]] virtual storagesphere::Result<void>
    store_chunk(const storagesphere::ChunkId& chunk_id,
                std::span<const std::byte> data) = 0;

    /// Reads the chunk identified by @p chunk_id from local storage.
    [[nodiscard]] virtual storagesphere::Result<std::vector<std::byte>>
    retrieve_chunk(const storagesphere::ChunkId& chunk_id) const = 0;

    /// Removes the chunk identified by @p chunk_id from local storage.
    [[nodiscard]] virtual storagesphere::Result<void>
    delete_chunk(const storagesphere::ChunkId& chunk_id) = 0;

    /// Returns true if @p chunk_id exists on this node (no data transfer).
    [[nodiscard]] virtual bool
    chunk_exists(const storagesphere::ChunkId& chunk_id) const noexcept = 0;

    // ── Health / Lifecycle ────────────────────────────────────────────────

    /// Returns the current operational snapshot of this node.
    [[nodiscard]] virtual NodeInfo node_info() const = 0;

    /// Initialises the node and registers it with the cluster coordinator.
    [[nodiscard]] virtual storagesphere::Result<void> start() = 0;

    /// Performs a graceful shutdown, flushing any pending writes.
    virtual void stop() noexcept = 0;

protected:
    IStorageNode() = default;
};

using StorageNodePtr = std::shared_ptr<IStorageNode>;

} // namespace storagesphere::core
