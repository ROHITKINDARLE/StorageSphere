/**
 * @file ConsoleLogger.hpp
 * @brief Thread-safe, timestamped console logger.
 *
 * Concrete implementation of ILogger that writes coloured, formatted
 * log lines to stdout (Info/Debug/Trace) and stderr (Warning+).
 *
 * @namespace storagesphere::logging
 */

#pragma once

#include "logging/ILogger.hpp"

#include <mutex>
#include <string>

namespace storagesphere::logging {

/**
 * @brief Thread-safe console logger.
 *
 * Purpose:
 *   Provide a human-readable, coloured console log output for Phase 1.
 *
 * Responsibilities:
 *   - Format each message with [TIMESTAMP] [LEVEL] message.
 *   - Route Warning+ messages to stderr; everything else to stdout.
 *   - Protect concurrent writes with a mutex.
 *
 * Private members:
 *   - min_level_  : minimum severity threshold.
 *   - mutex_      : protects stdout/stderr write interleaving.
 *
 * Relationships:
 *   - Implements ILogger; returned as a Logger (shared_ptr) from make_console_logger().
 *
 * Future responsibilities:
 *   - Phase 2: Async logging via a lock-free ring buffer.
 *   - Phase 3: JSON-formatted output mode.
 */
class ConsoleLogger final : public ILogger {
public:
    /**
     * @brief Constructs a ConsoleLogger.
     * @param min_level Messages below this level are silently discarded.
     */
    explicit ConsoleLogger(LogLevel min_level = LogLevel::Info);

    // ── ILogger overrides ─────────────────────────────────────────────────
    void log(LogLevel level, std::string_view message) override;
    void trace(std::string_view message)    override;
    void debug(std::string_view message)    override;
    void info(std::string_view message)     override;
    void warning(std::string_view message)  override;
    void error(std::string_view message)    override;
    void critical(std::string_view message) override;

    void set_level(LogLevel min_level) noexcept override;
    [[nodiscard]] LogLevel level() const noexcept override;

private:
    LogLevel          min_level_;
    mutable std::mutex mutex_;

    /// Formats a line as "[2026-01-01 00:00:00.000] [INFO ] message".
    [[nodiscard]] std::string format(LogLevel level, std::string_view message) const;

    /// Returns current UTC time as "YYYY-MM-DD HH:MM:SS.mmm".
    [[nodiscard]] static std::string current_timestamp();

    /// Returns the ANSI colour escape for a given log level.
    [[nodiscard]] static std::string_view level_colour(LogLevel level) noexcept;

    /// Returns the padded string label for a log level (e.g., "INFO ").
    [[nodiscard]] static std::string_view level_label(LogLevel level) noexcept;
};

/// Factory — creates and returns a shared ConsoleLogger.
[[nodiscard]] Logger make_console_logger(LogLevel min_level = LogLevel::Info);

} // namespace storagesphere::logging
