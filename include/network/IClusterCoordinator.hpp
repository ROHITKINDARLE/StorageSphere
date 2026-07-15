/**
 * @file IClusterCoordinator.hpp
 * @brief Contract for simulated cluster coordination (renamed from INetworkManager).
 *
 * In StorageSphere Phase 1, all inter-node communication is simulated
 * in-process. IClusterCoordinator replaces INetworkManager to reflect that
 * the primary responsibility here is cluster topology management, not raw
 * network I/O.
 *
 * Phase 3+: Real gRPC/TCP transport will be injected beneath this interface.
 *
 * @namespace storagesphere::network
 */

#pragma once

#include "common/Types.hpp"
#include "common/Result.hpp"
#include "core/IStorageNode.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <vector>

namespace storagesphere::network {

/// Callback type invoked when a node heartbeat is received.
using HeartbeatCallback = std::function<void(const storagesphere::NodeId&,
                                             storagesphere::core::NodeStatus)>;

/// Callback type invoked when a node is detected as unreachable.
using NodeFailureCallback = std::function<void(const storagesphere::NodeId&)>;

/**
 * @brief Abstract cluster coordination interface.
 *
 * Purpose:
 *   Simulate inter-node communication and cluster topology management.
 *
 * Responsibilities:
 *   - Maintain a directory of known nodes (address + port).
 *   - Simulate heartbeat emission and reception.
 *   - Detect nodes that have exceeded the heartbeat timeout threshold.
 *   - Provide simulated RPC stubs for Phase 1 (no real network in Phase 1).
 *   - Invoke registered callbacks when node health events occur.
 *
 * Public methods:
 *   - register_node()        — add a node to the coordinator's registry.
 *   - unregister_node()      — remove a node from the registry.
 *   - send_heartbeat()       — simulate a heartbeat from a node.
 *   - check_timeouts()       — detect and report timed-out nodes.
 *   - discover_nodes()       — return all currently known nodes.
 *   - on_heartbeat()         — register a callback for heartbeat events.
 *   - on_node_failure()      — register a callback for failure events.
 *   - start() / stop()       — lifecycle management.
 *
 * Relationships:
 *   - Injected into MasterNode for node health monitoring.
 *   - Injected into IStorageNode for heartbeat emission.
 *   - Receives ILogger via constructor injection.
 *
 * Future responsibilities:
 *   - Phase 3: Replace simulated heartbeat with real UDP/TCP transport.
 *   - Phase 4: Gossip protocol for decentralised node discovery.
 */
class IClusterCoordinator {
public:
    virtual ~IClusterCoordinator() = default;

    IClusterCoordinator(const IClusterCoordinator&)            = delete;
    IClusterCoordinator& operator=(const IClusterCoordinator&) = delete;
    IClusterCoordinator(IClusterCoordinator&&)                 = default;
    IClusterCoordinator& operator=(IClusterCoordinator&&)      = default;

    // ── Node registry ─────────────────────────────────────────────────────

    /// Adds @p node_id (at @p address:@p port) to the coordinator's directory.
    [[nodiscard]] virtual storagesphere::Result<void>
    register_node(const storagesphere::NodeId&      node_id,
                  const storagesphere::HostAddress& address,
                  storagesphere::Port               port) = 0;

    /// Removes @p node_id from the coordinator's directory.
    [[nodiscard]] virtual storagesphere::Result<void>
    unregister_node(const storagesphere::NodeId& node_id) = 0;

    // ── Heartbeat ─────────────────────────────────────────────────────────

    /// Simulates receipt of a heartbeat from @p node_id with @p status.
    virtual void send_heartbeat(const storagesphere::NodeId&     node_id,
                                storagesphere::core::NodeStatus  status) = 0;

    /// Scans all registered nodes; invokes the failure callback for any
    /// that have not sent a heartbeat within the timeout threshold.
    virtual void check_timeouts() = 0;

    // ── Discovery ─────────────────────────────────────────────────────────

    /// Returns the NodeId list of all nodes known to the coordinator.
    [[nodiscard]] virtual std::vector<storagesphere::NodeId> discover_nodes() const = 0;

    // ── Callbacks ─────────────────────────────────────────────────────────

    /// Registers a callback to be invoked on each heartbeat receipt.
    virtual void on_heartbeat(HeartbeatCallback callback) = 0;

    /// Registers a callback to be invoked when a node times out.
    virtual void on_node_failure(NodeFailureCallback callback) = 0;

    // ── Lifecycle ─────────────────────────────────────────────────────────

    /// Starts the coordinator (begins timeout checking loop in Phase 2+).
    [[nodiscard]] virtual storagesphere::Result<void> start() = 0;

    /// Stops the coordinator gracefully.
    virtual void stop() noexcept = 0;

protected:
    IClusterCoordinator() = default;
};

using ClusterCoordinatorPtr = std::shared_ptr<IClusterCoordinator>;

} // namespace storagesphere::network
