/**
 * @file IIdGenerator.hpp
 * @brief Pluggable ID generation interface.
 *
 * Renamed from IUUIDGenerator to IIdGenerator to make the strategy
 * pattern explicit: any ID scheme can be injected — UUID v4 (default),
 * time-ordered Snowflake IDs, sequential integers, or deterministic
 * test stubs — without changing any dependent code.
 *
 * Design intent
 * ─────────────
 * Dependent classes (FileMetadataImpl, BlockMetadataImpl, etc.) depend
 * only on this interface and on the IdGeneratorPtr alias. Swapping the
 * underlying algorithm requires only a different factory call at the
 * composition root (main.cpp).
 *
 * Phase 1  : RandomIdGenerator (UUID v4 via std::mt19937).
 * Phase 3+ : SnowflakeIdGenerator for time-ordered, distributed-safe IDs.
 * Tests    : SequentialIdGenerator for deterministic, reproducible IDs.
 *
 * @namespace storagesphere::utils
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace storagesphere::utils {

/**
 * @brief Abstract pluggable ID generator interface.
 *
 * Purpose:
 *   Generate globally unique string identifiers in a strategy-pattern style.
 *
 * Responsibilities:
 *   - Produce a unique string ID on demand.
 *   - Validate that a given string was produced by this generator's scheme.
 *   - Expose the scheme name for metadata and diagnostics.
 *
 * Public methods:
 *   - generate()      — returns a new unique ID string.
 *   - is_valid()      — returns true if @p id conforms to this scheme's format.
 *   - scheme_name()   — returns a human-readable name (e.g., "UUID-v4").
 *
 * Relationships:
 *   - Injected into FileMetadataImpl, BlockMetadataImpl to assign record IDs.
 *   - Concrete implementations: RandomIdGenerator (Phase 1),
 *     SnowflakeIdGenerator (Phase 3+), SequentialIdGenerator (tests).
 *
 * Future responsibilities:
 *   - Phase 3: Time-ordered IDs (Snowflake / ULIDv2) for better index locality.
 *   - Phase 5: Namespaced IDs prefixed with the issuing node ID.
 */
class IIdGenerator {
public:
    virtual ~IIdGenerator() = default;

    IIdGenerator(const IIdGenerator&)            = delete;
    IIdGenerator& operator=(const IIdGenerator&) = delete;
    IIdGenerator(IIdGenerator&&)                 = default;
    IIdGenerator& operator=(IIdGenerator&&)      = default;

    /// Generates and returns a new unique identifier string.
    [[nodiscard]] virtual std::string generate() const = 0;

    /// Returns true if @p id conforms to this generator's format.
    [[nodiscard]] virtual bool is_valid(std::string_view id) const noexcept = 0;

    /// Returns a human-readable name for the underlying ID scheme.
    [[nodiscard]] virtual std::string_view scheme_name() const noexcept = 0;

protected:
    IIdGenerator() = default;
};

/// Shared-ownership pointer type for the ID generator (shared across metadata builders).
using IdGeneratorPtr = std::shared_ptr<IIdGenerator>;

/// Factory — creates and returns a RandomIdGenerator (UUID v4 backed).
[[nodiscard]] IdGeneratorPtr make_id_generator();

} // namespace storagesphere::utils
