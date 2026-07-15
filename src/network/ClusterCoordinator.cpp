/**
 * @file ClusterCoordinator.cpp
 * @brief Simulated cluster coordinator implementation.
 */

#include "network/ClusterCoordinator.hpp"

namespace storagesphere::network {

ClusterCoordinator::ClusterCoordinator(storagesphere::logging::Logger logger,
                                        std::uint32_t heartbeat_timeout_ms)
    : logger_(std::move(logger))
    , timeout_ms_(heartbeat_timeout_ms)
{}

storagesphere::Result<void> ClusterCoordinator::start() {
    running_ = true;
    logger_->info("[ClusterCoordinator] Started. Timeout threshold: "
                  + std::to_string(timeout_ms_) + "ms.");
    return storagesphere::Result<void>::Ok();
}

void ClusterCoordinator::stop() noexcept {
    running_ = false;
    logger_->info("[ClusterCoordinator] Stopped.");
}

storagesphere::Result<void>
ClusterCoordinator::register_node(const storagesphere::NodeId&      node_id,
                                   const storagesphere::HostAddress& address,
                                   storagesphere::Port               port) {
    std::lock_guard lock(mutex_);
    if (registry_.contains(node_id)) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::NodeAlreadyExists);
    }
    registry_.emplace(node_id, NodeEntry{
        .address        = address,
        .port           = port,
        .status         = storagesphere::core::NodeStatus::Online,
        .last_heartbeat = std::chrono::steady_clock::now(),
    });
    logger_->info("[ClusterCoordinator] Registered: " + node_id + " @ "
                  + address + ":" + std::to_string(port));
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void>
ClusterCoordinator::unregister_node(const storagesphere::NodeId& node_id) {
    std::lock_guard lock(mutex_);
    if (!registry_.erase(node_id)) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NodeNotFound);
    }
    logger_->warning("[ClusterCoordinator] Unregistered: " + node_id);
    return storagesphere::Result<void>::Ok();
}

void ClusterCoordinator::send_heartbeat(const storagesphere::NodeId&    node_id,
                                         storagesphere::core::NodeStatus status) {
    std::lock_guard lock(mutex_);
    auto it = registry_.find(node_id);
    if (it == registry_.end()) return;
    it->second.status         = status;
    it->second.last_heartbeat = std::chrono::steady_clock::now();
    logger_->trace("[ClusterCoordinator] Heartbeat: " + node_id);
    for (auto& cb : heartbeat_cbs_) cb(node_id, status);
}

void ClusterCoordinator::check_timeouts() {
    const auto now     = std::chrono::steady_clock::now();
    const auto timeout = std::chrono::milliseconds(timeout_ms_);
    std::lock_guard lock(mutex_);
    for (auto& [id, entry] : registry_) {
        if (now - entry.last_heartbeat > timeout) {
            if (entry.status != storagesphere::core::NodeStatus::Unreachable) {
                entry.status = storagesphere::core::NodeStatus::Unreachable;
                logger_->warning("[ClusterCoordinator] Node timed out: " + id);
                for (auto& cb : failure_cbs_) cb(id);
            }
        }
    }
}

std::vector<storagesphere::NodeId>
ClusterCoordinator::discover_nodes() const {
    std::lock_guard lock(mutex_);
    std::vector<storagesphere::NodeId> ids;
    ids.reserve(registry_.size());
    for (const auto& [id, _] : registry_) ids.push_back(id);
    return ids;
}

void ClusterCoordinator::on_heartbeat(HeartbeatCallback callback) {
    std::lock_guard lock(mutex_);
    heartbeat_cbs_.push_back(std::move(callback));
}

void ClusterCoordinator::on_node_failure(NodeFailureCallback callback) {
    std::lock_guard lock(mutex_);
    failure_cbs_.push_back(std::move(callback));
}

ClusterCoordinatorPtr make_cluster_coordinator(
    storagesphere::logging::Logger logger,
    std::uint32_t heartbeat_timeout_ms) {
    return std::make_shared<ClusterCoordinator>(
        std::move(logger), heartbeat_timeout_ms);
}

} // namespace storagesphere::network
