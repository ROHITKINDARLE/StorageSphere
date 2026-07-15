/**
 * @file IThreadPool.hpp
 * @brief Interface for a generic task-based thread pool.
 *
 * Thread pool implementation is deferred to Phase 2. The interface is
 * introduced in Phase 1 so that all services can accept an IThreadPool
 * dependency without coupling to a concrete implementation.
 *
 * Design aligns with the executor model from the C++ Networking TS.
 *
 * @namespace storagesphere::utils
 */

#pragma once

#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <string_view>

namespace storagesphere::utils {

/**
 * @brief Abstract thread pool interface.
 *
 * Purpose:
 *   Decouple task submission from thread lifecycle management.
 *
 * Responsibilities:
 *   - Accept arbitrary callable tasks and schedule them on worker threads.
 *   - Expose pool health metrics (active threads, queue depth).
 *   - Provide graceful shutdown with optional drain semantics.
 *
 * Public methods:
 *   - submit()            — enqueue a callable; returns std::future<T>.
 *   - shutdown()          — signal all workers to exit after draining queue.
 *   - shutdown_now()      — signal workers to exit without draining queue.
 *   - active_threads()    — number of threads currently executing a task.
 *   - pending_tasks()     — number of tasks waiting in the queue.
 *   - pool_size()         — total number of worker threads.
 *   - is_shutdown()       — true after shutdown() has been called.
 *
 * Relationships:
 *   - Injected into MasterNode for background replication scheduling.
 *   - Injected into StorageEngine for parallel chunk upload/download.
 *   - Injected into ClusterCoordinator for async heartbeat processing.
 *
 * Future responsibilities:
 *   - Phase 2: Concrete implementation using std::jthread + std::condition_variable.
 *   - Phase 4: Priority queues for replica-recovery tasks.
 */
class IThreadPool {
public:
    virtual ~IThreadPool() = default;

    IThreadPool(const IThreadPool&)            = delete;
    IThreadPool& operator=(const IThreadPool&) = delete;
    IThreadPool(IThreadPool&&)                 = default;
    IThreadPool& operator=(IThreadPool&&)      = default;

    // ── Task submission ───────────────────────────────────────────────────

    /**
     * @brief Enqueues a callable task and returns a future for its result.
     *
     * @tparam F   Callable type (lambda, function pointer, functor).
     * @tparam Args Parameter pack for the callable's arguments.
     * @param  fn   The callable to execute on a worker thread.
     * @param  args Arguments forwarded to @p fn.
     * @return std::future<std::invoke_result_t<F, Args...>>
     *
     * @throws std::runtime_error if the pool has been shut down.
     */
    template <typename F, typename... Args>
    [[nodiscard]] auto submit(F&& fn, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>>;

    // ── Lifecycle ─────────────────────────────────────────────────────────

    /// Signals all workers to stop accepting new tasks and drains the queue.
    virtual void shutdown() noexcept = 0;

    /// Signals all workers to stop immediately, abandoning queued tasks.
    virtual void shutdown_now() noexcept = 0;

    // ── Observability ─────────────────────────────────────────────────────

    /// Returns the number of threads currently executing a task.
    [[nodiscard]] virtual std::uint32_t active_threads()  const noexcept = 0;

    /// Returns the number of tasks waiting in the queue.
    [[nodiscard]] virtual std::uint32_t pending_tasks()   const noexcept = 0;

    /// Returns the total number of worker threads in the pool.
    [[nodiscard]] virtual std::uint32_t pool_size()       const noexcept = 0;

    /// Returns true if shutdown() or shutdown_now() has been called.
    [[nodiscard]] virtual bool          is_shutdown()     const noexcept = 0;

protected:
    IThreadPool() = default;
};

using ThreadPoolPtr = std::shared_ptr<IThreadPool>;

} // namespace storagesphere::utils
