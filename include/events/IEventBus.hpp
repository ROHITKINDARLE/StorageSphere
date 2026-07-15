/**
 * @file IEventBus.hpp
 * @brief Observer-pattern event bus interface for StorageSphere.
 *
 * IEventBus decouples event producers (MasterNode, ClusterCoordinator,
 * StorageEngine) from event consumers (loggers, replication monitors,
 * alerting systems) without creating direct dependencies between them.
 *
 * This is an interface-only declaration for Phase 1.
 * Phase 2 provides an InProcessEventBus concrete implementation using a
 * subscription registry and synchronous dispatch.
 * Phase 4 provides an AsyncEventBus backed by IThreadPool for non-blocking
 * subscriber notification.
 *
 * @namespace storagesphere::events
 */

#pragma once

#include "events/IEvent.hpp"
#include "events/EventType.hpp"

#include <functional>
#include <memory>
#include <string>

namespace storagesphere::events {

/// Callback type for event subscribers.
/// Receives a shared_ptr so the subscriber controls its own lifetime of the event.
using EventCallback = std::function<void(EventPtr)>;

/// Opaque subscription handle returned by subscribe().
/// Call IEventBus::unsubscribe(handle) to cancel the subscription.
using SubscriptionHandle = std::uint64_t;

/**
 * @brief Abstract publish/subscribe event bus interface.
 *
 * Purpose:
 *   Decouple event producers from consumers using the observer pattern.
 *
 * Responsibilities:
 *   - Accept event publications from any component via publish().
 *   - Route events to all matching subscribers.
 *   - Support type-filtered subscriptions (subscribe to ONE EventType).
 *   - Support wildcard subscriptions (subscribe to ALL events).
 *   - Allow subscribers to cancel registrations via unsubscribe().
 *
 * Public methods:
 *   - publish()          — emit an event to all matching subscribers.
 *   - subscribe()        — register a callback for a specific EventType.
 *   - subscribe_all()    — register a callback for every EventType.
 *   - unsubscribe()      — cancel a subscription by handle.
 *   - subscriber_count() — number of active subscriptions (diagnostics).
 *
 * Relationships:
 *   - Injected into MasterNode, ClusterCoordinator, StorageEngine (Phase 2+).
 *   - Implemented by InProcessEventBus (Phase 2) and AsyncEventBus (Phase 4).
 *   - Consumers: ReplicationMonitor, AlertManager, StructuredLogger (Phase 3+).
 *
 * Future responsibilities:
 *   - Phase 2: InProcessEventBus with synchronous fan-out.
 *   - Phase 4: AsyncEventBus with IThreadPool-backed dispatch queue.
 *   - Phase 5: Persistent event log for crash recovery and audit.
 */
class IEventBus {
public:
    virtual ~IEventBus() = default;

    IEventBus(const IEventBus&)            = delete;
    IEventBus& operator=(const IEventBus&) = delete;
    IEventBus(IEventBus&&)                 = default;
    IEventBus& operator=(IEventBus&&)      = default;

    // ── Publishing ────────────────────────────────────────────────────────

    /// Publishes @p event to all subscribers matching event->type()
    /// and to all wildcard subscribers.
    /// Thread-safety: implementation-defined; noted in concrete class.
    virtual void publish(EventPtr event) = 0;

    // ── Subscription ──────────────────────────────────────────────────────

    /// Registers @p callback to be called for every event of @p type.
    /// Returns a SubscriptionHandle that can be passed to unsubscribe().
    [[nodiscard]] virtual SubscriptionHandle
    subscribe(EventType type, EventCallback callback) = 0;

    /// Registers @p callback to be called for ALL event types (wildcard).
    /// Returns a SubscriptionHandle that can be passed to unsubscribe().
    [[nodiscard]] virtual SubscriptionHandle
    subscribe_all(EventCallback callback) = 0;

    /// Cancels the subscription identified by @p handle.
    /// No-op if the handle is not found (already cancelled or never issued).
    virtual void unsubscribe(SubscriptionHandle handle) noexcept = 0;

    // ── Observability ─────────────────────────────────────────────────────

    /// Returns the total number of active subscriptions (type-specific + wildcard).
    [[nodiscard]] virtual std::size_t subscriber_count() const noexcept = 0;

protected:
    IEventBus() = default;
};

/// Shared-ownership pointer — the event bus is shared across all producers and consumers.
using EventBusPtr = std::shared_ptr<IEventBus>;

} // namespace storagesphere::events
