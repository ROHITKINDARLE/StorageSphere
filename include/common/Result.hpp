/**
 * @file Result.hpp
 * @brief Type-safe Result<T, E> monad for explicit error handling.
 *
 * Inspired by std::expected (C++23) and Rust's Result<T, E>.
 * We implement it manually so the project remains on C++20.
 *
 * Usage:
 * @code
 *   Result<FileId> r = file_manager.store("foo.txt");
 *   if (!r) {
 *       logger.error(to_string(r.error()));
 *       return;
 *   }
 *   use(r.value());
 * @endcode
 *
 * @namespace storagesphere
 */

#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>

namespace storagesphere {

// ─────────────────────────────────────────────────────────────────────────────
// StorageError — canonical error enumeration
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief Enumeration of every error that can propagate through StorageSphere.
 *
 * Error codes are grouped by subsystem so that callers can match broadly
 * (e.g., all chunk errors) or precisely (e.g., only ChunkCorrupted).
 */
enum class StorageError : std::uint32_t {
    // ── General ──────────────────────────────────────────────────────────
    Unknown            = 0,
    NotImplemented     = 1,
    InvalidArgument    = 2,
    PermissionDenied   = 3,
    OutOfMemory        = 4,

    // ── File / IO ────────────────────────────────────────────────────────
    FileNotFound       = 100,
    FileAlreadyExists  = 101,
    IOError            = 102,
    ReadError          = 103,
    WriteError         = 104,
    PathTooLong        = 105,

    // ── Chunk ────────────────────────────────────────────────────────────
    ChunkNotFound      = 200,
    ChunkCorrupted     = 201,
    ChunkWriteFailed   = 202,
    ChunkReadFailed    = 203,

    // ── Metadata ─────────────────────────────────────────────────────────
    MetadataNotFound   = 300,
    MetadataCorrupted  = 301,
    MetadataWriteFailed= 302,

    // ── Cluster / Node ───────────────────────────────────────────────────
    NodeNotFound                  = 400,
    NodeUnreachable               = 401,
    NodeTimeout                   = 402,
    InsufficientNodes             = 403,
    NodeAlreadyExists             = 404,
    ClusterConfigurationInvalid   = 405, ///< Phase 4: RF > available healthy nodes at startup.

    // ── Configuration ────────────────────────────────────────────────────
    ConfigNotFound     = 500,
    ConfigParseError   = 501,
    ConfigKeyNotFound  = 502,

    // ── Security ─────────────────────────────────────────────────────────
    EncryptionFailed   = 600,
    DecryptionFailed   = 601,
    ChecksumMismatch   = 602,
    AuthenticationFailed = 603,
};

/// Returns a human-readable description for a given StorageError.
/// Defined in src/common/Types.cpp.
[[nodiscard]] std::string to_string(StorageError err);

// ─────────────────────────────────────────────────────────────────────────────
// Result<T, E> — primary template
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief Discriminated union of a success value T or an error value E.
 *
 * @tparam T  The type of the success value.
 * @tparam E  The type of the error value (defaults to StorageError).
 *
 * Responsibilities:
 * - Prevent silent error propagation (callers must check is_ok() / is_err()).
 * - Provide ergonomic combinators: map(), value_or().
 * - Act as a drop-in for exception-based code paths.
 *
 * Relationships:
 * - Used as the return type of every fallible method across all modules.
 * - StorageError is the default error type; callers may specialise E.
 *
 * Future responsibilities:
 * - Phase 2: and_then() / or_else() combinator chains for pipeline composition.
 * - Phase 3: Integration with co_await for async coroutine workflows.
 */
template <typename T, typename E = StorageError>
class Result {
public:
    // ── Factory methods ───────────────────────────────────────────────────

    /// Creates a successful Result containing @p value.
    [[nodiscard]] static Result<T, E> Ok(T value) {
        return Result<T, E>(std::in_place_index<0>, std::move(value));
    }

    /// Creates a failure Result containing @p error.
    [[nodiscard]] static Result<T, E> Err(E error) {
        return Result<T, E>(std::in_place_index<1>, std::move(error));
    }

    // ── Observers ────────────────────────────────────────────────────────

    /// Returns true if the result holds a success value.
    [[nodiscard]] bool is_ok()  const noexcept { return data_.index() == 0; }

    /// Returns true if the result holds an error.
    [[nodiscard]] bool is_err() const noexcept { return data_.index() == 1; }

    /// Implicit bool — true when successful, for use in if-guards.
    explicit operator bool() const noexcept { return is_ok(); }

    // ── Value accessors ───────────────────────────────────────────────────

    /// Returns a const reference to the success value.
    /// @throws std::logic_error if the result is an error.
    [[nodiscard]] const T& value() const {
        if (is_err()) throw std::logic_error("Result::value() called on an error result");
        return std::get<0>(data_);
    }

    /// Returns a mutable reference to the success value.
    /// @throws std::logic_error if the result is an error.
    [[nodiscard]] T& value() {
        if (is_err()) throw std::logic_error("Result::value() called on an error result");
        return std::get<0>(data_);
    }

    /// Returns the success value, or @p fallback if the result is an error.
    [[nodiscard]] T value_or(T fallback) const noexcept {
        return is_ok() ? std::get<0>(data_) : std::move(fallback);
    }

    // ── Error accessor ────────────────────────────────────────────────────

    /// Returns a const reference to the error.
    /// @throws std::logic_error if the result is a success.
    [[nodiscard]] const E& error() const {
        if (is_ok()) throw std::logic_error("Result::error() called on a success result");
        return std::get<1>(data_);
    }

    // ── Combinators ───────────────────────────────────────────────────────

    /// Applies @p fn to the success value and wraps the result.
    /// Propagates errors unchanged.
    template <typename U>
    [[nodiscard]] Result<U, E> map(std::function<U(const T&)> fn) const {
        if (is_ok()) return Result<U, E>::Ok(fn(value()));
        return Result<U, E>::Err(error());
    }

private:
    // Variant index 0 = T (success), index 1 = E (error).
    std::variant<T, E> data_;

    template <std::size_t I, typename V>
    explicit Result(std::in_place_index_t<I> /*tag*/, V&& v)
        : data_(std::in_place_index<I>, std::forward<V>(v)) {}
};

// ─────────────────────────────────────────────────────────────────────────────
// Result<void, E> — partial specialisation for side-effecting operations
// ─────────────────────────────────────────────────────────────────────────────

/**
 * @brief Specialisation for operations that succeed with no value.
 *
 * Used by delete_chunk(), write_file(), etc. where the caller only
 * cares whether the operation succeeded, not what it returned.
 */
template <typename E>
class Result<void, E> {
public:
    [[nodiscard]] static Result<void, E> Ok()       { return Result<void, E>{true,  std::nullopt}; }
    [[nodiscard]] static Result<void, E> Err(E err) { return Result<void, E>{false, std::move(err)}; }

    [[nodiscard]] bool is_ok()  const noexcept { return success_; }
    [[nodiscard]] bool is_err() const noexcept { return !success_; }
    explicit operator bool() const noexcept { return is_ok(); }

    /// @throws std::logic_error if the result is a success.
    [[nodiscard]] const E& error() const {
        if (is_ok()) throw std::logic_error("Result<void>::error() called on a success result");
        return *error_;
    }

private:
    Result(bool ok, std::optional<E> e) : success_(ok), error_(std::move(e)) {}
    bool success_;
    std::optional<E> error_;
};

} // namespace storagesphere
