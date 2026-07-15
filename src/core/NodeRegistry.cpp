/**
 * @file NodeRegistry.cpp
 * @brief NodeRegistry — direct-access storage node lookup service.
 *
 * Provides O(1) NodeId → StorageNodePtr resolution for StorageEngine.
 * Maintains stable insertion order for deterministic list_nodes() output.
 */

#include "core/NodeRegistry.hpp"

namespace storagesphere::core {

NodeRegistry::NodeRegistry(storagesphere::logging::Logger logger)
    : logger_(std::move(logger))
{}

// ─────────────────────────────────────────────────────────────────────────────
// Registration
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
NodeRegistry::register_node(StorageNodePtr node) {
    if (!node) {
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::InvalidArgument);
    }
    const auto id = node->node_info().node_id;
    if (nodes_.contains(id)) {
        logger_->warning("[NodeRegistry] Node already registered: " + id);
        return storagesphere::Result<void>::Err(
            storagesphere::StorageError::NodeAlreadyExists);
    }
    nodes_.emplace(id, std::move(node));
    order_.push_back(id);
    logger_->debug("[NodeRegistry] Registered: " + id
                   + " (total=" + std::to_string(nodes_.size()) + ")");
    return storagesphere::Result<void>::Ok();
}

// ─────────────────────────────────────────────────────────────────────────────
// Lookup
// ─────────────────────────────────────────────────────────────────────────────

StorageNodePtr
NodeRegistry::find_node(const storagesphere::NodeId& node_id) const {
    auto it = nodes_.find(node_id);
    return (it != nodes_.end()) ? it->second : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Enumeration
// ─────────────────────────────────────────────────────────────────────────────

std::vector<StorageNodePtr>
NodeRegistry::list_nodes() const {
    std::vector<StorageNodePtr> result;
    result.reserve(order_.size());
    for (const auto& id : order_) {
        auto it = nodes_.find(id);
        if (it != nodes_.end()) result.push_back(it->second);
    }
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Capacity
// ─────────────────────────────────────────────────────────────────────────────

std::size_t NodeRegistry::size() const noexcept {
    return nodes_.size();
}

bool NodeRegistry::empty() const noexcept {
    return nodes_.empty();
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

NodeRegistryPtr make_node_registry(storagesphere::logging::Logger logger) {
    return std::make_shared<NodeRegistry>(std::move(logger));
}

} // namespace storagesphere::core
