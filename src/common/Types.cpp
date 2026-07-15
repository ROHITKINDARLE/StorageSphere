/**
 * @file Types.cpp
 * @brief Definitions for to_string() overloads declared in Result.hpp and core headers.
 */

#include "common/Result.hpp"
#include "core/IStorageNode.hpp"

namespace storagesphere {

std::string to_string(StorageError err) {
    switch (err) {
        case StorageError::Unknown:              return "Unknown error";
        case StorageError::NotImplemented:       return "Feature not yet implemented";
        case StorageError::InvalidArgument:      return "Invalid argument supplied";
        case StorageError::PermissionDenied:     return "Permission denied";
        case StorageError::OutOfMemory:          return "Out of memory";
        case StorageError::FileNotFound:         return "File not found";
        case StorageError::FileAlreadyExists:    return "File already exists";
        case StorageError::IOError:              return "I/O error";
        case StorageError::ReadError:            return "Read error";
        case StorageError::WriteError:           return "Write error";
        case StorageError::PathTooLong:          return "Path exceeds maximum length";
        case StorageError::ChunkNotFound:        return "Chunk not found";
        case StorageError::ChunkCorrupted:       return "Chunk data is corrupted";
        case StorageError::ChunkWriteFailed:     return "Chunk write failed";
        case StorageError::ChunkReadFailed:      return "Chunk read failed";
        case StorageError::MetadataNotFound:     return "Metadata record not found";
        case StorageError::MetadataCorrupted:    return "Metadata is corrupted";
        case StorageError::MetadataWriteFailed:  return "Metadata write failed";
        case StorageError::NodeNotFound:         return "Storage node not found";
        case StorageError::NodeUnreachable:      return "Storage node is unreachable";
        case StorageError::NodeTimeout:          return "Storage node timed out";
        case StorageError::InsufficientNodes:    return "Insufficient healthy nodes for replication";
        case StorageError::NodeAlreadyExists:    return "Node ID already registered";
        case StorageError::ConfigNotFound:       return "Configuration file not found";
        case StorageError::ConfigParseError:     return "Configuration file parse error";
        case StorageError::ConfigKeyNotFound:    return "Configuration key not found";
        case StorageError::EncryptionFailed:     return "Encryption operation failed";
        case StorageError::DecryptionFailed:     return "Decryption operation failed";
        case StorageError::ChecksumMismatch:     return "Checksum mismatch — data integrity violation";
        case StorageError::AuthenticationFailed: return "Authentication failed";
    }
    return "Unrecognised error code";
}

std::string_view to_string(StorageNodeState state) noexcept {
    switch (state) {
        case StorageNodeState::ONLINE:     return "ONLINE";
        case StorageNodeState::OFFLINE:    return "OFFLINE";
        case StorageNodeState::RECOVERING: return "RECOVERING";
        case StorageNodeState::SYNCING:    return "SYNCING";
        case StorageNodeState::FAILED:     return "FAILED";
    }
    return "UNKNOWN";
}

} // namespace storagesphere


namespace storagesphere::core {

std::string to_string(NodeStatus status) {
    switch (status) {
        case NodeStatus::Online:      return "Online";
        case NodeStatus::Offline:     return "Offline";
        case NodeStatus::Unreachable: return "Unreachable";
        case NodeStatus::Degraded:    return "Degraded";
    }
    return "Unknown";
}

} // namespace storagesphere::core
