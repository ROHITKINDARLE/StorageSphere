/**
 * @file StorageNode.cpp
 * @brief StorageNode — Phase 4: state machine + I/O gating.
 *
 * Phase 4 changes:
 *   - All I/O operations (store/retrieve/delete/exists) are gated behind
 *     state_ == ONLINE. Any other state returns NodeUnreachable / false.
 *   - set_state() transitions the state machine and logs NODE FAILED /
 *     NODE RECOVERED.
 *   - node_info() maps StorageNodeState → NodeStatus for display.
 */

#include "core/StorageNode.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace storagesphere::core {

StorageNode::StorageNode(storagesphere::NodeId   node_id,
                          std::filesystem::path  root_dir,
                          storagesphere::Port    port,
                          storagesphere::logging::Logger logger)
    : node_id_(std::move(node_id))
    , root_dir_(std::move(root_dir))
    , port_(port)
    , logger_(std::move(logger))
{}

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
StorageNode::start() {
    logger_->info("[StorageNode:" + node_id_ + "] Starting.");
    std::error_code ec;
    std::filesystem::create_directories(root_dir_, ec);
    if (ec) {
        logger_->error("[StorageNode:" + node_id_ + "] Cannot create root dir: " + ec.message());
        return storagesphere::Result<void>::Err(storagesphere::StorageError::IOError);
    }
    running_ = true;
    state_   = storagesphere::StorageNodeState::ONLINE;
    logger_->info("[StorageNode:" + node_id_ + "] Online at port " + std::to_string(port_)
                  + " | root: " + root_dir_.string());
    return storagesphere::Result<void>::Ok();
}

void StorageNode::stop() noexcept {
    running_ = false;
    logger_->info("[StorageNode:" + node_id_ + "] Stopped.");
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 4: State management (concrete-only)
// ─────────────────────────────────────────────────────────────────────────────

void StorageNode::set_state(storagesphere::StorageNodeState new_state) noexcept {
    std::lock_guard lock(mutex_);
    const auto old_state = state_;
    state_ = new_state;

    if (new_state == storagesphere::StorageNodeState::ONLINE &&
        old_state != storagesphere::StorageNodeState::ONLINE) {
        logger_->info("[StorageNode:" + node_id_ + "] NODE RECOVERED: " + node_id_);
    } else if (new_state != storagesphere::StorageNodeState::ONLINE &&
               old_state == storagesphere::StorageNodeState::ONLINE) {
        logger_->warning("[StorageNode:" + node_id_ + "] NODE FAILED: " + node_id_);
    }
}

storagesphere::StorageNodeState StorageNode::get_state() const noexcept {
    std::lock_guard lock(mutex_);
    return state_;
}

// ─────────────────────────────────────────────────────────────────────────────
// Chunk I/O — gated behind ONLINE check
// ─────────────────────────────────────────────────────────────────────────────

storagesphere::Result<void>
StorageNode::store_chunk(const storagesphere::ChunkId& chunk_id,
                          std::span<const std::byte> data) {
    {
        std::lock_guard lock(mutex_);
        if (state_ != storagesphere::StorageNodeState::ONLINE) {
            logger_->warning("[StorageNode:" + node_id_ + "] store_chunk refused (node not ONLINE): "
                             + chunk_id);
            return storagesphere::Result<void>::Err(storagesphere::StorageError::NodeUnreachable);
        }
    }

    const auto path = chunk_path(chunk_id);
    logger_->debug("[StorageNode:" + node_id_ + "] BLOCK WRITTEN: " + chunk_id
                   + " (" + std::to_string(data.size()) + " bytes) -> " + path.string());

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        logger_->error("[StorageNode:" + node_id_ + "] ERROR: Cannot open for write: " + path.string());
        return storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
    }
    ofs.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!ofs) {
        logger_->error("[StorageNode:" + node_id_ + "] ERROR: Write failed: " + path.string());
        return storagesphere::Result<void>::Err(storagesphere::StorageError::WriteError);
    }
    return storagesphere::Result<void>::Ok();
}

storagesphere::Result<std::vector<std::byte>>
StorageNode::retrieve_chunk(const storagesphere::ChunkId& chunk_id) const {
    {
        std::lock_guard lock(mutex_);
        if (state_ != storagesphere::StorageNodeState::ONLINE) {
            logger_->warning("[StorageNode:" + node_id_ + "] retrieve_chunk refused (node not ONLINE): "
                             + chunk_id);
            return storagesphere::Result<std::vector<std::byte>>::Err(
                storagesphere::StorageError::NodeUnreachable);
        }
    }

    const auto path = chunk_path(chunk_id);
    if (!std::filesystem::exists(path)) {
        logger_->error("[StorageNode:" + node_id_ + "] ERROR: Chunk not found: " + chunk_id);
        return storagesphere::Result<std::vector<std::byte>>::Err(
            storagesphere::StorageError::ChunkNotFound);
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        logger_->error("[StorageNode:" + node_id_ + "] ERROR: Cannot open for read: " + path.string());
        return storagesphere::Result<std::vector<std::byte>>::Err(
            storagesphere::StorageError::ReadError);
    }

    const std::string char_buf(
        (std::istreambuf_iterator<char>(ifs)),
        std::istreambuf_iterator<char>());

    std::vector<std::byte> data;
    data.reserve(char_buf.size());
    for (const char c : char_buf) {
        data.push_back(static_cast<std::byte>(c));
    }

    logger_->debug("[StorageNode:" + node_id_ + "] BLOCK READ: " + chunk_id
                   + " (" + std::to_string(data.size()) + " bytes)");
    return storagesphere::Result<std::vector<std::byte>>::Ok(std::move(data));
}

storagesphere::Result<void>
StorageNode::delete_chunk(const storagesphere::ChunkId& chunk_id) {
    {
        std::lock_guard lock(mutex_);
        if (state_ != storagesphere::StorageNodeState::ONLINE) {
            logger_->warning("[StorageNode:" + node_id_ + "] delete_chunk refused (node not ONLINE): "
                             + chunk_id);
            return storagesphere::Result<void>::Err(storagesphere::StorageError::NodeUnreachable);
        }
    }

    const auto path = chunk_path(chunk_id);
    std::error_code ec;
    if (!std::filesystem::remove(path, ec)) {
        logger_->error("[StorageNode:" + node_id_ + "] ERROR: Delete failed: " + chunk_id);
        return storagesphere::Result<void>::Err(storagesphere::StorageError::ChunkNotFound);
    }
    logger_->debug("[StorageNode:" + node_id_ + "] BLOCK DELETED: " + chunk_id);
    return storagesphere::Result<void>::Ok();
}

bool StorageNode::chunk_exists(const storagesphere::ChunkId& chunk_id) const noexcept {
    std::lock_guard lock(mutex_);
    if (state_ != storagesphere::StorageNodeState::ONLINE) return false;
    return std::filesystem::exists(chunk_path(chunk_id));
}

// ─────────────────────────────────────────────────────────────────────────────
// Health — node_info() maps StorageNodeState → NodeStatus
// ─────────────────────────────────────────────────────────────────────────────

NodeInfo StorageNode::node_info() const {
    std::lock_guard lock(mutex_);
    std::error_code ec;
    const auto space = std::filesystem::space(root_dir_, ec);

    std::uint32_t chunk_count = 0;
    if (std::filesystem::exists(root_dir_)) {
        for (const auto& entry : std::filesystem::directory_iterator(root_dir_, ec)) {
            if (entry.path().extension() == ".chunk") ++chunk_count;
        }
    }

    // Map StorageNodeState → NodeStatus
    NodeStatus status = NodeStatus::Online;
    switch (state_) {
        case storagesphere::StorageNodeState::ONLINE:
            status = NodeStatus::Online; break;
        case storagesphere::StorageNodeState::OFFLINE:
            status = NodeStatus::Offline; break;
        case storagesphere::StorageNodeState::RECOVERING:
        case storagesphere::StorageNodeState::FAILED:
            status = NodeStatus::Unreachable; break;
        case storagesphere::StorageNodeState::SYNCING:
            status = NodeStatus::Degraded; break;
    }

    return NodeInfo{
        .node_id         = node_id_,
        .address         = "127.0.0.1",
        .port            = port_,
        .status          = status,
        .total_bytes     = ec ? 0ULL : space.capacity,
        .used_bytes      = ec ? 0ULL : (space.capacity - space.free),
        .available_bytes = ec ? 0ULL : space.available,
        .chunk_count     = chunk_count,
    };
}

// ─────────────────────────────────────────────────────────────────────────────
// Private helpers
// ─────────────────────────────────────────────────────────────────────────────

std::filesystem::path
StorageNode::chunk_path(const storagesphere::ChunkId& chunk_id) const {
    return root_dir_ / (chunk_id + ".chunk");
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

StorageNodePtr make_storage_node(storagesphere::NodeId          node_id,
                                  std::filesystem::path          root_dir,
                                  storagesphere::Port            port,
                                  storagesphere::logging::Logger logger) {
    return std::make_shared<StorageNode>(
        std::move(node_id), std::move(root_dir), port, std::move(logger));
}

} // namespace storagesphere::core
