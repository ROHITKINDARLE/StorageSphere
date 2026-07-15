/**
 * @file StorageNode.hpp
 * @brief Concrete StorageNode — Phase 4: state machine + I/O gating.
 *
 * Phase 4 additions (concrete-only, not on IStorageNode interface):
 *   state_      — StorageNodeState tracking ONLINE/OFFLINE/RECOVERING/SYNCING/FAILED.
 *   set_state() — transitions state and logs NODE FAILED / NODE RECOVERED.
 *   get_state() — returns current state without locking (read under mutex).
 *
 * All I/O operations (store/retrieve/delete/exists) are gated: if the node
 * is not ONLINE they return NodeUnreachable / false immediately.
 */

#pragma once

#include "core/IStorageNode.hpp"
#include "common/Types.hpp"
#include "logging/ILogger.hpp"

#include <filesystem>
#include <unordered_map>
#include <mutex>

namespace storagesphere::core {

/**
 * @brief Local-filesystem storage node implementation (Phase 1 skeleton).
 *
 * Stores chunks as individual files under a configurable root directory.
 * All storage logic is stubbed — only the DI wiring and lifecycle are real.
 *
 * Constructor injection:
 *   - NodeId         : unique identity of this node.
 *   - root_dir       : filesystem path where chunks will be written.
 *   - port           : data-transfer port this node listens on.
 *   - ILogger        : structured logger shared with other components.
 */
class StorageNode final : public IStorageNode {
public:
    StorageNode(storagesphere::NodeId    node_id,
                std::filesystem::path   root_dir,
                storagesphere::Port     port,
                storagesphere::logging::Logger logger);

    [[nodiscard]] storagesphere::Result<void>
    store_chunk(const storagesphere::ChunkId& chunk_id,
                std::span<const std::byte> data) override;

    [[nodiscard]] storagesphere::Result<std::vector<std::byte>>
    retrieve_chunk(const storagesphere::ChunkId& chunk_id) const override;

    [[nodiscard]] storagesphere::Result<void>
    delete_chunk(const storagesphere::ChunkId& chunk_id) override;

    [[nodiscard]] bool
    chunk_exists(const storagesphere::ChunkId& chunk_id) const noexcept override;

    [[nodiscard]] NodeInfo node_info() const override;

    [[nodiscard]] storagesphere::Result<void> start() override;
    void stop() noexcept override;

    // ── Phase 4: concrete-only state management ───────────────────────────

    /// Transitions the node to @p new_state and logs NODE FAILED / NODE RECOVERED.
    void set_state(storagesphere::StorageNodeState new_state) noexcept;

    /// Returns the current StorageNodeState (fast, caller need not hold lock).
    [[nodiscard]] storagesphere::StorageNodeState get_state() const noexcept;

private:
    storagesphere::NodeId          node_id_;
    std::filesystem::path          root_dir_;
    storagesphere::Port            port_;
    storagesphere::logging::Logger    logger_;
    bool                              running_ = false;
    storagesphere::StorageNodeState   state_   = storagesphere::StorageNodeState::ONLINE;
    mutable std::mutex             mutex_;

    [[nodiscard]] std::filesystem::path chunk_path(
        const storagesphere::ChunkId& chunk_id) const;
};

[[nodiscard]] StorageNodePtr make_storage_node(
    storagesphere::NodeId           node_id,
    std::filesystem::path           root_dir,
    storagesphere::Port             port,
    storagesphere::logging::Logger  logger);

} // namespace storagesphere::core
