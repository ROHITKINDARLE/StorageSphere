/**
 * @file IEvent.hpp
 * @brief Abstract base interface for all StorageSphere system events.
 *
 * Every event that flows through the IEventBus must derive from IEvent.
 * IEvent carries the minimum metadata needed for routing and filtering:
 * an EventType discriminator, a source node ID, and a timestamp.
 *
 * Concrete event classes (Phase 2+) extend IEvent with event-specific
 * payload fields (e.g., NodeFailedEvent adds node_info(), NodeId, etc.).
 *
 * @namespace storagesphere::events
 */

#pragma once

#include "events/EventType.hpp"
#include "common/Types.hpp"

#include <chrono>
#include <memory>
#include <string_view>

namespace storagesphere::events {

/**
 * @brief Abstract base for all StorageSphere events.
 *
 * Purpose:
 *   Provide a uniform type-erased handle for all events flowing through
 *   the event bus, enabling subscriber polymorphism.
 *
 * Responsibilities:
 *   - Carry the event discriminator (EventType).
 *   - Record the source node or component that emitted the event.
 *   - Record the wall-clock time at which the event occurred.
 *   - Provide a human-readable summary for logging.
 *
 * Public methods:
 *   - type()       — returns the EventType discriminator.
 *   - source_id()  — returns the NodeId or component name that emitted the event.
 *   - timestamp()  — returns the event creation time.
 *   - summary()    — returns a one-line human-readable description.
 *
 * Relationships:
 *   - Published via IEventBus::publish(std::shared_ptr<IEvent>).
 *   - Received by subscriber callbacks registered via IEventBus::subscribe().
 *   - Concrete subclasses: NodeFailedEvent, ChunkReplicatedEvent (Phase 2+).
 *
 * Future responsibilities:
 *   - Phase 2: Add event_id() (UUID) for deduplication and audit logging.
 *   - Phase 4: Serialisation to JSON/protobuf for remote event forwarding.
 */
class IEvent {
public:
    virtual ~IEvent() = default;

    IEvent(const IEvent&)            = delete;
    IEvent& operator=(const IEvent&) = delete;
    IEvent(IEvent&&)                 = default;
    IEvent& operator=(IEvent&&)      = default;

    /// Returns the EventType discriminator for this event.
    [[nodiscard]] virtual EventType type() const noexcept = 0;

    /// Returns the ID of the node or component that emitted this event.
    [[nodiscard]] virtual std::string_view source_id() const noexcept = 0;

    /// Returns the wall-clock time at which this event was created.
    [[nodiscard]] virtual storagesphere::Timestamp timestamp() const noexcept = 0;

    /// Returns a one-line human-readable description for logging.
    [[nodiscard]] virtual std::string_view summary() const noexcept = 0;

protected:
    IEvent() = default;
};

/// Shared-ownership event handle — events are passed by shared_ptr so that
/// multiple subscribers can hold references without ownership ambiguity.
using EventPtr = std::shared_ptr<IEvent>;

} // namespace storagesphere::events
