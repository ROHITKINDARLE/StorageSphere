/**
 * @file ClusterCoordinator.hpp
 * @brief Simulated cluster coordinator skeleton (renamed from NetworkManager).
 */

#pragma once

#include "network/IClusterCoordinator.hpp"
#include "logging/ILogger.hpp"
#include "common/Constants.hpp"

#include <chrono>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace storagesphere::network {

/**
 * @brief In-process simulated cluster coordinator (Phase 1 skeleton).
 *
 * Tracks nodes in an in-memory registry and simulates heartbeat timeouts.
 * No real network I/O occurs in Phase 1.
 *
 * Constructor injection:
 *   - ILogger         : structured logger.
 *   - heartbeat_timeout_ms : override for the default timeout threshold.
 */
class ClusterCoordinator final : public IClusterCoordinator {
public:
    explicit ClusterCoordinator(
        storagesphere::logging::Logger logger,
        std::uint32_t heartbeat_timeout_ms =
            storagesphere::constants::DEFAULT_NODE_TIMEOUT_MS);

    [[nodiscard]] storagesphere::Result<void>
    register_node(const storagesphere::NodeId&      node_id,
                  const storagesphere::HostAddress& address,
                  storagesphere::Port               port) override;

    [[nodiscard]] storagesphere::Result<void>
    unregister_node(const storagesphere::NodeId& node_id) override;

    void send_heartbeat(const storagesphere::NodeId&    node_id,
                        storagesphere::core::NodeStatus status) override;

    void check_timeouts() override;

    [[nodiscard]] std::vector<storagesphere::NodeId> discover_nodes() const override;

    void on_heartbeat(HeartbeatCallback callback) override;
    void on_node_failure(NodeFailureCallback callback) override;

    [[nodiscard]] storagesphere::Result<void> start() override;
    void stop() noexcept override;

private:
    struct NodeEntry {
        storagesphere::HostAddress            address;
        storagesphere::Port                   port;
        storagesphere::core::NodeStatus       status;
        std::chrono::steady_clock::time_point last_heartbeat;
    };

    storagesphere::logging::Logger                              logger_;
    std::uint32_t                                               timeout_ms_;
    bool                                                        running_ = false;
    mutable std::mutex                                          mutex_;
    std::unordered_map<storagesphere::NodeId, NodeEntry>        registry_;
    std::vector<HeartbeatCallback>                              heartbeat_cbs_;
    std::vector<NodeFailureCallback>                            failure_cbs_;
};

[[nodiscard]] ClusterCoordinatorPtr make_cluster_coordinator(
    storagesphere::logging::Logger logger,
    std::uint32_t heartbeat_timeout_ms =
        storagesphere::constants::DEFAULT_NODE_TIMEOUT_MS);

} // namespace storagesphere::network
