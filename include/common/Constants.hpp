/**
 * @file Constants.hpp
 * @brief Compile-time system-wide constants for StorageSphere.
 *
 * All magic numbers live here. Each constant is documented with its
 * rationale so that future engineers understand why each value was chosen
 * (mirroring HDFS/Ceph design decisions).
 *
 * @namespace storagesphere::constants
 */

#pragma once

#include <cstdint>
#include <string_view>

namespace storagesphere::constants {

// ─────────────────────────────────────────────────────────────────────────────
// Chunk / Storage
// ─────────────────────────────────────────────────────────────────────────────

/// Default chunk size: 64 MiB (matching HDFS default block size).
/// Larger blocks reduce metadata overhead; too large wastes space for small files.
inline constexpr std::uint64_t DEFAULT_CHUNK_SIZE_BYTES = 64ULL * 1024ULL * 1024ULL;

/// Phase 2 block size: 4 MiB.
/// Chosen to be large enough for efficient sequential I/O yet small enough to
/// demonstrate multi-block splitting on typical test files (>4 MiB).
/// Configurable via configs/storagesphere.conf → block_size_bytes.
inline constexpr std::uint64_t PHASE2_BLOCK_SIZE_BYTES = 4ULL * 1024ULL * 1024ULL;

/// Replication factor: 3 copies (one local rack + two remote racks in HDFS).
/// Tolerates two simultaneous node failures without data loss.
inline constexpr std::uint8_t DEFAULT_REPLICATION_FACTOR = 3;

/// Maximum number of storage nodes supported in a single cluster.
inline constexpr std::uint32_t MAX_STORAGE_NODES = 1024;

// ─────────────────────────────────────────────────────────────────────────────
// Networking / Cluster
// ─────────────────────────────────────────────────────────────────────────────

/// Default RPC port for the master (coordinator) node.
inline constexpr std::uint16_t DEFAULT_MASTER_PORT = 9000;

/// Default data-transfer port for storage nodes.
inline constexpr std::uint16_t DEFAULT_STORAGE_PORT = 9001;

/// Interval at which storage nodes send heartbeats to the master (ms).
inline constexpr std::uint32_t DEFAULT_HEARTBEAT_INTERVAL_MS = 3'000;

/// How long the master waits before declaring a node unreachable (ms).
/// Must be > (3 × heartbeat interval) to avoid false positives.
inline constexpr std::uint32_t DEFAULT_NODE_TIMEOUT_MS = 30'000;

// ─────────────────────────────────────────────────────────────────────────────
// Thread Pool
// ─────────────────────────────────────────────────────────────────────────────

/// Default number of worker threads. Phase 2+ will tune this at runtime.
inline constexpr std::uint32_t DEFAULT_THREAD_POOL_SIZE = 8;

// ─────────────────────────────────────────────────────────────────────────────
// File System
// ─────────────────────────────────────────────────────────────────────────────

/// Maximum file name length in bytes (POSIX NAME_MAX = 255).
inline constexpr std::uint32_t MAX_FILENAME_LENGTH = 255;

// ─────────────────────────────────────────────────────────────────────────────
// Project Identity
// ─────────────────────────────────────────────────────────────────────────────

/// Human-readable project name.
inline constexpr std::string_view PROJECT_NAME = "StorageSphere";

/// SemVer project version.
inline constexpr std::string_view PROJECT_VERSION = "1.0.0";

/// Default path to the configuration file (relative to working directory).
inline constexpr std::string_view DEFAULT_CONFIG_PATH = "configs/storagesphere.conf";

} // namespace storagesphere::constants
