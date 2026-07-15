/**
 * @file UUIDGenerator.hpp
 * @brief Compatibility shim — forwards to IIdGenerator.hpp.
 *
 * This header is kept so that existing #include "utils/UUIDGenerator.hpp"
 * statements continue to compile without modification.
 * All new code should include "utils/IIdGenerator.hpp" directly.
 *
 * Backward-compatibility aliases:
 *   IUUIDGenerator  → IIdGenerator
 *   UUIDGeneratorPtr→ IdGeneratorPtr
 *   make_uuid_generator() → make_id_generator()
 */

#pragma once

#include "utils/IIdGenerator.hpp"

namespace storagesphere::utils {

// ── Backward-compatibility aliases (no runtime cost) ─────────────────────────

/// Legacy name — prefer IIdGenerator in new code.
using IUUIDGenerator    = IIdGenerator;

/// Legacy pointer alias — prefer IdGeneratorPtr in new code.
using UUIDGeneratorPtr  = IdGeneratorPtr;

/// Legacy factory — prefer make_id_generator() in new code.
[[nodiscard]] inline IdGeneratorPtr make_uuid_generator() {
    return make_id_generator();
}

} // namespace storagesphere::utils
