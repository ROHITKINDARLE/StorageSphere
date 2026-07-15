/**
 * @file NodeRegistry.hpp
 * @brief Direct-access storage node registry for StorageEngine I/O.
 *
 * NodeRegistry is the Phase 2 service that decouples StorageEngine from
 * the concrete MasterNode class. StorageEngine receives a NodeRegistryPtr
 * through constructor injection and uses find_node() for O(1) direct I/O
 * routing — without querying through the master node.
 *
 * Separation of concerns:
 *   MasterNode  — placement authority: which node gets the next chunk.
 *   NodeRegistry — lookup authority: given a NodeId, return its StorageNode.
 *
 * Both are populated in parallel during cluster bootstrap in main.cpp.
 *
 * @namespace storagesphere::core
 */

#pragma once

#include "core/IStorageNode.hpp"
#include "common/Result.hpp"
#include "logging/ILogger.hpp"

#include <memory>
#include <unordered_map>
#include <vector>

namespace storagesphere::core {

/**
 * @brief Service that registers StorageNode objects and resolves them by NodeId.
 *
 * Purpose:
 *   Provide O(1) lookup of StorageNodePtr by NodeId, enabling StorageEngine
 *   to route I/O directly to the target node without depending on the
 *   concrete MasterNode class.
 *
 * Responsibilities:
 *   - Accept and store StorageNodePtr instances keyed by NodeId.
 *   - Return StorageNodePtr for a given NodeId (nullptr if absent).
 *   - Enumerate all registered nodes in stable insertion order.
 *
 * Public methods:
 *   - register_node() — add a node; fails if the NodeId is already present.
 *   - find_node()     — resolve a NodeId to its StorageNodePtr (O(1)).
 *   - list_nodes()    — return all nodes in registration order.
 *   - size()          — count of registered nodes.
 *   - empty()         — true if no nodes are registered.
 *
 * Relationships:
 *   - Built alongside MasterNode in main.cpp (composition root).
 *   - Injected into StorageEngine via constructor.
 *   - Does NOT interact with IMasterNode — purposefully decoupled.
 *
 * Future responsibilities:
 *   - Phase 3: Health-check integration — find_node() returns nullptr for degraded nodes.
 *   - Phase 4: Weighted lookup — prefer nodes with more available space.
 */
class NodeRegistry {
public:
    explicit NodeRegistry(storagesphere::logging::Logger logger);

    // Non-copyable; shared via NodeRegistryPtr.
    NodeRegistry(const NodeRegistry&)            = delete;
    NodeRegistry& operator=(const NodeRegistry&) = delete;
    NodeRegistry(NodeRegistry&&)                 = default;
    NodeRegistry& operator=(NodeRegistry&&)      = default;

    // ── Registration ──────────────────────────────────────────────────────

    /// Registers @p node by its node_info().node_id.
    /// Returns NodeAlreadyExists if that NodeId is already in the registry.
    [[nodiscard]] storagesphere::Result<void>
    register_node(StorageNodePtr node);

    // ── Lookup ────────────────────────────────────────────────────────────

    /// Returns the StorageNodePtr for @p node_id, or nullptr if not found.
    [[nodiscard]] StorageNodePtr
    find_node(const storagesphere::NodeId& node_id) const;

    // ── Enumeration ───────────────────────────────────────────────────────

    /// Returns all registered nodes in stable insertion order.
    [[nodiscard]] std::vector<StorageNodePtr> list_nodes() const;

    // ── Capacity ──────────────────────────────────────────────────────────

    /// Returns the number of registered nodes.
    [[nodiscard]] std::size_t size() const noexcept;

    /// Returns true if no nodes are registered.
    [[nodiscard]] bool empty() const noexcept;

private:
    storagesphere::logging::Logger                              logger_;
    std::unordered_map<storagesphere::NodeId, StorageNodePtr>  nodes_;
    std::vector<storagesphere::NodeId>                         order_; ///< Stable insertion order.
};

using NodeRegistryPtr = std::shared_ptr<NodeRegistry>;

/// Factory — creates a NodeRegistry with the given logger.
[[nodiscard]] NodeRegistryPtr
make_node_registry(storagesphere::logging::Logger logger);

} // namespace storagesphere::core
