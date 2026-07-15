/**
 * @file MasterNode.cpp
 * @brief MasterNode — Phase 4 implementation.
 *
 * Phase 4 changes vs Phase 2/3:
 *   allocate_chunk() — filters node_order_ to ONLINE-only nodes before
 *                       round-robin selection. Returns InsufficientNodes if
 *                       fewer online nodes than replication_factor.
 *   set_node_state()  — transitions a node via concrete StorageNode::set_state().
 *   get_node_state()  — reads current state from concrete StorageNode.
 *   online_node_count()— counts StorageNodeState::ONLINE nodes for startup
 *                         validation (RF ≤ online_node_count).
 */

#include "core/MasterNode.hpp"
#include "core/StorageNode.hpp"   // concrete — for set_state/get_state

#include <algorithm>
#include <format>

namespace storagesphere::core {

MasterNode::MasterNode(storagesphere::logging::Logger logger)
    : logger_(std::move(logger)) {}

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void> MasterNode::start() {
    std::lock_guard lock(mutex_);
    running_ = true;
    logger_->info("[MasterNode] Started. Awaiting node registrations.");
    return storagesphere::Result<void>::Ok();
}

void MasterNode::stop() noexcept {
    std::lock_guard lock(mutex_);
    running_ = false;
    logger_->info("[MasterNode] Stopped. Registered nodes: "
                  + std::to_string(nodes_.size()));
}

// ─────────────────────────────────────────────────────────────────────────────
// Node registry
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
MasterNode::register_node(StorageNodePtr node) {
    if (!node) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::InvalidArgument);
    }
    const auto info = node->node_info();
    std::lock_guard lock(mutex_);
    if (nodes_.contains(info.node_id)) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NodeAlreadyExists);
    }
    nodes_.emplace(info.node_id, std::move(node));
    node_order_.push_back(info.node_id);   // maintain stable insertion order
    logger_->info("[MasterNode] Registered node: " + info.node_id);
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<void>
MasterNode::deregister_node(const storagesphere::NodeId& node_id) {
    std::lock_guard lock(mutex_);
    if (!nodes_.contains(node_id)) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NodeNotFound);
    }
    nodes_.erase(node_id);
    std::erase(node_order_, node_id);     // C++20: std::erase for vectors
    // Wrap cursor to avoid out-of-bounds after removal
    if (!node_order_.empty()) {
        rr_index_ %= node_order_.size();
    }
    logger_->warning("[MasterNode] Deregistered node: " + node_id);
    return storagesphere::Result<void>::Ok();
}

// ─────────────────────────────────────────────────────────────────────────────
// Chunk placement — stateful round-robin
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<ChunkPlacement>
MasterNode::allocate_chunk(storagesphere::ReplicationFactor replication_factor) {
    std::lock_guard lock(mutex_);
    if (node_order_.empty()) {
        return storagesphere::Result<ChunkPlacement>::Err(
            storagesphere::StorageError::InsufficientNodes);
    }

    // Phase 4: collect only online nodes (skip offline/failed/recovering)
    std::vector<storagesphere::NodeId> online_nodes;
    online_nodes.reserve(node_order_.size());
    for (const auto& nid : node_order_) {
        auto it = nodes_.find(nid);
        if (it != nodes_.end() && it->second->node_info().status == NodeStatus::Online) {
            online_nodes.push_back(nid);
        }
    }

    if (online_nodes.size() < static_cast<std::size_t>(replication_factor)) {
        return storagesphere::Result<ChunkPlacement>::Err(
            storagesphere::StorageError::InsufficientNodes);
    }

    // Round-robin over online-only list
    std::vector<storagesphere::NodeId> selected;
    selected.reserve(replication_factor);
    for (std::uint8_t i = 0; i < replication_factor; ++i) {
        const std::size_t idx = (rr_index_ + i) % online_nodes.size();
        selected.push_back(online_nodes[idx]);
    }
    rr_index_ = (rr_index_ + 1) % online_nodes.size();

    const auto chunk_id = std::format("block_{:06d}", ++next_chunk_seq_);
    logger_->debug("[MasterNode] Allocated chunk: " + chunk_id
                   + " -> primary: " + selected.front()
                   + (selected.size() > 1 ? " replica: " + selected[1] : ""));

    return storagesphere::Result<ChunkPlacement>::Ok(
        ChunkPlacement{.chunk_id = chunk_id, .node_ids = std::move(selected)});
}

storagesphere::Result<void>
MasterNode::report_chunk(const storagesphere::NodeId&  node_id,
                          const storagesphere::ChunkId& chunk_id) {
    std::lock_guard lock(mutex_);
    auto& vec = chunk_map_[chunk_id];
    if (std::find(vec.begin(), vec.end(), node_id) == vec.end()) {
        vec.push_back(node_id);
    }

    if (chunk_id.starts_with("block_")) {
        try {
            std::uint64_t seq = std::stoull(chunk_id.substr(6));
            if (seq > next_chunk_seq_) {
                next_chunk_seq_ = seq;
            }
        } catch (...) {
            // ignore parse failure
        }
    }

    logger_->debug("[MasterNode] Chunk " + chunk_id + " reported by node " + node_id);
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<std::vector<storagesphere::NodeId>>
MasterNode::get_chunk_locations(const storagesphere::ChunkId& chunk_id) const {
    std::lock_guard lock(mutex_);
    auto it = chunk_map_.find(chunk_id);
    if (it == chunk_map_.end()) {
        return storagesphere::Result<std::vector<storagesphere::NodeId>>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }
    return storagesphere::Result<std::vector<storagesphere::NodeId>>::Ok(it->second);
}

// ─────────────────────────────────────────────────────────────────────────────
// Observability
// ─────────────────────────────────────────────────────────────────────────────

std::vector<NodeInfo> MasterNode::list_nodes() const {
    std::lock_guard lock(mutex_);
    std::vector<NodeInfo> result;
    result.reserve(nodes_.size());
    // Return in stable registration order for consistent CLI output
    for (const auto& id : node_order_) {
        auto it = nodes_.find(id);
        if (it != nodes_.end()) {
            result.push_back(it->second->node_info());
        }
    }
    return result;
}

std::uint32_t MasterNode::healthy_node_count() const noexcept {
    std::lock_guard lock(mutex_);
    return static_cast<std::uint32_t>(
        std::ranges::count_if(nodes_, [](const auto& kv) {
            return kv.second->node_info().status == NodeStatus::Online;
        }));
}

StorageNodePtr MasterNode::get_node(const storagesphere::NodeId& node_id) const {
    std::lock_guard lock(mutex_);
    auto it = nodes_.find(node_id);
    return (it != nodes_.end()) ? it->second : nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 4: Node state management (concrete-only)
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
MasterNode::set_node_state(const storagesphere::NodeId& node_id,
                            storagesphere::StorageNodeState state) {
    std::lock_guard lock(mutex_);
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NodeNotFound);
    }
    auto* concrete = dynamic_cast<StorageNode*>(it->second.get());
    if (!concrete) {
        return storagesphere::Result<void>::Err(storagesphere::StorageError::NotImplemented);
    }
    concrete->set_state(state);
    return storagesphere::Result<void>::Ok();
}

storagesphere::StorageNodeState
MasterNode::get_node_state(const storagesphere::NodeId& node_id) const {
    std::lock_guard lock(mutex_);
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return storagesphere::StorageNodeState::FAILED;
    }
    auto* concrete = dynamic_cast<StorageNode*>(it->second.get());
    return concrete ? concrete->get_state() : storagesphere::StorageNodeState::FAILED;
}

std::uint32_t MasterNode::online_node_count() const noexcept {
    std::lock_guard lock(mutex_);
    std::uint32_t count = 0;
    for (const auto& [id, node] : nodes_) {
        auto* concrete = dynamic_cast<StorageNode*>(node.get());
        if (concrete && concrete->get_state() == storagesphere::StorageNodeState::ONLINE) {
            ++count;
        }
    }
    return count;
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

MasterNodePtr make_master_node(storagesphere::logging::Logger logger) {
    return std::make_shared<MasterNode>(std::move(logger));
}

} // namespace storagesphere::core
