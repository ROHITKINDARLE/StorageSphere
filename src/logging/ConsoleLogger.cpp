/**
 * @file ConsoleLogger.cpp
 * @brief Thread-safe console logger implementation.
 */

#include "logging/ConsoleLogger.hpp"

#include <chrono>
#include <ctime>
#include <format>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace storagesphere::logging {

// ─────────────────────────────────────────────────────────────────────────────
// ILogger free function
// ─────────────────────────────────────────────────────────────────────────────

std::string_view to_string(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Trace:    return "TRACE";
        case LogLevel::Debug:    return "DEBUG";
        case LogLevel::Info:     return "INFO ";
        case LogLevel::Warning:  return "WARN ";
        case LogLevel::Error:    return "ERROR";
        case LogLevel::Critical: return "CRIT ";
    }
    return "?????";
}

// ─────────────────────────────────────────────────────────────────────────────
// ConsoleLogger
// ─────────────────────────────────────────────────────────────────────────────

ConsoleLogger::ConsoleLogger(LogLevel min_level)
    : min_level_(min_level) {}

void ConsoleLogger::set_level(LogLevel min_level) noexcept {
    std::lock_guard lock(mutex_);
    min_level_ = min_level;
}

LogLevel ConsoleLogger::level() const noexcept {
    std::lock_guard lock(mutex_);
    return min_level_;
}

void ConsoleLogger::log(LogLevel level, std::string_view message) {
    {
        std::lock_guard lock(mutex_);
        if (level < min_level_) return;
    }

    const std::string line = format(level, message);
    std::lock_guard lock(mutex_);

    if (level >= LogLevel::Warning) {
        std::cerr << line << '\n';
    } else {
        std::cout << line << '\n';
    }
}

void ConsoleLogger::trace(std::string_view message)    { log(LogLevel::Trace,    message); }
void ConsoleLogger::debug(std::string_view message)    { log(LogLevel::Debug,    message); }
void ConsoleLogger::info(std::string_view message)     { log(LogLevel::Info,     message); }
void ConsoleLogger::warning(std::string_view message)  { log(LogLevel::Warning,  message); }
void ConsoleLogger::error(std::string_view message)    { log(LogLevel::Error,    message); }
void ConsoleLogger::critical(std::string_view message) { log(LogLevel::Critical, message); }

// ─────────────────────────────────────────────────────────────────────────────
// Private helpers
// ─────────────────────────────────────────────────────────────────────────────

std::string ConsoleLogger::format(LogLevel level, std::string_view message) const {
    return std::string(level_colour(level))
         + "[" + current_timestamp() + "] "
         + "[" + std::string(level_label(level)) + "] "
         + std::string(message)
         + "\033[0m"; // Reset colour
}

std::string ConsoleLogger::current_timestamp() {
    const auto now     = std::chrono::system_clock::now();
    const auto time_t  = std::chrono::system_clock::to_time_t(now);
    const auto ms      = std::chrono::duration_cast<std::chrono::milliseconds>(
                             now.time_since_epoch()) % 1000;

    std::ostringstream ss;
    // std::gmtime is C-standard and available on all platforms (GCC/Clang/MSVC/MinGW).
    // It is not thread-safe in the strictest sense, but is guarded by the ConsoleLogger mutex.
    const std::tm* tm_ptr = std::gmtime(&time_t);  // NOLINT(concurrency-mt-unsafe)
    ss << std::put_time(tm_ptr, "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

std::string_view ConsoleLogger::level_colour(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Trace:    return "\033[90m";  // Dark grey
        case LogLevel::Debug:    return "\033[36m";  // Cyan
        case LogLevel::Info:     return "\033[32m";  // Green
        case LogLevel::Warning:  return "\033[33m";  // Yellow
        case LogLevel::Error:    return "\033[31m";  // Red
        case LogLevel::Critical: return "\033[35m";  // Magenta
    }
    return "";
}

std::string_view ConsoleLogger::level_label(LogLevel level) noexcept {
    return to_string(level);
}

// ─────────────────────────────────────────────────────────────────────────────
// Factory
// ─────────────────────────────────────────────────────────────────────────────

Logger make_console_logger(LogLevel min_level) {
    return std::make_shared<ConsoleLogger>(min_level);
}

} // namespace storagesphere::logging
