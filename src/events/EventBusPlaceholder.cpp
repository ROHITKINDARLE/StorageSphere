/**
 * @file EventBusPlaceholder.cpp
 * @brief Phase 1 placeholder translation unit for the events subsystem.
 *
 * Provides the to_string(EventType) implementation so that the ss_events
 * CMake target has at least one source file to compile.
 *
 * Phase 2 will add:
 *   - InProcessEventBus.hpp/.cpp  (synchronous fan-out implementation)
 *   - BaseEvent.hpp               (convenience IEvent base class with ctor)
 *
 * Phase 4 will add:
 *   - AsyncEventBus.hpp/.cpp      (IThreadPool-backed dispatch queue)
 */

#include "events/EventType.hpp"

namespace storagesphere::events {

std::string_view to_string(EventType type) noexcept {
    switch (type) {
        // Node lifecycle
        case EventType::NODE_REGISTERED:        return "NODE_REGISTERED";
        case EventType::NODE_DEREGISTERED:      return "NODE_DEREGISTERED";
        case EventType::NODE_ONLINE:            return "NODE_ONLINE";
        case EventType::NODE_OFFLINE:           return "NODE_OFFLINE";
        case EventType::NODE_RECOVERING:        return "NODE_RECOVERING";
        case EventType::NODE_SYNCING:           return "NODE_SYNCING";
        case EventType::NODE_FAILED:            return "NODE_FAILED";
        case EventType::NODE_HEARTBEAT:         return "NODE_HEARTBEAT";
        case EventType::NODE_TIMEOUT:           return "NODE_TIMEOUT";

        // File lifecycle
        case EventType::FILE_UPLOADED:          return "FILE_UPLOADED";
        case EventType::FILE_DOWNLOADED:        return "FILE_DOWNLOADED";
        case EventType::FILE_DELETED:           return "FILE_DELETED";
        case EventType::FILE_CORRUPTED:         return "FILE_CORRUPTED";

        // Chunk / replication
        case EventType::CHUNK_WRITTEN:          return "CHUNK_WRITTEN";
        case EventType::CHUNK_READ:             return "CHUNK_READ";
        case EventType::CHUNK_DELETED:          return "CHUNK_DELETED";
        case EventType::CHUNK_REPLICATED:       return "CHUNK_REPLICATED";
        case EventType::CHUNK_UNDER_REPLICATED: return "CHUNK_UNDER_REPLICATED";
        case EventType::CHUNK_CORRUPTED:        return "CHUNK_CORRUPTED";

        // Cluster coordination
        case EventType::CLUSTER_STARTED:        return "CLUSTER_STARTED";
        case EventType::CLUSTER_STOPPED:        return "CLUSTER_STOPPED";
        case EventType::REPLICATION_TRIGGERED:  return "REPLICATION_TRIGGERED";

        // System
        case EventType::SYSTEM_STARTUP:         return "SYSTEM_STARTUP";
        case EventType::SYSTEM_SHUTDOWN:        return "SYSTEM_SHUTDOWN";
        case EventType::UNKNOWN:                return "UNKNOWN";
    }
    return "UNKNOWN";
}

} // namespace storagesphere::events
