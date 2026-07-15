/**
 * @file EventType.hpp
 * @brief Enumeration of all system event types for the StorageSphere event bus.
 *
 * EventType is the discriminator that tells IEventBus subscribers which
 * category of event they have received. Events are coarse-grained by design:
 * fine-grained filtering is the subscriber's responsibility.
 *
 * Phase 1: The enum is declared here with all anticipated event categories.
 *          No concrete event classes or bus implementations exist yet.
 * Phase 2: IEventBus::publish() and IEventBus::subscribe() are wired up.
 * Phase 4: Real-time node-failure and replication events flow through the bus.
 *
 * @namespace storagesphere::events
 */

#pragma once

#include <cstdint>
#include <string_view>

namespace storagesphere::events {

/**
 * @brief Discriminated event category enum.
 *
 * Values are grouped by subsystem prefix so that subscribers can
 * filter with a simple range comparison (e.g., all NODE_* events).
 */
enum class EventType : std::uint32_t {
    // ── Node lifecycle ────────────────────────────────────────────────────
    NODE_REGISTERED    = 1000,  ///< A new storage node joined the cluster.
    NODE_DEREGISTERED  = 1001,  ///< A node was gracefully removed.
    NODE_ONLINE        = 1002,  ///< A node transitioned to ONLINE state.
    NODE_OFFLINE       = 1003,  ///< A node transitioned to OFFLINE state.
    NODE_RECOVERING    = 1004,  ///< A node entered RECOVERING state after a missed heartbeat.
    NODE_SYNCING       = 1005,  ///< A node started catch-up replication (SYNCING state).
    NODE_FAILED        = 1006,  ///< A node is permanently unavailable (FAILED state).
    NODE_HEARTBEAT     = 1007,  ///< A periodic heartbeat was received from a node.
    NODE_TIMEOUT       = 1008,  ///< A node exceeded its heartbeat timeout threshold.

    // ── File lifecycle ────────────────────────────────────────────────────
    FILE_UPLOADED      = 2000,  ///< A file was successfully uploaded to the cluster.
    FILE_DOWNLOADED    = 2001,  ///< A file was successfully retrieved.
    FILE_DELETED       = 2002,  ///< A file and its chunks were deleted.
    FILE_CORRUPTED     = 2003,  ///< A checksum mismatch was detected on a file.

    // ── Chunk / replication ───────────────────────────────────────────────
    CHUNK_WRITTEN      = 3000,  ///< A chunk was successfully written to a node.
    CHUNK_READ         = 3001,  ///< A chunk was successfully read from a node.
    CHUNK_DELETED      = 3002,  ///< A chunk was deleted from a node.
    CHUNK_REPLICATED   = 3003,  ///< A chunk replica was created on a new node.
    CHUNK_UNDER_REPLICATED = 3004, ///< A chunk has fewer replicas than the target factor.
    CHUNK_CORRUPTED    = 3005,  ///< Checksum mismatch detected for a chunk.

    // ── Cluster coordination ──────────────────────────────────────────────
    CLUSTER_STARTED    = 4000,  ///< The cluster coordinator started.
    CLUSTER_STOPPED    = 4001,  ///< The cluster coordinator stopped.
    REPLICATION_TRIGGERED = 4002, ///< Re-replication was triggered for an under-replicated chunk.

    // ── System ────────────────────────────────────────────────────────────
    SYSTEM_STARTUP     = 9000,  ///< StorageSphere system started successfully.
    SYSTEM_SHUTDOWN    = 9001,  ///< StorageSphere system is shutting down.
    UNKNOWN            = 0,     ///< Sentinel / unrecognised event type.
};

/// Returns the string label for an EventType (e.g., "NODE_FAILED").
[[nodiscard]] std::string_view to_string(EventType type) noexcept;

} // namespace storagesphere::events
