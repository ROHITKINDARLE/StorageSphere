/**
 * @file Types.hpp
 * @brief System-wide primitive type aliases for StorageSphere.
 *
 * Centralising type definitions here ensures a single point of change
 * if the underlying representation ever needs to evolve (e.g., switching
 * NodeId from std::string to a compact UUID struct).
 *
 * @namespace storagesphere
 */

#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

namespace storagesphere {

/// Unique identifier for a node in the storage cluster.
using NodeId = std::string;

/// Unique identifier for a single data chunk.
using ChunkId = std::string;

/// Unique identifier for a stored logical file.
using FileId = std::string;

/// Unique identifier for a metadata block record.
using BlockId = std::string;

/// Byte offset within a file or chunk.
using Offset = std::uint64_t;

/// Size in bytes for files, chunks, or buffers.
using Size = std::uint64_t;

/// Number of replicas to maintain for a given chunk.
using ReplicationFactor = std::uint8_t;

/// Hex-encoded checksum string (SHA-256 produces 64 hex chars).
using Checksum = std::string;

/// Network port number.
using Port = std::uint16_t;

/// IP address or hostname string.
using HostAddress = std::string;

/// System-clock timestamp used for file and metadata events.
using Timestamp = std::chrono::system_clock::time_point;

// ─────────────────────────────────────────────────────────────────────────────
// StorageNodeState — node lifecycle state machine
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief Operational lifecycle state of a storage node.
 *
 * Models the full state machine for node health tracking:
 *
 *   OFFLINE ──start()──► ONLINE ──heartbeat_miss──► RECOVERING
 *     ▲                    │                             │
 *     └──stop()────────────┘     ◄──re-register──────────┘
 *                                ──────failure────────────► FAILED
 *
 *   ONLINE ──sync_start──► SYNCING ──sync_done──► ONLINE
 *
 * Phase 1: Declared for future lifecycle management (no behavior yet).
 * Phase 2: IStorageNode::transition_to(StorageNodeState) will enforce
 *          valid transitions and emit events via IEventBus.
 */
enum class StorageNodeState : std::uint8_t {
    ONLINE     = 0,  ///< Node is healthy and accepting chunk I/O.
    OFFLINE    = 1,  ///< Node is cleanly shut down; not accepting I/O.
    RECOVERING = 2,  ///< Node missed heartbeats; re-registration in progress.
    SYNCING    = 3,  ///< Node is replicating catch-up data from a peer.
    FAILED     = 4,  ///< Node is permanently unavailable; requires intervention.
};

/// Returns a human-readable label for @p state (e.g., "ONLINE").
/// Defined in src/common/Types.cpp; noexcept because labels are compile-time constants.
[[nodiscard]] std::string_view to_string(StorageNodeState state) noexcept;

} // namespace storagesphere

