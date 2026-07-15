/**
 * @file ILogger.hpp
 * @brief Abstract structured logger interface (Strategy Pattern).
 *
 * Every StorageSphere component receives an ILogger via constructor injection.
 * This decouples components from the logging sink (console, file, remote)
 * and enables silent loggers in unit tests.
 *
 * Log level ordering (lowest → highest severity):
 *   Trace < Debug < Info < Warning < Error < Critical
 *
 * @namespace storagesphere::logging
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace storagesphere::logging {

// ─────────────────────────────────────────────────────────────────────────────
// LogLevel
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief Severity levels for log messages.
 *
 * Stored as uint8_t so comparisons are a single integer compare.
 */
enum class LogLevel : std::uint8_t {
    Trace    = 0,  ///< Extremely verbose; per-byte or per-call tracing.
    Debug    = 1,  ///< Developer diagnostics; not for production.
    Info     = 2,  ///< Normal operational events (startup, shutdown, transfers).
    Warning  = 3,  ///< Non-fatal anomalies that warrant attention.
    Error    = 4,  ///< Operation failed; system remains running.
    Critical = 5,  ///< System integrity threatened; immediate action required.
};

/// Returns the string label for a log level (e.g., LogLevel::Info → "INFO").
[[nodiscard]] std::string_view to_string(LogLevel level) noexcept;

// ─────────────────────────────────────────────────────────────────────────────
// ILogger
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief Pure abstract logger interface.
 *
 * Purpose:
 *   Provides a uniform logging contract decoupled from the output sink.
 *
 * Responsibilities:
 *   - Accept messages at various severity levels.
 *   - Filter messages below the configured minimum level.
 *   - Stamp messages with timestamps and level labels.
 *
 * Public methods:
 *   - log()      — generic entry point accepting an explicit level.
 *   - trace()    — shorthand for log(LogLevel::Trace, …).
 *   - debug()    — shorthand for log(LogLevel::Debug, …).
 *   - info()     — shorthand for log(LogLevel::Info, …).
 *   - warning()  — shorthand for log(LogLevel::Warning, …).
 *   - error()    — shorthand for log(LogLevel::Error, …).
 *   - critical() — shorthand for log(LogLevel::Critical, …).
 *   - set_level()— change the minimum level at runtime.
 *   - level()    — query the current minimum level.
 *
 * Relationships:
 *   - Injected into every service via std::shared_ptr<ILogger>.
 *   - Implemented by ConsoleLogger (Phase 1) and FileLogger (Phase 2+).
 *
 * Future responsibilities:
 *   - Structured logging (JSON output) in Phase 3.
 *   - Remote log shipping (fluentd / Loki) in Phase 5.
 */
class ILogger {
public:
    virtual ~ILogger() = default;

    // Prevent slicing; concrete classes manage their own copy semantics.
    ILogger(const ILogger&)            = delete;
    ILogger& operator=(const ILogger&) = delete;
    ILogger(ILogger&&)                 = default;
    ILogger& operator=(ILogger&&)      = default;

    // ── Core interface ────────────────────────────────────────────────────

    /// Emit a message at the given @p level.
    virtual void log(LogLevel level, std::string_view message) = 0;

    /// Emit a Trace-level message.
    virtual void trace(std::string_view message)    = 0;

    /// Emit a Debug-level message.
    virtual void debug(std::string_view message)    = 0;

    /// Emit an Info-level message.
    virtual void info(std::string_view message)     = 0;

    /// Emit a Warning-level message.
    virtual void warning(std::string_view message)  = 0;

    /// Emit an Error-level message.
    virtual void error(std::string_view message)    = 0;

    /// Emit a Critical-level message.
    virtual void critical(std::string_view message) = 0;

    // ── Configuration ─────────────────────────────────────────────────────

    /// Set the minimum log level; messages below this level are discarded.
    virtual void set_level(LogLevel min_level) noexcept = 0;

    /// Returns the currently active minimum log level.
    [[nodiscard]] virtual LogLevel level() const noexcept = 0;

protected:
    ILogger() = default;
};

// ─────────────────────────────────────────────────────────────────────────────
// Type alias
// ─────────────────────────────────────────────────────────────────────────────

/// Shared logger handle — loggers are shared across all components of a node.
using Logger = std::shared_ptr<ILogger>;

} // namespace storagesphere::logging
